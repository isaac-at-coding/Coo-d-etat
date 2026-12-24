// Online play over a simulated link: whole matches agree whatever the network does, nobody can cheat,
// freeze or flood the other side, and a match goes on after a lost connection or a restart.
// With -DCOO_OLD it compiles against 0.8.0, to see which of these holes that version had.
// Which match a seed plays changes with every rule. No check may depend on it: see scene(). An offset for all
// seeds as the argument plays others.
#include "match.h"
#include <unistd.h>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <optional>
using namespace coo_d_etat;
using nlohmann::json;

static int fails = 0;
static void check(bool ok, const std::string& what) { if (!ok) fails++; printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); fflush(stdout); }

namespace {

uint64_t offset = 0;

#ifdef COO_OLD
bool finished(const CooDEtatGame& g) { return g.over() || g.phase() == Phase::VictoryDigest; }
std::string slotOf(const gk::mp::Room&) { return "turn"; }
#else
using duel::finished;
std::string slotOf(const gk::mp::Room& r) { return static_cast<const duel::Rules*>(r.game())->slot(); }
#endif

// An honest player's window on one side, and on the other a peer whose code we write: it holds the real
// invite and a valid seat, and signs whatever it likes.
struct Table {
    std::shared_ptr<sim::Network> net;
    gk::HostConfig cfg;
    std::unique_ptr<Duel> duel;
    std::unique_ptr<sim::Player> peer;
    gk::mp::Key key = gk::mp::Key::make();
    Pilot me{1}, them{2};
    json last;
    int side, peerSide;
    int64_t nextTick = 0, began = 0;
    bool honest = true;                    // the peer plays its turns
    std::string dir;

    std::unique_ptr<gk::mp::Net> wrap(const std::string& invite) {
        auto raw = std::make_unique<sim::Link>(net);
#ifdef COO_OLD
        (void)invite;
        return raw;
#else
        std::array<unsigned char, duel::kInviteHex / 2> b{};
        sodium_hex2bin(b.data(), b.size(), invite.c_str(), invite.size(), nullptr, nullptr, nullptr);
        return std::make_unique<duel::Line>(std::move(raw), duel::lineKey(b.data() + duel::kInviteBytes + 32), false);
#endif
    }
    json start(const std::string& mode, const std::string& code) {
        duel = std::make_unique<Duel>();
#ifdef COO_TUNE
        COO_TUNE(*duel, "");
#endif
        Params p;
        p.pvp = true; p.playerPigeons = p.enemyPigeons = 4;
        return duel->start(mode, code, p, [this] { return std::unique_ptr<gk::mp::Net>(std::make_unique<sim::Link>(net)); }, dir);
    }
    // The honest side hosts (ours=0) or joins a room the peer opened under its own rules.
    explicit Table(sim::Conditions c = {}, uint64_t seed = 1, const std::string& folder = "") : side(0), peerSide(1), dir(folder) {
        sim::now = 1800000000000 + (int64_t)seed * 86400000;
        sim::seedRandom(seed);
        net = std::make_shared<sim::Network>(c, seed);
        cfg.picture = [](const gk::Game&, json&) {};
        began = sim::now;
        const json opened = start("host", "");
        invite = opened["invite"];
        peer = std::make_unique<sim::Player>(duel::mpSpec(), key, wrap(invite), "");
        peer->with([&](gk::mp::Player& p) { p.join(invite.substr(10, 64)); std::string why; return p.requestSeat("", why); });
    }
    std::string invite;

    void step() {
        sim::now += 33;
        net->run();
        if (sim::now >= nextTick) { sim::Player::tickAll(); nextTick = sim::now + 1000; }
        if (duel) {
            const auto& g = duel->game();
            last = drawn(*duel, g.activeTeam() == side && !last.is_null() && last["waiting"] == "" ? me(g) : 0, cfg);
        }
        if (peer && honest) peerPlays();
    }
    // The peer's whole turn as one message, two seconds after it is due.
    int64_t dueAt = 0;
    std::vector<int> turnKeys(const CooDEtatGame& from) {
        CooDEtatGame g = from;
        std::vector<int> keys;
        const int t = g.turnsPlayed();
        while (!finished(g) && g.turnsPlayed() == t && keys.size() < duel::kMaxKeys) { keys.push_back(them(g)); g.step(keys.back(), {}); }
        return keys;
    }
    bool peerDue() {
        return peer->with([&](gk::mp::Player& p) { for (auto& d : p.room().due()) if (d.seat == peerSide) return true; return false; });
    }
    const CooDEtatGame& peerGame() { return static_cast<const duel::Rules*>(peer->with([](gk::mp::Player& p) { return p.room().game(); }))->g; }
    void peerPlays() {
        if (!peerDue()) { dueAt = 0; return; }
        if (!dueAt) dueAt = sim::now + 2000;
        if (sim::now < dueAt) return;
        act(turnKeys(peerGame()));
        dueAt = 0;
    }
    std::string act(const std::vector<int>& keys) {
        std::string why;
        peer->with([&](gk::mp::Player& p) { return p.act(slotOf(p.room()), duel::encode(keys), why); });
        return why;
    }
    // Signs a message for any round and state and puts it on the wire, past every check of the peer's own code.
    json forge(const std::string& kind, int64_t round, const std::string& slot, const json& body, const std::string& state, int64_t when, const std::string& prev = "") {
        return peer->with([&](gk::mp::Player& p) {
            const auto& r = p.room();
            json m = {{"v", 1}, {"game", duel::kGame}, {"room", r.id()}, {"kind", kind}, {"round", round}, {"slot", slot}, {"seat", peerSide},
                      {"prev", prev.empty() ? head() : prev}, {"state", state}, {"when", when}, {"body", body}};
            gk::mp::sign(m, key);
            return m;
        });
    }
    std::string head() {
        return peer->with([&](gk::mp::Player& p) {
            const std::string h = p.room().head(peerSide);
            if (!h.empty()) return h;
            for (auto& [id, m] : p.room().messages()) if (m["kind"] == "roster") return id;
            return h;
        });
    }
    void put(const json& m) {
        const std::string plain = m.dump();
#ifdef COO_OLD
        net->put(77, topic(), plain);
#else
        std::array<unsigned char, duel::kInviteHex / 2> b{};
        sodium_hex2bin(b.data(), b.size(), invite.c_str(), invite.size(), nullptr, nullptr, nullptr);
        duel::Wire w;
        w.key = duel::lineKey(b.data() + duel::kInviteBytes + 32);
        net->put(77, topic(), w.seal(plain));
#endif
    }
#ifndef COO_OLD
    // A word beside the match, signed by whoever.
    json word(const std::string& kind, const std::string& says, const gk::mp::Key& by) const {
        unsigned char sig[crypto_sign_BYTES];
        const std::string text = duel::Wire::noteText(topic(), kind, says);
        crypto_sign_detached(sig, nullptr, reinterpret_cast<const unsigned char*>(text.data()), text.size(), by.sk.data());
        return {{"note", kind}, {"invite", says}, {"sig", gk::toHex(sig, sizeof sig)}};
    }
#endif
    std::string topic() const { return gk::mp::roomTopic(duel::kGame, invite.substr(10, 64)); }
    // Runs until f() or so many seconds. Returns the seconds it took, -1 if it never came.
    double until(double seconds, const std::function<bool()>& f) {
        const int64_t from = sim::now;
        while (sim::now - from < (int64_t)(seconds * 1000)) { if (f()) return (double)(sim::now - from) / 1000; step(); }
        return f() ? seconds : -1;
    }
    bool over() const { return !last.is_null() && last["over"].get<bool>(); }
    bool closed() const { return !last.is_null() && last["closed"].get<bool>(); }
    bool won() const { return over() && last["won"].get<bool>(); }
    // One flock is gone: the match ended as matches do. Everything else that ends one is about the line or the peer.
    bool byRules() const { return duel && finished(duel->game()); }
    bool ended() const { return over() || closed(); }
    bool caught() const { return won() && !byRules(); }
    int turns() const { return duel->game().turnsPlayed(); }
    bool mine() const { return duel->game().activeTeam() == side && duel->game().phase() == Phase::Turn; }
    std::string state() { return peer->with([](gk::mp::Player& p) { return p.room().stateHash(); }); }
    int64_t round() { return peer->with([](gk::mp::Player& p) { return p.room().round(); }); }
    std::string said() const { return last.is_null() ? "nothing" : (over() ? (won() ? "won" : "lost") : closed() ? "closed" : "goes on") + (", " + last["why"].get<std::string>()) + " " + last["waiting"].get<std::string>(); }
};

// Plays f on a match, and on another one as long as the rules ended it before f had what it needs: f then
// returns nothing. An end by the rules is never taken for a cheat that was caught, nor for a match that was lost.
using Result = std::optional<bool>;
void scene(const sim::Conditions& c, uint64_t seed, const std::string& dir, const std::function<Result(Table&, std::string&)>& f) {
    std::string what = "no match lasted long enough";
    for (uint64_t i = 0; i < 40; i++) {
        if (!dir.empty()) { std::filesystem::remove_all(dir); }
        Table t(c, offset + seed + 1000 * i, dir);
        std::string said;
        const Result ok = f(t, said);
        if (!said.empty()) what = said;
        if (ok) { check(*ok, said); return; }
    }
    check(false, what + " (in none of 40 matches)");
}
// The peer has to move, and we have seen that many turns.
bool toPeer(Table& t, int turns) {
    return t.until(900, [&] { return t.ended() || (t.turns() >= turns && t.peerDue() && t.duel->game().activeTeam() == t.peerSide); }) >= 0 && !t.ended();
}

sim::Conditions rough(int latency, int jitter, double loss, double twice) {
    sim::Conditions c;
    c.latencyMs = latency; c.jitterMs = jitter; c.loss = loss; c.twice = twice;
    return c;
}

// hurry: both players use the keys that end a turn and wind forward, all the time.
void agreement(bool hurry) {
    int over = 0, same = 0, n = 0; std::string trouble;
    int64_t most = 0; double sent = 0, turns = 0;
    for (auto c : {rough(50, 50, 0, 0), rough(400, 4600, 0, .3), rough(300, 3000, .3, .3), rough(0, 0, 1, 0)})
        for (uint64_t seed : {1, 2, 3}) {
            if (c.loss > .2) { c.storeSilent = .2; c.storeAnswerMs = 3000; }
            auto r = sim::playMatch(c, offset + seed, {{"pvp", true}, {"playerPigeons", 2}, {"enemyPigeons", 2}, {"env", (int)seed - 1}}, 0
#ifdef COO_TUNE
                , [](Duel& d) { COO_TUNE(d, ""); }
#else
                , {}
#endif
                , {}, hurry
            );
            n++; over += r.over; same += r.hash[0] == r.hash[1] && r.winner[0] == r.winner[1]; trouble += r.trouble;
            most = std::max(most, r.worst10min);
            if (c.loss == 0) { sent += (double)(r.messages[0] + r.messages[1]) - 3; turns += r.turns; }   // without open, join and roster
        }
    check(over == n && same == n && trouble.empty(), std::to_string(n) + (hurry ? " hurried" : "") + " matches over good, slow, lossy and Store-only links end the same on both sides " + trouble);
    // By design: two shares of a long think, the shot, the rest. What gets lost goes out again, so only without loss.
    check(most < 85 && sent <= 5 * turns, "at most " + std::to_string(most) + " messages in ten minutes per player, " + std::to_string(sent / turns).substr(0, 4) + " a turn where nothing is lost");
}

void strangers() {
    // A stranger reads the topic and asks for the seat before the friend does.
    sim::Conditions c; c.latencyMs = 100;
    bool stolen = false;
    scene(c, 5, "", [&](Table& t, std::string& said) -> Result {
        t.peer.reset();                    // the friend isn't here yet
        t.net->queue.clear();
        const auto thief = gk::mp::Key::make();
        gk::mp::Room fake(duel::mpSpec(), t.invite.substr(10, 64));
        std::string why;
        for (int i = 0; i < 100; i++) t.step();
        const json ask = fake.composeJoin(thief, "", sim::now, why);
        t.net->put(66, t.topic(), ask.dump());
        for (int i = 0; i < 100; i++) t.step();
        stolen = t.last["waiting"] == "";
        said = "a stranger on the topic, without the invite, gets no seat";
        return !stolen;
    });
    if (stolen) return;
    scene(c, 6, "", [&](Table& t, std::string& said) -> Result {
        t.peer.reset();
        t.net->queue.clear();
        for (int i = 0; i < 100; i++) t.step();
        // Noise: garbage, an oversized message, a copy of everything heard so far.
        for (int i = 0; i < 200; i++) { std::string junk(1 + (size_t)i * 37, '\0'); randombytes_buf(junk.data(), junk.size()); t.net->put(66, t.topic(), junk); }
        t.net->put(66, t.topic(), std::string(2000000, 'x'));
        t.net->put(66, t.topic(), std::string(3000, '['));
        const auto heard = t.net->store;
        for (auto& m : heard) t.net->put(66, m.topic, m.bytes);
        std::string why;
        t.peer = std::make_unique<sim::Player>(duel::mpSpec(), t.key, t.wrap(t.invite), "");
        t.peer->with([&](gk::mp::Player& p) { p.join(t.invite.substr(10, 64)); return p.requestSeat("", why); });
        t.until(900, [&] { return t.ended() || t.turns() >= 5; });
        if (t.byRules()) return {};
        said = "garbage, oversized messages and replayed copies change nothing: " + t.said();
        return t.turns() >= 5 && !t.ended();
    });
}

void cheats() {
    sim::Conditions c; c.latencyMs = 100; c.jitterMs = 50;
    auto secs = [](double s) { return " after " + std::to_string((int)s) + " s"; };
    scene(c, 11, "", [&](Table& t, std::string& said) -> Result {
        if (!toPeer(t, 4)) return {};
        t.honest = false;
        auto keys = t.turnKeys(t.peerGame());
        keys.insert(keys.end(), 40, kInFire);   // on into our turn
        t.put(t.forge("act", t.round(), "turn", duel::encode(keys), t.state(), sim::now));
        const double took = t.until(400, [&] { return t.ended(); });
        said = "inputs past the end of the turn: " + t.said() + secs(took);
        return took >= 0 && took < 5 && t.caught();
    });
    scene(c, 12, "", [&](Table& t, std::string& said) -> Result {
        if (!toPeer(t, 4)) return {};
        t.honest = false;
        const auto keys = t.turnKeys(t.peerGame());
        auto other = keys;
        for (auto& k : other) if (!k) { k = kInAimUp; break; }
        if (other == keys) return {};
        const int64_t round = t.round();
        const std::string state = t.state(), prev = t.head();
        t.put(t.forge("act", round, "turn", duel::encode(keys), state, sim::now, prev));
        t.until(400, [&] { return t.ended() || t.mine(); });      // shown, and our turn has begun
        for (int i = 0; i < 60; i++) t.step();
        if (t.byRules()) return {};
        t.put(t.forge("act", round, "turn", duel::encode(other), state, sim::now, prev));
        const double took = t.until(400, [&] { return t.ended(); });
        said = "two versions of one turn, the second after we saw the first: " + t.said() + secs(took);
        return took >= 0 && took < 5 && t.caught();
    });
    scene(c, 14, "", [&](Table& t, std::string& said) -> Result {
        // The peer takes nearly all its time, dates its move back to the start of it, and at once skips us.
        if (!toPeer(t, 4)) return {};
        t.honest = false;
        const auto keys = t.turnKeys(t.peerGame());
        const int64_t due = t.peer->with([&](gk::mp::Player& p) { return p.room().dueSince(t.peerSide); });
        const int64_t limit = t.peer->with([&](gk::mp::Player& p) { return p.room().deadline("turn"); });
        while (sim::now < due + limit - 20000) t.step();
        t.put(t.forge("act", t.round(), "turn", duel::encode(keys), t.state(), due));
        t.until(5, [&] { return !t.peerDue(); });
        t.put(t.forge("skip", t.round(), "turn", {{"target", t.side}}, t.state(), sim::now + 25000));
        t.until(20, [&] { return t.ended(); });
        if (t.byRules()) return {};
        said = "a move dated back and our turn skipped at once: " + t.said();
        return !t.ended() || t.caught();
    });
    scene(c, 15, "", [&](Table& t, std::string& said) -> Result {
        if (!toPeer(t, 4)) return {};
        t.honest = false;
        const double took = t.until(1000, [&] { return t.ended(); });
        said = "a peer that stops playing loses" + secs(took) + ": " + t.said();
        return took > 0 && t.caught();
    });
    scene(c, 16, "", [&](Table& t, std::string& said) -> Result {
        // Stalling in small parts, one every 18 s: as short as the rules let it, or else long ones.
        if (!toPeer(t, 4)) return {};
        t.honest = false;
        const int64_t from = sim::now;
        int parts = 0; std::string refused; int64_t lastPart = from;
        const int turn = t.turns();
        while (sim::now - from < 24 * 3600 * 1000LL && !t.ended() && t.turns() == turn) {
#ifdef COO_OLD
            const int least = 120;
#else
            const int least = duel::kMinPartTicks;
#endif
            if (t.peerDue() && sim::now - lastPart > 18000) {
                lastPart = sim::now;
                for (int n : {1, least, 200}) {        // a short one if it is taken, or else a long one
                    std::vector<int> part((size_t)n, 0);
                    part[0] = kInAimUp;
                    if ((refused = t.act(part)).empty()) { parts++; break; }
                }
                if (!refused.empty()) break;
            }
            t.step();
        }
        const double minutes = (double)(sim::now - from) / 60000;
        said = "a turn stalled part by part lasts " + std::to_string(minutes).substr(0, 3) + " min at most (" + std::to_string(parts) + " parts) " + refused;
        said += ", then: " + t.said();
        return parts > 3 && minutes < 2.5 && t.ended() && t.caught();
    });
#ifndef COO_OLD
    scene(c, 18, "", [&](Table& t, std::string& said) -> Result {
        // "Your turn took too long", said by a peer: about a turn that has just begun, and by a stranger who has the invite.
        if (t.until(600, [&] { return t.ended() || (t.turns() > 2 && t.mine()); }) < 0 || t.ended()) return {};
        const std::string turn = std::to_string(t.turns());
        t.put(t.word("late", turn, gk::mp::Key::make()));
        for (const char* odd : {"", "-3", "99999999999999999999", "1e3", "0"}) t.put(t.word("late", odd, t.key));
        t.until(5, [&] { return t.ended(); });
        const bool deaf = !t.ended() || t.byRules();
        t.put(t.word("late", turn, t.key));
        t.until(20, [&] { return t.ended(); });
        if (t.byRules()) return {};
        said = "a peer that calls us late in a turn that has just begun: " + t.said();
        return deaf && t.caught();
    });
    scene(c, 19, "", [&](Table& t, std::string& said) -> Result {
        // The same word after this computer slept through its own turn: true.
        if (t.until(600, [&] { return t.ended() || (t.turns() > 2 && t.mine()); }) < 0 || t.ended()) return {};
        t.step();
        const std::string turn = std::to_string(t.turns());
        sim::now += 115000;
        t.put(t.word("late", turn, t.key));
        for (int i = 0; i < 40 && !t.ended(); i++) t.step();
        if (t.byRules()) return {};
        said = "a peer that calls us late after we slept for 115 s: " + t.said();
        return t.ended() && !t.won();
    });
#endif
    scene(c, 17, "", [&](Table& t, std::string& said) -> Result {
        // 6000 different messages, all signed by the peer: rounds to come, other states, leaves long ago.
        if (!toPeer(t, 4)) return {};
        t.honest = false;
        const auto keys = t.turnKeys(t.peerGame());
        const std::string state = t.state(), prev = t.head();
        const int64_t round = t.round();
        const auto cpu = [from = std::clock()] { return (double)(std::clock() - from) / CLOCKS_PER_SEC; };   // whatever else the machine does
        for (int i = 0; i < 6000 && cpu() < 40; i++) {
            t.put(t.forge("act", round + 5 + i, "turn", {{"k", {i % 200}}}, prev, sim::now, std::string(64, 'a')));
            if (i % 60 == 59) for (int k = 0; k < 8; k++) t.step();
        }
        const double sec = cpu();
        t.put(t.forge("act", round, "turn", duel::encode(keys), state, sim::now, prev));
        const bool on = t.until(60, [&] { return t.byRules() || t.mine(); }) >= 0;
        said = "6000 junk messages cost " + std::to_string(sec).substr(0, 4) + " s of CPU; the sender's own next move " + (on ? "is taken" : "is refused") + ": " + t.said();
        return sec < 35;
    });
}

// Whoever is about to lose may claim that we let a turn pass which we played: any turn, before or after its deadline.
void falseSkips() {
    int early = 0, on = 0, late = 0, won = 0; std::string trouble;
    sim::Conditions c; c.latencyMs = 200; c.jitterMs = 200;
    struct Turn { int64_t round, when; std::string slot, state; };
    for (uint64_t seed = 70; seed < 74; seed++) for (int at : {4, 10}) for (size_t which = 0; which < 3; which++) for (bool soon : {true, false})
        for (uint64_t i = 0; i < 40; i++) {
            Table t(c, offset + seed + 1000 * i);
            if (t.until(1500, [&] { return t.ended() || (t.turns() >= at && t.peerDue()); }) < 0 || t.ended()) continue;   // a short match: another one
            std::vector<Turn> ours;
            const int64_t deadline = t.peer->with([&](gk::mp::Player& p) {
                for (auto& [id, m] : p.room().messages()) if (m["kind"] == "act" && m["seat"] == t.side) ours.push_back({m["round"], m["when"], m["slot"], m["state"]});
                std::sort(ours.begin(), ours.end(), [](auto& a, auto& b) { return a.round < b.round; });
                return p.room().deadline(ours[(ours.size() - 1) * which / 2].slot);
            });
            const Turn turn = ours[(ours.size() - 1) * which / 2];
            const int64_t limit = turn.when + deadline;    // no later than that it was allowed
            t.honest = false;
            if (!soon) while (sim::now < limit && !t.ended()) t.step();
            if (!t.ended()) t.put(t.forge("skip", turn.round, turn.slot, {{"target", t.side}}, turn.state, soon ? std::min(sim::now, limit - 20000) : sim::now));
            t.until(20, [&] { return t.ended(); });
            if (soon) { early++; on += !t.ended(); } else { late++; won += t.caught(); }
            if (soon ? t.ended() : !t.caught()) trouble += " seed " + std::to_string(seed + 1000 * i) + ": " + t.said();
            break;
        }
    check(early == 24 && late == 24 && on == early && won == late, "false skips of turns we played: before their time " + std::to_string(on) + " of " + std::to_string(early)
          + " refused, after it we won " + std::to_string(won) + " of " + std::to_string(late) + trouble);
}

// A host whose room gives the guest no time, or other rules than the invite says.
void crookedHost() {
#ifndef COO_OLD
    for (int kind : {0, 1}) {
        sim::seedRandom(21 + (uint64_t)kind);
        sim::now = 1900000000000 + kind * 86400000;
        auto net = std::make_shared<sim::Network>(sim::Conditions{}, 3);
        const auto key = gk::mp::Key::make();
        Params p; p.pvp = true;
        duel::Place place;
        place.settings = duel::pack(p);
        randombytes_buf(place.secret.data(), place.secret.size());
        sim::Player host(duel::mpSpec(), key, std::make_unique<duel::Line>(std::make_unique<sim::Link>(net), duel::lineKey(place.secret.data()), false), "");
        gk::mp::OpenRules rules;
        rules.rules = duel::mpSpec().rulesVersion;
        auto params = p.toJson();
        if (kind) params["playerPigeons"] = 6;
        rules.params = params;
        rules.deadlines = kind ? duel::deadlines(p) : json{{"*", 1}};
        const std::string room = host.with([&](gk::mp::Player& h) { return h.create(rules); });
        Duel guest; guest.threads = false;
        gk::HostConfig cfg; cfg.picture = [](const gk::Game&, json&) {};
        guest.start("join", place.invite(room), {}, [&] { return std::unique_ptr<gk::mp::Net>(std::make_unique<sim::Link>(net)); }, "");
        json last;
        for (int i = 0; i < 30 * 30; i++) { sim::now += 33; net->run(); if (i % 30 == 0) sim::Player::tickAll(); last = drawn(guest, 0, cfg); if (last["closed"] == true) break; }
        check(last["closed"] == true, std::string(kind ? "a room with other rules than its invite" : "a room that gives a turn 1 ms") + " is refused: " + last["waiting"].get<std::string>());
    }
#endif
}

void interruptions() {
    sim::Conditions c; c.latencyMs = 300; c.jitterMs = 300;
    // Offline for a while from the start of our turn on.
    for (int seconds : {30, 60})
        scene(c, 30 + (uint64_t)seconds, "", [&](Table& t, std::string& said) -> Result {
            t.until(900, [&] { return t.ended() || (t.turns() >= 3 && t.mine()); });
            const int turn = t.turns();
            t.net->sides[0].offline = true;
            for (int i = 0; i < seconds * 30; i++) t.step();
            t.net->sides[0].offline = false;
            const double took = t.until(300, [&] { return t.ended() || t.turns() >= turn + 2; });
            if (t.byRules()) return {};
            said = std::to_string(seconds) + " s offline: the match goes on " + std::to_string((int)took) + " s later: " + t.said();
            return took >= 0 && !t.ended();
        });
#ifndef COO_OLD
    // Basecamp restarts in the middle of a turn: the host takes its seat again with its own invite.
    const std::string dir = std::string(std::getenv("TMPDIR") ? std::getenv("TMPDIR") : "/tmp") + "/coo_link_seat_" + std::to_string(::getpid());
    scene(c, 40, dir, [&](Table& t, std::string& said) -> Result {
        t.until(900, [&] { return t.ended() || (t.turns() >= 5 && t.mine()); });
        if (t.ended()) return {};
        const int turn = t.turns();
        t.duel.reset();
        for (int i = 0; i < 30 * 30; i++) t.step();
        const bool offered = duel::unfinished(dir) == t.invite;
        const auto again = t.start("join", t.invite);
        t.last = nullptr;
        const bool seat = again.value("duel", "") == "host" && again.value("side", -1) == 0;
        const double back = t.until(60, [&] { return t.ended() || (t.turns() >= turn && t.mine()); });
        const bool there = back >= 0 && back < 25 && t.turns() == turn && !t.ended();
        t.until(900, [&] { return t.ended() || t.turns() >= turn + 4; });
        if (there && t.byRules()) return {};
        const bool on = t.turns() >= turn + 4 && !t.ended();
        struct stat st{};
        ::stat(duel::seatFile(dir, t.invite.substr(10, 64)).c_str(), &st);
        const bool hidden = (st.st_mode & 0777) == 0600;
        t.duel->leave();
        const bool gone = duel::unfinished(dir).empty();
        said = std::string("a restart: the cut-off match is ") + (offered ? "" : "NOT ") + "offered again, the host " + (seat ? "has" : "does NOT have") + " its seat back, "
             + (there ? "in its turn after " : "NOT in its turn after ") + std::to_string(back).substr(0, 4) + " s, " + (on ? "plays on" : "does NOT play on") + ", the seat file is " + (hidden ? "" : "NOT ")
             + "private, a match that was left is " + (gone ? "not offered again" : "STILL offered") + ": " + t.said();
        return offered && seat && there && on && hidden && gone;
    });
    std::filesystem::remove_all(dir);
#endif
}

// What a part may be, apart from the rules of the game.
void parts() {
#ifndef COO_OLD
    Params p; p.pvp = true;
    duel::Rules r(std::string(64, 'b'), p);
    auto body = [](int n, int key = kInAimUp) { return duel::encode(std::vector<int>((size_t)n, key)); };
    check(r.check({0, "turn"}, body(duel::kMinPartTicks - 1)) == "too short a part" && r.check({0, "turn"}, body(duel::kMinPartTicks)).empty(), "a part that only walks and aims has a least length");
    check(r.check({0, "turn"}, body(duel::kMinPartTicks, 0)) == "a part that shows nothing", "and shows something");
    check(!r.check({0, "more"}, body(duel::kMinPartTicks)).empty(), "the first part of a turn is in its own slot");
    int n = 0;
    while (n < 100 && r.due()[0].seat == 0 && r.check(r.due()[0], body(duel::kMinPartTicks)).empty()) { r.resolve(r.due(), {body(duel::kMinPartTicks)}, {false}); n++; }
    check(n < duel::kMaxParts, "a turn has at most " + std::to_string(duel::kMaxParts) + " parts (" + std::to_string(n) + " open ones taken)");
    // The certain part of a shot ends exactly where input counts again.
    CooDEtatGame g(std::string(64, 'c'), p);
    std::vector<int> keys;
    while (g.phase() == Phase::Turn) { keys.push_back(keys.size() < 15 ? kInAimUp : g.charge() < 60 ? kInFire : 0); g.step(keys.back(), {}); }
    const size_t fired = keys.size();
    duel::certain(g, keys);
    for (size_t i = fired; i < keys.size(); i++) g.step(0, {});
    check(keys.size() > fired + 10 && duel::steerable(g), "a shot is sent with its whole flight, " + std::to_string(keys.size() - fired) + " ticks ahead");
#endif
}

}  // namespace

// Somebody who corrects the aim with quick taps fills a message long before the turn is over: it has to go out all the same.
void taps() {
    std::string trouble; int turns = 0;
    for (int press : {2, 3}) for (int seconds : {20, 60}) for (uint64_t seed : {1, 2}) {
        tapping = press;
        auto r = sim::playMatch(rough(400, 600, 0, 0), seed + offset, {{"teamSize", 2}, {"turnSeconds", seconds}}, 6, [](Duel& d) { COO_TUNE(d, ""); });
        turns += r.turns; trouble += r.trouble;
    }
    tapping = 0;
    check(turns > 20 && trouble.empty(), std::to_string(turns) + " turns full of quick taps go through " + trouble);
}

// The rival's turn runs like a film: it starts soon after the first key and rarely stops in mid-step, also with somebody
// who walks and aims for seconds, and never with a bird in the air.
void film() {
    std::vector<double> first, step; int64_t most = 0; size_t frozen = 0; std::string trouble;
    restless = true;
    for (uint64_t seed = 1; seed <= 6; seed++) {
        auto r = sim::playMatch(rough(400, 600, 0, 0), offset + 90 + seed, {{"pvp", true}, {"playerPigeons", 3}, {"enemyPigeons", 3}}, 12, [](Duel& d) { COO_TUNE(d, ""); });
        first.insert(first.end(), r.first.begin(), r.first.end()); step.insert(step.end(), r.midStep.begin(), r.midStep.end());
        most = std::max(most, r.worst10min); trouble += r.trouble; frozen += r.frozen.size();
    }
    restless = false;
    std::sort(first.begin(), first.end());
    const double median = first.empty() ? 99 : first[first.size() / 2] / 1000, stops = 100. * (double)std::count_if(step.begin(), step.end(), [](double x) { return x > 300; }) / (double)std::max<size_t>(1, step.size());
    check(first.size() > 30 && median < 3 && stops < 15 && !frozen && most < 85 && trouble.empty(), "the rival's film starts " + std::to_string(median).substr(0, 3) + " s after the first key, and stops in mid-step in " + std::to_string((int)stops) + " % of " + std::to_string(first.size()) + " turns, in the air " + std::to_string(frozen) + " times, with at most " + std::to_string(most) + " messages " + trouble);
}

#ifndef COO_OLD
// Three matches in a row: the messages of the last one count in the next.
void rematches() {
    int64_t most = 0; std::string trouble, each; std::vector<double> first; size_t frozen = 0; int over = 0;
    restless = true;
    for (uint64_t seed : {1, 2}) {
        std::vector<int64_t> at[2];
        std::shared_ptr<duel::Sent> sent[2] = {std::make_shared<duel::Sent>(), std::make_shared<duel::Sent>()};
        for (uint64_t n = 0; n < 3; n++) {
            int side = 0;
            auto r = sim::playMatch(rough(400, 600, .1, .1), offset + 120 + 10 * seed + n, {{"pvp", true}, {"playerPigeons", 3}, {"enemyPigeons", 3}}, 0, [&](Duel& d) { COO_TUNE(d, ""); d.sent = sent[side++]; });
            sim::startAt = r.endedAt + 3000;
            trouble += r.trouble; over += r.over; frozen += r.frozen.size();
            first.insert(first.end(), r.first.begin(), r.first.end());
            for (int i : {0, 1}) at[i].insert(at[i].end(), r.at[i].begin(), r.at[i].end());
        }
        sim::startAt = 0;
        for (auto& v : at) for (size_t a = 0, b = 0; b < v.size(); b++) { while (v[b] - v[a] > 600000) a++; most = std::max(most, (int64_t)(b - a + 1)); }
    }
    restless = false;
    std::sort(first.begin(), first.end());
    check(over == 6 && most < 85 && !frozen && trouble.empty(), "three matches in a row with 10 % loss, twice: at most " + std::to_string(most) + " messages in ten minutes, films start " + std::to_string(first[first.size() / 2] / 1000).substr(0, 3) + " s after the first key, p90 " + std::to_string(first[first.size() * 9 / 10] / 1000).substr(0, 3) + ", in the air " + std::to_string(frozen) + " times " + trouble);
}
#endif

int main(int argc, char** argv) {
    if (argc > 1) offset = std::strtoull(argv[1], nullptr, 10);
    parts();
    agreement(false);
    agreement(true);
    strangers();
    cheats();
    falseSkips();
    taps();
    film();
#ifndef COO_OLD
    rematches();
#endif
    crookedHost();
    interruptions();
    printf(fails ? "%d FAILED\n" : "online play: ok\n", fails);
    return fails ? 1 : 0;
}
