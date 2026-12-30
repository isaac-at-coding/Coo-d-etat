#pragma once
#include "coo_d_etat.h"
#include "board.h"
#include "mp.h"
#include <sodium.h>
#ifdef _WIN32
#include <filesystem>
#else
#include <sys/stat.h>
#endif
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <mutex>

namespace coo_d_etat {

// Online matches run on GameKit's gk::mp (gamekit docs/multiplayer.md). Each part of a turn is one
// signed message: the active player's inputs, tick by tick, run-length encoded. Both players rebuild
// the match from the same set of messages, so nobody can rewrite a turn once it is out, and a
// missed message comes back from the Store or the other player. Nothing is sent while waiting, so
// a match costs about one message per turn under RLN (the old link sent every 1.5 s).
namespace duel {

constexpr const char* kGame = "coo-d-etat";
constexpr size_t kMaxKeys = 4096;      // inputs in one part
constexpr size_t kPartBytes = 3000;    // send a part before its body nears gk::mp's 4 KiB

constexpr int kInviteBytes = 5;        // settings, then the 32-byte room id

inline bool finished(const CooDEtatGame& g) { return g.over() || g.phase() == Phase::VictoryDigest; }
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

// The match as gk::mp sees it. Seat 0 (the creator) plays team 0.
class Rules final : public gk::mp::TurnGame {
public:
    Rules(const std::string& seed, const Params& p) : g(seed, p) {}
    CooDEtatGame g;
    std::array<bool, 2> out{false, false};
    std::vector<std::pair<int, std::vector<int>>> parts;   // (team, inputs), in the order played

    std::vector<gk::mp::Due> due() const override {
        if (over()) return {};
        return {{int(g.activeTeam()), "turn"}};
    }
    std::string check(const gk::mp::Due& d, const nlohmann::json& body) const override {
        if (d.slot != "turn") return "no such slot";
        std::vector<int> keys;
        std::string why;
        if (!decode(body, keys, why)) return why;
        CooDEtatGame trial = g;
        return play(trial, keys);
    }
    std::string resolve(const std::vector<gk::mp::Due>& d, const std::vector<nlohmann::json>& bodies,
                        const std::vector<bool>& skipped) override {
        for (size_t i = 0; i < d.size(); i++) {
            if (skipped[i]) continue;   // two players: the layer ends the match
            std::vector<int> keys;
            std::string why;
            if (!decode(bodies[i], keys, why)) return why;
            if (auto e = play(g, keys); !e.empty()) return e;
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
    s.rulesVersion = spec().rulesVersion;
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

// The settings in an invite: the same five bytes the old invite started with.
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

// One signing key per install, in <data>/mp/key (0600). Without a data folder, one per run.
inline gk::mp::Key loadKey(const std::string& dir) {
    gk::mp::Key k;
    if (dir.empty()) return gk::mp::Key::make();
#ifdef _WIN32
    // Inherit the per-user Basecamp data directory ACL.
    const auto path = std::filesystem::u8path(dir) / "mp" / "key";
#else
    const std::string path = dir + "/mp/key";
#endif
    std::ifstream in(path, std::ios::binary);
    if (in.read(reinterpret_cast<char*>(k.pk.data()), 32) && in.read(reinterpret_cast<char*>(k.sk.data()), 64)) {
        unsigned char check[32];
        if (crypto_sign_ed25519_sk_to_pk(check, k.sk.data()) == 0 && std::equal(check, check + 32, k.pk.begin())) return k;
    }
    k = gk::mp::Key::make();
    in.close();
#ifdef _WIN32
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) return k;
    auto tmp = path;
    tmp += ".tmp";
#else
    ::mkdir(dir.c_str(), 0700);
    ::mkdir((dir + "/mp").c_str(), 0700);
    const std::string tmp = path + ".tmp";
#endif
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(k.pk.data()), 32);
        out.write(reinterpret_cast<const char*>(k.sk.data()), 64);
    }
#ifdef _WIN32
    std::filesystem::rename(tmp, path, ec);
    if (ec) std::filesystem::remove(tmp, ec);
#else
    ::chmod(tmp.c_str(), 0600);
    std::rename(tmp.c_str(), path.c_str());
#endif
    return k;
}

}  // namespace duel

class Duel {
    using Json = nlohmann::json;
    std::mutex gameMutex;
    std::unique_ptr<CooDEtatGame> match;   // what the view shows
    std::unique_ptr<gk::mp::LivePlayer> live;
    Params params_;
    int side = 0;
    bool shared = false, leaving = false;
    unsigned replayFrame = 0;
    size_t shown = 0, consumed = 0;        // the room's parts shown, and inputs shown of the next one
    std::vector<int> pending;              // this turn's inputs, not sent yet
    int pendingTurn = -1;
    unsigned previews = 0;
    bool sentAttack = false;
    std::string fault;
    std::vector<int> winners;
    bool ended = false;

    bool done() const { return ended || duel::finished(*match); }
    void advance(int input) {
        auto error = match->step(input, {});
        if (!error.empty()) fault = error;
    }
    static int64_t nowMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    }
    // Deadline for a turn: watching the last one back, playing this one, and room for a slow network.
    // COO_DUEL_DEADLINE_MS overrides it for tests that drive frames slowly (the live script).
    int64_t deadlineMs() const {
        if (const char* v = std::getenv("COO_DUEL_DEADLINE_MS")) { const long long ms = std::atoll(v); if (ms >= 10000) return ms; }
        return 180000 + 2000LL * params_.turnSeconds;
    }

    // Everything the network side needs, under the player's lock. Returns the waiting text.
    std::string sync(gk::mp::Player& p, int input) {
        gk::mp::Room& r = p.room();
        if (r.isVoid()) { fault = "This match can't go on (" + r.why() + "). Return to the menu to start another."; return ""; }
        if (side == 1 && !r.open().is_null() && r.open()["body"]["params"] != params_.toJson()) {
            fault = "This invite doesn't match the match it points to. Ask for a new invite.";
            return "";
        }
        if (r.phase() == "waiting for the open") return "Looking for the match on Logos Delivery…";
        if (r.phase() == "waiting for the roster") {
            if (side == 0) {
                auto joins = r.joins();
                std::string why;
                if (!joins.empty() && p.roster({p.key().pub(), joins.front().pub}, why)) return "Starting the match…";
                return "Waiting for a player to join…";
            }
            return "Waiting for the host to start the match…";
        }
        if (p.seat() != side) { fault = "This match already has two players."; return ""; }

        auto* rules = static_cast<const duel::Rules*>(r.game());
        // Leave a few ticks buffered. Never skip a frame of projectile flight.
        int budget=1;
        if(shown<rules->parts.size() && match->phase()==Phase::Turn &&
           (shown+1<rules->parts.size() || rules->parts[shown].second.size()>consumed+3*kTickHz)
           && ++replayFrame%2==0) budget=2;
        while (budget > 0 && shown < rules->parts.size() && pending.empty()) {
            const auto& keys = rules->parts[shown].second;
            while (budget > 0 && consumed < keys.size() && fault.empty()) { advance(keys[consumed++]); budget--; if(match->phase()!=Phase::Turn) budget=0; }
            if (consumed == keys.size()) { shown++; consumed = 0; }
            if (!fault.empty()) return "";
        }
        const bool caughtUp = shown == rules->parts.size() && consumed == 0;
        if (caughtUp && pending.empty() && match->stateHash32() != rules->g.stateHash32()) {
            fault = "Replay mismatch. Leave and start a new match.";
            return "";
        }
        if (caughtUp && r.over()) {
            ended = true;
            winners = r.winners();
            return "";
        }
        if (!caughtUp) return "";

        bool mine = false;
        for (auto& d : r.due()) if (d.seat == side) mine = true;
        if (mine) {
            if (pendingTurn!=match->turnsPlayed()) {
                pendingTurn=match->turnsPlayed();
                previews=0;
                sentAttack=false;
            }
            const auto phaseBefore=match->phase();
            advance(input);
            pending.push_back(input);
            const bool turnOver = duel::finished(*match) || match->turnsPlayed() != pendingTurn;
            // A preview after four seconds, then one more only for a long aim.
            // Bundle the entire flight, so a late packet cannot strand a rocket.
            const auto phase=match->phase();
            const bool attack=!sentAttack && (phase==Phase::Retreat ||
                (phaseBefore==Phase::Action && phase==Phase::Turn));
            const bool preview=!attack && !sentAttack && phase==Phase::Turn &&
                previews<2 && pending.size()>=(previews?8u:4u)*kTickHz;
            if (turnOver || preview || attack || pending.size() >= duel::kMaxKeys ||
                (pending.size()>180 && duel::encode(pending).dump().size() >= duel::kPartBytes)) {
                if(preview) ++previews;
                if(attack) sentAttack=true;
                std::string why;
                const size_t before = rules->parts.size();
                p.act("turn", duel::encode(pending), why);
                // Kept means played, even if the network refused it for now: tick() sends it again.
                rules = static_cast<const duel::Rules*>(r.game());
                if (!rules || rules->parts.size() != before + 1) { fault = "Your move wasn't accepted (" + why + ")."; return ""; }
                pending.clear();
                shown = rules->parts.size();
                if (r.over()) { ended = true; winners = r.winners(); }
            }
            return "";
        }
        // The rival is due. Past the deadline, the match is ours (two players: a skip is an exit).
        for (auto& d : r.due()) {
            if (d.seat == side) continue;
            const int64_t since = r.dueSince(d.seat), now = nowMs();
            if (now >= since + r.deadline(d.slot)) {
                std::string why;
                p.skip(d.seat, why);
                if (r.over()) { ended = true; winners = r.winners(); }
                return "";
            }
            if (now >= since + 1000LL * params_.turnSeconds + 45000)
                return "Waiting for the other player… (" + std::to_string((since + r.deadline(d.slot) - now) / 1000) + " s until you win)";
        }
        return "";
    }

public:
    std::string id, invite, seed;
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
    }
    const CooDEtatGame& game() const { return *match; }
    Json start(const std::string& mode, const std::string& code, Params params, const std::function<std::unique_ptr<gk::mp::Net>()>& net,
               const std::string& dataDir) {
        shared = mode == "local";
        side = mode == "join" ? 1 : 0;
        std::array<unsigned char, duel::kInviteBytes> settings{};
        std::string room;
        if (side) {
            std::vector<unsigned char> bytes(duel::kInviteBytes + 32);
            if (code.size() != 2 * bytes.size() ||
                sodium_hex2bin(bytes.data(), bytes.size(), code.c_str(), code.size(), nullptr, nullptr, nullptr) ||
                !duel::unpack(bytes.data(), params_))
                return {{"ok", false}, {"error", "Check the invite and game version."}};
            room = gk::toHex(bytes.data() + duel::kInviteBytes, 32);
        } else {
            params.pvp = true;
            params.enemyPigeons = params.playerPigeons;
            settings = duel::pack(params);
            if (!duel::unpack(settings.data(), params_)) return {{"ok", false}, {"error", "Invalid multiplayer settings"}};
        }
        if (shared) {
            unsigned char r[32];
            randombytes_buf(r, sizeof r);
            seed = gk::toHex(r, 32);
        } else {
            auto link = net ? net() : nullptr;
            if (!link) return {{"ok", false}, {"error", "Logos Delivery unavailable"}};
            live = std::make_unique<gk::mp::LivePlayer>(duel::mpSpec(), duel::loadKey(dataDir), std::move(link), dataDir);
            if (side) {
                live->with([&](gk::mp::Player& p) {
                    p.join(room);
                    std::string why;
                    return p.requestSeat("", why);
                });
            } else {
                gk::mp::OpenRules rules;
                rules.rules = spec().rulesVersion;
                rules.params = params_.toJson();
                rules.deadlines = {{"*", deadlineMs()}};
                room = live->with([&](gk::mp::Player& p) { return p.create(rules); });
                std::vector<unsigned char> bytes(settings.begin(), settings.end());
                for (size_t i = 0; i < 64; i += 2) bytes.push_back((unsigned char)std::stoi(room.substr(i, 2), nullptr, 16));
                invite = gk::toHex(bytes.data(), bytes.size());
            }
            seed = room;
        }
        id = "duel-" + seed.substr(0, 24);
        match = std::make_unique<CooDEtatGame>(seed, params_);
        return {{"ok", true}, {"gameId", id}, {"params", params_.toJson()}, {"duel", mode}, {"side", side},
                {"nameSeed", seed.substr(0, 7)}, {"claimable", false}, {"invite", mode == "host" ? invite : ""}};
    }
    Json frame(int input, const gk::HostConfig& cfg) {
        std::lock_guard<std::mutex> lock(gameMutex);
        auto& g = *match;
        std::string waiting;
        if (!done() && fault.empty()) {
            if (shared) advance(input);
            else waiting = live->with([&](gk::mp::Player& p) { return sync(p, input); });
        }
        bool firstWon, secondWon;
        if (ended && !winners.empty()) { firstWon = winners[0] == 0; secondWon = winners[0] == 1; }
        else { firstWon = g.won() || g.phase() == Phase::VictoryDigest; secondWon = g.why() == "defeated"; }
        std::string why = g.why();
        if (ended && !duel::finished(g)) why = (firstWon && side == 0) || (secondWon && side == 1) ? "rival left" : "you left";
        Json out = {{"ok", true}, {"tick", g.tick()}, {"seconds", g.tick() / kTickHz}, {"over", done()},
                    {"won", shared ? (firstWon || secondWon) : (side ? secondWon : firstWon)}, {"winner", firstWon ? 0 : secondWon ? 1 : -1},
                    {"why", why}, {"closed", !fault.empty()}, {"waiting", fault.empty() ? waiting : fault}, {"check", {{"state", "done"}}}};
        cfg.picture(g, out);
        return out;
    }
};

}  // namespace coo_d_etat
