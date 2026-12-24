// Offline only. No registration, network requests, or real account material.
#include "bot.h"
#include "claim.h"
#include "testkit.h"
#include <cassert>
#include <cstdio>
#include <sodium.h>

using namespace gk;
using nlohmann::json;
int main(){
    if(sodium_init()<0)return 1;
    const auto sp=coo_d_etat::spec();
    const coo_d_etat::Params params;
    test::Options opts;
    opts.params=params.toJson();
    opts.bot=coo_d_etat::bot;
    opts.botEvery=coo_d_etat::kBotEvery;
    opts.digestTicks=90;
    Beacon beacon;
    beacon.id=4242;
    beacon.tsMs=1000000;
    Claim c;
    c.game=sp.id;
    c.rulesVersion=sp.rulesVersion;
    c.beaconId=beacon.id;
    unsigned char sk[64],action[32]={1};
    crypto_sign_keypair(c.pub,sk);
    std::string seed;
    // Find a completed win before doing the full proof calculation.
    for(int i=0;i<40;++i){
        randombytes_buf(beacon.hash,32);
        seed=gameSeed(sp.id,beacon,c.pub);
        if(test::play(sp,seed,opts).won)break;
        seed.clear();
    }
    assert(!seed.empty());
    opts.pow=Pow{};
    printf("Default solo rules v%d, %lld chunks, %d bits, %zu KiB\n",sp.rulesVersion,(long long)params.goalChunks,opts.pow.bits,opts.pow.memKiB);
    fflush(stdout);
    auto played=test::play(sp,seed,opts);
    assert(played.won);
    c.record=played.rec.toBin();
    const auto sig=signClaim(c,sk,"logos-test",action,"");
    assert(sig.size()<=kMaxClaimBytes);
    GifterConfig cfg;
    std::string why;
    json rule={{"game",sp.id},{"rulesVersion",sp.rulesVersion},{"params",opts.params},{"pow",opts.pow.toJson()},
               {"minChunks",params.goalChunks},{"minTicks",params.minTicks}};
    assert(GifterConfig::fromJson({{"games",json::array({rule})}},cfg,why));
    auto lookup=[&](uint64_t id,Beacon& b,std::string&,bool& unavailable){
        unavailable=false;b=beacon;return id==beacon.id;
    };
    int64_t now=beacon.tsMs+played.ticks*1000/coo_d_etat::kTickHz+5000;
    auto check=[&](const std::vector<unsigned char>& bytes){
        json req={{"auth_type",kAuthType},{"domain","logos-test"},{"action_hex",toHex(action,32)},{"payload_hex",toHex(bytes.data(),bytes.size())}};
        return verifyClaim(req,cfg,[&](const Allowed&){return nativeVerifier(sp);},lookup,now);
    };
    auto ok=check(sig);
    assert(ok.value("ok",false) && ok.value("nullifier","")==seed);
    assert(check(sig).value("nullifier","")==seed);
    // A match played faster than its ticks: refused until it is as old as they are.
    assert(claimWaitMs(beacon,played.ticks,coo_d_etat::kTickHz,now)<=0);
    now-=60000;
    assert(!check(sig).value("ok",true));
    assert(claimWaitMs(beacon,played.ticks,coo_d_etat::kTickHz,now)==60000);
    now+=60000;
    auto changed=sig; changed.back()^=1;
    assert(!check(changed).value("ok",true));
    action[0]^=1;
    assert(!check(sig).value("ok",true));
    action[0]^=1;
    --c.rulesVersion;
    assert(!check(signClaim(c,sk,"logos-test",action,"")).value("ok",true));
    ++c.rulesVersion;
    c.record.pop_back();
    assert(!check(signClaim(c,sk,"logos-test",action,"")).value("ok",true));
    sodium_memzero(sk,sizeof sk);
    printf("Native claim accepted (%zu/%zu bytes), stable nullifier, invalid signature/action/version/record rejected\n",sig.size(),kMaxClaimBytes);
}
