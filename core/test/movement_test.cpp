#include "coo_d_etat.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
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
    // A tap is one pixel, a walk becomes a run, and nobody runs over a cliff or into a sleeping mine.
    int ran=0, held=0;
    for(int env:{0,1,2}) for(int s=0;s<40;s++) for(int dir:{-1,1}){
        p=Params{}; p.env=env;
        char id[65]; snprintf(id,65,"%08x%056x",(s+1)*2654435761u,s);
        CooDEtatGame w(id,p);
        auto& bird=const_cast<Pigeon&>(w.pigeons()[w.activePigeonIdx()]);
        const int key=dir>0?kInRight:kInLeft, from=bird.x/kFp;
        assert(w.step(key,{}).empty() && std::abs(bird.x/kFp-from)<=1 && w.step(0,{}).empty());
        std::vector<int> steps;
        for(int n=0;n<200 && bird.grounded && w.phase()==Phase::Turn;n++){
            const int x=bird.x/kFp;
            bool mine=false; for(auto& m:w.mines()) mine|=m.triggered;
            assert(w.step(key,{}).empty());
            const int by=std::abs(bird.x/kFp-x);
            assert(by<=2 && (n>=kRunAfter || by<=1));
            if(by==2) ran++;
            steps.push_back(by);
            bool set=false; for(auto& m:w.mines()) set|=m.triggered;
            if(set && !mine){ held++; for(int k=std::max(0,int(steps.size())-8);k<int(steps.size());k++) assert(steps[k]<=1); }
        }
        const int y=bird.y;
        for(int n=0;n<60 && !bird.grounded && bird.alive;n++) assert(w.step(0,{}).empty());
        if(!bird.alive || bird.y-y>30*kFp){ held++; for(int k=std::max(0,int(steps.size())-8);k<int(steps.size());k++) assert(steps[k]<=1); }
    }
    assert(ran>1000 && held>20);
    printf("Ran %d steps, slowed down before %d edges and mines\n",ran,held);
    puts("Peck, Hook, walk and retreat passed");
}
