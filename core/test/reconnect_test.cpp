#include "coo_d_etat_host.h"
#include <atomic>
#include <cassert>
#include <chrono>
#include <thread>
using namespace std::chrono_literals;
using nlohmann::json;

// Simulate loss in both directions without shutting down either game instance.
static std::atomic<int> guestRepairs{0};
static std::atomic<bool> blocked{true}, dropped{false};
struct Switchable : gk::ScoreTransport {
    std::unique_ptr<gk::ScoreTransport> link;
    std::atomic<bool>& offline;
    bool guest=false;
    Switchable(std::shared_ptr<gk::LoopbackBus> bus,std::atomic<bool>& off)
        :link(gk::loopback(bus)),offline(off){}
    bool up(const std::string& topic,OnMessage f,std::string& status) override{
        bool joining=guest;
        return link->up(topic,[joining,f](const std::string& id,auto bytes){
            if(joining && blocked){dropped=true;return;}
            f(id,std::move(bytes));
        },status);
    }
    void reconnect() override{
        if(guest){blocked=false;++guestRepairs;}
    }
    bool send(const std::string& topic,const std::vector<unsigned char>& data,std::string& why) override{
        return !offline && link->send(topic,data,why);
    }
};
int main(){
    auto bus=std::make_shared<gk::LoopbackBus>();
    std::atomic<bool> offline{false};
    auto connect=[&]{return std::make_unique<Switchable>(bus,offline);};
    auto host=coo_d_etat::makeHost({},connect), guest=coo_d_etat::makeHost({},[&]{
        auto link=connect();link->guest=true;return link;
    });
    auto room=json::parse(host->newGame(R"({"practice":true,"duel":"host"})"));
    const auto id=room.at("gameId").get<std::string>();
    assert(json::parse(guest->newGame(json{{"practice",true},{"duel","join"},{"invite",room.at("invite")}}.dump())).at("ok")==true);
    json a,b;
    auto step=[&]{
        a=json::parse(host->frame(id,"{}"));
        b=json::parse(guest->frame(id,"{}"));
        assert(!a.at("closed").get<bool>() && !b.at("closed").get<bool>());
    };
    for(int n=0;n<80;++n){
        step();
        assert(a["tick"]==0 && b["tick"]==0 && a["waiting"]!="" && b["waiting"]!="");
        std::this_thread::sleep_for(50ms);
    }
    assert(dropped && blocked && a["waiting"]=="Checking the return connection…");
    for(int n=0;n<500;++n){
        step();
        if(a["tick"]>0 && b["tick"]>0)break;
        std::this_thread::sleep_for(50ms);
    }
    assert(a["tick"]>0 && b["tick"]>0);
    assert(!blocked);
    puts("One-way startup held both clocks until the guest reconnected.");
    offline=true;
    std::this_thread::sleep_for(27s);
    assert(guestRepairs>=2); // repaired during the outage, before host restart
    step();
    auto h=a["tick"],g=b["tick"];
    for(int i=0;i<20;++i){
        step();
        assert(a["waiting"]!="" && b["waiting"]!="" && a["tick"]==h && b["tick"]==g);
    }
    offline=false;
    for(int i=0;i<500;++i){
        step();
        if(a["tick"]>h && b["tick"]>g && a["waiting"]=="" && b["waiting"]==""){
            puts("Both game clocks paused on signal loss and resumed after reconnect.");
            return 0;
        }
        std::this_thread::sleep_for(50ms);
    }
    return 1;
}
