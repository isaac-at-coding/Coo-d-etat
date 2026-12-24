#pragma once
#include "coo_d_etat.h"

namespace coo_d_etat {

// How many ticks one frame (1/30 s) plays. The rules only count ticks, so this changes how long a
// match takes to watch and nothing else: same inputs, same ticks, same hash, same record.
//   1  a player acts, or something is about to happen or just did
//   2  it is on its way: a shot in the air, a bird falling, a walk across the map, the other side's turn
//   3  nothing moves
// The clock of a player who is deciding or aiming is never touched.
class Tempo {
    static constexpr int kSoon=9;            // ticks of warning before a blast or a landing
    static constexpr int kStride=5;          // a walk picks up after this many ticks, so a tap stays a step
    static constexpr int kPatience=18;       // a retreat nobody uses runs off after this many
    static constexpr int kClockSafe=8*kTickHz; // the end of the turn clock always runs in real time
    static constexpr int kLanding=18;        // long enough to see a bird land on its head
    int64_t walkFrom=-1, idleFrom=-1;

    // Plays a copy ahead without input: does anything blow up, land or die within n ticks?
    static bool soon(const CooDEtatGame& g,int n){
        CooDEtatGame ahead=g;
        const size_t cuts=g.craters().size();
        while(n-->0 && !ahead.over()){
            ahead.step(0,{});
            if(ahead.craters().size()!=cuts) return true;
            for(size_t i=0;i<g.pigeons().size();++i){
                const auto &now=g.pigeons()[i], &then=ahead.pigeons()[i];
                if(now.alive!=then.alive || (then.landedAt!=now.landedAt && then.knocked)) return true;
            }
        }
        return false;
    }
    static bool mineTicking(const CooDEtatGame& g){
        for(const auto& m:g.mines()) if(m.active && m.triggered) return true;
        return false;
    }
    static bool justHappened(const CooDEtatGame& g){
        for(const auto& b:g.blasts()) if(b.ttl*2>b.maxTtl) return true;
        for(const auto& b:g.pigeons()) if(b.alive && g.tick()-b.landedAt<kLanding && b.knocked) return true;
        return false;
    }
    static bool moving(const CooDEtatGame& g){
        if(!g.projectiles().empty()) return true;
        for(const auto& b:g.pigeons()) if(b.alive && !b.grounded) return true;
        for(const auto& a:g.airdrops()) if(!a.dropped[4] || !a.dropped[0]) return true;
        return mineTicking(g);
    }

public:
    static constexpr int kFast=5;            // the viewer holds the fast-forward key
    static constexpr int kDone=24;           // the player has finished: the rest of the turn runs off

    // The player whose turn it is may still act.
    static bool acting(const CooDEtatGame& g){ return g.phase()==Phase::Turn || g.phase()==Phase::Retreat; }
    // May that player give up the rest of the turn? Not with a shot half drawn: letting go would fire it.
    static bool mayFinish(const CooDEtatGame& g){ return acting(g) && !g.charging(); }

    // input: what the player of this turn presses now. watching: that player is not at this keyboard.
    int ticks(const CooDEtatGame& g,int input,bool watching,bool fast=false){
        const Phase phase=g.phase();
        if(phase==Phase::VictoryDigest || g.over()) return 1;
        const bool idle=phase==Phase::Retreat && input<=0;
        if(!idle) idleFrom=-1; else if(idleFrom<0) idleFrom=g.tick();
        const auto* me=g.activePigeonIdx()>=0 ? &g.pigeons()[g.activePigeonIdx()] : nullptr;
        const bool walk=acting(g) && me && me->grounded && (input==kInLeft || input==kInRight);
        if(!walk) walkFrom=-1; else if(walkFrom<0) walkFrom=g.tick();

        if(!watching && acting(g) && (!idle || g.tick()-idleFrom<kPatience)){
            const bool stride=walk && g.tick()-walkFrom>=kStride && !mineTicking(g);
            return stride && (phase==Phase::Retreat || g.turnTicks()>kClockSafe) ? 2 : 1;
        }
        if(fast) return kFast;
        if(phase==Phase::Turn) return 2;
        for(const auto& p:g.projectiles()){
            if(p.age<6 && !p.isBomblet && p.weapon!=Weapon::Airdrop) return 1;
            if(p.weapon==Weapon::Fowlitzer && p.vy>0) return 1; // its whistle is timed to the impact
        }
        if(justHappened(g) || soon(g,kSoon)) return 1;
        return moving(g) ? 2 : 3;
    }
};

} // namespace coo_d_etat
