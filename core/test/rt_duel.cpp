// Exercise real Coo rules with GameKit's simulated private UDP rooms.
#include "coo_d_etat.h"
#include "rt_sim.h"
#include <cassert>
#include <cstdio>
using namespace sim;
using namespace coo_d_etat;
void testPath(Nat kind) {
    Net net;
    net.loss=.03;
    Box& r=net.box("5.5.5.5:47700");
    Relay relay(r,RelayConfig{});
    auto& a=net.box("192.168.1.10:5000",net.router(kind,"6.6.6.6"));
    auto& b=net.box("192.168.7.20:5000",net.router(kind,"7.7.7.7"));
    Params params; params.pvp=true;params.turnSeconds=20;
    CooDEtatGame host(std::string(64,'a'),params),guest(std::string(64,'a'),params);
    auto events=[](CooDEtatGame& g){
        Node::Events e;
        e.message=[&g](int,const uint8_t* bytes,size_t len,bool reliable){
            if(len==1 && bytes[0]==255)return;
            assert(reliable && len==1);
            assert(g.step(bytes[0],{}).empty());
        };
        return e;
    };
    uint8_t h[32]={1},j[32]={2};
    Node server(a,h,events(host)),client(b,j,events(guest));
    server.addRelay(r.me);client.addRelay(r.me);
    auto pump=[&](int ms){for(int t=0;t<ms;t+=5){
        net.step(net.now+5);relay.poll(net.now);server.poll(net.now);client.poll(net.now);
    }};
    server.host({"coo","Test","",1,2,true,true});
    pump(3500);
    assert(!server.code().empty() && client.joinCode(server.code(),"coo"));
    pump(5000);
    assert(server.stats(1).open && client.stats(0).open);
    uint8_t hello=255; assert(client.send(0,&hello,1,true));assert(server.send(1,&hello,1,true));
    assert(client.stats(0).direct==(kind==Nat::Cone));
    for(int turn=0;turn<4;turn++){
        bool away=host.activeTeam()==1;
        auto& g=away?guest:host;
        auto& sender=away?client:server;
        for(int t=0;g.turnsPlayed()==turn && t<1200;t++){
            uint8_t input=t<9?kInRight:t<23?kInAimUp:t<46?kInFire:0;
            assert(g.step(input,{}).empty());
            assert(sender.send(away?0:1,&input,1,true));
            pump(t%3?35:30);
        }
        pump(2000);
        assert(host.turnsPlayed()==turn+1 && guest.turnsPlayed()==turn+1);
        assert(host.stateHash32()==guest.stateHash32());
    }
    printf("%s: four turns matched with 3%% simulated loss, %d shots\n",client.stats(0).direct?"direct":"relay",host.fireCount());
}
int main(){testPath(Nat::Cone);testPath(Nat::Symmetric);}
