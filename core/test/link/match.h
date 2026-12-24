#pragma once
// One whole online match in simulated time, and what it felt like on each side.
#include "sim.h"
#include "pilot.h"
#include "tune.h"
#include <map>
#include <memory>
#include <utility>

namespace sim {

struct Seat {
    std::unique_ptr<coo_d_etat::Duel> duel;
    std::unique_ptr<coo_d_etat::Pilot> pilot;
    int side = 0;
    int64_t nextFrame = 0;
    std::map<int64_t, int64_t> shown;     // tick -> when this side saw it
    int64_t idleMs = 0, longestMs = 0, stillSince = 0, lastTick = -1, turnFrom = 0;
    int lastTurn = 0;
    coo_d_etat::Phase lastPhase = coo_d_etat::Phase::Turn;
    nlohmann::json last;
};
struct Turn { int team = 0; int64_t from = 0, shot = -1, end = -1; };

struct Report {
    bool over = false;
    std::string trouble;
    int turns = 0;
    int64_t ticks = 0, lengthMs = 0, connectMs = 0, joinMs = 0;   // from the join until the host plays; until the joiner is in
    double before = 0, between = 0, after = 0;   // idle by what was seen last: nothing of this turn, some of it, the shot
    std::vector<double> idle, longest, shotDelay, handover, rival;   // ms, one entry per turn (idle: per rival turn)
    int64_t looks = 0, messages[2] = {0, 0}, bytes[2] = {0, 0}, largest = 0, worst10min = 0;
    uint32_t hash[2] = {0, 0};
    int winner[2] = {-2, -2};
};

// Keys, nonces and so the maps come from the seed too: every version and policy plays the same matches.
inline void seedRandom(uint64_t seed) {
    static std::mt19937_64 rng;
    static randombytes_implementation fixed = {
        [] { return "fixed"; }, [] { return (uint32_t)rng(); }, nullptr, nullptr,
        [](void* to, size_t n) { for (size_t i = 0; i < n; i++) static_cast<unsigned char*>(to)[i] = (unsigned char)rng(); }, nullptr};
    static bool once = [] { randombytes_set_implementation(&fixed); return sodium_init() >= 0; }();
    (void)once;
    rng.seed(seed);
}

inline Report playMatch(const Conditions& c, uint64_t seed, const nlohmann::json& setup, int maxTurns,
                        const std::function<void(coo_d_etat::Duel&)>& tune = {},
                        const std::function<void(Network&, Seat*, int64_t)>& meddle = {}, bool hurry = false) {
    using namespace coo_d_etat;
    Report rep;
    seedRandom(seed);
    now = 1800000000000 + (int64_t)seed * 1000;
    auto net = std::make_shared<Network>(c, seed);
    gk::HostConfig cfg;
    cfg.picture = [](const gk::Game&, nlohmann::json&) {};
    Seat seat[2];
    auto make = [&] { return std::unique_ptr<gk::mp::Net>(std::make_unique<Link>(net)); };
    Params p;
    std::string why;
    Params::fromJson(setup, p, why);
    seat[0].duel = std::make_unique<Duel>();
    if (tune) tune(*seat[0].duel);
    auto opened = seat[0].duel->start("host", "", p, make, "");
    if (!opened.value("ok", false)) { rep.trouble = opened.dump(); return rep; }
    seat[1].duel = std::make_unique<Duel>();
    if (tune) tune(*seat[1].duel);
    seat[1].side = 1;
    for (int i : {0, 1}) seat[i].pilot = std::make_unique<Pilot>(seed * 7 + (uint64_t)i);
    const int64_t begin = now, joinAt = now + 5000;
    bool joined = false;
    std::vector<Turn> turns;
    int64_t nextTick = now + 1000;
    int played = 0;
    for (; now < begin + 4 * 3600 * 1000LL; now += 1) {
        net->run();
        if (!joined && now >= joinAt) {
            auto r = seat[1].duel->start("join", opened["invite"], Params{}, make, "");
            if (!r.value("ok", false)) { rep.trouble = r.dump(); return rep; }
            joined = true;
        }
        if (now >= nextTick) { Player::tickAll(); nextTick += 1000; }
        bool ended = true;
        for (auto& s : seat) {
            if (s.side == 1 && !joined) { ended = false; continue; }
            if (now >= s.nextFrame && now >= net->sides[s.side].busyUntil) {
                s.nextFrame = std::max(s.nextFrame + 33, now);
                const CooDEtatGame& g = s.duel->game();
                const int key = g.activeTeam() == s.side && !s.last.is_null() && s.last["waiting"] == "" ? (*s.pilot)(g) : 0;
                s.last = drawn(*s.duel, key, cfg, hurry);
                const int64_t t = g.tick();
                if (!s.last["closed"].get<bool>()) {
                    for (int64_t k = s.lastTick + 1; k <= t; k++) s.shown[k] = now;
                    if (t != s.lastTick || s.stillSince == 0) {
                        if (s.stillSince && rep.connectMs && now - s.stillSince > 100) {
                            s.idleMs += now - s.stillSince; s.longestMs = std::max(s.longestMs, now - s.stillSince);
                            (s.lastTick <= s.turnFrom + 1 ? rep.before : s.lastPhase == Phase::Turn ? rep.between : rep.after) += (double)(now - s.stillSince);
                        }
                        s.stillSince = now;
                    }
                    if (g.turnsPlayed() != s.lastTurn) { s.lastTurn = g.turnsPlayed(); s.turnFrom = t; }
                    s.lastPhase = g.phase();
                    s.lastTick = t;
                }
                while ((int)turns.size() < g.turnsPlayed()) turns.push_back({});
                auto& cur = turns[(size_t)g.turnsPlayed() - 1];
                if (g.activeTeam() == s.side && s.last["waiting"] == "") {
                    if (cur.end < 0) { cur.team = s.side; if (!cur.from) cur.from = t; }
                    if (cur.shot < 0 && g.phase() != Phase::Turn) cur.shot = t;
                }
                if (g.turnsPlayed() > 1 && turns[(size_t)g.turnsPlayed() - 2].end < 0) {
                    turns[(size_t)g.turnsPlayed() - 2].end = t;
                    for (auto& w : seat) { rep.idle.push_back((double)w.idleMs); rep.longest.push_back((double)w.longestMs); w.idleMs = w.longestMs = 0; }
                }
                played = std::max(played, g.turnsPlayed());
            }
            const bool done = !s.last.is_null() && (s.last["over"].get<bool>() || s.last["closed"].get<bool>());
            if (!done) ended = false;
        }
        if (!rep.connectMs && joined && seat[0].lastTick > 0) rep.connectMs = now - joinAt;
        if (!rep.joinMs && joined && !seat[1].last.is_null() && seat[1].last["waiting"] == "") rep.joinMs = now - joinAt;
        if (meddle) meddle(*net, seat, now - begin);
        if (ended) break;
        if (maxTurns && seat[0].duel->game().turnsPlayed() > maxTurns && seat[1].duel->game().turnsPlayed() > maxTurns) break;
        // Nothing to do for a while: jump.
        int64_t next = nextTick;
        if (!joined) next = std::min(next, joinAt);
        if (!net->queue.empty()) next = std::min(next, net->queue.begin()->first);
        for (auto& s : seat) if (s.side == 0 || joined) next = std::min(next, std::max(s.nextFrame, net->sides[s.side].busyUntil));
        if (next > now + 1) now = next - 1;
    }
    for (int i : {0, 1}) {
        const auto& d = net->sides[i];
        rep.messages[i] = d.messages; rep.looks += d.looks; rep.bytes[i] = d.bytes; rep.largest = std::max(rep.largest, d.largest);
        for (size_t a = 0, b = 0; b < d.at.size(); b++) { while (d.at[b] - d.at[a] > 600000) a++; rep.worst10min = std::max(rep.worst10min, (int64_t)(b - a + 1)); }
        rep.hash[i] = seat[i].duel->game().stateHash32();
        if (!seat[i].last.is_null()) {
            rep.winner[i] = seat[i].last.value("winner", -2);
            if (seat[i].last["closed"].get<bool>()) rep.trouble += "side " + std::to_string(i) + ": " + seat[i].last["waiting"].get<std::string>() + " ";
        }
    }
    rep.over = seat[0].last["over"].get<bool>() && !seat[1].last.is_null() && seat[1].last["over"].get<bool>();
    rep.turns = played;
    rep.ticks = seat[0].duel->game().tick();
    rep.lengthMs = now - begin - 5000 - rep.connectMs;
    int64_t before = -1;                   // the tick the turn before ended at
    for (auto& t : turns) {
        if (t.end < 0) continue;
        const int64_t start = std::exchange(before, t.end);
        if (const auto& w = seat[1 - t.team].shown; start >= 0 && w.count(start) && w.count(t.end)) rep.rival.push_back((double)(w.at(t.end) - w.at(start)));
        const auto &actor = seat[t.team].shown, &watcher = seat[1 - t.team].shown;
        if (t.shot >= 0 && actor.count(t.shot) && watcher.count(t.shot)) rep.shotDelay.push_back((double)(watcher.at(t.shot) - actor.at(t.shot)));
        if (actor.count(t.end) && watcher.count(t.end)) rep.handover.push_back((double)(watcher.at(t.end) - actor.at(t.end)));
    }
    return rep;
}

}  // namespace sim
