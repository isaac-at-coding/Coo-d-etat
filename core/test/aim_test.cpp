#include "coo_d_etat.h"
#include <cassert>
#include <cstdio>
using namespace coo_d_etat;
int main(){
    Params p; p.env=0;
    for(int dir:{-1,1})for(int angle:{-30,0,30,60}){
        CooDEtatGame g(std::string(64,'2'),p);
        auto& b=const_cast<Pigeon&>(g.pigeons()[g.activePigeonIdx()]);
        b.facing=dir; b.aimDeg=angle;
        assert(g.step(kInFire,{}).empty());
        const int x=b.x,y=b.y-kAimHeight*kFp;
        assert(g.step(0,{}).empty());
        auto q=g.projectiles().at(0);
        assert((q.x-x)*dir>0);
        if(!angle)assert(q.y==y && q.vy==0);
        assert(std::abs((q.x-x)*q.vy-(q.y-y)*q.vx)<2500);
    }
    for(int dir:{-1,1}){
        CooDEtatGame g(std::string(64,'1'),p);
        auto& b=const_cast<Pigeon&>(g.pigeons()[g.activePigeonIdx()]);
        b.facing=dir;b.aimDeg=0;
        assert(g.step(kDropBase+2*kW+2,{}).empty());
        int line=b.y/kFp-kAimHeight;
        assert(g.step(kInFire,{}).empty());
        if(!g.craters().empty())assert(g.craters().back().y==line);
    }
    // A tap turns by one degree, whether it lasts one tick or five; a held key turns on and is quick for a long way.
    for(int key:{kInAimUp,kInAimDown}) for(int ticks=1;ticks<=5;ticks++){
        CooDEtatGame g(std::string(64,'2'),p);
        auto& b=const_cast<Pigeon&>(g.pigeons()[g.activePigeonIdx()]);
        const int way=key==kInAimUp?1:-1; b.aimDeg=0;
        for(int tap=1;tap<=4;tap++){
            for(int i=0;i<ticks;i++) assert(g.step(key,{}).empty());
            assert(b.aimDeg==tap*way && g.step(0,{}).empty() && b.aimDeg==tap*way);
        }
        int held=0;
        b.aimDeg=0;
        while(std::abs(b.aimDeg)<60) { assert(g.step(key,{}).empty()); ++held; }
        assert(held<=26);
        for(int i=0;i<20;i++) assert(g.step(key,{}).empty());
        assert(b.aimDeg==(way>0?kAimHigh:kAimLow));
        assert(g.step(kInAimUp|kInAimDown,{}).empty() && b.aimDeg==(way>0?kAimHigh:kAimLow));
        // The other way starts slowly again.
        assert(g.step(key==kInAimUp?kInAimDown:kInAimUp,{}).empty() && std::abs(b.aimDeg)==(way>0?kAimHigh:-kAimLow)-1);
    }
    {   // An angle can be taken at once, but not while a shot is being drawn.
        CooDEtatGame g(std::string(64,'2'),p);
        const auto& b=g.pigeons()[g.activePigeonIdx()];
        for(int deg:{kAimLow,-1,0,37,kAimHigh}) assert(g.step(aimInput(deg),{}).empty() && b.aimDeg==deg);
        assert(!g.step(kInputEnd,{}).empty());
        CooDEtatGame h(std::string(64,'2'),p);
        const auto& c=h.pigeons()[h.activePigeonIdx()];
        const int before=c.aimDeg;
        assert(h.step(kInFire,{}).empty() && h.charging() && h.step(aimInput(5),{}).empty() && c.aimDeg==before);
    }
    puts("Aim checks passed");
}
