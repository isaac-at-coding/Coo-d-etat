#pragma once
// A person at the keys, more or less: looks, walks, picks a weapon, aims, charges, lets go, walks away.
// The same seed plays the same moves whatever the network does.
#include "coo_d_etat.h"
#include <random>

namespace coo_d_etat {

// How long they think: 1 = 0.8 to 3.3 s of looking and 0.5 to 3.7 s along the aim. A slow one hurries when the clock runs out.
inline double thinking = 1;
// Somebody who is on the move for some five seconds before every shot: to and fro, with short stops, aiming in between.
inline bool restless = false;
// Somebody who taps the aim for most of the turn: a press and a break of so many ticks each. 0: nobody does.
inline int tapping = 0;

class Pilot {
    uint64_t seed;
    int turn = -1, step = 0, left = 0;
    int look = 0, walk = 0, dir = 1, slot = 0, deg = 30, settle = 0, power = 60, away = 0;
    bool sleepy = false, fired = false;
    int busy = 0;
    void plan(const CooDEtatGame& g) {
        std::mt19937_64 r(seed * 1000003u + (uint64_t)g.turnsPlayed());
        auto in = [&](int lo, int hi) { return lo + (int)(r() % (uint64_t)(hi - lo + 1)); };
        step = 0; left = 0; fired = false;
        sleepy = in(0, 19) == 0;             // one turn in twenty runs out
        look = (int)(thinking * in(25, 100));                  // 0.8 to 3.3 s
        walk = in(0, 3) ? in(10, 70) : 0;
        dir = in(0, 1) ? 1 : -1;
        static const int slots[] = {0, 0, 0, 0, 1, 1, 2, 3, 6, 9};
        slot = slots[in(0, 9)];
        deg = in(5, 70);
        settle = (int)(thinking * in(15, 110));                // looking along the aim: 0.5 to 3.7 s
        power = in(35, 95);
        away = in(20, 80);
        busy = restless ? in(110, 170) : 0;
        // Usually turn towards the nearest rival.
        const auto& me = g.pigeons()[(size_t)g.activePigeonIdx()];
        int best = 1 << 30;
        for (auto& p : g.pigeons()) if (p.alive && p.team != me.team && std::abs(p.x - me.x) < best) { best = std::abs(p.x - me.x); face = p.x > me.x ? 1 : -1; }
    }
    int face = 1;
public:
    explicit Pilot(uint64_t s) : seed(s) {}
    int operator()(const CooDEtatGame& g) {
        const int idx = g.activePigeonIdx();
        if (idx < 0 || !g.pigeons()[(size_t)idx].alive) return 0;
        if (g.turnsPlayed() != turn) { turn = g.turnsPlayed(); plan(g); }
        const auto& me = g.pigeons()[(size_t)idx];
        if (g.phase() == Phase::Retreat) return away-- > 0 ? (face > 0 ? kInLeft : kInRight) : 0;
        if (g.phase() != Phase::Turn) return 0;
        if (g.turnTicks() < 150 && thinking > 1 && !sleepy) look = walk = settle = 0;
        if (look-- > 0 || sleepy) return 0;
        if (tapping && g.turnTicks() > 150) return g.turnTicks() / tapping % 2 ? (g.turnTicks() / 240 % 2 ? kInAimUp : kInAimDown) : 0;
        if (busy-- > 0) return busy % 45 < 5 ? 0 : busy % 45 < 14 ? (busy / 45 % 2 ? kInAimUp : kInAimDown) : busy / 45 % 2 ? kInRight : kInLeft;
        if (walk-- > 0 && !restless) return dir > 0 ? kInRight : kInLeft;
        if ((int)g.activeWeapon() != slot && step == 0) { step = 1; return kDropBase + 2 * kW + slot; }
        if (me.facing != face && !g.charging()) return face > 0 ? kInRight : kInLeft;
        if (me.aimDeg < deg - 2 && !g.charging()) return kInAimUp;
        if (me.aimDeg > deg + 2 && !g.charging()) return kInAimDown;
        if (settle-- > 0) return 0;
        if (g.activeWeapon() == Weapon::Shotgun || g.activeWeapon() == Weapon::WingSlap) { left ^= 1; return left ? kInFire : 0; }
        if (g.charge() < power) return kInFire;
        return 0;
    }
};

}  // namespace coo_d_etat
