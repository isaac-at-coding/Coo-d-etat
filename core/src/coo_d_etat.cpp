#include "coo_d_etat.h"
#include <algorithm>

namespace coo_d_etat {
namespace {

constexpr int kGravity = 26;

constexpr int kMaxCharge = 100;
// Accumulate fractional wind without rounding away low wind levels.
constexpr int rocketDrift(int wind, int age) {
    return (13*wind*age)/10 - (13*wind*(age-1))/10;
}
static_assert(rocketDrift(1,4)==2 && rocketDrift(-1,4)==-2);
constexpr int rocketSpeed(int power) {
    return 460 + power * 13 + std::max(0,power-65)*18;
}

constexpr int16_t kSinQ[91] = {
      0,   4,   9,  13,  18,  22,  27,  31,  36,  40,  44,  49,  53,
     58,  62,  66,  71,  75,  79,  83,  88,  92,  96, 100, 104, 108,
    112, 116, 120, 124, 128, 132, 136, 139, 143, 147, 150, 154, 158,
    161, 165, 168, 171, 175, 178, 181, 184, 187, 190, 193, 196, 199,
    202, 204, 207, 210, 212, 215, 217, 219, 222, 224, 226, 228, 230,
    232, 234, 236, 237, 239, 241, 242, 243, 245, 246, 247, 248, 249,
    250, 251, 252, 253, 254, 254, 255, 255, 255, 256, 256, 256, 256,
};

int32_t sinDeg(int deg) {
    deg %= 360;
    if (deg < 0) deg += 360;
    if (deg <= 90)  return kSinQ[deg];
    if (deg <= 180) return kSinQ[180 - deg];
    if (deg <= 270) return -kSinQ[deg - 180];
    return -kSinQ[360 - deg];
}

int32_t cosDeg(int deg) { return sinDeg(deg + 90); }

int32_t isqrt32(int64_t v) {
    if (v <= 0) return 0;
    int64_t x = v;
    int64_t y = (x + 1) >> 1;
    while (y < x) { x = y; y = (x + v / x) >> 1; }
    return static_cast<int32_t>(x);
}

uint32_t fnvMix(uint32_t h, uint32_t v) { h ^= v; h *= 16777619u; return h; }

int blastDurationTicks(BlastKind k) {
    switch (k) {
        case BlastKind::Poozooka:       return 23; // ~760 ms at 30Hz
        case BlastKind::Grenade:         return 21; // ~690 ms
        case BlastKind::Cluster:         return 18; // ~600 ms
        case BlastKind::ClusterFragment: return 14; // ~460 ms
        case BlastKind::Kamikaze:    return 25; // ~840 ms
    }
    return 20;
}

} // namespace

nlohmann::json Params::toJson() const {
    return {
        {"playerPigeons", playerPigeons}, {"enemyPigeons", enemyPigeons},
        {"goalChunks", goalChunks},       {"minTicks", minTicks},
        {"maxTicks", maxTicks},           {"pvp", pvp},
        {"weather",weather}, {"env", env}, {"turnSeconds",turnSeconds}, {"wind",wind}, {"crates",crates}
    };
}

bool Params::fromJson(const nlohmann::json& j, Params& out, std::string& why) {
    out = Params{};
    if (j.is_null() || j.empty()) return true;
    if (!j.is_object()) { why = "params must be object"; return false; }

    if(j.contains("weather")){
        const auto& w=j["weather"];
        if(!w.is_number_integer() || w<0 || w>2){why="invalid weather";return false;}
        out.weather=w.get<int>();
    }
    if (j.contains("turnSeconds")) {
        const auto& n=j["turnSeconds"];
        if(!n.is_number_integer() || n<10 || n>60){why="invalid turn length";return false;}
        out.turnSeconds=n.get<int>();
    }
    for(const auto key:{"wind","crates"}) if(j.contains(key) && !j[key].is_boolean()){
        why="invalid match toggle"; return false;
    }
    out.wind=j.value("wind",true);
    out.crates=j.value("crates",true);
    if (j.contains("playerPigeons")) out.playerPigeons = j["playerPigeons"].get<int>();
    if (j.contains("enemyPigeons"))  out.enemyPigeons  = j["enemyPigeons"].get<int>();
    if (j.contains("goalChunks"))    out.goalChunks    = j["goalChunks"].get<int64_t>();
    if (j.contains("minTicks"))      out.minTicks      = j["minTicks"].get<int64_t>();
    if (j.contains("maxTicks"))      out.maxTicks      = j["maxTicks"].get<int64_t>();
    if (j.contains("pvp"))           out.pvp           = j["pvp"].get<bool>();
    if (j.contains("env"))           out.env           = j["env"].get<int>();

    if (out.playerPigeons < 1 || out.playerPigeons > 6) { why = "playerPigeons out of range"; return false; }
    if (out.enemyPigeons < 1  || out.enemyPigeons > 6)  { why = "enemyPigeons out of range";  return false; }
    if (out.goalChunks < 1    || out.goalChunks > 100)  { why = "goalChunks out of range";    return false; }
    if (out.minTicks < 0 || out.maxTicks <= out.minTicks) { why = "invalid tick limits"; return false; }
    if (out.env < -1 || out.env > 2) { why = "env out of range"; return false; }
    return true;
}

CooDEtatGame::CooDEtatGame(const std::string& seedHex, const Params& p) : params_(p) {
    rng_.seed(seedHex);
    env_ = (p.env >= 0 && p.env <= 2) ? static_cast<Env>(p.env)
                                      : static_cast<Env>(rng_.below(3));
    wind_ = static_cast<int>(rng_.below(15)) - 7;
    if(!p.wind) wind_=0;
    int32_t totalHp = params_.enemyPigeons * birdHp(params_.enemyPigeons);
    hpPerChunk_ = std::max<int32_t>(1, totalHp / static_cast<int32_t>(params_.goalChunks));
    generateTerrain();
    spawnPigeons();
    for (auto& p : pigeons_) p.hp = static_cast<int16_t>(birdHp(p.team ? params_.enemyPigeons : params_.playerPigeons));
    spawnInitialMines();
    startTurn(0);
}

int CooDEtatGame::weaponAmmo(int team, Weapon w) const {
    int t = team & 1;
    switch (w) {
        case Weapon::Fowlitzer:    return heavyAmmo_[t];
        case Weapon::Cluster:      return clusterAmmo_[t];
        case Weapon::Mine:         return mineAmmo_[t];
        case Weapon::Airdrop:      return airdropAmmo_[t];
        case Weapon::Kamikaze: return kamikazeAmmo_[t];
        default:                   return -1; // unlimited
    }
}

bool CooDEtatGame::solid(int x, int y) const {
    if (x < edge_ || x >= kW-edge_ || y < 0 || y >= kH) return false;
    int idx = y * kW + x;
    return (terrain_[idx >> 5] & (1u << (idx & 31))) != 0;
}

// Integer smoothstep keeps native and WASM terrain identical.
static int blendHeight(int a, int b, int d, int span) {
    const int64_t t = std::clamp(d, 0, span) * 4096 / span;
    const int64_t w = t*t*(12288-2*t) >> 24;
    return a + static_cast<int>((b-a)*w / 4096);
}

void CooDEtatGame::generateIsland() {
    const int left = kEdgeMargin, right = kW - 1 - left;
    const int span = right - left;
    const int peaks = 3 + rng_.below(3);
    const int intervals = 2*peaks;
    const int summit = 1 + 2*rng_.below(peaks);
    const int inlet = 2 + 2*rng_.below(peaks-1);
    const bool split = rng_.below(4)==0;
    const int gap = 22 + rng_.below(24);
    const int step = span / intervals;
    const int phase = rng_.below(360);
    heightmap_.fill(kH);
    int ax=left, ay=kWaterY-5, bay=0;
    for (int i=1; i<=intervals; ++i) {
        const int bx = i==intervals ? right : left + i*span/intervals
            + static_cast<int>(rng_.below(step/2)) - step/4;
        int by;
        if (i==intervals) by=kWaterY-5;
        else if (i==summit) by=125+rng_.below(48);
        else if (i==inlet) { by=323+rng_.below(36); bay=bx; }
        else if (i%2) by=185+rng_.below(77);
        else by=272+rng_.below(56);
        for (int x=ax; x<=bx; ++x) {
            int y=blendHeight(ay,by,x-ax,bx-ax);
            y+=(10*sinDeg(x*4+phase)+4*sinDeg(x*7-phase)+2*sinDeg(x*13+phase))/kFp;
            heightmap_[x]=std::clamp(y,105,kWaterY-3);
        }
        ax=bx; ay=by;
    }
    if (split) {
        for (int x=left;x<=right;++x) {
            const int d=std::abs(x-bay)-gap;
            if (d<0) heightmap_[x]=kH;
            else if (d<36) heightmap_[x]=blendHeight(kWaterY-3,heightmap_[x],d,36);
        }
    }
    // Divide dry land by available frontage, so a sea channel never gets a spawn.
    std::vector<int> dry;
    for (int x=left+20;x<=right-20;++x)
        if (heightmap_[x-18]<kH && heightmap_[x+18]<kH && heightmap_[x]<kWaterY-27)
            dry.push_back(x);
    const int n=params_.playerPigeons+params_.enemyPigeons;
    // The fixed shoreline/peak bounds leave several hundred candidates even
    // with a channel. Keep the fallback safe if the dimensions change later.
    if (static_cast<int>(dry.size()) < n) {
        dry.clear();
        for (int x=left+20; x<=right-20; ++x) {
            heightmap_[x]=std::min<int>(heightmap_[x],kWaterY-48);
            dry.push_back(x);
        }
    }
    const int band=static_cast<int>(dry.size())/n;
    for (int i=0;i<n;++i) {
        const int mid=i*band+band/2;
        int best=0, cost=100000;
        for (int j=mid-band/5;j<=mid+band/5;++j) {
            int x=dry[j];
            const int slope=std::abs(heightmap_[x-8]-heightmap_[x+8]);
            int score=slope*2+std::abs(mid-j)/3+rng_.below(14);
            if (score<cost) { best=x; cost=score; }
        }
        starts_.push_back(best);
        // Blend a short, walkable perch into the bank without introducing a step.
        for (int dx=-16; dx<=16; ++dx)
            heightmap_[best+dx]=blendHeight(heightmap_[best],heightmap_[best+dx],std::abs(dx)-5,11);
    }
}

void CooDEtatGame::generateDistrict() {
    heightmap_.fill(kH);
    waterY_=kH;
    const bool city=env_==Env::City;
    const int span=kW-2*kEdgeMargin;
    const int count=(city?6:4)+rng_.below(3);
    const int tower=2+rng_.below(count-4);
    const int phase=rng_.below(360);
    int left=kEdgeMargin;
    for(int i=0;i<count;++i){
        const int boundary=kEdgeMargin+(i+1)*span/count;
        const int right=i==count-1 ? kW-kEdgeMargin : boundary-(city?21:31)-int(rng_.below(city?16:27));
        const int width=right-left;
        int top=(i%2?145:245)+int(rng_.below(66));
        if(city && i==tower) top=186+rng_.below(38);
        if(city && i==tower+1) top=269+rng_.below(43);
        if(city && i==tower-1) top=218+rng_.below(42);
        if(i==0) top=267+rng_.below(41);
        if(i==1) top=134+rng_.below(24);
        // Join neighbouring roofs in groups, retaining open streets between groups.
        if(city && i>0 && (i+tower)%3!=0){
            const auto& prev=districts_.back();
            top=std::clamp(prev[2]+int(rng_.below(9))-4,130,316);
            blocks_.push_back({prev[1],std::min(top,prev[2])-4,left-prev[1],9,10});
        }
        districts_.push_back({left,right,top});
        const int crest=width/3+rng_.below(width/3);
        const int rise=26+rng_.below(46);
        const int shelf=int(rng_.below(3));
        const int bias=int(rng_.below(45))-22;
        for(int x=left;x<right;++x){
            const int d=x-left;
            int y=top;
            if(!city){
                const int dh=d<crest?blendHeight(rise,0,d,crest):blendHeight(0,rise,d-crest,width-crest);
                y+=dh+(8*sinDeg(5*x+phase)+3*sinDeg(13*x))/kFp;
                y+=bias*(d-crest)/width;
                if(shelf==1 && d<crest) y+=blendHeight(34,0,d-crest/2,17);
                if(shelf==2 && d>crest) y-=blendHeight(0,28,d-crest-12,19);
                y=std::min(378,y-y%6/2);
                const int edge=std::min(d,width-1-d);
                if(edge<7)y+=(7-edge)*(7-edge)/3;
            } else if(d<5 || d>=width-5) y-=4;
            heightmap_[x]=y;
        }
        // Collidable additions share their rectangles with the terrain painter.
        if(city && i==tower){
            const int x=left+width/2, y=std::max(34,top-103);
            blocks_.push_back({x-3,y-34,6,26,7});
            blocks_.push_back({x-7,y,14,top-y,1});
            blocks_.push_back({x-41,y-8,202,8,2});
            blocks_.push_back({x-40,y,23,14,3});
            blocks_.push_back({x+7,y,19,18,4});
        } else if(city && i%2==0){
            blocks_.push_back({left+12,top-17,26,17,5});
        } else if(city && i>1){
            blocks_.push_back({right-32,top-32,20,32,8});

        }
        left=boundary;
    }
    // Reserve perches away from gaps, rooftop equipment and the crane mast.
    std::vector<int> dry;
    for(const auto& part:districts_){
        for(int x=part[0]+12;x<part[1]-12;++x){
            bool safe=true;
            for(const auto& b:blocks_)
                if(x>=b[0]-11 && x<b[0]+b[2]+11 && b[1]+b[3]>heightmap_[x]-27) safe=false;
            if(safe) dry.push_back(x);
        }
    }
    const int n=params_.playerPigeons+params_.enemyPigeons;
    for(int i=0;i<n;++i){
        int x=dry[(2*i+1)*dry.size()/(2*n)];
        starts_.push_back(x);
        if(!city) for(int d=-11;d<=11;d++)
            heightmap_[x+d]=blendHeight(heightmap_[x],heightmap_[x+d],std::abs(d)-5,6);
    }
}

// Fixed geometry per seed. Keep the starting perches and the RNG stream intact.
void CooDEtatGame::addShade(){
    const int width=48;
    for(int band=0;band<6;++band){
        int mid=kEdgeMargin+(2*band+1)*(kW-2*kEdgeMargin)/12;
        for(int attempt=0;attempt<31;++attempt){
            int x=mid-width/2+(attempt%2?1:-1)*((attempt+1)/2)*4;
            int high=kH, low=0;
            for(int u=x;u<x+width;++u){
                high=std::min(high,int(heightmap_[u]));
                low=std::max(low,int(heightmap_[u]));
            }
            if(low>=kWaterY-8 || low-high>46) continue;
            int y=high-46;
            bool clear=true;
            for(const auto& b:blocks_)
                if(x<b[0]+b[2]+5 && b[0]<x+width+5 && y<b[1]+b[3]+15 && b[1]<low) clear=false;
            if(clear){blocks_.push_back({x,y,width,9,9});break;}
        }
    }
}

void CooDEtatGame::generateTerrain() {
    terrain_.fill(0);
    if(env_==Env::Island) generateIsland();
    else generateDistrict();
    if(params_.weather==2) addShade();
    auto fill=[&](int x,int y){
        const int idx=y*kW+x;
        terrain_[idx>>5]|=1u<<(idx&31);
    };
    for(int x=0;x<kW;++x) for(int y=heightmap_[x];y<kH;++y) fill(x,y);
    for(const auto& b:blocks_)
        for(int x=b[0];x<b[0]+b[2];++x)
            for(int y=b[1];y<b[1]+b[3];++y) fill(x,y);
    if(env_==Env::Canyon){
        for(const auto& part:districts_) {
            if(rng_.below(4)==0) continue;
            const int side=rng_.below(2)?1:-1;
            const int lip=side==1?part[0]:part[1]-1;
            const int y=heightmap_[lip]+39+rng_.below(27);
            if(y>382) continue;
            carveCrater(lip+side*9,y,19+rng_.below(14),BlastKind::ClusterFragment);
            blasts_.pop_back();
        }
    }
}

void CooDEtatGame::spawnPigeons() {
    int total = params_.playerPigeons + params_.enemyPigeons;
    auto slots=starts_;
    for (int i = total - 1; i > 0; --i) {
        int j = static_cast<int>(rng_.below(i + 1));
        std::swap(slots[i], slots[j]);
    }
    pigeons_.clear();
    int pLeft = params_.playerPigeons, eLeft = params_.enemyPigeons;
    for (int i = 0; i < total; ++i) {
        uint8_t team = 0;
        if (pLeft > 0 && eLeft > 0) team = (i % 2 == 0) ? 0 : 1;
        else if (eLeft > 0) team = 1;
        if (team == 0) --pLeft; else --eLeft;

        Pigeon p;
        int sx = slots[i];
        int sy = std::min<int>(heightmap_[sx]-1, kWaterY - 8);
        p.x = sx * kFp;
        p.y = sy * kFp;
        p.descentTicks = 0;
        p.team = team;
        p.facing = (sx < kW / 2) ? 1 : -1;
        p.aimDeg = 25;
        p.flapsLeft = 2;
        p.grounded = true;
        pigeons_.push_back(p);
    }
}

void CooDEtatGame::spawnInitialMines() {
    mines_.clear();
    int count = 4;
    int minX = kEdgeMargin + 22;
    int maxX = kW - kEdgeMargin - 22;
    for (int i = 0; i < count; ++i) {
        for (int attempt = 0; attempt < 20; ++attempt) {
            int mx = minX + static_cast<int>(rng_.below(maxX - minX));
            int my = heightmap_[mx];
            if (my >= kWaterY - 10) continue;
            bool tooClose = false;
            for (const auto& p : pigeons_) {
                if (std::abs((p.x / kFp) - mx) < 22) { tooClose = true; break; }
            }
            for (const auto& m : mines_) {
                if (std::abs((m.x / kFp) - mx) < 28) { tooClose = true; break; }
            }
            if (!tooClose) {
                Mine m;
                m.x = mx * kFp;
                m.y = my * kFp;
                m.armTicks = 0;
                m.active = true;
                mines_.push_back(m);
                break;
            }
        }
    }
}

int CooDEtatGame::nextPigeonIdx(int team) const {
    const int n = static_cast<int>(pigeons_.size());
    for (int step = 1; step <= n; ++step) {
        const int idx = (teamCursor_[team] + step) % n;
        if (pigeons_[idx].alive && pigeons_[idx].team == team) return idx;
    }
    return -1;
}

void CooDEtatGame::startTurn(uint8_t team) {
    hookX_=-1; pecking_=false;
    activeTeam_ = team;
    phase_ = Phase::Turn;
    turnTicks_ = params_.turnSeconds*kTickHz;
    planted_=secondShot_=false;
    peckBudget_=kPeckRangeFp;
    peckTicks_=0;
    charging_ = false;
    charge_ = 0;
    weapon_ = Weapon::Poozooka;
    shotsLeft_ = 1;
    aiPlanned_ = false;
    aiWait_ = 6;
    walked_ = turned_ = 0;

    // Gradual wind shift between turns (-3..+3), clamped to [-12, 12]
    if (turnsPlayed_ > 0) {
        int delta = static_cast<int>(rng_.below(7)) - 3;
        wind_ = params_.wind ? std::clamp(wind_ + delta, -10, 10) : 0;
    }

    activePigeon_ = nextPigeonIdx(team);
    if (activePigeon_ >= 0) {
        teamCursor_[team] = activePigeon_;
        pigeons_[activePigeon_].flapsLeft = 2;
    }
    if(params_.crates && turnsPlayed_>=nextSupplyTurn_ && activePigeon_>=0){
        // Replace abandoned supplies instead of blocking every future drop.
        nextSupplyTurn_=turnsPlayed_+2+int(rng_.below(2));
        const int x=pigeons_[activePigeon_].x/kFp;
        const int dir=rng_.below(2)?1:-1;
        const int d=22+int(rng_.below(26));
        // Try the other side and then nearby columns when a drop would miss land.
        for(int i=0;i<2*kW;++i){
            const int offset=(d+i/2)%kW;
            const int col=x+(i%2?-dir:dir)*offset;
            if(col<kEdgeMargin || col>=kW-kEdgeMargin) continue;
            int ground=0;
            while(ground<waterY_ && !solid(col,ground)) ++ground;
            if(ground>=waterY_) continue;
            int roll=rng_.below(100);
            supply_={col,0,roll<40?0:roll<65?1:roll<85?2:3,true,false};
            break;
        }
    }
    ++turnsPlayed_;
}

void CooDEtatGame::advanceTurn() {
    uint8_t nextTeam = (activeTeam_ == 0) ? 1 : 0;
    if (aliveCount(nextTeam) > 0) startTurn(nextTeam);
    else if (aliveCount(activeTeam_) > 0) startTurn(activeTeam_);
}

std::string CooDEtatGame::step(int input, const std::vector<int64_t>& digests) {
    if (over_) return "game already over";
    if (input < -1 || input >= kInputEnd) return "invalid input";

    for (int64_t d : digests) {
        if (queue_.empty() || d != chunks_) return "unexpected digest chunk";
        queue_.erase(queue_.begin());
        ++chunks_;
    }

    int curIn = (input == -1) ? lastInput_ : input;
    int prevIn = prevInput_;
    lastInput_ = curIn;
    prevInput_ = curIn;
    ++tick_;
    pecking_=false;

    for (auto& b : blasts_) if (b.ttl > 0) --b.ttl;
    blasts_.erase(std::remove_if(blasts_.begin(), blasts_.end(), [](const Blast& b) { return b.ttl <= 0; }), blasts_.end());

    stepAirdrops();
    if (phase_ == Phase::VictoryDigest) {
        stepPigeons();
        stepAnimations();
        checkEndConditions();
        return "";
    }

    stepEnvironment();
    if (phase_ == Phase::Turn) {
        if (activePigeon_ >= 0 && pigeons_[activePigeon_].alive) {
            if (activeTeam_ == 0 || params_.pvp) handleControlInput(curIn, prevIn);
            else stepAi();
        }
        if (phase_ == Phase::Turn) {
            --turnTicks_;
            if (turnTicks_ <= 0) {
                if (charging_) fireCurrentWeapon(std::max(15, charge_));
                else { releaseHook(); phase_ = Phase::Settle; settleTicks_ = 15; }
            }
        }
    } else if (phase_ == Phase::Action) {
        stepProjectiles();
        bool anyActive = false;
        for (const auto& pr : projectiles_) if (pr.active) { anyActive = true; break; }
        for (const auto& ad : airdrops_) if (ad.loaded()) { anyActive = true; break; }
        if (!anyActive) {
            if (shotsLeft_ > 0 && activePigeon_ >= 0 && pigeons_[activePigeon_].alive && turnTicks_ > 0) phase_ = Phase::Turn;
            else finishAttack();
        }
    } else if (phase_ == Phase::Retreat) {
        auto& p=pigeons_[activePigeon_];
        if(p.alive && (activeTeam_==0 || params_.pvp) && curIn<256) {
            const int mask=kInLeft|kInRight|kInJump;
            handleControlInput(curIn&mask,prevIn&mask);
        }
        if(!p.alive || --turnTicks_<=0) {
            if(p.anim==Anim::Walk) p.anim=Anim::Idle;
            phase_=Phase::Settle; settleTicks_=1;
        }
    } else if (phase_ == Phase::Settle) {
        stepProjectiles();
        if (allSettled()) {
            // One fixed second of tide per handover. Finish drowning checks
            // before choosing the next living pigeon or starting its clock.
            if (settleTicks_ > 0 && --settleTicks_ == 0 &&
                env_ == Env::Island && tick_ >= kSuddenTick)
                tideTicks_ = kTickHz;
            if (tideTicks_ > 0) {
                waterY_ = std::max(0,waterY_-1);
                --tideTicks_;
            } else if (settleTicks_ == 0) {
                checkEndConditions();
                if (!over_ && phase_ != Phase::VictoryDigest) advanceTurn();
            }
        }
    }

    if(phase_!=Phase::Turn || (hookX_>=0 && !solid(hookX_,hookY_))) releaseHook();
    stepPigeons();
    stepSupply();
    stepMines();
    stepAnimations();
    if (phase_ == Phase::Turn && (activePigeon_ < 0 || !pigeons_[activePigeon_].alive)) {
        charging_ = false; charge_ = 0; phase_ = Phase::Settle; settleTicks_ = 20;
    }
    checkEndConditions();
    return "";
}

// One pixel along the ground. False at a wall and at the end of the world.
bool CooDEtatGame::stride(int& x, int& y, int dir) const {
    const int nx = x + dir;
    if (nx < 0 || nx >= kW) return false;
    int climb = 0;
    while (climb <= 5 && solid(nx, y - climb)) ++climb;
    if (climb > 5) return false;
    x = nx; y -= climb;
    if (climb == 0) {
        int drop = 0;
        while (drop < 4 && !solid(nx, y + drop + 1)) ++drop;
        if (solid(nx, y + drop + 1)) y += drop;
    }
    return true;
}

// No deep drop and no sleeping mine close ahead: a bird that runs can still be stopped in time.
bool CooDEtatGame::clearRun(int x, int y, int dir) const {
    for (const auto& m : mines_)
        if (m.active && !m.triggered && (m.x / kFp - x) * dir > 0 && (m.x / kFp - x) * dir < 13 + kRunLook && std::abs(m.y / kFp - y) < 40) return false;
    for (int i = 0; i < kRunLook && stride(x, y, dir); ++i) {
        int drop = 0;
        while (drop <= 20 && !solid(x, y + 1 + drop)) ++drop;
        if (drop > 20) return false;
        y += drop;
    }
    return true;
}

void CooDEtatGame::finishAttack() {
    charging_=false; charge_=0;
    if(pigeons_[activePigeon_].alive && (activeTeam_==0 || params_.pvp)){
        phase_=Phase::Retreat; turnTicks_=2*kTickHz;
    } else { phase_=Phase::Settle; settleTicks_=8; }
}

void CooDEtatGame::releaseHook() {
    if(hookX_<0) return;
    auto& p=pigeons_[activePigeon_];
    hookX_=-1; p.descentTicks=p.dropFp=0; p.flapped=false; p.launched=!p.grounded; p.swinging=!p.grounded;
}

void CooDEtatGame::useHook(Pigeon& p,int in,int rising) {
    const int px=p.x/kFp, py=p.y/kFp-9;
    if(hookX_>=0 && ((rising&(kInFire|kInJump)) || !solid(hookX_,hookY_))){
        releaseHook(); return;
    }
    if(hookX_<0){
        for(int r=4;r<=240;r++){
            int x=px+p.facing*cosDeg(p.aimDeg)*r/kFp, y=py-sinDeg(p.aimDeg)*r/kFp;
            if(!solid(x,y)) continue;
            if(r<8) return;
            hookX_=x; hookY_=y; ropeLength_=r*kFp; break;
        }
        if(hookX_<0) return;
    }
    // A tension-only spring preserves momentum tangential to the rope.
    int reel= (in&kInAimDown)?2:(in&kInAimUp)?-3:-1;
    ropeLength_=std::clamp(ropeLength_+reel*kFp,8*kFp,240*kFp);
    int dx=hookX_*kFp-p.x, dy=(hookY_+9)*kFp-p.y;
    int len=std::max(1,isqrt32(int64_t(dx)*dx+int64_t(dy)*dy));
    int radial=int((int64_t(dx)*p.vx+int64_t(dy)*p.vy)/len);
    int pull=len>=ropeLength_?std::clamp((len-ropeLength_)/4-radial/2,0,230):0;
    int swing=((in&kInRight)?1:0)-((in&kInLeft)?1:0);
    p.vx=std::clamp(p.vx+pull*dx/len+swing*16,-675,675);
    p.vy=std::clamp(p.vy+pull*dy/len,-780,780);
    p.grounded=false; p.flapped=false; p.launched=false;
}

void CooDEtatGame::peck(Pigeon& p,int in) {
    if(in&kInLeft) p.facing=-1;
    if(in&kInRight) p.facing=1;
    const int dx=p.facing*cosDeg(p.aimDeg),dy=-sinDeg(p.aimDeg);
    int x=p.x/kFp+dx*14/kFp, y=p.y/kFp-10+dy*14/kFp;
    bool earth=false;
    for(int r=0;r<35;r+=2)
        if(solid(p.x/kFp+dx*r/kFp,p.y/kFp-9+dy*r/kFp)){ earth=true; break; }
    if(!earth) return;
    if(peckBudget_<=0) return;
    pecking_=true;
    if(peckTicks_++%5==0){
        carveCrater(x,y,14,BlastKind::ClusterFragment);
        blasts_.pop_back(); // A beak cut has no blast, damage or impulse.
    }
    const int distance=std::min(peckBudget_,(4*kFp+2)/5);
    const int mx=dx*distance/kFp,my=dy*distance/kFp;
    if(!solid((p.x+mx)/kFp,(p.y+my)/kFp) && !solid((p.x+mx)/kFp,(p.y+my)/kFp-7)){
        peckBudget_-=distance;
        p.x+=mx; p.y+=my; p.vx=0; p.vy=0;
    }
}

void CooDEtatGame::handleControlInput(int in, int prevIn) {
    Pigeon& p = pigeons_[activePigeon_];
    if(in>=kAimBase) {
        if(!charging_) p.aimDeg=static_cast<int16_t>(kAimLow+in-kAimBase);
        return;
    }
    if(in>=kDropBase+2*kW) {
        auto w=static_cast<Weapon>(in-kDropBase-2*kW);
        if(!charging_ && !secondShot_ && w!=weapon_ && !(w==Weapon::Mine && planted_) && weaponAmmo(activeTeam_,w)!=0){
            releaseHook(); weapon_=w; shotsLeft_=w==Weapon::Shotgun?2:1;
        }
        return;
    }
    if (in >= kDropBase) {
        if (in != prevIn && weapon_==Weapon::Airdrop && !charging_ && airdropAmmo_[activeTeam_]>0)
            fireCurrentWeapon(100,(in-kDropBase)/2,(in&1)?-1:1);
        return;
    }
    if (prevIn>=kDropBase) prevIn=0;
    int rising = in & (~prevIn);
    int falling = (~in) & prevIn;

    if (!charging_ && !secondShot_ && (rising & kInNextWep)) {
        releaseHook();
        int next = static_cast<int>(weapon_);
        for (int tries = 0; tries < static_cast<int>(Weapon::Count); ++tries) {
            next = (next + 1) % static_cast<int>(Weapon::Count);
            Weapon w = static_cast<Weapon>(next);
            int ammo = weaponAmmo(activeTeam_, w);
            if (ammo != 0 && !(w==Weapon::Mine && planted_)) { weapon_ = w; break; }
        }
        shotsLeft_ = (weapon_ == Weapon::Shotgun) ? 2 : 1;
    }
    if (!charging_ && (rising & kInAction) && !(in & kInJump)) {
        if (weapon_ == Weapon::Grenade || weapon_ == Weapon::Cluster) {
            fuseSec_ = (fuseSec_ >= 5) ? 2 : (fuseSec_ + 1);
        }
    }
    if(phase_==Phase::Turn && weapon_==Weapon::Hook && (hookX_>=0 || (rising&kInFire))){
        useHook(p,in,rising); return;
    }
    // One degree per tap; a key that stays down turns on after a moment, first slowly, then fast.
    const int turn = ((in & kInAimUp) ? 1 : 0) - ((in & kInAimDown) ? 1 : 0);
    turned_ = !turn ? 0 : turned_ * turn > 0 ? turned_ + turn : turn;
    p.aimDeg = static_cast<int16_t>(std::clamp(p.aimDeg + turn * aimStep(std::abs(turned_)), kAimLow, kAimHigh));

    if(phase_==Phase::Turn && weapon_==Weapon::Peck && (in&kInFire)) { peck(p,in); return; }
    int moveDir = ((in & kInRight) ? 1 : 0) - ((in & kInLeft) ? 1 : 0);
    if (!moveDir) walked_ = 0;

    if (!charging_) {
        if (p.grounded) {
            if (moveDir != 0) {
                walked_ = p.facing == moveDir ? walked_ + 1 : 1;
                p.facing = static_cast<int8_t>(moveDir);
                int px = p.x / kFp, py = p.y / kFp;
                const bool run = walked_ > kRunAfter && clearRun(px, py, moveDir);
                if (stride(px, py, moveDir)) {
                    if (p.anim == Anim::Idle) { p.anim = Anim::Walk; p.animTicks = 0; }
                    if (run && solid(px, py + 1) && stride(px, py, moveDir)) ++p.animTicks;
                    p.x = px * kFp; p.y = py * kFp; p.descentTicks = 0;
                }
            } else if (p.anim == Anim::Walk) {
                p.anim = Anim::Idle; p.animTicks = 0;
            }
        } else if (moveDir != 0) {
            // Minimal horizontal air steering during flap flight
            p.facing = static_cast<int8_t>(moveDir);
            const int cap=p.swinging ? 675 : 220;
            p.vx = std::clamp(p.vx + moveDir * 24, -cap, cap);
        }

        // 2-flap jump mechanism (up to 2 flaps per airborne sequence)
        if ((rising & kInJump) && p.flapsLeft > 0) {
            p.grounded = false;
            p.descentTicks=p.dropFp=0; p.flapped=true; p.launched=false;
            --p.flapsLeft;
            p.vy = p.swinging ? std::min(-510,p.vy) : -510;
            if (p.swinging) {
                p.vx=std::clamp(p.vx+moveDir*32,-675,675);
            } else if (moveDir != 0) {
                p.facing = static_cast<int8_t>(moveDir);
                p.vx = moveDir * 68;
            } else {
                p.vx = (p.vx * 65) / 100;
            }
            p.anim = Anim::Flap;
            p.animTicks = 0;
        }
    }

    if(phase_==Phase::Retreat || weapon_==Weapon::Hook || weapon_==Weapon::Peck) return;
    if (weapon_ == Weapon::Shotgun || weapon_ == Weapon::Mine || weapon_==Weapon::WingSlap) {
        if (rising & kInFire) fireCurrentWeapon(100);
    } else {
        if ((in & kInFire) && !charging_) { charging_ = true; charge_ = 10; }
        else if (charging_) {
            if (in & kInFire) {
                charge_ = std::min(kMaxCharge, charge_ + 3);
                if (charge_ >= kMaxCharge) fireCurrentWeapon(kMaxCharge);
            } else if (falling & kInFire) {
                fireCurrentWeapon(charge_);
            }
        }
    }
}

void CooDEtatGame::stepAi() {
    if (aiWait_ > 0) { --aiWait_; return; }
    Pigeon& me = pigeons_[activePigeon_];
    if (!aiPlanned_) {
        int bestIdx = -1;
        int64_t bestD2 = 1LL << 60;
        for (int i = 0; i < static_cast<int>(pigeons_.size()); ++i) {
            if (pigeons_[i].alive && pigeons_[i].team == 0) {
                int64_t dx = (pigeons_[i].x - me.x) / kFp, dy = (pigeons_[i].y - me.y) / kFp;
                if (dx * dx + dy * dy < bestD2) { bestD2 = dx * dx + dy * dy; bestIdx = i; }
            }
        }
        if (bestIdx < 0) { phase_ = Phase::Settle; settleTicks_ = 10; return; }

        const Pigeon& tgt = pigeons_[bestIdx];
        int dx = (tgt.x - me.x) / kFp;
        me.facing = (dx >= 0) ? 1 : -1;
        weapon_ = Weapon::Poozooka;
        shotsLeft_ = 1;

        int bestDeg = 45, bestPow = 60;
        int64_t bestErr = 1LL << 60;
        constexpr int candDegs[6] = {15, 30, 45, 60, 72, 5};
        constexpr int candPows[6] = {28, 44, 60, 76, 88, 98};

        for (int deg : candDegs) {
            for (int pow : candPows) {
                int32_t sx = me.x, sy = me.y - kAimHeight * kFp, speed = rocketSpeed(pow);
                int32_t vx = (me.facing * cosDeg(deg) * speed) / kFp;
                int32_t vy = (-sinDeg(deg) * speed) / kFp;
                for (int t = 0; t < 115; ++t) {
                    vx += rocketDrift(wind_,t+1); vy += kGravity; sx += vx; sy += vy;
                    int px = sx / kFp, py = sy / kFp;
                    if (px < 0 || px >= kW || py >= kH) break;
                    if (solid(px, py)) {
                        int64_t ex = px - (tgt.x / kFp), ey = py - ((tgt.y / kFp) - 4);
                        if (ex * ex + ey * ey < bestErr) { bestErr = ex * ex + ey * ey; bestDeg = deg; bestPow = pow; }
                        break;
                    }
                }
            }
        }
        int degJitter = static_cast<int>(rng_.below(11)) - 5;
        int powJitter = static_cast<int>(rng_.below(13)) - 6;
        aiTargetDeg_ = std::clamp(bestDeg + degJitter, -60, 78);
        aiTargetPower_ = std::clamp(bestPow + powJitter, 20, 98);
        aiWalkTicks_ = static_cast<int>(rng_.below(10));
        aiWalkDir_ = (dx >= 0) ? 1 : -1;
        aiPlanned_ = true;
    }

    if (aiWalkTicks_ > 0 && me.grounded) {
        --aiWalkTicks_;
        handleControlInput((aiWalkDir_ > 0) ? kInRight : kInLeft, 0);
        return;
    }
    if (me.aimDeg < aiTargetDeg_ - 2) { me.aimDeg = static_cast<int16_t>(me.aimDeg + 3); return; }
    if (me.aimDeg > aiTargetDeg_ + 2) { me.aimDeg = static_cast<int16_t>(me.aimDeg - 3); return; }

    charging_ = true;
    charge_ += 4;
    if (charge_ >= aiTargetPower_) fireCurrentWeapon(aiTargetPower_);
}

void CooDEtatGame::fireCurrentWeapon(int power, int column, int direction) {
    Pigeon& p = pigeons_[activePigeon_];
    charging_ = false; charge_ = 0;
    ++fireCount_;
    firedWeapon_=static_cast<int>(weapon_);
    int32_t startX = p.x, startY = p.y - kAimHeight * kFp;
    int32_t dxDir = p.facing * cosDeg(p.aimDeg), dyDir = -sinDeg(p.aimDeg);

    if (weapon_ == Weapon::Shotgun) {
        ++shotgunShots_;
        secondShot_=shotsLeft_==2;
        --shotsLeft_;
        p.anim = Anim::Shotgun; p.animTicks = 0;
        int victim=-1;
        int hitX = startX / kFp, hitY = startY / kFp;
        for (int step = 6; step <= 230; ++step) {
            int px = (startX + dxDir * step) / kFp, py = (startY + dyDir * step) / kFp;
            if (px < 0 || px >= kW || py < 0 || py >= kH) { hitX = -1; break; }
            bool hitPigeon = false;
            for (int i = 0; i < static_cast<int>(pigeons_.size()); ++i) {
                if (i == activePigeon_ || !pigeons_[i].alive) continue;
                int wx = pigeons_[i].x / kFp, wy = (pigeons_[i].y / kFp) - kAimHeight;
                if ((px - wx) * (px - wx) + (py - wy) * (py - wy) <= 25) { victim=i; hitPigeon = true; break; }
            }
            if (hitPigeon || solid(px, py)) { hitX = px; hitY = py; break; }
        }
        if (hitX >= 0) explode(hitX, hitY, 8, 27, 200, BlastKind::ClusterFragment, victim, p.facing);
        if(shotsLeft_<=0) finishAttack();
        return;
    }

    if(weapon_==Weapon::WingSlap){
        shotsLeft_=0;
        p.anim=Anim::Slap; p.animTicks=0;
        Pigeon* target=nullptr;
        int nearest=22;
        for(auto& other:pigeons_){
            int dx=(other.x-p.x)*p.facing/kFp;
            if(!other.alive || other.inRocket || &other==&p || dx<0 || dx>=nearest || std::abs(other.y-p.y)>12*kFp) continue;
            bool clear=true;
            for(int i=1;i<dx;++i)
                if(solid(p.x/kFp+i*p.facing,p.y/kFp-9+(other.y-p.y)/kFp*i/dx)){clear=false;break;}
            if(clear){nearest=dx;target=&other;}
        }
        lastSlapHit_ = target != nullptr;
        if(target){
            damagePigeon(*target,5);
            target->vx=p.facing*380; target->vy=-255;
            target->grounded=false; target->knocked=target->launched=true;
            target->swinging=target->flapped=false;
            target->spinVel=p.facing*9; target->animTicks=0;
            target->descentTicks=target->dropFp=0;
        }
        finishAttack();
        return;
    }
    if (weapon_ == Weapon::Mine) {
        if(planted_ || !mineAmmo_[activeTeam_]) return;
        planted_=true;
        if (mineAmmo_[activeTeam_] > 0) --mineAmmo_[activeTeam_];
        Mine m;
        m.x = p.x + p.facing * 10 * kFp;
        m.y = p.y - 4 * kFp;
        m.vx = p.facing * 180;
        m.vy = -180;
        m.armTicks = 45; // 1.5s grace period before arming
        m.active = true;
        m.placedTurn=turnsPlayed_;
        mines_.push_back(m);
        return;
    }

    if (weapon_ == Weapon::Airdrop) {
        shotsLeft_ = 0;
        if (airdropAmmo_[activeTeam_] > 0) --airdropAmmo_[activeTeam_];
        int targetX = column>=0 ? column : std::clamp((p.x / kFp) + p.facing * (35 + power * 2), kEdgeMargin + 36, kW - kEdgeMargin - 36);
        AirdropRun run;
        run.team = activeTeam_;
        run.y = 18 * kFp;
        run.vx = (direction ? direction : p.facing) * 1150;
        run.x = (run.vx > 0) ? (-24 * kFp) : ((kW + 24) * kFp);
        for (int i = 0; i < 5; ++i) {
            run.dropXs[i] = static_cast<int16_t>(std::clamp(targetX + (i - 2) * 22, 0, kW - 1));
            run.dropped[i] = false;
        }
        run.active = true;
        airdrops_.push_back(run);
        phase_ = Phase::Action;
        return;
    }

    shotsLeft_ = 0;
    if (weapon_ == Weapon::Cluster && clusterAmmo_[activeTeam_] > 0) --clusterAmmo_[activeTeam_];
    if (weapon_ == Weapon::Kamikaze && kamikazeAmmo_[activeTeam_] > 0) --kamikazeAmmo_[activeTeam_];

    if(weapon_==Weapon::Fowlitzer){
        --heavyAmmo_[activeTeam_];
        dxDir=-dxDir;
        p.anim=Anim::Fowlitzer; p.animTicks=0;
    } else if (weapon_ == Weapon::Poozooka) {
        p.anim = Anim::Poozooka; p.animTicks = 0;
    } else if (weapon_ == Weapon::Grenade || weapon_ == Weapon::Cluster) {
        p.anim = Anim::GrenadeThrow; p.animTicks = 0;
    } else if (weapon_ == Weapon::Kamikaze) {
        p.anim = Anim::RocketFlight; p.animTicks = 0;
        p.inRocket = true;
    }

    int32_t speed = (weapon_ == Weapon::Kamikaze) ? (760 + power * 6) :
        weapon_==Weapon::Poozooka ? rocketSpeed(power) : (460 + power * 13);
    Projectile pr;
    pr.x = startX + dxDir * 6; pr.y = startY + dyDir * 6;
    pr.vx = (dxDir * speed) / kFp; pr.vy = (dyDir * speed) / kFp;
    pr.weapon = weapon_;
    pr.team = activeTeam_;
    pr.shooter = static_cast<int16_t>(activePigeon_);
    pr.fuse = static_cast<int16_t>(grenadeFuseSec() * kTickHz);
    pr.active = true;
    projectiles_.push_back(pr);
    phase_ = Phase::Action;
}

void CooDEtatGame::stepAirdrops() {
    for (auto& ad : airdrops_) {
        if (!ad.active || (phase_ == Phase::VictoryDigest && ad.loaded())) continue;
        // Hurries in and away, takes its time over the target.
        const int first = ad.dropXs[ad.vx > 0 ? 0 : 4] * kFp;
        const bool far = !ad.loaded() || std::abs(first - ad.x) > kAirdropNear * kFp;
        ad.x += far ? ad.vx * 4 : ad.vx;
        int ax = ad.x / kFp;
        for (int i = 0; i < 5; ++i) {
            if (ad.dropped[i]) continue;
            bool passed = (ad.vx > 0) ? (ax >= ad.dropXs[i]) : (ax <= ad.dropXs[i]);
            if (passed) {
                ad.dropped[i] = true;
                Projectile blob;
                blob.x = ad.dropXs[i] * kFp;
                blob.y = ad.y + 4 * kFp;
                blob.vx = ad.vx / 6;
                blob.vy = 160;
                blob.weapon = Weapon::Airdrop;
                blob.team = ad.team;
                blob.active = true;
                projectiles_.push_back(blob);
            }
        }
        if ((ad.vx > 0 && ax > kW + 40) || (ad.vx < 0 && ax < -40)) ad.active = false;
    }
    airdrops_.erase(std::remove_if(airdrops_.begin(), airdrops_.end(), [](const AirdropRun& a) { return !a.active; }), airdrops_.end());
}

// Forecast only the audible approach, using the same integer substeps as flight.
int CooDEtatGame::forecastImpact(Projectile shot) const {
    if (shot.weapon != Weapon::Fowlitzer || shot.vy <= 0) return -1;
    for (int tick=1; tick<=40; ++tick) {
        shot.vx += wind_*2;
        shot.vy += kGravity;
        const int steps=std::max(std::abs(shot.vx),std::abs(shot.vy))/kFp+1;
        for(int i=0; i<steps; ++i){
            shot.x+=shot.vx/steps;
            shot.y+=shot.vy/steps;
            int x=shot.x/kFp, y=shot.y/kFp;
            if(x< -32 || x>=kW+32 || y>=waterY_) return tick;
            if(solid(x,y)) return tick;
            for(const auto& bird:pigeons_){
                if(!bird.alive || bird.inRocket) continue;
                int dx=x-bird.x/kFp, dy=y-bird.y/kFp+kAimHeight;
                if(dx*dx+dy*dy<=24) return tick;
            }
        }
    }
    return -1;
}

void CooDEtatGame::stepProjectiles() {
    std::vector<Projectile> spawned;
    for (auto& pr : projectiles_) {
        if (!pr.active) continue;
        ++pr.age;

        if (pr.weapon == Weapon::Kamikaze) {
            // Ballistic heading stays fixed apart from quarter-strength wind drift.
            if ((pr.age & 1)==0) pr.vx += wind_;
        } else {
            if ((pr.weapon == Weapon::Poozooka || pr.weapon==Weapon::Fowlitzer || pr.weapon == Weapon::Airdrop) && !pr.isBomblet) {
                pr.vx += pr.weapon==Weapon::Poozooka ? rocketDrift(wind_,pr.age) : wind_*2;
            }
            pr.vy += kGravity;
        }

        bool isBouncer = (!pr.isBomblet) && (pr.weapon == Weapon::Grenade || pr.weapon == Weapon::Cluster);
        int steps = std::max(std::abs(pr.vx), std::abs(pr.vy)) / kFp + 1;
        int32_t sx = pr.vx / steps, sy = pr.vy / steps;
        bool detonated = pr.weapon==Weapon::Kamikaze && pr.age>150;
        int directHitIdx = -1;

        for (int s = 0; s < steps; ++s) {
            int32_t nx = pr.x + sx, ny = pr.y + sy;
            int px = nx / kFp, py = ny / kFp;
            if (px < -32 || px >= kW + 32 || py >= waterY_) {
                if(env_==Env::Island && px>=0 && px<kW && py>=waterY_) ++waterHits_;
                pr.active = false;
                if (pr.weapon == Weapon::Kamikaze && pr.shooter >= 0 && pr.shooter < static_cast<int>(pigeons_.size())) {
                    Pigeon& sh = pigeons_[pr.shooter];
                    if (env_==Env::Island && py>=waterY_ && px>=0 && px<kW) {
                        sh.submerged=true; sh.x=nx; sh.y=waterY_*kFp;
                        sh.spinDeg=pr.vy>std::abs(pr.vx)?180:(pr.vx>0?90:-90);
                    }
                    sh.x=nx; sh.y=ny;
                    explode(px,py,22,70,780,BlastKind::Kamikaze);
                    sh.inRocket=false; sh.burst=!sh.submerged;
                    damagePigeon(sh, sh.hp);
                }
                break;
            }

            bool hitTerrain = solid(px, py);
            bool hitPigeon = false;
            if (!isBouncer) {
                for (int i = 0; i < static_cast<int>(pigeons_.size()); ++i) {
                    if (!pigeons_[i].alive || pigeons_[i].inRocket) continue;
                    if (pr.weapon == Weapon::Kamikaze && i == pr.shooter) continue;
                    int wx = pigeons_[i].x / kFp, wy = (pigeons_[i].y / kFp) - kAimHeight;
                    if ((px - wx) * (px - wx) + (py - wy) * (py - wy) <= 24) {
                        hitPigeon = true;
                        directHitIdx = i;
                        break;
                    }
                }
            }
            if (hitTerrain || hitPigeon) {
                if (isBouncer) {
                    bool hitX = solid(px, pr.y / kFp), hitY = solid(pr.x / kFp, py);
                    if (hitX) { pr.vx = -(pr.vx * 60) / 100; sx = -sx; }
                    if (hitY) { pr.vy = -(pr.vy * 55) / 100; pr.vx = (pr.vx * 80) / 100; sy = -sy; }
                    if (!hitX && !hitY) { pr.vx = -(pr.vx * 60) / 100; pr.vy = -(pr.vy * 55) / 100; }
                } else {
                    pr.x = nx; pr.y = ny; detonated = true; break;
                }
            } else {
                pr.x = nx; pr.y = ny;
            }
        }
        if (!pr.active) continue;
        if (isBouncer && --pr.fuse <= 0) detonated = true;

        if (detonated) {
            pr.active = false;
            int ex = pr.x / kFp, ey = pr.y / kFp;
            if (pr.isBomblet) {
                explode(ex, ey, 11, 22, 480, BlastKind::ClusterFragment);
            } else if (pr.weapon == Weapon::Cluster) {
                explode(ex, ey, 14, 30, 560, BlastKind::Cluster);
                blasts_.back().clusterShell=true;
                constexpr int32_t spreadVx[4] = {-390, -135, 135, 390};
                for (int i = 0; i < 4; ++i) {
                    Projectile b;
                    b.x = pr.x; b.y = pr.y - 3 * kFp; b.vx = spreadVx[i];
                    b.vy = -820 - (i == 1 || i == 2 ? 140 : 0);
                    b.weapon = Weapon::Cluster; b.team = pr.team; b.isBomblet = true; b.active = true;
                    spawned.push_back(b);
                }
            } else if (pr.weapon == Weapon::Grenade) {
                explode(ex, ey, 18, 60, 740, BlastKind::Grenade);
            } else if (pr.weapon == Weapon::Airdrop) {
                explode(ex, ey, 15, 36, 560, BlastKind::Grenade);
                craters_.back().white=blasts_.back().white=true;
            } else if(pr.weapon==Weapon::Fowlitzer){
                explode(ex,ey,kFowlitzerCrater,70,830,BlastKind::Poozooka,directHitIdx);
                craters_.back().white=blasts_.back().white=true;
            } else if (pr.weapon == Weapon::Kamikaze) {
                explode(ex, ey, 22, 70, 780, BlastKind::Kamikaze, directHitIdx);
                if (pr.shooter >= 0 && pr.shooter < static_cast<int>(pigeons_.size())) {
                    Pigeon& sh = pigeons_[pr.shooter];
                    sh.inRocket = false;
                    sh.x=pr.x; sh.y=pr.y; sh.burst=true;
                    damagePigeon(sh, sh.hp); // kamikaze self-sacrifice
                }
            } else {
                explode(ex, ey, 18, 65, 720, BlastKind::Poozooka);
                craters_.back().white=blasts_.back().white=true;
            }
        }
    }
    for (const auto& s : spawned) projectiles_.push_back(s);
    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(), [](const Projectile& p) { return !p.active; }), projectiles_.end());
}

void CooDEtatGame::stepSupply(){
    auto& box=supply_;
    if(!box.active) return;
    if(box.y>=waterY_){box.active=false;return;}
    for(int i=0;i<2;++i){
        box.landed=solid(box.x,box.y+1);
        if(box.landed) break;
        if(++box.y>=waterY_){box.active=false;return;}
    }
    for(auto& bird:pigeons_){
        if(!bird.alive || bird.inRocket || std::abs(bird.x/kFp-box.x)>10 || std::abs(bird.y/kFp-box.y)>12) continue;
        box.active=false;
        box.recipient=int(&bird-pigeons_.data());
        box.collectedAt=tick_;
        switch(box.reward){
            case 0: bird.hp+=25;break;
            case 1: ++airdropAmmo_[bird.team];break;
            case 2: ++heavyAmmo_[bird.team];break;
            case 3: {
                Mine trap;
                trap.x=box.x*kFp; trap.y=box.y*kFp;
                trap.triggered=true;trap.fuse=51;trap.crateRecipient=box.recipient;
                mines_.push_back(trap);break;
            }
        }
        break;
    }
}

void CooDEtatGame::stepMines() {
    for (auto& m : mines_) {
        if (!m.active) continue;
        if(m.y/kFp>=waterY_){m.active=false;continue;}
        if (m.armTicks > 0) --m.armTicks;

        int mx = m.x / kFp, my = m.y / kFp;
        if (!solid(mx, my + 1)) {
            m.vy += kGravity;
            m.x += m.vx;
            m.y += m.vy;
            int nmx = m.x / kFp, nmy = m.y / kFp;
            if (nmy >= waterY_ || nmx < -16 || nmx >= kW + 16) { m.active = false; continue; }
            if (m.vy > 0 && solid(nmx, nmy + 1)) {
                m.y = nmy * kFp; m.vx = 0; m.vy = 0;
            }
        } else {
            m.vx = 0; m.vy = 0;
        }

        if (!m.triggered && m.armTicks <= 0) {
            for (const auto& p : pigeons_) {
                if (!p.alive || p.inRocket) continue;
                int dx = (p.x - m.x) / kFp;
                int dy = ((p.y - 4 * kFp) - m.y) / kFp;
                if (dx * dx + dy * dy <= 169) { // within 13px
                    m.triggered = true;
                    m.fuse = 51; // 1.7s countdown
                    break;
                }
            }
        }

        if (m.triggered) {
            --m.fuse;
            if (m.fuse <= 0) {
                m.active = false;
                const int recipient=m.crateRecipient;
                const int priorHp=recipient>=0 ? pigeons_[recipient].hp : 0;
                bool hitAny = explode(m.x / kFp, m.y / kFp, 14, 30, 520, BlastKind::Cluster);
                const bool endsTurn=recipient>=0 ?
                    (activePigeon_==recipient && pigeons_[recipient].hp<priorHp) :
                    (hitAny || m.placedTurn==turnsPlayed_);
                if (endsTurn && phase_ == Phase::Turn) {
                    releaseHook();
                    finishAttack();
                }
            }
        }
    }
    mines_.erase(std::remove_if(mines_.begin(), mines_.end(), [](const Mine& m) { return !m.active; }), mines_.end());
}

bool CooDEtatGame::exposed(int x,int y) const {
    for(int row=y-1;row>=0;--row) if(solid(x,row)) return false;
    return true;
}

bool CooDEtatGame::sheltered(const Pigeon& bird) const {
    if(!bird.alive || bird.inRocket) return false;
    const int x=bird.x/kFp,y=bird.y/kFp;
    if(!exposed(x,y-kAimHeight)) return true;
    // Both banks must rise six units above the feet. A single slope is not a pit.
    if(!bird.grounded) return false;
    for(int dir:{-1,1}){
        bool bank=false;
        for(int d=3;d<=22;++d)
            if(solid(x+dir*d,y-6) && solid(x+dir*d,y-4)){bank=true;break;}
        if(!bank) return false;
    }
    return true;
}

void CooDEtatGame::stepEnvironment(){
    const int elapsed=int(tick_)-kSuddenTick;
    if(elapsed>=0 && env_!=Env::Island){
        if(env_==Env::Canyon) {
            edge_=std::min(kW/2,kEdgeMargin+28*(1+elapsed/(6*kTickHz)));
            if(hookX_>=0 && !solid(hookX_,hookY_)) releaseHook();
        } else if(elapsed%(8*kTickHz)==0) {
            for(auto& b:pigeons_) if(b.alive && b.grounded && !b.inRocket){
                damagePigeon(b,8);
                if(!b.alive){b.burst=true;continue;}
                b.grounded=false; b.vx=rng_.below(2)?205:-205; b.vy=-175;
                b.flapped=b.swinging=false; b.launched=true;
                b.knocked=true; b.spinVel=b.vx>0?6:-6;
                b.animTicks=b.descentTicks=b.dropFp=0;
            }
        }
    }
    if(!params_.weather) return;
    const int period=10*kTickHz;
    if(params_.weather==1 && tick_%period==period-kTickHz)
        strikeX_=kEdgeMargin+rng_.below(kW-2*kEdgeMargin);
    if(tick_%period!=0) return;
    if(params_.weather==1){
        strikeY_=0;
        while(strikeY_<waterY_ && !solid(strikeX_,strikeY_)) ++strikeY_;
        for(auto& m:mines_) if(m.active && std::abs(m.x/kFp-strikeX_)<=18 &&
                m.y/kFp<=strikeY_+4 && exposed(m.x/kFp,m.y/kFp)){
            m.active=false;
            explode(m.x/kFp,m.y/kFp,14,30,520,BlastKind::Cluster);
        }
    }
    for(auto& b:pigeons_) if(b.alive && !b.inRocket){
        int x=b.x/kFp, y=b.y/kFp-kAimHeight;
        if(params_.weather==1 && (std::abs(x-strikeX_)>18 || y>strikeY_)) continue;
        if(params_.weather==2 ? !sheltered(b) : exposed(x,y)){
            damagePigeon(b,params_.weather==1?5:2);
            if(!b.alive) b.burst=true;
        }
    }
}

void CooDEtatGame::stepPigeons() {
    for (auto& p : pigeons_) {
        if (!p.alive || p.inRocket) continue;
        int px = p.x / kFp, py = p.y / kFp;
        if(env_==Env::Island && py>=waterY_){
            p.submerged=true;
            damagePigeon(p,p.hp);
            continue;
        }
        // Follow at most ten pixels of contiguous downhill ground per landing.
        int landingAge=int(tick_)-p.landedAt;
        if(p.tumble && landingAge>0 && landingAge<=10 && p.grounded && p.anim==Anim::Idle){
            int next=px+p.tumble, y=py;
            while(y<py+4 && !solid(next,y+1)) ++y;
            if(y>=py+4 || solid(next,y) || solid(next,y-6)) p.tumble=0;
            else {
                px=next; py=y;
                p.x=px*kFp; p.y=py*kFp;
            }
        }
        if (p.grounded && !solid(px, py + 1)) { p.grounded = false; p.descentTicks = 0; }
        if (!p.grounded) {
            int32_t gStep = p.flapped && !p.swinging ? (p.vy<0 ? 52 : 36) : kGravity;
            p.vy += gStep;
            if(hookX_>=0 && &p==&pigeons_[activePigeon_]) p.descentTicks=0;
            else p.descentTicks = (p.launched || p.vy>0) ? p.descentTicks+1 : 0;
            if(p.vy<=0 || (hookX_>=0 && &p==&pigeons_[activePigeon_])) p.dropFp=0;
            int steps = std::max(std::abs(p.vx), std::abs(p.vy)) / kFp + 1;
            int32_t sx = p.vx / steps, sy = p.vy / steps;
            for (int s = 0; s < steps; ++s) {
                int32_t nx = p.x + sx, ny = p.y + sy;
                int npx = nx / kFp, npy = ny / kFp;
                // No boundary bouncing: only collide with solid terrain horizontally
                if (npx >= 0 && npx < kW && solid(npx, p.y / kFp - 2)) {
                    p.vx = -(p.vx / 3); sx = 0; nx = p.x; npx = nx / kFp;
                }
                if(sy>0) p.dropFp+=sy;
                if (sy > 0 && npy < waterY_ && solid(npx, npy + 1)) {
                    p.x = nx; p.y = npy * kFp; p.grounded = true; p.spinVel = 0; p.animTicks = 0; p.vx = 0; p.vy = 0;
                    // A direct landing also trips a freshly planted mine.
                    for (auto& mine : mines_) {
                        if (mine.active && !mine.triggered &&
                            std::abs(p.x - mine.x) <= 12 * kFp &&
                            std::abs(p.y - mine.y) <= 6 * kFp) {
                            mine.triggered = true;
                            mine.fuse = 51;
                        }
                    }
                    p.flapsLeft = 2;
                    if (p.anim == Anim::Flap) { p.anim = Anim::Idle; p.animTicks = 0; }
                    if (p.knocked || p.descentTicks>=12) {
                        p.landedAt=tick_;
                        p.landingAngle=p.spinDeg;
                        p.tumble=0;
                        const int angle=std::abs(p.spinDeg);
                        if(angle<135 || angle>=225){
                            for(int dir:{-1,1}){
                                if(!solid(npx+dir*5,npy+4) && solid(npx+dir*5,npy+9)){
                                    p.tumble=dir;
                                    break;
                                }
                            }
                        }
                    }
                    if(p.dropFp>=30*kFp) damagePigeon(p,fallDamage(p.descentTicks,p.flapped));
                    p.dropFp=0;
                    p.swinging=p.flapped=p.launched=false;
                    p.descentTicks=0;
                    break;
                } else if (sy < 0 && solid(npx, npy - 7)) {
                    p.vy = 0; sy = 0; ny = p.y;
                }
                p.x = nx; p.y = ny;
                // Sink/die in water or fall off abyss/street edges
                if (p.y >= waterY_ * kFp || p.x < -36 * kFp || p.x > (kW + 36) * kFp) {
                    p.submerged=env_==Env::Island && p.y>=waterY_*kFp && px>=0 && px<kW;
                    damagePigeon(p, p.hp);
                    break;
                }
            }
        }
    }
}

void CooDEtatGame::stepAnimations() {
    for (auto& p : pigeons_) {
        if (!p.alive) continue;
        if(p.anim==Anim::Walk && (&p!=&pigeons_[activePigeon_] ||
            (phase_!=Phase::Turn && phase_!=Phase::Retreat) || charging_ || pecking_)) {
            p.anim=Anim::Idle; p.animTicks=0;
        }
        ++p.animTicks;
        if((p.anim==Anim::Slap || p.anim==Anim::Fowlitzer) && p.animTicks>=15) p.anim=Anim::Idle;
        if (p.anim == Anim::Poozooka && p.animTicks >= 36) { p.anim = Anim::Idle; p.animTicks = 0; }
        else if (p.anim == Anim::GrenadeThrow && p.animTicks >= 24) { p.anim = Anim::Idle; p.animTicks = 0; }
        else if (p.anim == Anim::Shotgun && p.animTicks >= 24) { p.anim = Anim::Idle; p.animTicks = 0; }
        else if (!p.grounded && !p.inRocket) {
            if (p.knocked) {
                p.spinDeg = static_cast<int16_t>((p.spinDeg + p.spinVel) % 360);
                if (p.anim == Anim::Flap) { p.anim = Anim::Idle; p.animTicks = 0; }
            } else if (p.anim != Anim::Flap) {
                p.anim = Anim::Flap; p.animTicks = 0;
            }
        } else if (p.grounded && p.knocked) {
            if (p.animTicks >= 16) {
                p.spinDeg = static_cast<int16_t>((p.spinDeg * 3) / 4);
                if (std::abs(p.spinDeg) <= 3) {
                    p.spinDeg = 0;
                    p.knocked = false;
                }
            }
        }
    }
}

void CooDEtatGame::carveCrater(int cx, int cy, int radius, BlastKind kind) {
    int r2 = radius * radius;
    int y0 = std::max(0, cy - radius), y1 = std::min(kH - 1, cy + radius);
    int x0 = std::max(0, cx - radius), x1 = std::min(kW - 1, cx + radius);
    for (int y = y0; y <= y1; ++y) {
        int dy = y - cy;
        for (int x = x0; x <= x1; ++x) {
            int dx = x - cx;
            if (dx * dx + dy * dy <= r2) {
                int idx = y * kW + x;
                terrain_[idx >> 5] &= ~(1u << (idx & 31));
            }
        }
    }
    int dur = blastDurationTicks(kind);
    craters_.push_back({static_cast<int16_t>(cx), static_cast<int16_t>(cy), static_cast<int16_t>(radius)});
    blasts_.push_back({static_cast<int16_t>(cx), static_cast<int16_t>(cy), static_cast<int16_t>(radius),
                       static_cast<int16_t>(dur), static_cast<int16_t>(dur), kind});
}

bool CooDEtatGame::explode(int cx, int cy, int radius, int maxDmg, int knockback, BlastKind kind, int directHitIdx, int pushDirection) {
    carveCrater(cx, cy, radius, kind);
    const int blastRange = radius==kFowlitzerCrater ? kFowlitzerRange : radius+16;
    bool hitAny = false;
    for (int i = 0; i < static_cast<int>(pigeons_.size()); ++i) {
        auto& p = pigeons_[i];
        if (!p.alive || p.inRocket) continue;
        int dx = (p.x / kFp) - cx, dy = ((p.y / kFp) - 4) - cy;
        int dist = isqrt32(static_cast<int64_t>(dx) * dx + static_cast<int64_t>(dy) * dy);
        if (i == directHitIdx || dist < blastRange) {
            int scale = (i == directHitIdx) ? 256 : (((blastRange - dist) * 256) / blastRange);
            // The inner half of a blast hurts at full strength, the outer half fades out. The push fades from the centre.
            int dmg = (maxDmg * std::min(256, scale * 2)) / 256;
            if (dmg > 0) { damagePigeon(p, dmg); p.burst=!p.alive; hitAny = true; }
            if (p.alive) {
                int force = (knockback * scale) / 256;
                int safeDist = std::max(4, dist);
                if(&p==&pigeons_[activePigeon_]) releaseHook();
                p.swinging=false; p.flapped=false; p.launched=true;
                p.vx=std::clamp(p.vx+(dx*force*11)/(safeDist*10),-520,520);
                p.vy=std::max(-1250,std::min(0,p.vy)-force*11/10+std::min(0,dy*force/(safeDist*2)));
                if (pushDirection && i==directHitIdx) {
                    p.vx=pushDirection*240;
                    p.vy=-205;
                }
                p.grounded = false;
                p.knocked = true;
                p.spinVel = static_cast<int16_t>((dx >= 0 ? 4 : -4) + ((force / 90) * (dx >= 0 ? 1 : -1)));
                p.anim = Anim::Idle;
                p.animTicks = 0;
                p.descentTicks = 0;
            }
        }
    }
    return hitAny;
}

void CooDEtatGame::damagePigeon(Pigeon& p, int dmg) {
    if (!p.alive || dmg <= 0) return;
    int actual = std::min<int>(p.hp, dmg);
    p.hp = static_cast<int16_t>(p.hp - actual);
    if (p.hp <= 0) { p.hp = 0; p.alive = false; }
    if (p.team == 1) creditEnemyDamage(actual);
}

void CooDEtatGame::creditEnemyDamage(int dmg) {
    totalEnemyDamage_ += dmg;
    damageBank_ += dmg;
    while (damageBank_ >= hpPerChunk_ && chunks_ + static_cast<int64_t>(queue_.size()) < params_.goalChunks) {
        damageBank_ -= hpPerChunk_;
        queue_.push_back({tick_, stateHash32()});
    }
}

int CooDEtatGame::aliveCount(uint8_t team) const {
    int c = 0;
    for (const auto& p : pigeons_) if (p.alive && p.team == team) ++c;
    return c;
}

bool CooDEtatGame::allSettled() const {
    for (const auto& p : pigeons_) if (p.alive && !p.grounded) return false;
    for (const auto& pr : projectiles_) if (pr.active) return false;
    for (const auto& ad : airdrops_) if (ad.loaded()) return false;
    for (const auto& m : mines_) if (m.active && m.triggered) return false;
    return true;
}

void CooDEtatGame::checkEndConditions() {
    if (over_) return;
    if (!blasts_.empty()) return;
    int p0 = aliveCount(0), p1 = aliveCount(1);
    if (p0 == 0) { over_ = true; won_ = false; why_ = (p1 == 0) ? "draw" : "defeated"; return; }
    if (p1 == 0) {
        while (chunks_ + static_cast<int64_t>(queue_.size()) < params_.goalChunks) {
            queue_.push_back({tick_, stateHash32()});
        }
        phase_ = Phase::VictoryDigest;
        if (chunks_ >= params_.goalChunks && tick_ >= params_.minTicks) {
            over_ = true; won_ = true; why_ = "victory";
        }
        return;
    }
    if (tick_ >= params_.maxTicks) { over_ = true; won_ = false; why_ = "timeout"; }
}

uint32_t CooDEtatGame::stateHash32() const {
    uint32_t h = 2166136261u;
    h = fnvMix(h, static_cast<uint32_t>(tick_));
    h = fnvMix(h, static_cast<uint32_t>(env_));
    h = fnvMix(h, static_cast<uint32_t>(phase_));
    h = fnvMix(h, static_cast<uint32_t>(activeTeam_));
    h = fnvMix(h, static_cast<uint32_t>(activePigeon_));
    h = fnvMix(h, static_cast<uint32_t>(wind_));
    h = fnvMix(h, static_cast<uint32_t>(turnTicks_));
    h = fnvMix(h, static_cast<uint32_t>(chunks_));
    h = fnvMix(h, static_cast<uint32_t>(queue_.size()));
    for(int v:{params_.weather,waterY_,tideTicks_,edge_,strikeX_,strikeY_,int(weapon_),charge_,shotsLeft_,int(planted_),int(secondShot_),walked_,turned_,peckBudget_,peckTicks_,
               nextSupplyTurn_,supply_.x,supply_.y,supply_.reward,int(supply_.active),int(supply_.landed)}) h=fnvMix(h,v);
    for(int t:{0,1}) for(int v:{mineAmmo_[t],heavyAmmo_[t],airdropAmmo_[t],clusterAmmo_[t],kamikazeAmmo_[t]}) h=fnvMix(h,v);
    h=fnvMix(h,hookX_+1);
    if(hookX_>=0){ h=fnvMix(h,hookY_); h=fnvMix(h,ropeLength_); }
    for (uint32_t s : rng_.s) h = fnvMix(h, s);
    for (const auto& p : pigeons_) {
        h = fnvMix(h, static_cast<uint32_t>(p.x));
        h = fnvMix(h, static_cast<uint32_t>(p.y));
        h = fnvMix(h, static_cast<uint32_t>(p.vx));
        h = fnvMix(h, static_cast<uint32_t>(p.vy));
        h=fnvMix(h,p.dropFp);
        h=fnvMix(h,p.tumble);
        h=fnvMix(h,p.landedAt);
        h=fnvMix(h,p.descentTicks*8+4*p.swinging+2*p.launched+p.flapped);
        h = fnvMix(h, static_cast<uint32_t>(p.hp));
        h = fnvMix(h, static_cast<uint32_t>(p.aimDeg));
        h = fnvMix(h, static_cast<uint32_t>((p.alive ? 1 : 0) | (p.grounded ? 2 : 0) | (p.flapsLeft << 2)));
    }
    for (const auto& pr : projectiles_) {
        h = fnvMix(h, static_cast<uint32_t>(pr.x));
        h = fnvMix(h, static_cast<uint32_t>(pr.y));
        h = fnvMix(h, static_cast<uint32_t>(pr.vx));
        h = fnvMix(h, static_cast<uint32_t>(pr.vy));
        h = fnvMix(h, static_cast<uint32_t>(pr.fuse));
    }
    for (const auto& m : mines_) {
        h=fnvMix(h,m.crateRecipient); h=fnvMix(h,m.placedTurn); h=fnvMix(h,m.armTicks);
        h = fnvMix(h, static_cast<uint32_t>(m.x));
        h = fnvMix(h, static_cast<uint32_t>(m.y));
        h = fnvMix(h, static_cast<uint32_t>(m.fuse | (m.triggered ? 0x10000 : 0)));
    }
    for (uint32_t word : terrain_) h = fnvMix(h, word);
    return h;
}

nlohmann::json CooDEtatGame::summary() const {
    int hpLeft = 0;
    for (const auto& p : pigeons_) if (p.alive && p.team == 0) hpLeft += p.hp;
    return {
        {"won", won_}, {"why", why_}, {"ticks", tick_}, {"turns", turnsPlayed_},
        {"playerPigeonsLeft", aliveCount(0)}, {"playerHpLeft", hpLeft},
        {"enemyDamage", totalEnemyDamage_}, {"chunks", chunks_}
    };
}

gk::Spec spec() {
    gk::Spec s;
    s.id = "coo-d-etat";
    s.rulesVersion = 17;
    s.make = [](const std::string& seedHex, const nlohmann::json& params,
                gk::Limits& lim, std::string& why) -> std::unique_ptr<gk::Game> {
        Params p;
        if (!Params::fromJson(params, p, why)) return nullptr;
        lim.goalChunks = p.goalChunks; lim.minTicks = p.minTicks;
        lim.maxTicks = p.maxTicks;     lim.tickHz = kTickHz;
        return std::make_unique<CooDEtatGame>(seedHex, p);
    };
    s.score = [](const gk::Game& g, int64_t& score) {
        if (!g.won()) return false;
        score = g.tick();
        return true;
    };
    s.lowerIsBetter = true;
    s.scoreUnit = "ticks";
    return s;
}

} // namespace coo_d_etat
