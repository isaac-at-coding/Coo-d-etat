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
    puts("Aim checks passed");
}
