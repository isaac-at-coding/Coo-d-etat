#include "coo_d_etat.h"
#include <cassert>
#include <cstdio>
using namespace coo_d_etat;
constexpr int full=birdHp(4);   // the hit points a bird of the default flock starts with
int main() {
    static_assert(fallDamage(19)==0 && fallDamage(30)==2 && fallDamage(60)==5 && fallDamage(60,true)==0 && fallDamage(900)==20);
    Params p; p.env=0;
    for(int t:{0,18,37,60,300}) {
        CooDEtatGame g(std::string(64,'1'),p);
        // Arrange the last step of a descent over the original flat spawn pad.
        auto& b=const_cast<Pigeon&>(g.pigeons().back());
        b.grounded=false; b.vy=kFp; b.descentTicks=t; b.dropFp=40*kFp; b.spinDeg=176; b.knocked=true;
        assert(g.step(0,{}).empty());
        assert(b.grounded && b.hp==full-fallDamage(t+1) && b.descentTicks==0);
        assert(b.landingAngle==176 && b.landedAt==g.tick());
    }
    for(int env:{0,1,2}) {
        p.env=env;
        CooDEtatGame g(std::string(64,'2'),p);
        auto& b=const_cast<Pigeon&>(g.pigeons().back());
        b.x=8*kFp; b.y=(g.waterY()-1)*kFp; b.grounded=false; b.vy=kFp;
        assert(g.step(0,{}).empty());
        assert(!b.alive && b.submerged==(env==0));
    }
    puts("Landing damage, orientation and map-specific water checks passed");
}
