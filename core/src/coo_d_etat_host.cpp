#include "coo_d_etat_host.h"
#include "coo_d_etat.h"
#include "duel.h"
#include "tempo.h"
#include <atomic>
#include <thread>

using nlohmann::json;

namespace coo_d_etat {

static bool applySetup(json& p,const json& setup){
    if(!setup.is_object()) return false;
    for(auto it=setup.begin();it!=setup.end();++it){
        const auto& k=it.key();
        const auto& v=it.value();
        if(k=="teamSize"){
            if(!v.is_number_integer() || v<1 || v>6) return false;
            p["playerPigeons"]=p["enemyPigeons"]=v;
        } else if(k=="weather" || k=="env" || k=="turnSeconds"){
            if(!v.is_number_integer() || v< -1 || v>60) return false;
            if(k=="weather" && (v<0 || v>1))return false;
            p[k]=v;
        } else if(k=="wind" || k=="crates"){
            if(!v.is_boolean()) return false;
            p[k]=v;
        } else return false;
    }
    Params validated;
    std::string why;
    return Params::fromJson(p,validated,why);
}

// Keep custom practice sessions separate from the host that owns claims and scores.
static void attachLevel(gk::Host* h);
static void attachViewer(gk::HostConfig& c);
static json levelData(const CooDEtatGame& g){
    json hm = json::array();
    for (uint16_t y : g.initialHeightmap()) hm.push_back(y);
    return json{
        {"w", kW}, {"h", kH}, {"waterY", kWaterY},
        {"edgeMargin", kEdgeMargin}, {"env", static_cast<int>(g.env())},
        {"heightmap", hm},{"districts",g.districts()},{"blocks",g.blocks()}
    };
}

// The old match goes on a thread of its own: gk::mp waits for its Store query, which can take a minute.
void MatchHost::setDuel(std::shared_ptr<Duel> next) {
    if(auto old=std::atomic_exchange(&duel_,std::move(next)))
        std::thread([old=std::move(old),busy=duel::Busy()]() mutable { old.reset(); }).detach();
}

MatchHost::~MatchHost() {
    setDuel({});
    duel::Busy::wait(50);   // idle ones are gone in one; the others finish by themselves
}

std::string MatchHost::snapshot() {
    auto out=json::parse(gk::Host::snapshot());
    const auto now=std::atomic_load(&duel_);
    out["rejoin"]=now && !now->canRematch()?"":duel::unfinished(dataDir_?dataDir_():std::string());
    return out.dump();
}

std::string MatchHost::newGame(const std::string& options) {
    const auto opts=json::parse(options,nullptr,false);
#ifdef COO_SOLO
    if(opts.contains("duel"))return R"({"ok":false,"error":"Single-player build"})";
#endif
    if(opts.contains("duel")){
        if(!opts.is_object() || !opts.contains("practice") || opts["practice"]!=true ||
           (opts["duel"]!="local" && opts["duel"]!="host" && opts["duel"]!="join" && opts["duel"]!="rematch") ||
           (opts.contains("invite") && !opts["invite"].is_string()))
            return R"({"ok":false,"error":"Invalid multiplayer request"})";
        auto raw=Params().toJson();
        Params settings; std::string why;
        if((opts.contains("setup") && !applySetup(raw,opts["setup"])) || !Params::fromJson(raw,settings,why))
            return R"({"ok":false,"error":"Invalid multiplayer settings"})";
        auto mode=opts["duel"].get<std::string>(), invite=opts.value("invite","");
        std::shared_ptr<Duel> before;
        if(mode=="rematch"){
            before=std::atomic_load(&duel_);
            invite=before && before->canRematch()?before->offered():"";
            if(!before || !before->canRematch() || (!before->hosting() && invite.empty()))
                return R"({"ok":false,"error":"The other player hasn't answered"})";
            mode=before->hosting()?"host":"join";
            settings=before->params();
        }
        auto next=std::make_shared<Duel>();
        if(!sent_) sent_=std::make_shared<duel::Sent>();
        next->sent=sent_;
        next->again=!!before;
        auto result=next->start(mode,invite,settings,mpNet_,dataDir_?dataDir_():std::string(),mpOutcome_);
        if(result.value("ok",false)){
            if(before && before->hosting()) before->offer(next->invite);
            std::atomic_store(&practice_,std::shared_ptr<gk::Host>{});
            setDuel(next);
        }
        return result.dump();
    }
    setDuel({});
    if(opts.contains("setup")){
        auto local=practiceConfig_;
        local.defaultParams=params();
        if(!opts.contains("practice") || opts["practice"]!=true || (opts.contains("scored") && opts["scored"]!=false) ||
           !applySetup(local.defaultParams,opts["setup"]))
            return R"({"ok":false,"error":"Invalid practice settings"})";
        local.envPrefix="COO_LOCAL_PRACTICE";
        attachViewer(local);
        auto next=std::make_shared<gk::Host>(std::move(local));
        attachLevel(next.get());
        auto result=next->newGame(R"({"practice":true})");
        std::atomic_store(&practice_,next);
        return result;
    }
    std::atomic_store(&practice_,std::shared_ptr<gk::Host>{});
    return gk::Host::newGame(options);
}

std::string MatchHost::call(const std::string& method,const std::vector<std::string>& args) {
    if(method=="newGame") return newGame(args.empty()?"{}":args[0]);
    if(method=="snapshot") return snapshot();
    auto duel=std::atomic_load(&duel_);
    if(duel && !args.empty() && args[0]==duel->id){
        if(method=="level"){
            auto out=levelData(duel->game());out["ok"]=true;return out.dump();
        }
        if(method=="frame"){
            auto raw=json::parse(args.size()>1?args[1]:"{}",nullptr,false);
            auto on=[&](const char* k){return raw.is_object() && raw.contains(k) && raw[k].is_boolean() && raw[k].get<bool>();};
            return duel->frame(std::max(0,practiceConfig_.input(raw)),on("done"),on("fast"),practiceConfig_).dump();
        }
        if(method=="abandon"){
            duel->leave();
            if(!duel->canRematch()) setDuel({});
            return R"({"ok":true})";
        }
        if(method=="rematch") return duel->rematch(args.size()>1 && args[1]=="ask").dump();
    }
    auto local=std::atomic_load(&practice_);
    if(local && (method=="frame" || method=="level" || method=="abandon" || method=="record" || method=="checkRecord"))
        return local->call(method,args);
    return gk::Host::call(method,args);
}

// The viewer's side of a match: its keys as the rules' input, and how fast a match against the computer
// is played back. One per host, as the session's own loop asks for the pace.
static void attachViewer(gk::HostConfig& c) {
    struct Viewer { std::atomic<bool> fast{false}, done{false}, hold{false}; int skipped=-1; Tempo tempo; };
    auto viewer=std::make_shared<Viewer>();
    c.pace=[viewer](const gk::Game& gg,int input){
        const auto& g=static_cast<const CooDEtatGame&>(gg);
        if(viewer->hold) return 0.0;
        if(g.tick()==0){ viewer->tempo=Tempo(); viewer->skipped=-1; }
        const bool watching=g.activeTeam()!=0;
        if(viewer->done && !watching && Tempo::mayFinish(g)) viewer->skipped=g.turnsPlayed();
        if(viewer->skipped==g.turnsPlayed() && Tempo::acting(g)) return double(Tempo::kDone);
        return double(viewer->tempo.ticks(g,input,watching,viewer->fast));
    };
    c.input = [viewer](const json& in) {
        if (!in.is_object() || in.empty()) return -1;
        auto on = [&](const char* k) { return in.contains(k) && in[k].is_boolean() && in[k].get<bool>(); };
        viewer->fast=on("fast");
        viewer->done=on("done");
        viewer->hold=on("hold");
        if(on("done")) return 0;
        if(in.contains("slot") && in["slot"].is_number_integer()){
            auto slot=in["slot"].get<int64_t>();
            if(slot>=0 && slot<static_cast<int>(Weapon::Count)) return kDropBase+2*kW+int(slot);
        }
        if (in.contains("dropX") && in["dropX"].is_number_integer()) {
            auto x=in["dropX"].get<int64_t>();
            if (x>=0 && x<kW) return dropInput(int(x),on("reverse"));
        }
        if (in.contains("aim") && in["aim"].is_number_integer()) {
            auto deg=in["aim"].get<int64_t>();
            if (deg>=kAimLow && deg<=kAimHigh) return aimInput(int(deg));
        }
        return (on("left") ? kInLeft : 0) | (on("right") ? kInRight : 0)
             | (on("aimUp") ? kInAimUp : 0) | (on("aimDown") ? kInAimDown : 0)
             | (on("jump") ? kInJump : 0) | (on("fire") ? kInFire : 0)
             | (on("nextWep") ? kInNextWep : 0) | (on("action") ? kInAction : 0);
    };
}

std::unique_ptr<MatchHost> makeHost(
    std::function<std::string()> dataDir,
    std::function<std::unique_ptr<gk::ScoreTransport>()> transport,
    std::function<std::unique_ptr<gk::Claimer>()> claimer,
    std::function<std::unique_ptr<gk::mp::Net>()> mpNet,
    std::function<std::string(const std::string&)> mpOutcome) {

    gk::HostConfig c;
    c.claimer = std::move(claimer);
    c.dataDir = std::move(dataDir);
    c.scoreTransport = std::move(transport);
    c.spec = spec();
    c.envPrefix = "COO_D_ETAT";
    c.defaultParams = Params().toJson();

    attachViewer(c);

    c.picture = [](const gk::Game& gg, json& out) {
        const auto& g = static_cast<const CooDEtatGame&>(gg);
        json pgs = json::array();
        int p0Alive = 0, p1Alive = 0, p0Hp = 0, p1Hp = 0;
        for (const auto& p : g.pigeons()) {
            const int x=p.x/kFp, y=p.y/kFp;
            auto surface=[&](int col){
                for(int dy=-6;dy<=7;++dy)
                    if(g.solid(col,y+dy) && !g.solid(col,y+dy-1)) return dy;
                return 8;
            };
            int slope=p.grounded ? surface(x+4)-surface(x-4) : 0;
            pgs.push_back({
                {"x", p.x / kFp}, {"y", p.y / kFp}, {"hp", p.hp}, {"team", p.team},
                {"facing", p.facing}, {"aim", p.aimDeg}, {"alive", p.alive},
                {"sheltered",g.params().weather==2 && g.sheltered(p)},{"grounded", p.grounded}, {"knocked", p.knocked}, {"spinDeg", p.spinDeg}, {"flaps", p.flapsLeft}, {"inRocket", p.inRocket},
                {"tumble",p.tumble},{"slope",slope},{"burst",p.burst},{"submerged",p.submerged}, {"landedAt",p.landedAt}, {"landingAngle",p.landingAngle},
                {"anim", static_cast<int>(p.anim)}, {"animTick", p.animTicks}
            });
            if (p.alive) {
                if (p.team == 0) { ++p0Alive; p0Hp += p.hp; } else { ++p1Alive; p1Hp += p.hp; }
            }
        }
        out["pigeons"] = std::move(pgs);

        json prjs = json::array();
        for (const auto& pr : g.projectiles()) {
            if (!pr.active) continue;
            prjs.push_back({
                {"x", pr.x / kFp}, {"y", pr.y / kFp}, {"vx", pr.vx}, {"vy", pr.vy},
                {"wep", static_cast<int>(pr.weapon)}, {"team", pr.team},
                {"fuse", (pr.fuse + kTickHz - 1) / kTickHz}, {"bomblet", pr.isBomblet},
                {"age", pr.age},{"impactIn",g.forecastImpact(pr)}
            });
        }
        out["projectiles"] = std::move(prjs);

        json mns = json::array();
        for (const auto& m : g.mines()) {
            if (!m.active) continue;
            mns.push_back({{"x", m.x / kFp}, {"y", m.y / kFp}, {"armed", m.armTicks <= 0},
                           {"triggered", m.triggered}, {"fuse", m.fuse}});
        }
        out["mines"] = std::move(mns);
        const auto& box=g.supply();
        if(box.collectedAt>=0 && g.tick()-box.collectedAt<50)
            out["pickup"]={{"reward",box.reward},{"bird",box.recipient},{"age",g.tick()-box.collectedAt}};
        if(box.active) out["crate"]={{"x",box.x},{"y",box.y},{"landed",box.landed}};

        json ads = json::array();
        for (const auto& ad : g.airdrops()) {
            if (!ad.active) continue;
            ads.push_back({{"x", ad.x / kFp}, {"y", ad.y / kFp}, {"dir", ad.vx > 0 ? 1 : -1},
                           {"team", ad.team}, {"target", ad.dropXs[2]}, {"loaded", ad.loaded()}});
        }
        out["airdrops"] = std::move(ads);

        json bs = json::array();
        for (const auto& b : g.blasts()) {
            bs.push_back({b.x, b.y, b.r, b.ttl, b.maxTtl, static_cast<int>(b.kind),b.white,b.clusterShell});
        }
        out["blasts"] = std::move(bs);

        json cs = json::array();
        for (const auto& cr : g.craters()) cs.push_back({cr.x, cr.y, cr.r,cr.white});
        out["craters"] = std::move(cs);

        int t = g.activeTeam();
        out["stats"] = {
            {"chunks", g.chunks()}, {"queued", static_cast<int64_t>(g.queue().size())},
            {"goal", g.params().goalChunks}, {"phase", static_cast<int>(g.phase())},
            {"env", static_cast<int>(g.env())},
            {"weather",g.params().weather},{"strikeX",g.strikeX()},{"strikeY",g.strikeY()},
            {"waterY",g.waterY()},{"edge",g.edge()},{"suddenTick",kSuddenTick},
            {"activeTeam", t}, {"activePigeon", g.activePigeonIdx()},
            {"wind", g.wind()}, {"turnSec", (g.turnTicks() + kTickHz - 1) / kTickHz},
            {"aimHeight",kAimHeight},{"hookX",g.hookX()}, {"hookY",g.hookY()}, {"pecking",g.pecking()},
            {"charge", g.charge()}, {"charging", g.charging()},
            {"weapon", static_cast<int>(g.activeWeapon())},
            {"fuseSec", g.grenadeFuseSec()},
            {"clusterAmmo", g.weaponAmmo(t, Weapon::Cluster)},
            {"fowlitzerAmmo",g.weaponAmmo(t,Weapon::Fowlitzer)},{"planted",g.planted()},
            {"secondShot",g.secondShot()},{"peckLeft",g.peckLeft()},
            {"mineAmmo", g.weaponAmmo(t, Weapon::Mine)},
            {"airdropAmmo", g.weaponAmmo(t, Weapon::Airdrop)},
            {"waterHits",g.waterHits()},{"slapHit",g.slapHit()},{"fireCount",g.fireCount()},{"firedWeapon",g.firedWeapon()},{"shotgunShots",g.shotgunShots()}, {"kamikazeAmmo", g.weaponAmmo(t, Weapon::Kamikaze)},
            {"shotsLeft", g.shotsLeft()}, {"turns", g.turnsPlayed()},
            {"p0Alive", p0Alive}, {"p1Alive", p1Alive}, {"p0Hp", p0Hp}, {"p1Hp", p1Hp}
        };
        if (g.params().pvp) {   // for planning ahead while the other flock plays
            auto left = [&](Weapon w) { return g.weaponAmmo(1 - t, w); };
            out["next"] = {{"bird", g.nextPigeonIdx(1 - t)},
                           {"ammo", {{"clusterAmmo", left(Weapon::Cluster)}, {"mineAmmo", left(Weapon::Mine)}, {"airdropAmmo", left(Weapon::Airdrop)},
                                     {"kamikazeAmmo", left(Weapon::Kamikaze)}, {"fowlitzerAmmo", left(Weapon::Fowlitzer)}}}};
        }
    };

    // The view asks once per drawn frame. A tick it has already seen needs no new picture.
    c.pictureView = [picture = c.picture](const gk::Game& gg, const json& in, json& out) {
        const auto& g = static_cast<const CooDEtatGame&>(gg);
        if (in.is_object() && in.contains("seen") && in["seen"].is_number_integer() && in["seen"].get<int64_t>() == g.tick() &&
            !g.over() && g.phase() != Phase::VictoryDigest) { out["same"] = true; return; }
        picture(g, out);
    };

    auto host = std::make_unique<MatchHost>(c, std::move(mpNet), std::move(mpOutcome));
    attachLevel(host.get());
    return host;
}

static void attachLevel(gk::Host* h) {
    h->on("level", [h](const std::vector<std::string>& a) {
        return h->withGame(a.empty() ? "" : a[0], [](const gk::Game& gg) {
            const auto& g = static_cast<const CooDEtatGame&>(gg);
            return levelData(g);
        });
    });
}

} // namespace coo_d_etat
