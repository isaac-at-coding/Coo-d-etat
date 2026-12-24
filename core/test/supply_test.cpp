#include "coo_d_etat.h"
#include <cassert>
#include <cstdio>
using namespace coo_d_etat;
constexpr int full=birdHp(4);   // the hit points a bird of the default flock starts with
constexpr int pick(Weapon w){return kDropBase+2*kW+int(w);}
int main(){
    Params p; p.env=0; p.wind=false;
    std::string seed(64,'1');
    for(int reward=0;reward<4;++reward){
        CooDEtatGame g(seed,p);
        assert(g.turnTicks()==600 && g.pigeons().size()==8 && !g.wind());
        assert(g.supply().active && g.weaponAmmo(0,Weapon::Fowlitzer)==0);
        assert(g.step(pick(Weapon::Fowlitzer),{}).empty());
        assert(g.activeWeapon()==Weapon::Poozooka);
        auto& bird=const_cast<Pigeon&>(g.pigeons()[g.activePigeonIdx()]);
        bird.hp=100;
        auto& box=const_cast<Supply&>(g.supply());
        box={bird.x/kFp,bird.y/kFp,reward,true,true};
        assert(g.step(0,{}).empty() && !box.active);
        assert(box.recipient==g.activePigeonIdx() && box.collectedAt==g.tick());
        if(reward==0) assert(bird.hp==125);
        if(reward==1) assert(g.weaponAmmo(0,Weapon::Airdrop)==2);
        if(reward==2){
            assert(g.weaponAmmo(0,Weapon::Fowlitzer)==1);
            bird.facing=1;bird.aimDeg=-50;
            assert(g.step(pick(Weapon::Fowlitzer),{}).empty());
            for(int i=0;i<10;i++)assert(g.step(kInFire,{}).empty());
            assert(g.step(0,{}).empty());
            assert(g.projectiles().at(0).vx<0 && g.weaponAmmo(0,Weapon::Fowlitzer)==0);
            for(int i=0;i<60 && g.blasts().empty();i++) assert(g.step(0,{}).empty());
            assert(!g.blasts().empty() && g.blasts().back().white && g.craters().back().r==64);
        }
        if(reward==3){
            auto& m=const_cast<Mine&>(g.mines().back());
            assert(m.triggered && m.fuse==50);
            m.x=5*kFp;m.y=10*kFp;m.fuse=1;
            assert(g.step(0,{}).empty() && g.phase()==Phase::Turn);
        }
    }
    p.crates=false;
    CooDEtatGame g(seed,p);
    assert(!g.supply().active);
    auto& a=const_cast<Pigeon&>(g.pigeons()[g.activePigeonIdx()]);
    auto& b=const_cast<Pigeon&>(g.pigeons().back());
    a.x=400*kFp; a.y=50*kFp; a.facing=1;
    b.x=a.x+14*kFp; b.y=a.y;
    assert(g.step(pick(Weapon::WingSlap),{}).empty());
    assert(g.step(kInFire,{}).empty());
    assert(b.vx>0 && b.hp==full-5 && g.phase()==Phase::Retreat && g.turnTicks()==90 && g.craters().empty());
    CooDEtatGame j(seed,p);
    auto& jumper=const_cast<Pigeon&>(j.pigeons()[j.activePigeonIdx()]);
    int y=jumper.y, high=y;
    int frames=0;
    do {
        assert(j.step(frames==0?kInJump:0,{}).empty());++frames;
        high=std::min(high,int(jumper.y));
    } while(!jumper.grounded && frames<60);
    assert(y-high>8*kFp && frames<26 && jumper.hp==full);
    jumper.grounded=false;jumper.vy=kFp;jumper.descentTicks=90;jumper.dropFp=20*kFp;
    assert(j.step(0,{}).empty() && jumper.hp==full);
    puts("All four supply outcomes, backwards shot, slap, jump and short fall passed");
}
