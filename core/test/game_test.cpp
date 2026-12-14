#include "coo_d_etat.h"
#include "coo_d_etat_host.h"
#include "testkit.h"
#include "bot.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace coo_d_etat;
using nlohmann::json;

// Acknowledged sends may disappear, arrive twice or arrive out of order.
struct UnreliableLink final : gk::ScoreTransport {
    std::unique_ptr<gk::ScoreTransport> link;
    std::vector<unsigned char> delayed;
    int sent=0;
    explicit UnreliableLink(std::shared_ptr<gk::LoopbackBus> bus):link(gk::loopback(bus)){}
    bool up(const std::string& topic,OnMessage cb,std::string& why) override{
        return link->up(topic,std::move(cb),why);
    }
    bool send(const std::string& topic,const std::vector<unsigned char>& data,std::string& why) override{
        if(++sent==1)return true;
        if(sent==3){delayed=data;return true;}
        if(!link->send(topic,data,why))return false;
        if(!delayed.empty()){
            link->send(topic,delayed,why);
            delayed.clear();
        }
        return link->send(topic,data,why);
    }
};

static int smokeDuel(bool unreliable=false){
    auto bus=std::make_shared<gk::LoopbackBus>();
    auto connect=[bus,unreliable]() -> std::unique_ptr<gk::ScoreTransport>{
        if(unreliable)return std::make_unique<UnreliableLink>(bus);
        return gk::loopback(bus);
    };
    auto host=makeHost({},connect), rival=makeHost({},connect);
    if(json::parse(host->newGame(R"({"practice":true,"setup":{"weather":2}})")).value("ok",true))return 1;
    auto room=json::parse(host->newGame(R"({"practice":true,"duel":"host","setup":{"teamSize":2,"weather":1,"env":1}})"));
    if(!room.value("ok",false) || room.value("claimable",true))return 1;
    auto id=room["gameId"].get<std::string>();
    auto guest=json::parse(rival->newGame(json{{"practice",true},{"duel","join"},{"invite",room["invite"]}}.dump()));
    if(guest["gameId"]!=id || guest["params"]!=room["params"] || guest["side"]!=1)return 1;
    auto until=std::chrono::steady_clock::now()+std::chrono::seconds(12);
    json a,b;
    for(int i=0;i<1100 && std::chrono::steady_clock::now()<until;++i){
        auto move=[](const json& f){
            if(f.empty() || !f["waiting"].get<std::string>().empty())return std::string("{}");
            return f["stats"]["weapon"]!=9 ? std::string(R"({"slot":9})") : std::string(R"({"fire":true})");
        };
        a=json::parse(host->frame(id,move(a)));
        b=json::parse(rival->frame(id,move(b)));
        if(a["stats"]["turns"]>=3 && b["stats"]["turns"]>=3 && a["waiting"]=="" && b["waiting"]==""){
            if(a["pigeons"].size()!=4 || b["pigeons"].size()!=4 || a["stats"]["weather"]!=1)return 1;
            if(!unreliable){
                rival->abandon(id);
                auto last=json::parse(host->frame(id,"{}"));
                if(!last.value("closed",false) || last["tick"]!=a["tick"] || last.value("won",false))return 1;
                printf("Leaving freezes the remote match without awarding a win\n");
            }
            printf("Two linked flocks exchanged both turns on GameKit loopback%s\n",unreliable?" with packet loss, duplication and reordering":"");
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    printf("Duel stalled %s %s / %s %s\n",a["tick"].dump().c_str(),b["tick"].dump().c_str(),a["waiting"].dump().c_str(),b["waiting"].dump().c_str());
    return 1;
}

static int smokeHost() {
    int fails = 0;
    auto h = makeHost();
    json g = json::parse(h->newGame("{\"practice\":true}"));
    const std::string id = g.value("gameId", "");
    json lv = json::parse(h->call("level", {id}));
    if (!g.value("ok", false) || !lv.value("ok", false) || lv["heightmap"].size() != kW) {
        printf("FAIL host: newGame/level: %s\n", lv.dump().substr(0, 200).c_str());
        fails++;
    }
    json f;
    for (int i = 0; i < 20; i++) f = json::parse(h->frame(id, "{\"right\":true}"));
    if (!f.value("ok", false) || !f.contains("pigeons") || !f.contains("claimBytes")) {
        printf("FAIL host: frame: %s\n", f.dump().substr(0, 200).c_str());
        fails++;
    }
    if (json::parse(h->frame("nope", "{}")).value("ok", true)) {
        printf("FAIL host: unknown game answered\n");
        fails++;
    }
    h->abandon(id);
    auto local=json::parse(h->newGame(R"({"practice":true,"setup":{"teamSize":2,"turnSeconds":15,"crates":false,"wind":false,"env":1}})"));
    if(!local.value("ok",false) || local.value("claimable",true)) ++fails;
    else {
        auto view=json::parse(h->frame(local["gameId"].get<std::string>(),"{}"));
        if(view["pigeons"].size()!=4 || view.contains("crate") || view["stats"]["wind"]!=0 ||
           view["stats"]["turnSec"]!=15 || view["stats"]["env"]!=1) ++fails;
        h->abandon(local["gameId"].get<std::string>());
    }
    for(const char* bad:{R"({"setup":{"teamSize":1}})",R"({"practice":true,"setup":{"goalChunks":1}})",R"({"practice":true,"setup":{"teamSize":7}})"})
        if(json::parse(h->newGame(bad)).value("ok",false)) ++fails;
    printf("host: %s\n", fails ? "FAILED" : "ok");
    return fails;
}

int main(int argc, char** argv) {
    gk::test::Options o;
    o.bot = coo_d_etat::bot;
    o.botEvery = kBotEvery;
    o.digestTicks = 45;
    o.games = argc > 1 ? atoi(argv[1]) : 6;
    o.show = argc > 2 && !strcmp(argv[2], "--show");
    if (const char* v = getenv("WRITE_VECTORS")) o.vectorsOut = v;
    const gk::Spec sp = spec();
    gk::test::Options defaults = o;
    defaults.digestTicks = 90;
    gk::test::report(sp, defaults, std::max(2, o.games / 3), "default rules");
    o.params = {{"goalChunks", 12}, {"minTicks", 600}};
    int fails = gk::test::run(sp, o);
    fails += smokeHost();
    fails += smokeDuel();
    fails += smokeDuel(true);
    return fails ? 1 : 0;
}
