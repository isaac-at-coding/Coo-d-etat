#include "bot.h"
#include <algorithm>
#include <cstdlib>

namespace coo_d_etat {

int bot(const gk::Game& gg) {
    const auto& g = static_cast<const CooDEtatGame&>(gg);

    static int lastTurn = -1;
    static int targetDeg = 45;
    static int targetPower = 60;
    static int8_t targetFacing = 1;
    static bool firing = false;

    if (g.tick() <= 1) {
        lastTurn = -1;
        firing = false;
    }
    if (g.phase() != Phase::Turn || g.activeTeam() != 0) {
        firing = false;
        return 0;
    }
    int idx = g.activePigeonIdx();
    if (idx < 0) return 0;
    const Pigeon& me = g.pigeons()[idx];
    if (!me.alive) return 0;

    if (g.turnsPlayed() != lastTurn) {
        lastTurn = g.turnsPlayed();
        firing = false;
        int bestEnemy = -1;
        int64_t bestD2 = 1LL << 60;
        for (int i = 0; i < static_cast<int>(g.pigeons().size()); ++i) {
            const Pigeon& pg = g.pigeons()[i];
            if (pg.alive && pg.team == 1) {
                int64_t dx = (pg.x - me.x) / kFp, dy = (pg.y - me.y) / kFp;
                if (dx * dx + dy * dy < bestD2) { bestD2 = dx * dx + dy * dy; bestEnemy = i; }
            }
        }
        if (bestEnemy < 0) return 0;
        const Pigeon& tgt = g.pigeons()[bestEnemy];
        targetFacing = (tgt.x >= me.x) ? 1 : -1;

        int bestDeg = 45, bestPow = 60;
        int64_t bestErr = 1LL << 60;
        constexpr int degs[10] = {5, 15, 25, 35, 45, 55, 65, 72, 78, -10};
        constexpr int cosV[10] = {255, 247, 232, 210, 181, 147, 108, 79, 53, 252};
        constexpr int sinV[10] = {22,   66, 108, 147, 181, 210, 232, 243, 250, -44};

        for (int di = 0; di < 10; ++di) {
            for (int pow = 18; pow <= 99; pow += 6) {
                int32_t sx = me.x + targetFacing * cosV[di] * 6;
                int32_t sy = (me.y - kAimHeight * kFp) - sinV[di] * 6;
                int32_t speed = 460 + pow * 13;
                int32_t vx = (targetFacing * cosV[di] * speed) / kFp;
                int32_t vy = (-sinV[di] * speed) / kFp;
                for (int t = 0; t < 150; ++t) {
                    vx += g.wind() * 2; vy += 26; sx += vx; sy += vy;
                    int px = sx / kFp, py = sy / kFp;
                    if (px < -16 || px >= kW + 16 || py >= kWaterY) break;
                    int64_t ex = px - (tgt.x / kFp), ey = py - ((tgt.y / kFp) - 4);
                    int64_t err = ex * ex + ey * ey;
                    if (err <= 49 || g.solid(px, py)) {
                        if (err < bestErr) { bestErr = err; bestDeg = degs[di]; bestPow = pow; }
                        break;
                    }
                }
            }
        }
        targetDeg = bestDeg;
        targetPower = bestPow;
    }

    if (me.facing != targetFacing && !firing) return (targetFacing > 0) ? kInRight : kInLeft;
    if (!firing) {
        if (me.aimDeg < targetDeg - 2) return kInAimUp;
        if (me.aimDeg > targetDeg + 2) return kInAimDown;
        firing = true;
    }
    if (g.charge() < targetPower) return kInFire;
    firing = false;
    return 0;
}

} // namespace coo_d_etat
