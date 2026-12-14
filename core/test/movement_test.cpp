#include "coo_d_etat.h"
#include <cassert>
#include <cstdio>
using namespace coo_d_etat;
constexpr int selectTool(Weapon w){ return kDropBase+2*kW+int(w); }
int main(){
    Params p; p.env=0;
    const std::string seed(64,'1');
    CooDEtatGame g(seed,p);
    auto& b=const_cast<Pigeon&>(g.pigeons()[g.activePigeonIdx()]);
    b.facing=-1; b.aimDeg=-55; // Drill into the uphill bank.
    assert(g.step(selectTool(Weapon::Peck),{}).empty());
    int y=b.y;
    for(int i=0;i<48;i++) assert(g.step(kInFire,{}).empty());
    printf("Peck cuts %zu depth %d\n",g.craters().size(),(b.y-y)/kFp);
    assert(g.craters().size()>3 && g.blasts().empty() && b.y>y+14*kFp);
    assert(g.step(0,{}).empty());
    assert(g.step(selectTool(Weapon::Hook),{}).empty());
    b.aimDeg=70;
    assert(g.step(kInFire,{}).empty());
    assert(g.hookX()>=0);
    int hookY=b.y;
    for(int i=0;i<18;i++) assert(g.step(kInAimUp,{}).empty());
    assert(b.y<hookY);
    assert(g.step(kInFire,{}).empty() && g.hookX()<0);
    assert(b.swinging);
    b.vx=475; b.vy=-315;
    b.y=45*kFp; b.x=300*kFp;
    assert(g.step(kInJump|kInRight,{}).empty());
    assert(b.vx>=475 && b.vy<-250);
    CooDEtatGame h(seed,p);
    int a=h.activePigeonIdx(), x=h.pigeons()[a].x;
    assert(h.step(selectTool(Weapon::Mine),{}).empty());
    assert(h.step(kInFire,{}).empty());
    assert(h.phase()==Phase::Turn && h.planted());
    assert(h.step(0,{}).empty() && h.step(kInFire,{}).empty());
    assert(h.weaponAmmo(0,Weapon::Mine)==2);
    assert(h.step(selectTool(Weapon::WingSlap),{}).empty());
    assert(h.step(kInFire,{}).empty());
    assert(h.phase()==Phase::Retreat && h.turnTicks()==90);
    for(int i=0;i<90;i++) {
        assert(h.phase()==Phase::Retreat && h.turnTicks()==90-i);
        assert(h.step(i<4?kInLeft:(i%2?kInFire:0),{}).empty());
    }
    assert(h.phase()!=Phase::Retreat && h.pigeons()[a].x!=x && h.weaponAmmo(0,Weapon::Mine)==2);
    puts("Peck, Hook and retreat passed");
}
