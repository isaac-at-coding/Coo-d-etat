#include "coo_d_etat.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <random>
#include <set>
using namespace coo_d_etat;

int main() {
    std::mt19937 seq(12345);
    int splits=0, minSpan=kH, minGap=kW, cuts=0;
    std::set<uint32_t> shapes;
    for(int i=0;i<600;i++) {
        char seed[65];
        for(int k=0;k<8;k++) snprintf(seed+8*k,9,"%08x",unsigned(seq()));
        Params p;
        p.env=0;
        p.playerPigeons=i%6+1;
        p.enemyPigeons=(i/6)%6+1;
        CooDEtatGame g(seed,p), copy(seed,p);
        auto &h=g.initialHeightmap();
        assert(h==copy.initialHeightmap() && g.stateHash32()==copy.stateHash32());
        bool split=false;
        int lo=kH,hi=0;
        uint32_t sig=0;
        for(int x=0;x<kW;x++) {
            sig=sig*31+h[x];
            assert(h[x]<=kH && !g.solid(x,h[x]-1));
            if(x<kEdgeMargin || x>=kW-kEdgeMargin) assert(h[x]==kH);
            else if(h[x]==kH) split=true;
            else {
                assert(h[x]<kWaterY && g.solid(x,h[x]));
                lo=std::min(lo,int(h[x])); hi=std::max(hi,int(h[x]));
            }
        }
        splits+=split;
        minSpan=std::min(minSpan,hi-lo);
        shapes.insert(sig);
        assert(g.pigeons().size()==size_t(p.playerPigeons+p.enemyPigeons));
        for(auto &b:g.pigeons()) {
            int x=b.x/kFp, y=b.y/kFp;
            assert(y<kWaterY-20);
            for(int dx=-5;dx<=5;dx++)
                assert(!g.solid(x+dx,y) && g.solid(x+dx,y+1));
            for(auto &other:g.pigeons()) if(&b!=&other) minGap=std::min(minGap,std::abs(x-other.x/kFp));
            for(auto &m:g.mines()) assert(std::abs(x-m.x/kFp)>=22 && m.y/kFp<kWaterY);
        }
        if(i>=80) continue;
        for(int t=0;t<240 && !g.over();t++) {
            int in=t<10?kInFire:0;
            assert(g.step(in,{}).empty());
            assert(copy.step(in,{}).empty());
        }
        assert(g.stateHash32()==copy.stateHash32());
        for(auto cr:g.craters()){
            cuts++;
            for(int dx=-cr.r;dx<=cr.r;dx++)
                for(int dy=-cr.r;dy<=cr.r;dy++)
                    if(dx*dx+dy*dy<=cr.r*cr.r) assert(!g.solid(cr.x+dx,cr.y+dy));
        }
    }
    printf("%zu shapes, %d split, minimum relief %d, minimum spacing %d, %d cuts\n",shapes.size(),splits,minSpan,minGap,cuts);
    assert(shapes.size()==600 && splits>80 && splits<220 && minSpan>140 && minGap>=32 && cuts>0);
}
