#include "coo_d_etat.h"
#include "coo_d_etat_host.h"
#include "testkit.h"
#include "bot.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <mutex>
#include <random>
#include <thread>
#include "mp.h"
#include "duel.h"

using namespace coo_d_etat;
using nlohmann::json;

// A gk::mp loopback shared by two hosts on threads. unreliable: deliveries are shuffled and some
// arrive twice (lost messages are gk::mp's own tests).
struct Network {
    std::shared_ptr<gk::mp::LoopbackHub> hub=std::make_shared<gk::mp::LoopbackHub>();
    std::shared_ptr<std::mutex> lock=std::make_shared<std::mutex>();
    std::atomic<bool> stop{false};
    std::thread pump;
    bool unreliable=false;
    struct Locked : gk::mp::Net {
        std::unique_ptr<gk::mp::Net> in;
        std::shared_ptr<std::mutex> m;
        void subscribe(const std::string& t, OnMessage on) override { std::lock_guard<std::mutex> l(*m); in->subscribe(t, on); }
        bool send(const std::string& t, const std::string& b, std::string& why) override { std::lock_guard<std::mutex> l(*m); return in->send(t, b, why); }
        int historyPage(const std::string& t, int64_t s, int64_t u, const OnStored& on, bool& more) override {
            std::lock_guard<std::mutex> l(*m);
            return in->historyPage(t, s, u, on, more);
        }
    };
    explicit Network(bool shaky):unreliable(shaky){
        pump=std::thread([this]{
            std::mt19937 rng(5);
            while(!stop){
                {
                    std::lock_guard<std::mutex> l(*lock);
                    if(unreliable && hub->queue.size()>1){
                        std::vector<size_t> order(hub->queue.size());
                        for(size_t i=0;i<order.size();i++)order[i]=i;
                        std::shuffle(order.begin(),order.end(),rng);
                        auto q=hub->queue; auto f=hub->queueFrom;
                        for(size_t i=0;i<order.size();i++){hub->queue[i]=q[order[i]];hub->queueFrom[i]=f[order[i]];}
                        if(rng()%3==0){hub->queue.push_back(hub->queue[0]);hub->queueFrom.push_back(hub->queueFrom[0]);}
                    }
                    hub->deliver();
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(unreliable?40:5));
            }
        });
    }
    ~Network(){stop=true;pump.join();}
    std::function<std::unique_ptr<gk::mp::Net>()> factory(){
        return [this]{auto n=std::make_unique<Locked>();n->in=gk::mp::loopback(hub);n->m=lock;return std::unique_ptr<gk::mp::Net>(std::move(n));};
    }
};

static int smokeDuel(bool unreliable=false){
    Network net(unreliable);
    auto host=makeHost({},{},{},net.factory()), rival=makeHost({},{},{},net.factory());
    if(json::parse(host->newGame(R"({"practice":true,"setup":{"weather":2}})")).value("ok",true))return 1;
    auto room=json::parse(host->newGame(R"({"practice":true,"duel":"host","setup":{"teamSize":2,"weather":1,"env":1}})"));
    if(!room.value("ok",false) || room.value("claimable",true) || room["invite"].get<std::string>().size()!=duel::kInviteHex)return 1;
    auto id=room["gameId"].get<std::string>();
    if(json::parse(rival->newGame(json{{"practice",true},{"duel","join"},{"invite",room["invite"].get<std::string>().substr(0,42)}}.dump())).value("ok",true))return 1;
    auto guest=json::parse(rival->newGame(json{{"practice",true},{"duel","join"},{"invite",room["invite"]}}.dump()));
    if(guest["gameId"]!=id || guest["params"]!=room["params"] || guest["side"]!=1)return 1;
    auto until=std::chrono::steady_clock::now()+std::chrono::seconds(30);
    json a,b;
    auto sent=[&]{std::lock_guard<std::mutex> l(*net.lock);return net.hub->sent.size();};
    for(int i=0;i<6000 && std::chrono::steady_clock::now()<until;++i){
        auto move=[](const json& f){
            if(f.empty() || !f["waiting"].get<std::string>().empty())return std::string("{}");
            return f["stats"]["weapon"]!=9 ? std::string(R"({"slot":9})") : std::string(R"({"fire":true})");
        };
        a=json::parse(host->frame(id,move(a)));
        b=json::parse(rival->frame(id,move(b)));
        if(a["closed"]==true || b["closed"]==true){printf("Duel closed: %s / %s\n",a["waiting"].dump().c_str(),b["waiting"].dump().c_str());return 1;}
        if(a["stats"]["turns"]>=4 && b["stats"]["turns"]>=4 && a["waiting"]=="" && b["waiting"]=="" && a["stats"]["turns"]==b["stats"]["turns"]){
            if(a["pigeons"].size()!=4 || b["pigeons"].size()!=4 || a["stats"]["weather"]!=1)return 1;
            const size_t messages=sent();
            if(!unreliable){
                rival->abandon(id);
                json last;
                for(int k=0;k<200;k++){last=json::parse(host->frame(id,"{}"));if(last.value("over",false))break;std::this_thread::sleep_for(std::chrono::milliseconds(10));}
                if(!last.value("over",false) || last.value("closed",true) || !last.value("won",false) || last["why"]!="rival left")return 1;
                printf("Leaving ends the match: the other player wins\n");
            }
            printf("Two linked flocks played %d turns on gk::mp loopback%s, %zu messages in all (open, join, roster, turns)\n",
                   a["stats"]["turns"].get<int>(),unreliable?" with shuffled and duplicated deliveries":"",messages);
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    printf("Duel stalled %s %s / %s %s turns %s %s active %s %s over %s %s msgs %zu\n",a["tick"].dump().c_str(),b["tick"].dump().c_str(),a["waiting"].dump().c_str(),b["waiting"].dump().c_str(),a["stats"]["turns"].dump().c_str(),b["stats"]["turns"].dump().c_str(),a["stats"]["activeTeam"].dump().c_str(),b["stats"]["activeTeam"].dump().c_str(),a["over"].dump().c_str(),b["over"].dump().c_str(),sent());
    return 1;
}


// gk::mp rules: a whole bot match through Rules; a part that runs past its turn, an empty or oversized
// part and an unknown input are refused.
static int rulesDuel(){
    int fails=0;
    Params p; p.pvp=true; p.playerPigeons=p.enemyPigeons=2;
    const std::string room(64,'a');
    std::string why;
    auto made=duel::mpSpec().make(p.toJson(),2,room,why);
    auto& r=*static_cast<duel::Rules*>(made.get());
    CooDEtatGame ref(room,p);
    int turns=0;
    while(!r.over() && turns<200){
        auto d=r.due();
        std::vector<int> keys;
        CooDEtatGame probe=r.g;
        const int t=probe.turnsPlayed();
        while(!duel::finished(probe) && probe.turnsPlayed()==t){int k=std::max(0,bot(probe));keys.push_back(k);probe.step(k,{});}
        auto body=duel::encode(keys);
        if(body.dump().size()>duel::kPartBytes)printf("  a bot turn needs %zu bytes\n",body.dump().size());
        if(!keys.empty()){
            auto extra=keys; extra.push_back(0);
            if(!duel::finished(probe) && r.check(d[0],duel::encode(extra)).empty()){printf("FAIL a part past its turn was accepted\n");fails++;}
        }
        if(!r.check(d[0],body).empty()){printf("FAIL a bot turn refused: %s\n",r.check(d[0],body).c_str());fails++;break;}
        r.resolve(d,{body},{false});
        for(int k:keys)ref.step(k,{});
        turns++;
    }
    if(!r.over() || r.g.stateHash32()!=ref.stateHash32() || r.winners().size()!=1){printf("FAIL rules: over %d winners %zu\n",r.over(),r.winners().size());fails++;}
    gk::mp::Due d0{0,"turn"};
    for(auto bad:{json{{"k",json::array()}},json{{"k",{{0,5000}}}},json{{"k",{duel::inputLimit()}}},json{{"k",{{1,0}}}},json{{"x",1}}})
        if(r.check(d0,bad).empty()){printf("FAIL accepted %s\n",bad.dump().c_str());fails++;}
    std::vector<int> back; std::vector<int> keys={0,0,0,5,5,7,0};
    if(!duel::decode(duel::encode(keys),back,why) || back!=keys){printf("FAIL run-length round trip\n");fails++;}
    printf("rules: a bot match over gk::mp rules, %d turns: %s\n",turns,fails?"FAILED":"ok");
    return fails;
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

// The viewer's keys against the computer: they end or speed up what is the viewer's own to end, nothing else.
static int viewerKeys(){
    using Clock=std::chrono::steady_clock;
    auto host=makeHost({},{},{},{});
    auto made=json::parse(host->newGame(R"({"practice":true,"setup":{"teamSize":2,"weather":0,"env":1}})"));
    if(!made.value("ok",false)){printf("FAIL keys: %s\n",made.dump().c_str());return 1;}
    const std::string id=made["gameId"];
    int fails=0;
    auto ask=[&](json in){return json::parse(host->frame(id,in.dump()));};
    auto expect=[&](bool ok,const char* what){if(!ok){printf("FAIL keys: %s\n",what);fails++;}};
    auto pause=[](int ms){std::this_thread::sleep_for(std::chrono::milliseconds(ms));};
    ask({{"hold",true}});pause(20);
    const int64_t held=ask({{"hold",true}})["tick"];
    pause(200);
    expect(ask({{"hold",true}})["tick"]==held,"the match went on while held");
    expect(ask({{"hold",true},{"seen",held}}).value("same",false),"a seen tick was sent again");
    expect(ask({{"hold",true},{"seen",held-1}}).contains("pigeons") && ask({{"hold",true},{"seen","x"}}).contains("pigeons"),"no picture for a stale or senseless tick");
    // Both keys held down for two rounds: the own turns run off, the computer still takes its shots.
    json f=ask(json::object());
    auto since=Clock::now();
    int64_t from=f["tick"],own=0,theirs=0;
    int turn=f["stats"]["turns"];
    const auto limit=Clock::now()+std::chrono::seconds(40);
    while(turn<5 && !f.value("over",false) && Clock::now()<limit){
        pause(8);
        const int team=f["stats"]["activeTeam"];
        f=ask({{"done",true},{"fast",true},{"fire",true},{"left",true}});
        if(!f.contains("stats")) break;
        if(f["stats"]["turns"]==turn) continue;
        const double ms=std::chrono::duration<double,std::milli>(Clock::now()-since).count();
        const double rate=double(f["tick"].get<int64_t>()-from)*1000/30/std::max(1.,ms);
        if(team==0) own+=f["tick"].get<int64_t>()-from; else theirs+=f["tick"].get<int64_t>()-from;
        expect(team==0 || rate<Tempo::kFast*1.3,"the computer's turn was skipped");
        turn=f["stats"]["turns"];from=f["tick"];since=Clock::now();
    }
    expect(turn>=5 || f.value("over",false),"two rounds did not end");
    // Played again from its record: the same picture, no key of the viewer's in it, and the computer fired twice before its clock ran out.
    const auto kept=json::parse(host->call("record",{id}));
    gk::Record rec;std::string why;
    int shots=0;Phase last=Phase::Turn;bool pressed=false;
    if(!gk::Record::fromJson(spec(),kept.value("record",json()),rec,why)){printf("FAIL keys: %s\n",why.c_str());return 1;}
    for(auto& change:rec.inputs) pressed|=change.first>held && change.second>0;
    gk::replay(spec(),kept["seed"],kept["params"],rec,true,nullptr,[&](const gk::Game& gg){
        auto& g=static_cast<const CooDEtatGame&>(gg);
        if(g.activeTeam()==1 && g.turnsPlayed()<5 && last==Phase::Turn && g.phase()!=Phase::Turn && g.turnTicks()>0) shots++;
        last=g.phase();
    });
    expect(!pressed,"a finished turn still took keys");
    expect(shots==2 || f.value("over",false),"the computer lost its shot");
    expect(own>=2*599 || f.value("over",false),"an ended turn left out ticks");
    host->call("abandon",{id});
    printf("keys: own turns %lld ticks, the computer's %lld: %s\n",(long long)own,(long long)theirs,fails?"FAILED":"ok");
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
    fails += viewerKeys();
    fails += rulesDuel();
    fails += smokeDuel();
    fails += smokeDuel(true);
    return fails ? 1 : 0;
}
