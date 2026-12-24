#pragma once
#include "coo_d_etat.h"
#include "board.h"
#include "mp.h"
#include "line.h"
#include "tempo.h"
#include <sodium.h>
#include <sys/stat.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <unistd.h>

namespace coo_d_etat {

// Online matches run on GameKit's gk::mp (gamekit docs/multiplayer.md). Each part of a turn is one
// signed message: the active player's inputs, tick by tick, run-length encoded. Both players rebuild
// the match from the same set of messages, so nobody can rewrite a turn once it is out, and a
// missed message comes back from the Store or the other player. Nothing is sent while waiting.
//
// A turn goes out in the parts that are worth seeing early: the shot the moment it is fired, with the
// whole flight (nobody can act then, so it is certain: the sender works it out ahead), and the end of
// the turn the moment the shooter can do nothing more. In between, a long turn shares what was done so
// far, at most Pace::shares times. That is two to four messages a turn, against 100 per RLN epoch.
namespace duel {

constexpr const char* kGame = "coo-d-etat";
constexpr int kProtocol = 2;           // of online matches, apart from the rules: sealed messages, parts, deadlines
constexpr size_t kMaxKeys = 4096;      // inputs in one part
constexpr size_t kPartBytes = 3000;    // send a part before its body nears gk::mp's 4 KiB
constexpr int kMaxParts = 12;          // parts of one turn, and
constexpr int kMinPartTicks = 120;     // the shortest that neither fires nor ends it: no stalling part by part
constexpr int kInviteBytes = 5;        // settings, then the 32-byte room id and the secret that seals the match
constexpr size_t kInviteHex = 2 * (kInviteBytes + 32 + kSecretBytes);

// When parts are sent, and how fast the other side shows them. Presentation and timing only: any pace
// plays with any other.
struct Pace {
    bool shot = true;        // a part the moment the shot is fired, flight included
    int shareTicks = 150;    // while aiming and walking, share what is older than this...
    int shares = 2;          // ...so many times a turn
    int budget = 60;         // messages in ten minutes; above it a turn goes out whole
};

inline bool finished(const CooDEtatGame& g) { return g.over() || g.phase() == Phase::VictoryDigest; }
// Whether input counts now. While it doesn't, what happens next is certain.
inline bool steerable(const CooDEtatGame& g) { return g.phase() == Phase::Turn || g.phase() == Phase::Retreat; }
inline int inputLimit() { return kDropBase + 2 * kW + int(Weapon::Count); }

// [[input, repeats], ...], with a bare input for a run of one.
inline nlohmann::json encode(const std::vector<int>& keys) {
    nlohmann::json runs = nlohmann::json::array();
    for (size_t i = 0; i < keys.size();) {
        size_t j = i;
        while (j < keys.size() && keys[j] == keys[i]) j++;
        if (j - i == 1) runs.push_back(keys[i]);
        else runs.push_back({keys[i], j - i});
        i = j;
    }
    return {{"k", runs}};
}

inline bool decode(const nlohmann::json& body, std::vector<int>& out, std::string& why) {
    out.clear();
    if (!body.is_object() || body.size() != 1 || !body.contains("k") || !body["k"].is_array()) { why = "a malformed turn"; return false; }
    for (const auto& r : body["k"]) {
        int64_t key, n = 1;
        if (r.is_number_integer()) key = r.get<int64_t>();
        else if (r.is_array() && r.size() == 2 && r[0].is_number_integer() && r[1].is_number_integer()) {
            key = r[0].get<int64_t>();
            n = r[1].get<int64_t>();
        } else { why = "a malformed turn"; return false; }
        if (key < 0 || key >= inputLimit() || n < 1 || out.size() + (size_t)n > kMaxKeys) { why = "a malformed turn"; return false; }
        out.insert(out.end(), (size_t)n, (int)key);
    }
    if (out.empty()) { why = "an empty turn"; return false; }
    return true;
}

// One part of a turn. A part may end before the turn does; it may not run past it.
inline std::string play(CooDEtatGame& g, const std::vector<int>& keys) {
    const int turn = g.turnsPlayed();
    for (int k : keys) {
        if (finished(g) || g.turnsPlayed() != turn) return "inputs after the turn ended";
        auto e = g.step(k, {});
        if (!e.empty()) return e;
    }
    return "";
}

// Adds the ticks up to the next moment input counts, or the end of the turn.
inline void certain(CooDEtatGame g, std::vector<int>& keys) {
    const int turn = g.turnsPlayed();
    while (!finished(g) && g.turnsPlayed() == turn && !steerable(g) && keys.size() < kMaxKeys && g.step(0, {}).empty()) keys.push_back(0);
}

// The match as gk::mp sees it. Seat 0 (the creator) plays team 0. The first part of a turn is the slot
// "turn", the others "more": whoever has begun has seen everything and gets less time.
class Rules final : public gk::mp::TurnGame {
public:
    Rules(const std::string& seed, const Params& p) : g(seed, p) {}
    CooDEtatGame g;
    std::array<bool, 2> out{false, false};
    std::vector<std::pair<int, std::vector<int>>> parts;   // (team, inputs), in the order played
    int ofTurn = 0;                                        // parts of the turn being played

    std::string slot() const { return ofTurn ? "more" : "turn"; }
    std::vector<gk::mp::Due> due() const override {
        if (over()) return {};
        return {{int(g.activeTeam()), slot()}};
    }
    std::string check(const gk::mp::Due& d, const nlohmann::json& body) const override {
        if (d.slot != slot()) return "no such slot";
        std::vector<int> keys;
        std::string why;
        if (!decode(body, keys, why)) return why;
        CooDEtatGame trial = g;
        if (auto e = play(trial, keys); !e.empty()) return e;
        const bool open = !finished(trial) && trial.turnsPlayed() == g.turnsPlayed();
        if (open && ofTurn + 1 >= kMaxParts) return "too many parts";
        if (open && trial.phase() == g.phase() && keys.size() < kMinPartTicks) return "too short a part";
        return "";
    }
    std::string resolve(const std::vector<gk::mp::Due>& d, const std::vector<nlohmann::json>& bodies,
                        const std::vector<bool>& skipped) override {
        for (size_t i = 0; i < d.size(); i++) {
            if (skipped[i]) continue;   // two players: the layer ends the match
            std::vector<int> keys;
            std::string why;
            if (!decode(bodies[i], keys, why)) return why;
            const int turn = g.turnsPlayed();
            if (auto e = play(g, keys); !e.empty()) return e;
            ofTurn = g.turnsPlayed() == turn ? ofTurn + 1 : 0;
            parts.push_back({d[i].seat, std::move(keys)});
        }
        return "";
    }
    void eliminate(int seat) override { if (seat == 0 || seat == 1) out[(size_t)seat] = true; }
    uint32_t stateHash32() const override { return g.stateHash32() * 31u + (out[0] ? 1u : 0u) + (out[1] ? 2u : 0u); }
    bool over() const override { return finished(g) || out[0] || out[1]; }
    std::vector<int> winners() const override {
        if (out[0] != out[1]) return {out[0] ? 1 : 0};
        if (out[0]) return {};
        if (g.won() || g.phase() == Phase::VictoryDigest) return {0};
        if (g.why() == "defeated") return {1};
        return {};
    }
    nlohmann::json view(int) const override { return {{"parts", parts.size()}, {"tick", g.tick()}}; }
};

inline gk::mp::Spec mpSpec() {
    gk::mp::Spec s;
    s.id = kGame;
    s.rulesVersion = spec().rulesVersion * 100 + kProtocol;
    s.minSeats = s.maxSeats = 2;
    s.make = [](const nlohmann::json& params, int seats, const std::string& room, std::string& why) -> std::unique_ptr<gk::mp::TurnGame> {
        Params p;
        if (seats != 2) { why = "two players"; return nullptr; }
        if (!Params::fromJson(params, p, why)) return nullptr;
        if (!p.pvp) { why = "not a duel"; return nullptr; }
        return std::make_unique<Rules>(room, p);
    };
    return s;
}

// How long a part may take, by the slot it fills. "turn" covers watching the last one back, the turn
// and a slow network. COO_DUEL_DEADLINE_MS overrides both for tests that drive frames slowly (the live script).
inline nlohmann::json deadlines(const Params& p) {
    int64_t turn = 90000 + 2000LL * p.turnSeconds, more = 60000 + 1000LL * p.turnSeconds;
    if (const char* v = std::getenv("COO_DUEL_DEADLINE_MS")) { const long long ms = std::atoll(v); if (ms >= 10000) turn = more = ms; }
    return {{"*", turn}, {"turn", turn}, {"more", more}};
}

// The settings in an invite.
inline std::array<unsigned char, kInviteBytes> pack(const Params& p) {
    return {static_cast<unsigned char>(spec().rulesVersion ^ 0x40), static_cast<unsigned char>(p.playerPigeons),
            static_cast<unsigned char>(p.turnSeconds), static_cast<unsigned char>(p.env + 1),
            static_cast<unsigned char>(p.weather * 4 + (p.wind ? 1 : 0) + (p.crates ? 2 : 0))};
}
inline bool unpack(const unsigned char* b, Params& p) {
    if (b[0] != (spec().rulesVersion ^ 0x40) || !b[1] || b[1] > 6 || b[2] < 10 || b[2] > 60 || b[3] > 3 || b[4] >= 8) return false;
    p = Params{};
    p.pvp = true;
    p.playerPigeons = p.enemyPigeons = b[1];
    p.turnSeconds = b[2];
    p.env = int(b[3]) - 1;
    p.weather = b[4] / 4;
    p.wind = b[4] & 1;
    p.crates = b[4] & 2;
    return true;
}

// This player's place in one match: who we are in it and how to get back in. Kept in <data>/mp/<room>.seat
// (0600), so a restarted Basecamp takes its seat again, host or guest. The signing key is the match's own:
// two opponents can't tell from it that they played the same person.
struct Place {
    int side = 0;
    std::array<unsigned char, kInviteBytes> settings{};
    std::array<unsigned char, kSecretBytes> secret{};
    gk::mp::Key key;

    std::string bytes() const {
        std::string b(1, (char)side);
        b.append(settings.begin(), settings.end()).append(secret.begin(), secret.end());
        return b.append(key.pk.begin(), key.pk.end()).append(key.sk.begin(), key.sk.end());
    }
    std::string invite(const std::string& room) const {
        std::string b(settings.begin(), settings.end());
        for (size_t i = 0; i < 64; i += 2) b += (char)std::stoi(room.substr(i, 2), nullptr, 16);
        b.append(secret.begin(), secret.end());
        return gk::toHex(reinterpret_cast<const unsigned char*>(b.data()), b.size());
    }
};

inline std::string seatFile(const std::string& dir, const std::string& room) { return dir + "/mp/" + room + ".seat"; }

inline void writePrivate(const std::string& path, const std::string& bytes) {
    const std::string tmp = path + ".tmp";
    ::unlink(tmp.c_str());
    const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return;
    const bool ok = ::write(fd, bytes.data(), bytes.size()) == (ssize_t)bytes.size();
    ::close(fd);
    if (ok) std::rename(tmp.c_str(), path.c_str()); else ::unlink(tmp.c_str());
}

inline void savePlace(const std::string& dir, const std::string& room, const Place& p) {
    if (dir.empty()) return;
    ::mkdir(dir.c_str(), 0700);
    ::mkdir((dir + "/mp").c_str(), 0700);
    writePrivate(seatFile(dir, room), p.bytes());
}

inline bool loadPlace(const std::string& dir, const std::string& room, Place& p) {
    if (dir.empty()) return false;
    std::ifstream in(seatFile(dir, room), std::ios::binary);
    const std::string b((std::istreambuf_iterator<char>(in)), {});
    if (b.size() != Place{}.bytes().size() || (b[0] != 0 && b[0] != 1)) return false;
    size_t at = 0;
    auto take = [&](auto& to) { std::copy_n(b.begin() + (long)at, to.size(), to.begin()); at += to.size(); };
    p.side = b[at++];
    take(p.settings); take(p.secret); take(p.key.pk); take(p.key.sk);
    unsigned char check[32];
    return crypto_sign_ed25519_sk_to_pk(check, p.key.sk.data()) == 0 && std::equal(check, check + 32, p.key.pk.begin());
}

// The match that was being played when the module stopped: its invite, for "rejoin". "" = none.
inline std::string lastFile(const std::string& dir) { return dir + "/mp/last"; }
inline std::string unfinished(const std::string& dir) {
    if (dir.empty()) return "";
    std::error_code ec;
    const auto written = std::filesystem::last_write_time(lastFile(dir), ec);
    if (ec || std::filesystem::file_time_type::clock::now() - written > std::chrono::minutes(30)) return "";
    std::ifstream in(lastFile(dir));
    std::string code;
    in >> code;
    return code.size() == kInviteHex ? code : "";
}

// Logs and seats of matches the Store has forgotten too (it keeps two weeks).
inline void forgetOld(const std::string& dir) {
    if (dir.empty()) return;
    std::error_code ec;
    for (const auto& f : std::filesystem::directory_iterator(dir + "/mp", ec)) {
        const auto ext = f.path().extension();
        if (ext != ".log" && ext != ".seat") continue;
        std::error_code e;
        const auto written = f.last_write_time(e);
        if (!e && std::filesystem::file_time_type::clock::now() - written > std::chrono::hours(24 * 14)) std::filesystem::remove(f.path(), e);
    }
}

}  // namespace duel

class Duel {
    using Json = nlohmann::json;
    std::mutex gameMutex;
    std::unique_ptr<CooDEtatGame> match;   // what the view shows
    std::unique_ptr<gk::mp::LivePlayer> live;
    std::shared_ptr<duel::Wire> wire;
    Params params_;
    std::string dir_;
    int side = 0;
    bool shared = false, leaving = false;
    bool resumed = false, returning = false;   // back in a match after a restart; and not caught up yet
    size_t shown = 0, consumed = 0;        // the room's parts shown, and inputs shown of the next one
    size_t agreed = 0;                     // parts after which our picture was compared with the room's game
    Tempo tempo;                           // how many ticks a frame plays
    std::vector<int> pending;              // this turn's inputs, not sent yet
    size_t runs = 0;                       // how many runs of one key they make
    int pendingTurn = -1, sharesLeft = 0;
    std::deque<int64_t> sentAt;            // our messages of the last ten minutes
    int64_t mineRound = -1, mineSince = 0; // the round we have to act in, and since when we knew
    size_t heard = 0;                      // messages the room held when it last got a new one,
    int64_t heardAt = 0, lookAt = 0, lookEvery = 0, lookedAt = 0;   // when that was, and when to ask the Store again
    int late = 0;                          // how often the Store had what live delivery didn't bring
    bool asked = false;                    // we want a rematch
    int64_t askAt = 0, askEvery = 0;       // when to look in the Store for the answer
    std::string fault, status;
    std::vector<int> winners;
    bool seated = false;                   // both players are known
    gk::mp::Key key;
    std::string ending;                    // why it ended, when the rules don't say
    bool ended = false;

    // Ticks to play now for the player at this keyboard. Finished: the rest of the turn runs off.
    int pace(int input, bool finishedActing, bool fast) {
        return finishedActing && Tempo::mayFinish(*match) ? Tempo::kDone : tempo.ticks(*match, input, false, fast);
    }
    bool done() const { return ended || duel::finished(*match); }
    void advance(int input) {
        auto error = match->step(input, {});
        if (!error.empty()) fault = error;
    }
    static int64_t nowMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    }
    void end(std::vector<int> who, const std::string& why = "") {
        ended = true;
        winners = std::move(who);
        ending = why;
        if (!dir_.empty()) ::unlink(duel::lastFile(dir_).c_str());
    }

    // The Store holds what live delivery missed. Asked when a link is missing, and when the other side has
    // been quiet for a while: less and less often, sooner where live delivery keeps failing.
    void listen(const gk::mp::Room& r, int64_t firstMs) {
        const int64_t now = nowMs();
        if (r.messages().size() != heard || !heardAt) {
            if (heardAt) late = lookedAt && now - lookedAt < 5000 ? std::min(late + 1, 4) : std::max(late - 1, 0);
            heard = r.messages().size();
            heardAt = now;
            lookedAt = 0;
            if (late >= 2) firstMs = std::min<int64_t>(firstMs, 4000);
            lookEvery = firstMs;
            lookAt = now + firstMs;
        }
        if (!r.missing().empty()) lookAt = std::min(lookAt, std::max(heardAt + 500, lookedAt + 4000));
        if (now < lookAt) return;
        lookedAt = now;
        lookAt = now + lookEvery;
        lookEvery = std::min<int64_t>(lookEvery * 3 / 2, 20000);
        duel::look(wire, std::max<int64_t>(0, r.newestWhen() - 2 * gk::mp::kSkewMs));
    }

    // The other side says we ran out of time. By our own clock, did we? A room can't tell (every message
    // carries its sender's own time), so a peer could date its moves back, or skip a turn we did play.
    bool wronged(const gk::mp::Room& r) const {
        for (const auto& e : r.equivocations()) if (e.seat == side) return false;
        for (const auto& [id, m] : r.messages())
            if (m["kind"] == "act" && m["seat"] == side && m["round"] == r.round()) return true;
        const auto* rules = static_cast<const duel::Rules*>(r.game());
        return !resumed && (mineRound != r.round() || nowMs() - mineSince < r.deadline(rules->slot()) - gk::mp::kSkewMs);
    }

    // Whether the match is over for a reason the rules don't know. True = nothing more to play.
    bool broken(const gk::mp::Room& r) {
        const int rival = 1 - side;
        if (r.over() && !r.live()[(size_t)side]) {
            if (!leaving && wronged(r)) end({side}, "rival left");
            else end(r.winners(), leaving ? "you left" : "too slow");
            return true;
        }
        if (r.over() && !r.live()[(size_t)rival]) { end({side}, "rival left"); return true; }
        // A move the rules refuse, or made in another state than ours. Waiting for a better one is no use.
        const std::string from = "act r" + std::to_string(r.round()) + " seat " + std::to_string(rival) + ": ";
        for (const auto& p : r.problems())
            if (p.compare(0, from.size(), from) == 0 && (p.find("refused by the rules") != std::string::npos || p.find("state mismatch") != std::string::npos)) {
                end({side}, "rival out of step");
                return true;
            }
        return false;
    }

    // How many ticks this frame plays of what has been decided. Tempo knows what is worth watching;
    // the rival's standing about is not, and the further behind we are, the less so.
    int playback(const duel::Rules& rules, bool fast) {
        size_t behind = 0, last = 0;
        for (size_t i = shown; i < rules.parts.size(); i++) behind += last = rules.parts[i].second.size();
        if (!(behind -= std::min(behind, consumed))) return 0;
        if ((returning || behind > 1800) && shown + 1 < rules.parts.size()) return (int)(behind - last);   // no film of the whole match
        const auto& [team, keys] = rules.parts[shown];
        const int ticks = tempo.ticks(*match, consumed < keys.size() ? keys[consumed] : 0, team != side, fast);
        if (team == side || match->phase() != Phase::Turn) return ticks;
        size_t still = consumed;
        while (still < keys.size() && !keys[still] && still < consumed + 8) still++;
        const auto& bird = match->pigeons()[(size_t)std::max(0, match->activePigeonIdx())];
        const bool standing = still == consumed + 8 && bird.grounded && !match->charging();
        return std::max(ticks, standing ? 4 : behind > 450 ? 3 : 1);
    }

    // Sends what is pending, with everything that is certain to follow it.
    void share(gk::mp::Player& p) {
        std::vector<int> part = pending;
        duel::certain(*match, part);
        auto* rules = static_cast<const duel::Rules*>(p.room().game());
        const size_t before = rules->parts.size();
        std::string why;
        p.act(rules->slot(), duel::encode(part), why);
        // Kept means played, even if the network refused it for now: it goes out again by itself.
        rules = static_cast<const duel::Rules*>(p.room().game());
        if (!rules || rules->parts.size() != before + 1) { fault = "Your move wasn't accepted (" + why + ")."; return; }
        sentAt.push_back(nowMs());
        shown = before;
        consumed = pending.size();
        if (consumed == part.size()) { shown++; consumed = 0; }
        pending.clear();
        runs = 0;
    }

    // Our own turn: plays this frame's ticks and shares what is worth sharing. finished: the player gives up the rest of it.
    void steer(gk::mp::Player& p, int input, bool finished, bool fast) {
        for (int n = pace(input, finished, fast); n-- > 0 && fault.empty();)
            if (step(p, finished ? 0 : input)) return;
    }
    // True when a part went out: what follows it is decided, or another's.
    bool step(gk::mp::Player& p, int input) {
        const int64_t now = nowMs();
        while (!sentAt.empty() && now - sentAt.front() > 600000) sentAt.pop_front();
        const bool plenty = (int)sentAt.size() < policy.budget;
        if (match->turnsPlayed() != pendingTurn) { pendingTurn = match->turnsPlayed(); sharesLeft = policy.shares; }
        const Phase before = match->phase();
        advance(input);
        if (pending.empty() || pending.back() != input) runs++;
        pending.push_back(input);
        const bool over = duel::finished(*match) || match->turnsPlayed() != pendingTurn;
        const bool full = pending.size() >= duel::kMaxKeys || runs * 13 >= duel::kPartBytes;
        const bool fired = before == Phase::Turn && match->phase() != Phase::Turn && plenty && policy.shot;
        const bool finishing = before == Phase::Retreat && !over && !duel::steerable(*match);
        const bool ripe = match->phase() == Phase::Turn && !match->charging() && plenty && sharesLeft > 0 &&
                          (int)pending.size() >= std::max(policy.shareTicks, duel::kMinPartTicks) && runs > 1;
        if (!over && !full && !fired && !finishing && !ripe) return false;
        if (ripe) sharesLeft--;
        share(p);
        return true;
    }

    // Everything the network side needs, under the player's lock. Returns the waiting text.
    std::string sync(gk::mp::Player& p, int input, bool finished, bool fast) {
        gk::mp::Room& r = p.room();
        int64_t ahead = 0;
        const std::string trouble = duel::trouble(wire, ahead);
        status.clear();
        if (ahead) status = "The two computers' clocks are " + std::to_string((ahead + 30000) / 60000) + " min apart. Set both to the network's time.";
        else if (!trouble.empty()) status = "Logos Delivery isn't connected (" + trouble + "). Trying again…";
        if (r.isVoid()) { fault = "This match can't go on (" + r.why() + "). Return to the menu to start another."; return ""; }
        if (side == 1 && !r.open().is_null() && (r.open()["body"]["params"] != params_.toJson() || r.open()["body"]["deadlines"] != duel::deadlines(params_))) {
            fault = "This invite doesn't match the match it points to. Ask for a new invite.";
            return "";
        }
        if (r.phase() == "waiting for the open") {
            listen(r, 1500);
            return status.empty() ? "Looking for the match on Logos Delivery…" : status;
        }
        if (r.phase() == "waiting for the roster") {
            listen(r, side ? 1500 : 5000);
            if (side == 0) {
                auto joins = r.joins();
                std::string why;
                if (!joins.empty() && p.roster({p.key().pub(), joins.front().pub}, why)) return "Starting the match…";
                return !status.empty() ? status : again ? "Rematch offered. Waiting for the other player…" : "Waiting for a player to join…";
            }
            return status.empty() ? "Waiting for the host to start the match…" : status;
        }
        if (p.seat() != side) { fault = "This match already has two players."; return ""; }
        if (!seated) {
            seated = true;
            key = p.key();
            std::lock_guard<std::mutex> l(wire->m);
            wire->friendKey = r.roster()[(size_t)(1 - side)];
        }
        if (broken(r)) return "";

        auto* rules = static_cast<const duel::Rules*>(r.game());
        if (shown > rules->parts.size()) { fault = "The match changed under us. Leave and start a new one."; return ""; }
        for (int budget = playback(*rules, fast); budget > 0 && shown < rules->parts.size();) {
            const auto& keys = rules->parts[shown].second;
            while (budget > 0 && consumed < keys.size() && fault.empty()) { advance(keys[consumed++]); budget--; }
            if (consumed == keys.size()) { shown++; consumed = 0; }
            if (!fault.empty()) return "";
            if (duel::steerable(*match) && rules->parts.size() == shown) break;
        }
        if (shown < rules->parts.size()) return "";
        returning = false;
        if (pending.empty() && agreed != shown) {
            agreed = shown;
            if (match->stateHash32() != rules->g.stateHash32()) { fault = "Replay mismatch. Leave and start a new match."; return ""; }
        }
        if (r.over()) { end(r.winners()); return ""; }

        for (auto& d : r.due()) {
            if (d.seat == side) {
                if (mineRound != r.round()) { mineRound = r.round(); mineSince = nowMs(); }
                steer(p, input, finished, fast);
                return "";
            }
            // The rival is due. Past the deadline, the match is ours (two players: a skip is an exit).
            listen(r, 10000);
            const int64_t since = r.dueSince(d.seat), now = nowMs(), left = since + r.deadline(d.slot) - now;
            if (left <= 0) {
                std::string why;
                p.skip(d.seat, why);
                if (r.over()) end(r.winners(), "rival left");
                return "";
            }
            const int64_t quiet = now - std::max(since, heardAt);
            if (status.empty() && quiet >= 1000LL * params_.turnSeconds + 8000)
                status = "No word from the other player for " + std::to_string(quiet / 1000) + " s. You win in " + std::to_string(left / 1000) + " s.";
            if (quiet >= 1000LL * params_.turnSeconds + 40000)
                return "Waiting for the other player… (" + std::to_string(left / 1000) + " s until you win)";
        }
        return "";
    }

public:
    std::string id, invite, seed;
    duel::Pace policy;
    bool again = false;                    // this match is a rematch: the other player was told
    bool threads = true;                   // off for tests in simulated time
    ~Duel() = default;
    void leave() {
        if (shared || !live) return;
        std::lock_guard<std::mutex> guard(gameMutex);
        if (done() || leaving) return;
        leaving = true;
        live->with([](gk::mp::Player& p) {
            std::string why;
            if (p.room().phase() == "playing" && p.seat() >= 0) p.leave(why);
            return 0;
        });
        if (!dir_.empty()) ::unlink(duel::lastFile(dir_).c_str());
    }
    // A rematch: the host opens the next match and sends its invite through this one, the guest asks for that.
    // want: this player pressed the button. Returns where things stand; "offer" is the invite to join.
    Json rematch(bool want) {
        std::lock_guard<std::mutex> guard(gameMutex);
        if (shared || !seated) return {{"ok", false}, {"error", "Nobody to play again with"}};
        const int64_t now = nowMs();
        if (want && !asked) {
            asked = true;
            if (side == 1 && offered().empty()) duel::noteRematch(wire, key, "");
        }
        if (!askAt) { askEvery = 3000; askAt = now + askEvery; }
        if (now >= askAt) {
            askEvery = std::min<int64_t>(askEvery * 3 / 2, 30000);
            askAt = now + askEvery;
            duel::look(wire, now - 10 * 60 * 1000);
        }
        std::lock_guard<std::mutex> l(wire->m);
        return {{"ok", true}, {"host", side == 0}, {"asked", asked}, {"wanted", wire->wanted || !wire->offer.empty()}, {"offer", wire->offer}};
    }
    std::string offered() const { std::lock_guard<std::mutex> l(wire->m); return wire->offer; }
    void offer(const std::string& code) { std::lock_guard<std::mutex> guard(gameMutex); duel::noteRematch(wire, key, code); }
    bool canRematch() const { return !shared && seated; }
    bool hosting() const { return side == 0; }
    const Params& params() const { return params_; }
    const CooDEtatGame& game() const { return *match; }
    Json start(const std::string& mode, const std::string& code, Params params, const std::function<std::unique_ptr<gk::mp::Net>()>& net,
               const std::string& dataDir, const std::function<std::string(const std::string&)>& outcome = {}) {
        shared = mode == "local";
        dir_ = dataDir;
        duel::Place place;
        std::string room;
        if (mode == "join") {
            std::vector<unsigned char> bytes(duel::kInviteHex / 2);
            if (code.size() != duel::kInviteHex ||
                sodium_hex2bin(bytes.data(), bytes.size(), code.c_str(), code.size(), nullptr, nullptr, nullptr) ||
                !duel::unpack(bytes.data(), params_))
                return {{"ok", false}, {"error", "Check the invite and game version."}};
            room = gk::toHex(bytes.data() + duel::kInviteBytes, 32);
            resumed = returning = duel::loadPlace(dataDir, room, place);   // our own seat, host's or guest's, after a restart
            if (!resumed) { place.side = 1; place.key = gk::mp::Key::make(); }
            std::copy_n(bytes.begin(), duel::kInviteBytes, place.settings.begin());
            std::copy_n(bytes.begin() + duel::kInviteBytes + 32, duel::kSecretBytes, place.secret.begin());
        } else {
            params.pvp = true;
            params.enemyPigeons = params.playerPigeons;
            place.settings = duel::pack(params);
            if (!duel::unpack(place.settings.data(), params_)) return {{"ok", false}, {"error", "Invalid multiplayer settings"}};
        }
        side = place.side;
        if (shared) {
            unsigned char r[32];
            randombytes_buf(r, sizeof r);
            seed = gk::toHex(r, 32);
        } else {
            auto link = net ? net() : nullptr;
            if (!link) return {{"ok", false}, {"error", "Logos Delivery unavailable"}};
            duel::forgetOld(dataDir);
            if (mode != "join") {
                place.key = gk::mp::Key::make();
                randombytes_buf(place.secret.data(), place.secret.size());
            }
            auto line = std::make_unique<duel::Line>(std::move(link), duel::lineKey(place.secret.data()), threads, outcome);
            wire = line->wire();
            live = std::make_unique<gk::mp::LivePlayer>(duel::mpSpec(), place.key, std::move(line), dataDir);
            if (mode == "join") {
                live->with([&](gk::mp::Player& p) {
                    p.join(room);
                    std::string why;
                    return side == 1 && p.requestSeat("", why);
                });
            } else {
                gk::mp::OpenRules rules;
                rules.rules = duel::mpSpec().rulesVersion;
                rules.params = params_.toJson();
                rules.deadlines = duel::deadlines(params_);
                room = live->with([&](gk::mp::Player& p) { return p.create(rules); });
            }
            invite = place.invite(room);
            if (!resumed) duel::savePlace(dataDir, room, place);
            if (!dataDir.empty()) duel::writePrivate(duel::lastFile(dataDir), invite);
            seed = room;
        }
        id = "duel-" + seed.substr(0, 24);
        match = std::make_unique<CooDEtatGame>(seed, params_);
        const char* as = shared ? "local" : side ? "join" : "host";
        return {{"ok", true}, {"gameId", id}, {"params", params_.toJson()}, {"duel", as}, {"side", side},
                {"nameSeed", seed.substr(0, 7)}, {"claimable", false}, {"invite", shared || side ? "" : invite}};
    }
    // finished: the player gives up the rest of the turn. fast: winds forward what is only watched.
    Json frame(int input, bool finishedActing, bool fast, const gk::HostConfig& cfg) {
        std::lock_guard<std::mutex> lock(gameMutex);
        auto& g = *match;
        std::string waiting;
        if (!done() && fault.empty()) {
            if (shared) {
                const int turn = g.turnsPlayed();
                for (int n = pace(input, finishedActing, fast); n-- > 0 && fault.empty() && !done() && g.turnsPlayed() == turn;) advance(finishedActing ? 0 : input);
            } else waiting = live->with([&](gk::mp::Player& p) { return sync(p, input, finishedActing, fast); });
            if (!shared && !ended && duel::finished(g)) end({});   // by the rules: they name the winner
        }
        bool firstWon, secondWon;
        if (ended && !winners.empty()) { firstWon = winners[0] == 0; secondWon = winners[0] == 1; }
        else { firstWon = g.won() || g.phase() == Phase::VictoryDigest; secondWon = g.why() == "defeated"; }
        Json out = {{"ok", true}, {"tick", g.tick()}, {"seconds", g.tick() / kTickHz}, {"over", done()},
                    {"won", shared ? (firstWon || secondWon) : (side ? secondWon : firstWon)}, {"winner", firstWon ? 0 : secondWon ? 1 : -1},
                    {"why", ended && !ending.empty() ? ending : g.why()}, {"closed", !fault.empty()}, {"waiting", fault.empty() ? waiting : fault},
                    {"status", status}, {"check", {{"state", "done"}}}};
        cfg.picture(g, out);
        return out;
    }
};

}  // namespace coo_d_etat
