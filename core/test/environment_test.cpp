#include "coo_d_etat.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace coo_d_etat;
constexpr int full=birdHp(4);   // the hit points a bird of the default flock starts with

static void advance(CooDEtatGame& g,int tick){
    while(g.tick()<tick){assert(!g.over());assert(g.step(0,{}).empty());}
}

int main(){
    std::mt19937 rng(1776);
    for(int env:{1,2}) for(int i=0;i<300;++i){
        char seed[65];
        for(int k=0;k<8;k++)snprintf(seed+8*k,9,"%08x",unsigned(rng()));
        Params p;p.env=env;p.playerPigeons=p.enemyPigeons=i%6+1;
        CooDEtatGame g(seed,p), copy(seed,p);
        assert(g.stateHash32()==copy.stateHash32());
        int gaps=0, links=0;
        for(auto d:g.districts()){
            if(d[1]>=kW-kEdgeMargin)continue;
            bool linked=false;
            for(auto b:g.blocks()) if(b[4]==10 && b[0]==d[1]) {
                linked=true;
                assert(g.solid(b[0]+b[2]/2,b[1]));
            }
            if(linked){++links;continue;}
            ++gaps;
            for(int y=0;y<kH;y++){
                int x=d[1]+3;
                if(!g.solid(x,y)) continue;
                bool crane=false;
                for(auto b:g.blocks()) if(b[4]==2 && x>=b[0] && x<b[0]+b[2] &&
                    y>=b[1] && y<b[1]+b[3]) crane=true;
                assert(crane);
            }
        }
        if(env==1) assert(gaps>=3 && g.blocks().empty());
        else assert(links>=3 && gaps>=1);
        for(auto& b:g.pigeons()){
            int x=b.x/kFp,y=b.y/kFp;
            assert(g.solid(x,y+1));
            for(int d=-4;d<=4;d++)
                for(int k=0;k<23;k++)assert(!g.solid(x+d,y-k));
        }
        for(auto b:g.blocks())assert(g.solid(b[0],b[1]));
        assert(g.supply().active);
    }
    puts("600 seeded districts passed");
    const std::string seed(64,'1');
    Params p;p.pvp=true;p.wind=false;
    for(int env:{0,1,2}){
        p.env=env;
        CooDEtatGame g(seed,p);
        assert(g.peckRemainingFp()==131*kFp+kFp/4);
        int prev=0;
        for(int turn=0;turn<10;turn++){
            int next=g.nextSupplyTurn();
            assert(next-prev==2 || next-prev==3);
            assert(g.supply().active);
            if(next>12)break;
            prev=next;
            while(g.turnsPlayed()<=next) advance(g,g.tick()+1);
        }
        advance(g,kSuddenTick-1);
        assert(g.waterY()==(env==0?kWaterY:kH) && !g.edge());
        for(auto& b:g.pigeons()) assert(b.alive && b.hp==full);
        advance(g,kSuddenTick);
        if(env==0){
            assert(g.waterY()==kWaterY);
            int low=0;
            for(auto& b:g.pigeons())low=std::max(low,b.y/kFp);
            int initial=kWaterY, completed=0;
            while(g.waterY()>low){
                const auto phase=g.phase();
                const int water=g.waterY(), turn=g.turnsPlayed();
                assert(g.tick()<kSuddenTick+12000);
                advance(g,g.tick()+1);
                if(phase!=Phase::Settle)assert(g.waterY()==water);
                if(g.waterY()!=water)assert(g.waterY()==water-1 && g.turnsPlayed()==turn);
                if(g.turnsPlayed()!=turn){
                    assert(initial-g.waterY()==kTickHz);
                    assert(g.turnTicks()==p.turnSeconds*kTickHz);
                    assert(g.pigeons()[g.activePigeonIdx()].alive);
                    initial=g.waterY();
                    ++completed;
                }
            }
            assert(completed>0);
            for(auto& b:g.pigeons())if(b.y/kFp==low)assert(!b.alive && b.submerged);
        }else if(env==1){
            assert(g.edge()==kEdgeMargin+28);
            for(int x=0;x<g.edge();x++) assert(!g.solid(x,400) && !g.solid(kW-1-x,400));
            advance(g,kSuddenTick+180);assert(g.edge()==kEdgeMargin+56);
        }else{
            for(auto& b:g.pigeons())assert(b.hp==full-8 && !b.grounded);
        }
    }
    puts("Supply cadence, Peck range and five-minute sudden death passed");
    p.env=2;p.weather=2;p.crates=false;
    for(int env:{0,1,2}){
        p.env=env;
        int shelves=0;
        for(int i=0;i<50;i++){
            std::string mapSeed=seed;
            snprintf(mapSeed.data(),9,"%08x",unsigned(rng()));
            mapSeed[8]='1';
            CooDEtatGame map(mapSeed,p);
            for(auto b:map.blocks())if(b[4]==9)++shelves;
        }
        printf("Heatwave %d, %d shelves over 50 maps\n",env,shelves);
        assert(shelves>=50);
    }
    CooDEtatGame pit(seed,p);
    auto& digger=const_cast<Pigeon&>(pit.pigeons()[pit.activePigeonIdx()]);
    for(int x=kEdgeMargin+25;x<kW-kEdgeMargin-25;++x){
        int y=pit.initialHeightmap()[x]-1;
        if(y>=kWaterY || pit.initialHeightmap()[x-23]!=y+1 || pit.initialHeightmap()[x+23]!=y+1) continue;
        digger.x=x*kFp;digger.y=y*kFp;
        if(!pit.sheltered(digger))break;
    }
    assert(!pit.sheltered(digger));
    digger.facing=1;digger.aimDeg=-75;
    assert(pit.step(kDropBase+2*kW+int(Weapon::Peck),{}).empty());
    for(int i=0;i<5;++i)assert(pit.step(kInFire,{}).empty());
    advance(pit,300);
    assert(digger.grounded && pit.exposed(digger.x/kFp,digger.y/kFp-11));
    assert(pit.sheltered(digger) && digger.hp==full);
    CooDEtatGame heat(seed,p);
    auto& birds=const_cast<std::vector<Pigeon>&>(heat.pigeons());
    for(auto b:heat.blocks()) if(b[4]==1){
        birds[0].x=(b[0]-11)*kFp;birds[0].y=(heat.initialHeightmap()[birds[0].x/kFp]-1)*kFp;
    }
    assert(!heat.exposed(birds[0].x/kFp,birds[0].y/kFp-11));
    advance(heat,300);assert(birds[0].hp==full);
    for(auto& b:birds) if(!heat.sheltered(b)) assert(b.hp==full-2);
    p.env=0;p.weather=1;
    CooDEtatGame storm(seed,p);
    advance(storm,299);
    auto& target=const_cast<Pigeon&>(storm.pigeons().back());
    const int x=storm.strikeX();assert(x>=kEdgeMargin);
    target.x=x*kFp;target.y=40*kFp;target.grounded=false;
    auto& m=const_cast<Mine&>(storm.mines().back());
    m.x=x*kFp;m.y=80*kFp;
    const int old=storm.turnsPlayed();const auto n=storm.mines().size();
    advance(storm,300);
    assert(storm.phase()==Phase::Turn && storm.turnsPlayed()==old && storm.mines().size()==n-1);
    assert(target.hp==full-5 && !storm.blasts().empty());
    puts("Roof shelter, 10-second strikes, mine ignition and turn continuity passed");
}
