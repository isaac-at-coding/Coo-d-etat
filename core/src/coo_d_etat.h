#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game.h"

namespace coo_d_etat {

constexpr int kW = 1152;
constexpr int kH = 420;
constexpr int kWaterY = 408;
constexpr int kEdgeMargin = 72; // ~10% water / abyss margin on each side
constexpr int kFp = 256;
constexpr int kAimHeight = 11;
constexpr int kTickHz = 30;
constexpr int kSuddenTick=5*60*kTickHz;
// A flock shares at most 300 hit points: 100 each up to three birds, then 75, 60, 50.
constexpr int birdHp(int flock) { return flock>3 ? 300/flock : 100; }
constexpr int kPeckRangeFp=375*kFp*7/20; // 131.25 world units
constexpr int kFowlitzerCrater=64, kFowlitzerRange=96;
constexpr int kRunAfter=6, kRunLook=16; // ticks until a walk becomes a run (2 px a tick), px it looks ahead
constexpr int kAirdropNear=110; // px before its first load the squadron slows down
// 2.4 points per airborne second. Flapping provides a longer grace period.
constexpr int fallDamage(int ticks,bool flapped=false) {
    const int t=flapped ? ticks-48 : ticks;
    return t<23 ? 0 : t>=250 ? 20 : (2*t+12)/25;
}
constexpr int kTerrainWords = (kW * kH) / 32;

// One replay event encodes the release column and direction above the legacy key mask.
constexpr int kDropBase=256;
constexpr int dropInput(int x,bool reverse) { return kDropBase+2*x+int(reverse); }
constexpr int kInLeft    = 1 << 0;
constexpr int kInRight   = 1 << 1;
constexpr int kInAimUp   = 1 << 2;
constexpr int kInAimDown = 1 << 3;
constexpr int kInJump    = 1 << 4;
constexpr int kInFire    = 1 << 5;
constexpr int kInNextWep = 1 << 6;
constexpr int kInAction  = 1 << 7;

enum class Env : uint8_t {
    Island = 0,
    Canyon = 1,
    City   = 2
};

enum class Weapon : uint8_t {
    Poozooka    = 0,
    Grenade      = 1,
    Shotgun      = 2,
    Cluster      = 3,
    Mine         = 4,
    Airdrop      = 5,
    Kamikaze = 6,
    Hook         = 7,
    Peck         = 8,
    WingSlap     = 9,
    Fowlitzer    = 10,
    Count        = 11
};

// Commands above the keys: kDropBase + a column and a direction, then one per tool, then one per angle.
constexpr int kAimLow=-75, kAimHigh=80;
constexpr int kAimBase=kDropBase+2*kW+int(Weapon::Count), kInputEnd=kAimBase+kAimHigh-kAimLow+1;
constexpr int aimInput(int deg) { return kAimBase+deg-kAimLow; }
// Degrees the aim turns in the n-th tick a key is down.
constexpr int aimStep(int n) { return n==1 ? 1 : n<6 ? 0 : n<16 ? 2 : 4; }

enum class Anim : uint8_t {
    Idle         = 0,
    Walk         = 1,
    Flap         = 2,
    Poozooka    = 3,
    GrenadeThrow = 4,
    Shotgun      = 5,
    RocketMount  = 6,
    RocketFlight = 7,
    Slap = 8,
    Fowlitzer = 9
};

enum class BlastKind : uint8_t {
    Poozooka       = 0,
    Grenade         = 1,
    Cluster         = 2,
    ClusterFragment = 3,
    Kamikaze    = 4
};

enum class Phase : uint8_t {
    Turn          = 0,
    Action        = 1,
    Settle        = 2,
    VictoryDigest = 3,
    Retreat       = 4
};

struct Params {
    int playerPigeons = 4;
    int turnSeconds = 20;
    int weather=0; // 0 clear, 1 thunderstorm, 2 heatwave
    bool wind = true, crates = true;
    int enemyPigeons  = 4;
    int64_t goalChunks = 20;
    int64_t minTicks   = 900;
    int64_t maxTicks   = 27000;
    bool pvp           = false;
    int env            = -1; // -1 = random from seed, 0=Island, 1=Canyon, 2=City

    nlohmann::json toJson() const;
    static bool fromJson(const nlohmann::json& j, Params& out, std::string& why);
};

struct Pigeon {
    int32_t x = 0;
    int32_t y = 0;
    int32_t vx = 0;
    int32_t vy = 0;
    int32_t descentTicks = 0, dropFp = 0;
    bool flapped=false, launched=false, swinging=false;
    bool burst=false;
    int32_t landedAt = -100;
    int tumble = 0;
    int16_t landingAngle = 0;
    bool submerged = false;
    int16_t hp = 100;
    int16_t aimDeg = 25;
    int8_t  facing = 1;
    uint8_t team = 0;
    uint8_t flapsLeft = 2;
    Anim    anim = Anim::Idle;
    int16_t animTicks = 0;
    bool    alive = true;
    bool    grounded = false;
    bool    inRocket = false;
    bool    knocked = false;
    int16_t spinDeg = 0;
    int16_t spinVel = 0;
};

struct Projectile {
    int32_t x = 0;
    int32_t y = 0;
    int32_t vx = 0;
    int32_t vy = 0;
    int16_t fuse = 0;
    int16_t age = 0;
    int16_t shooter = -1;
    uint8_t team = 0;
    Weapon  weapon = Weapon::Poozooka;
    bool    isBomblet = false;
    bool    active = false;
};

struct Supply {
    int x=0, y=0, reward=0;
    bool active=false, landed=false;
    int collectedAt=-1, recipient=-1;
};

struct Mine {
    int crateRecipient=-1;
    int placedTurn=-1;
    int32_t x = 0;
    int32_t y = 0;
    int32_t vx = 0;
    int32_t vy = 0;
    int16_t armTicks = 0;
    int16_t fuse = 0;
    bool    triggered = false;
    bool    active = true;
};

struct AirdropRun {
    int32_t x = 0;
    int32_t y = 0;
    int32_t vx = 0;
    int16_t dropXs[5] = {0, 0, 0, 0, 0};
    bool    dropped[5] = {false, false, false, false, false};
    uint8_t team = 0;
    bool    active = false;             // still over the map; the turn only waits for the loads
    bool loaded() const { return active && !(dropped[0] && dropped[4]); }
};

struct Crater {
    int16_t x = 0;
    int16_t y = 0;
    int16_t r = 0;
    bool white=false;
};

struct Blast {
    int16_t x = 0;
    int16_t y = 0;
    int16_t r = 0;
    int16_t ttl = 0;
    int16_t maxTtl = 24;
    BlastKind kind = BlastKind::Poozooka;
    bool white=false;
    bool clusterShell=false;
};

class CooDEtatGame : public gk::Game {
public:
    CooDEtatGame(const std::string& seedHex, const Params& p);

    std::string step(int input, const std::vector<int64_t>& digests) override;
    int64_t tick() const override { return tick_; }
    bool over() const override { return over_; }
    bool won() const override { return won_; }
    std::string why() const override { return why_; }
    int64_t chunks() const override { return chunks_; }
    const std::vector<gk::Queued>& queue() const override { return queue_; }
    uint32_t stateHash32() const override;
    nlohmann::json summary() const override;

    const Params& params() const { return params_; }
    Env env() const { return env_; }
    const std::array<uint16_t, kW>& initialHeightmap() const { return heightmap_; }
    const std::vector<Crater>& craters() const { return craters_; }
    const std::vector<Blast>& blasts() const { return blasts_; }
    const std::vector<Pigeon>& pigeons() const { return pigeons_; }
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    const std::vector<Mine>& mines() const { return mines_; }
    const std::vector<AirdropRun>& airdrops() const { return airdrops_; }
    Phase phase() const { return phase_; }
    uint8_t activeTeam() const { return activeTeam_; }
    int activePigeonIdx() const { return activePigeon_; }
    int nextPigeonIdx(int team) const;     // who of a flock comes next, as things stand; -1 = nobody
    int wind() const { return wind_; }
    int turnTicks() const { return turnTicks_; }
    int charge() const { return charge_; }
    bool charging() const { return charging_; }
    Weapon activeWeapon() const { return weapon_; }
    int grenadeFuseSec() const { return fuseSec_ + (weapon_ == Weapon::Grenade ? 1 : 0); }
    int weaponAmmo(int team, Weapon w) const;
    int clusterAmmo(int team) const { return weaponAmmo(team, Weapon::Cluster); }
    int hookX() const { return hookX_; }
    int hookY() const { return hookY_; }
    const Supply& supply() const {return supply_;}
    bool planted() const {return planted_;}
    bool secondShot() const {return secondShot_;}
    int peckLeft() const {return (peckBudget_+kFp-1)/kFp;}
    bool pecking() const { return pecking_; }
    int forecastImpact(Projectile shot) const;
    int waterHits() const { return waterHits_; }
    bool slapHit() const { return lastSlapHit_; }
    int fireCount() const { return fireCount_; }
    int firedWeapon() const { return firedWeapon_; }
    int shotgunShots() const { return shotgunShots_; }
    int shotsLeft() const { return shotsLeft_; }
    int turnsPlayed() const { return turnsPlayed_; }
    bool solid(int x, int y) const;
    bool sheltered(const Pigeon& b) const;
    bool exposed(int x,int y) const;
    const auto& districts() const {return districts_;}
    const auto& blocks() const {return blocks_;}
    int waterY() const {return waterY_;}
    int edge() const {return edge_;}
    int strikeX() const {return strikeX_;}
    int strikeY() const {return strikeY_;}
    int nextSupplyTurn() const {return nextSupplyTurn_;}
    int peckRemainingFp() const {return peckBudget_;}

private:
    void addShade();
    void generateTerrain();
    void generateIsland();
    void generateDistrict();
    void stepEnvironment();
    int waterY_=kWaterY,edge_=0,strikeX_=-1,strikeY_=0;
    std::vector<std::array<int,3>> districts_; // left, exclusive right, roof
    std::vector<std::array<int,5>> blocks_; // x, y, width, height, material
    std::vector<int> starts_;
    void spawnPigeons();
    void spawnInitialMines();
    void startTurn(uint8_t team);
    void advanceTurn();
    void handleControlInput(int in, int prevIn);
    void stepAi();
    void fireCurrentWeapon(int power, int column=-1, int direction=0);
    void stepProjectiles();
    void stepAirdrops();
    void stepMines();
    void stepPigeons();
    void stepAnimations();
    bool stride(int& x, int& y, int dir) const;
    bool clearRun(int x, int y, int dir) const;
    bool explode(int cx, int cy, int radius, int maxDmg, int knockback, BlastKind kind, int directHitIdx = -1, int pushDirection = 0);
    void carveCrater(int cx, int cy, int radius, BlastKind kind);
    void damagePigeon(Pigeon& p, int dmg);
    void creditEnemyDamage(int dmg);
    void checkEndConditions();
    int  aliveCount(uint8_t team) const;
    bool allSettled() const;

    Params params_;
    gk::Rng rng_;
    Env env_ = Env::Island;

    std::array<uint32_t, kTerrainWords> terrain_{};
    std::array<uint16_t, kW> heightmap_{};
    std::vector<Crater> craters_;
    std::vector<Blast> blasts_;
    std::vector<Pigeon> pigeons_;
    std::vector<Projectile> projectiles_;
    std::vector<Mine> mines_;
    std::vector<AirdropRun> airdrops_;

    int64_t tick_ = 0;
    int64_t chunks_ = 0;
    std::vector<gk::Queued> queue_;
    int32_t damageBank_ = 0;
    int32_t hpPerChunk_ = 20;
    int32_t totalEnemyDamage_ = 0;

    bool over_ = false;
    bool won_ = false;
    std::string why_;

    Phase phase_ = Phase::Turn;
    uint8_t activeTeam_ = 0;
    int activePigeon_ = 0;
    int teamCursor_[2] = {-1, -1};
    int clusterAmmo_[2] = {2, 2};
    int mineAmmo_[2] = {3, 3}, heavyAmmo_[2]={0,0};
    Supply supply_;
    int nextSupplyTurn_=0;
    void stepSupply();
    bool planted_=false, secondShot_=false;
    int peckBudget_=0, peckTicks_=0;
    int airdropAmmo_[2] = {1, 1};
    int kamikazeAmmo_[2] = {2, 2};
    int wind_ = 0;
    int turnTicks_ = 0;
    void finishAttack();
    void releaseHook();
    void useHook(Pigeon& p,int in,int rising);
    void peck(Pigeon& p,int in);
    int hookX_=-1, hookY_=0, ropeLength_=0;
    bool pecking_=false;
    int settleTicks_ = 0;
    int tideTicks_ = 0;
    int turnsPlayed_ = 0;

    Weapon weapon_ = Weapon::Poozooka;
    int fuseSec_ = 2;
    int waterHits_=0;
    bool lastSlapHit_ = false;
    int fireCount_=0, firedWeapon_=-1;
    int shotgunShots_ = 0;
    int shotsLeft_ = 1;
    bool charging_ = false;
    int charge_ = 0;

    int lastInput_ = 0;
    int prevInput_ = 0;

    int turned_ = 0;                    // ticks the aim has turned one way, negative downwards
    int walked_ = 0;                    // ticks the active bird has walked one way
    int aiWait_ = 0;
    int aiTargetDeg_ = 45;
    int aiTargetPower_ = 60;
    int aiWalkTicks_ = 0;
    int8_t aiWalkDir_ = 0;
    bool aiPlanned_ = false;
};

gk::Spec spec();

} // namespace coo_d_etat
