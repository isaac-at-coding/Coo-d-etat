// Online play over a simulated link: whole matches agree whatever the network does, nobody can cheat,
// freeze or flood the other side, and a match goes on after a lost connection or a restart.
// With -DCOO_OLD it compiles against 0.8.0, to see which of these holes that version had.
#include "match.h"
#include <unistd.h>
#include <cstdio>
#include <filesystem>
using namespace coo_d_etat;
using nlohmann::json;

static int fails = 0;
static void check(bool ok, const std::string& what) { if (!ok) fails++; printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); fflush(stdout); }

namespace {

#ifdef COO_OLD
std::string slotOf(const gk::mp::Room&) { return "turn"; }
#else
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
        p.pvp = true; p.playerPigeons = p.enemyPigeons = 3;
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
        while (!duel::finished(g) && g.turnsPlayed() == t && keys.size() < duel::kMaxKeys) { keys.push_back(them(g)); g.step(keys.back(), {}); }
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
    int turns() const { return duel->game().turnsPlayed(); }
    bool mine() const { return duel->game().activeTeam() == side && duel->game().phase() == Phase::Turn; }
    std::string state() { return peer->with([](gk::mp::Player& p) { return p.room().stateHash(); }); }
    int64_t round() { return peer->with([](gk::mp::Player& p) { return p.room().round(); }); }
    std::string said() const { return last.is_null() ? "nothing" : (over() ? (won() ? "won" : "lost") : closed() ? "closed" : "goes on") + (", " + last["why"].get<std::string>()) + " " + last["waiting"].get<std::string>(); }
};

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
            auto r = sim::playMatch(c, seed, {{"pvp", true}, {"playerPigeons", 2}, {"enemyPigeons", 2}, {"env", (int)seed - 1}}, 0
#ifdef COO_TUNE
                , [](Duel& d) { COO_TUNE(d, ""); }
#else
                , {}
#endif
                , {}, hurry
            );
            n++; over += r.over; same += r.hash[0] == r.hash[1] && r.winner[0] == r.winner[1]; trouble += r.trouble;
            most = std::max(most, r.worst10min); sent += (double)(r.messages[0] + r.messages[1]); turns += r.turns;
        }
    check(over == n && same == n && trouble.empty(), std::to_string(n) + (hurry ? " hurried" : "") + " matches over good, slow, lossy and Store-only links end the same on both sides " + trouble);
    check(most <= 60 && sent / turns < 3.6, "at most " + std::to_string(most) + " messages in ten minutes per player, " + std::to_string(sent / turns).substr(0, 4) + " a turn");
}

void strangers() {
    // A stranger reads the topic and asks for the seat before the friend does.
    sim::Conditions c; c.latencyMs = 100;
    Table t(c, 5);
    t.peer.reset();                        // the friend isn't here yet
    t.net->queue.clear();
    const auto thief = gk::mp::Key::make();
    gk::mp::Room fake(duel::mpSpec(), t.invite.substr(10, 64));
    std::string why;
    for (int i = 0; i < 100; i++) t.step();
    const json ask = fake.composeJoin(thief, "", sim::now, why);
    t.net->put(66, t.topic(), ask.dump());
    for (int i = 0; i < 100; i++) t.step();
    const bool stolen = t.last["waiting"] == "";
    check(!stolen, "a stranger on the topic, without the invite, gets no seat");
    if (stolen) return;
    // Noise: garbage, an oversized message, a copy of everything heard so far.
    for (int i = 0; i < 200; i++) { std::string junk(1 + (size_t)i * 37, '\0'); randombytes_buf(junk.data(), junk.size()); t.net->put(66, t.topic(), junk); }
    t.net->put(66, t.topic(), std::string(2000000, 'x'));
    t.net->put(66, t.topic(), std::string(3000, '['));
    const auto heard = t.net->store;
    for (auto& m : heard) t.net->put(66, m.topic, m.bytes);
    t.peer = std::make_unique<sim::Player>(duel::mpSpec(), t.key, t.wrap(t.invite), "");
    t.peer->with([&](gk::mp::Player& p) { p.join(t.invite.substr(10, 64)); return p.requestSeat("", why); });
    check(t.until(300, [&] { return t.turns() >= 5; }) > 0 && !t.closed() && !t.over(), "garbage, oversized messages and replayed copies change nothing: " + t.said());
}

void cheats() {
    sim::Conditions c; c.latencyMs = 100; c.jitterMs = 50;
    auto toPeer = [](Table& t, int turns) { return t.until(400, [&] { return t.turns() >= turns && t.peerDue() && t.duel->game().activeTeam() == t.peerSide; }) >= 0; };
    {
        Table t(c, 11);
        toPeer(t, 4);
        t.honest = false;
        auto keys = t.turnKeys(t.peerGame());
        keys.insert(keys.end(), 40, kInFire);   // on into our turn
        t.put(t.forge("act", t.round(), "turn", duel::encode(keys), t.state(), sim::now));
        const double took = t.until(400, [&] { return t.over() || t.closed(); });
        check(took >= 0 && took < 5 && t.won(), "inputs past the end of the turn: " + t.said() + " after " + std::to_string((int)took) + " s");
    }
    {
        Table t(c, 12);
        toPeer(t, 4);
        t.honest = false;
        const auto keys = t.turnKeys(t.peerGame());
        auto other = keys;
        for (auto& k : other) if (!k) { k = kInAimUp; break; }
        const int64_t round = t.round();
        const std::string state = t.state(), prev = t.head();
        t.put(t.forge("act", round, "turn", duel::encode(keys), state, sim::now, prev));
        t.until(400, [&] { return t.mine(); });      // shown, and our turn has begun
        for (int i = 0; i < 60; i++) t.step();
        t.put(t.forge("act", round, "turn", duel::encode(other), state, sim::now, prev));
        const double took = t.until(400, [&] { return t.over() || t.closed(); });
        check(took >= 0 && took < 5 && t.won(), "two versions of one turn, the second after we saw the first: " + t.said() + " after " + std::to_string((int)took) + " s");
    }
    for (uint64_t seed = 13, tries = 0;; seed += 100) {
        Table t(c, seed);
        const int64_t late = [] { Params p; p.pvp = true; return duel::deadlines(p)["turn"].get<int64_t>(); }() + 5000;
        t.until(400, [&] { return t.over() || (sim::now - t.began > late && t.peerDue()); });
        if (t.over() && ++tries < 30) continue;            // a short match: another one
        t.honest = false;
        // Our first turn, long played, "timed out": what a player signs who is about to lose.
        gk::mp::Room again(duel::mpSpec(), t.invite.substr(10, 64));
        std::map<int64_t, std::string> order;
        t.peer->with([&](gk::mp::Player& p) {
            for (auto& [id, m] : p.room().messages()) if (m["kind"] == "open" || m["kind"] == "roster") order[m["when"].get<int64_t>() * 2 + (m["kind"] == "roster")] = m.dump();
            return 0;
        });
        for (auto& [w, b] : order) again.add(b, sim::now);
        t.put(t.forge("skip", 0, "turn", {{"target", t.side}}, again.stateHash(), sim::now));
        const double took = t.until(20, [&] { return t.over() || t.closed(); });
        check(took >= 0 && t.won(), "skipping a turn we did play, at turn " + std::to_string(t.turns()) + ": " + t.said());
        break;
    }
    {
        // The peer takes nearly all its time, dates its move back to the start of it, and at once skips us.
        Table t(c, 14);
        toPeer(t, 4);
        t.honest = false;
        const auto keys = t.turnKeys(t.peerGame());
        const int64_t due = t.peer->with([&](gk::mp::Player& p) { return p.room().dueSince(t.peerSide); });
        const int64_t limit = t.peer->with([&](gk::mp::Player& p) { return p.room().deadline("turn"); });
        while (sim::now < due + limit - 20000) t.step();
        t.put(t.forge("act", t.round(), "turn", duel::encode(keys), t.state(), due));
        t.until(5, [&] { return !t.peerDue(); });
        t.put(t.forge("skip", t.round(), "turn", {{"target", t.side}}, t.state(), sim::now + 25000));
        const double took = t.until(20, [&] { return t.over() || t.closed(); });
        check(took < 0 || t.won(), "a move dated back and our turn skipped at once: " + t.said());
    }
    {
        Table t(c, 15);
        toPeer(t, 4);
        t.honest = false;
        const double took = t.until(1000, [&] { return t.over() || t.closed(); });
        check(took > 0 && t.won(), "a peer that stops playing loses after " + std::to_string((int)took) + " s: " + t.said());
    }
    {
        // Stalling in small parts: as short and as late as the rules let it.
        Table t(c, 16);
        toPeer(t, 4);
        t.honest = false;
        const int64_t from = sim::now;
        int parts = 0; std::string refused;
        const int turn = t.turns();
        while (sim::now - from < 24 * 3600 * 1000LL && !t.over() && !t.closed() && t.turns() == turn) {
            const int64_t left = t.peer->with([&](gk::mp::Player& p) { return p.room().dueSince(t.peerSide) + p.room().deadline(slotOf(p.room())) - sim::now; });
            if (t.peerDue() && left < 3000) { refused = t.act({0}); if (!refused.empty()) refused = t.act(std::vector<int>(120, 0)); if (refused.empty()) parts++; else break; }
            t.step();
        }
        const double minutes = (double)(sim::now - from) / 60000;
        check(minutes < 12, "a turn stalled part by part lasts " + std::to_string((int)minutes) + " min at most (" + std::to_string(parts) + " parts) " + refused);
    }
    {
        // 6000 different messages, all signed by the peer: rounds to come, other states, leaves long ago.
        Table t(c, 17);
        toPeer(t, 4);
        t.honest = false;
        const auto keys = t.turnKeys(t.peerGame());
        const std::string state = t.state(), prev = t.head();
        const int64_t round = t.round();
        const auto wall = std::chrono::steady_clock::now();
        double worst = 0;
        for (int i = 0; i < 6000; i++) {
            t.put(t.forge("act", round + 5 + i, "turn", {{"k", {i % 200}}}, prev, sim::now, std::string(64, 'a')));
            if (i % 60 == 59) { const auto a = std::chrono::steady_clock::now(); for (int k = 0; k < 8; k++) t.step(); worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count()); }
            if (std::chrono::steady_clock::now() - wall > std::chrono::seconds(40)) break;
        }
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - wall).count();
        t.put(t.forge("act", round, "turn", duel::encode(keys), state, sim::now, prev));
        const bool on = t.until(60, [&] { return t.mine(); }) >= 0;
        check(sec < 35, "6000 junk messages cost " + std::to_string(sec).substr(0, 4) + " s of CPU; the sender's own next move " + (on ? "is taken" : "is refused") + ": " + t.said());
    }
}

// A host whose room gives the guest no time, or other rules than the invite says.
// Whoever is about to lose may claim that we let a turn pass which we played: any turn, before or after its deadline.
void falseSkips() {
    int n = 0, on = 0, wins = 0; std::string trouble;
    sim::Conditions c; c.latencyMs = 200; c.jitterMs = 200;
    struct Turn { int64_t round, when; std::string slot, state; };
    for (uint64_t seed = 70; seed < 74; seed++) for (int at : {4, 10}) for (int which = 0; which < 3; which++) for (bool early : {true, false}) {
        Table t(c, seed);
        t.until(900, [&] { return t.over() || (t.turns() >= at && t.peerDue()); });
        if (t.over()) continue;                            // a short match
        std::vector<Turn> ours;
        const int64_t deadline = t.peer->with([&](gk::mp::Player& p) {
            for (auto& [id, m] : p.room().messages()) if (m["kind"] == "act" && m["seat"] == t.side) ours.push_back({m["round"], m["when"], m["slot"], m["state"]});
            std::sort(ours.begin(), ours.end(), [](auto& a, auto& b) { return a.round < b.round; });
            return p.room().deadline(ours[(ours.size() - 1) * (size_t)which / 2].slot);
        });
        const Turn turn = ours[(ours.size() - 1) * (size_t)which / 2];
        const int64_t limit = turn.when + deadline;        // no later than that it was allowed
        t.honest = false;
        if (!early) while (sim::now < limit && !t.over() && !t.closed()) t.step();
        if (!t.over()) t.put(t.forge("skip", turn.round, turn.slot, {{"target", t.side}}, turn.state, early ? std::min(sim::now, limit - 20000) : sim::now));
        t.until(20, [&] { return t.over() || t.closed(); });
        n++; on += !t.over() && !t.closed(); wins += t.won();
        if (!t.won() && (t.over() || t.closed())) trouble += " seed " + std::to_string(seed) + ": " + t.said();
    }
    check(n > 20 && on && wins && on + wins == n, std::to_string(n) + " false skips of turns we played: refused and played on " + std::to_string(on) + " times, won " + std::to_string(wins) + trouble);
}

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
    // Offline for a while in the middle of our turn and of theirs.
    for (int seconds : {30, 60}) {
        Table t(c, 30 + (uint64_t)seconds);
        t.until(400, [&] { return t.turns() >= 3 && t.mine(); });
        const int turn = t.turns();
        t.net->sides[0].offline = true;
        for (int i = 0; i < seconds * 30; i++) t.step();
        t.net->sides[0].offline = false;
        const double took = t.until(200, [&] { return t.over() || t.closed() || t.turns() >= turn + 2; });
        check(took >= 0 && !t.over() && !t.closed(), std::to_string(seconds) + " s offline: the match goes on " + std::to_string((int)took) + " s later: " + t.said());
    }
#ifndef COO_OLD
    // Basecamp restarts in the middle of a turn: the host takes its seat again with its own invite.
    const std::string dir = std::string(std::getenv("TMPDIR") ? std::getenv("TMPDIR") : "/tmp") + "/coo_link_seat_" + std::to_string(::getpid());
    std::filesystem::remove_all(dir);
    {
        Table t(c, 40, dir);
        t.until(900, [&] { return t.turns() >= 5 && t.mine(); });
        const int turn = t.turns();
        t.duel.reset();
        for (int i = 0; i < 30 * 30; i++) t.step();
        check(duel::unfinished(dir) == t.invite, "the cut-off match is offered again");
        const auto again = t.start("join", t.invite);
        t.last = nullptr;
        const int64_t from = sim::now;
        check(again["duel"] == "host" && again["side"] == 0, "its own invite gives the host its own seat back");
        const double back = t.until(60, [&] { return t.over() || t.closed() || (t.turns() >= turn && t.mine()); });
        check(back >= 0 && back < 25 && t.turns() == turn && !t.over(), "back at turn " + std::to_string(t.turns()) + " after " + std::to_string((double)(sim::now - from) / 1000).substr(0, 4) + " s: " + t.said());
        t.until(400, [&] { return t.over() || t.closed() || t.turns() >= turn + 4; });
        check(!t.closed() && (t.turns() >= turn + 4 || t.duel->game().over()), "and plays on: " + t.said());
        struct stat st{};
        ::stat(duel::seatFile(dir, t.invite.substr(10, 64)).c_str(), &st);
        check((st.st_mode & 0777) == 0600, "the seat file is private");
        t.duel->leave();
        check(duel::unfinished(dir).empty(), "a match that was left isn't offered again");
    }
    std::filesystem::remove_all(dir);
#endif
}

// What a part may be, apart from the rules of the game.
void parts() {
#ifndef COO_OLD
    Params p; p.pvp = true;
    duel::Rules r(std::string(64, 'b'), p);
    auto body = [](int n, int key = 0) { return duel::encode(std::vector<int>((size_t)n, key)); };
    check(r.check({0, "turn"}, body(duel::kMinPartTicks - 1)) == "too short a part" && r.check({0, "turn"}, body(duel::kMinPartTicks)).empty(), "a part that only passes time has a least length");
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

int main() {
    parts();
    agreement(false);
    agreement(true);
    strangers();
    cheats();
    falseSkips();
    crookedHost();
    interruptions();
    printf(fails ? "%d FAILED\n" : "online play: ok\n", fails);
    return fails ? 1 : 0;
}
