#include "coo_d_etat.h"
#include "tempo.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>
using namespace coo_d_etat;
constexpr int selectTool(Weapon w){ return kDropBase+2*kW+int(w); }

// Plays one frame at the tempo asked for, as the host and the duel do.
static int frame(CooDEtatGame& g,Tempo& t,int input,bool watching=false,bool fast=false){
    const uint32_t before=g.stateHash32();
    const int n=t.ticks(g,input,watching,fast), turn=g.turnsPlayed();
    assert(n>=1 && n<=Tempo::kFast && g.stateHash32()==before);
    for(int i=0;i<n && !g.over() && g.turnsPlayed()==turn;++i) assert(g.step(input,{}).empty());
    return n;
}

int main(){
    const std::string seed(64,'1');
    Params p; p.env=0; p.pvp=true;
    {   // Thinking, aiming, charging and flapping are the player's own time, fast key or not.
        CooDEtatGame g(seed,p); Tempo t;
        for(int in:{0,kInAimUp,kInAimDown,kInJump,kInJump|kInLeft,kInFire,kInLeft|kInAimUp})
            for(bool fast:{false,true}) assert(t.ticks(g,in,false,fast)==1);
    }
    {   // A tap is a step; a long walk picks up, but not while the clock runs out.
        p.turnSeconds=10;
        CooDEtatGame g(seed,p); Tempo t;
        for(int i=0;i<5;++i) assert(frame(g,t,kInLeft)==1);
        assert(g.pigeons()[g.activePigeonIdx()].grounded && frame(g,t,kInLeft)==2);
        assert(frame(g,t,0)==1 && frame(g,t,kInLeft)==1);
        while(g.turnTicks()>8*kTickHz) frame(g,t,kInLeft);
        for(int i=0;i<20;++i) assert(frame(g,t,kInLeft)==1);
        p.turnSeconds=20;
    }
    {   // A shot: leaves and lands in real time, travels at double speed. The retreat is the player's.
        CooDEtatGame g(seed,p); Tempo t;
        for(int i=0;i<24;++i) frame(g,t,kInAimUp);
        while(g.phase()==Phase::Turn) frame(g,t,g.charge()<70?kInFire:0);
        std::vector<int> pace;
        while(g.phase()==Phase::Action) pace.push_back(frame(g,t,0));
        assert(pace.front()==1 && pace.back()==1 && *std::max_element(pace.begin(),pace.end())==2);
        assert(g.phase()==Phase::Retreat);
        const int64_t from=g.tick();
        while(g.phase()==Phase::Retreat && g.tick()-from<9) assert(frame(g,t,0)==1);
        int frames=0;
        while(g.phase()==Phase::Retreat){ frame(g,t,0); ++frames; }
        assert(frames<60);
    }
    for(int env:{0,1,2}) for(int seedNo=0;seedNo<6;++seedNo){
        // Whole matches against the computer: the tempo changes how many frames, never the match.
        p=Params{}; p.env=env; p.maxTicks=15000;
        const std::string s(64,char('2'+seedNo));
        CooDEtatGame paced(s,p), plain(s,p); Tempo t;
        std::vector<int> keys;
        int64_t frames=0;
        while(!paced.over() && paced.phase()!=Phase::VictoryDigest){
            const bool mine=paced.activeTeam()==0;
            const int in=!mine?0:paced.phase()!=Phase::Turn?0:paced.turnTicks()>560?kInRight:paced.charge()<20+paced.turnsPlayed()%7*11?kInFire:0;
            const int n=t.ticks(paced,in,!mine), turn=paced.turnsPlayed();
            for(int i=0;i<n && !paced.over() && paced.turnsPlayed()==turn;++i){ keys.push_back(in); assert(paced.step(in,{}).empty()); }
            ++frames;
        }
        for(int k:keys) assert(plain.step(k,{}).empty());
        assert(plain.stateHash32()==paced.stateHash32() && plain.tick()==paced.tick() && frames<paced.tick());
    }
    {   // The mine leaves the turn open: finishing is allowed then, not with a shot half drawn.
        CooDEtatGame g(seed,Params{});
        assert(Tempo::mayFinish(g));
        assert(g.step(selectTool(Weapon::Mine),{}).empty() && g.step(kInFire,{}).empty());
        assert(g.planted() && Tempo::mayFinish(g));
        assert(g.step(selectTool(Weapon::Grenade),{}).empty() && g.step(kInFire,{}).empty());
        assert(g.charging() && !Tempo::mayFinish(g));
        while(g.phase()!=Phase::Action) assert(g.step(0,{}).empty());
        assert(!Tempo::mayFinish(g));
    }
    puts("Tempo: a player's own time is real time, dull stretches run faster, the match is the same");
}
