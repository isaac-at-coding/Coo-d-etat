#include "coo_d_etat.h"
#include <cassert>
#include <cstdio>
using namespace coo_d_etat;
int main(){
    int windy=0;
    for (int i=0;i<24;i++) {
        char seed[65]; snprintf(seed,65,"%02x%062x",i+1,i+5);
        Params p; p.env=0;
        CooDEtatGame g(seed,p), replay(seed,p);
        auto step=[&](int cmd){
            assert(g.step(cmd,{}).empty());
            assert(replay.step(cmd,{}).empty());
            assert(g.stateHash32()==replay.stateHash32());
        };
        for(int j=0;j<7 && g.activeWeapon()!=Weapon::Airdrop;j++){step(kInNextWep);step(0);}
        assert(g.activeWeapon()==Weapon::Airdrop);
        int x=144+i*36, dir=i%2?-1:1;
        int cmd=dropInput(x,dir<0);
        step(cmd); step(cmd);
        assert(g.airdrops().size()==1 && g.airdrops()[0].vx*dir>0);
        assert(g.airdrops()[0].dropXs[2]==x);
        assert(g.weaponAmmo(0,Weapon::Airdrop)==0);
        for(int j=0;j<300 && g.projectiles().empty();j++) step(0);
        assert(!g.projectiles().empty());
        const int vx=g.projectiles()[0].vx;
        step(0);
        assert(g.projectiles()[0].vx-vx==2*g.wind());
        windy+=g.wind()!=0;
    }
    assert(windy);
    printf("24 directed drops, %d with wind, all matched\n",windy);
}
