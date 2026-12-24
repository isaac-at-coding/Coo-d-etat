#include "coo_d_etat.h"
#include <cassert>
#include <cstdio>
using namespace coo_d_etat;
constexpr int full=birdHp(4);   // the hit points a bird of the default flock starts with
int main(){
    Params p; p.env=0;
    // A mine reaches 30 px: full strength in the inner half, half of it at three quarters, nothing at the rim.
    for(auto [away,left]:{std::pair{0,full-30},{15,full-30},{22,full-15},{30,full}}){
        CooDEtatGame g(std::string(64,'3'),p);
        auto& birds=const_cast<std::vector<Pigeon>&>(g.pigeons());
        auto& mines=const_cast<std::vector<Mine>&>(g.mines());
        auto& rival=birds[(g.activePigeonIdx()+1)%birds.size()];
        assert(!mines.empty());
        mines.resize(1);
        mines[0].x=rival.x+away*kFp; mines[0].y=rival.y-4*kFp; mines[0].triggered=true; mines[0].fuse=1;
        assert(g.step(0,{}).empty() && rival.hp==left);
    }
    for(int dir:{-1,1}){
        for(int slot:{2,6,3}){
            CooDEtatGame g(std::string(64,'3'),p);
            auto& birds=const_cast<std::vector<Pigeon>&>(g.pigeons());
            int a=g.activePigeonIdx();
            auto& b=birds[a]; auto& rival=birds[(a+1)%birds.size()];
            b.facing=dir;b.aimDeg=0;b.x=550*kFp;b.y=50*kFp;
            rival.x=(550+dir*40)*kFp;rival.y=slot==2?50*kFp:95*kFp;
            assert(g.step(kDropBase+2*kW+slot,{}).empty());
            assert(g.step(kInFire,{}).empty());
            if(slot==2){
                assert(g.shotgunShots()==1 && rival.hp==full-27);
                assert(rival.vx*dir==240 && rival.vy<0);
                continue;
            }
            assert(g.step(0,{}).empty());
            auto initial=g.projectiles().at(0);
            if(slot==6){
                for(int n=1;n<=16;n++){
                    assert(g.step(0,{}).empty());
                    auto pr=g.projectiles().at(0);
                    assert(pr.vy==initial.vy && pr.vx==initial.vx+(n/2)*g.wind());
                }
                for(int n=0;n<160 && b.alive;n++) assert(g.step(0,{}).empty());
                assert(!b.alive && !b.inRocket && !g.blasts().empty());
            }else{
                assert(initial.fuse==2*kTickHz);
                for(int n=0;n<110 && g.projectiles().size()==1;n++) assert(g.step(0,{}).empty());
                assert(g.projectiles().size()==4);
                int expected[]={-390,-135,135,390};
                for(int j=0;j<4;j++)assert(g.projectiles()[j].vx==expected[j]);
            }
        }
    }
    // Up to three birds have 100 points each, larger flocks share 300, whatever the other flock has.
    const int points[]={100,100,100,75,60,50};
    for(int mine=1;mine<=6;mine++) for(int theirs=1;theirs<=6;theirs++){
        Params q; q.env=0; q.playerPigeons=mine; q.enemyPigeons=theirs;
        CooDEtatGame g(std::string(64,'3'),q);
        for(auto& b:g.pigeons()) assert(b.hp==points[(b.team?theirs:mine)-1]);
    }
    puts("Both directions passed: push, unguided flight, detonation, cluster spread");
}
