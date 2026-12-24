#include "coo_d_etat_core_impl.h"
#include "coo_d_etat_host.h"
#include "delivery_scores.h"
#include "rln_claim.h"
#include "sound.h"
#include "mp_delivery.h"
#include "delivery_node.h"
#include <nlohmann/json.hpp>

// Every method is gk::Host's (shared by all gamekit games) or the game's own, registered in
// coo_d_etat_host.cpp; the module only forwards.
struct CooDEtatCorePrivate { std::unique_ptr<coo_d_etat::MatchHost> host; };

CooDEtatCoreImpl::CooDEtatCoreImpl() : d(new CooDEtatCorePrivate) {
    // The leaderboard: scores travel on this Basecamp's Logos Delivery node; the board and the
    // nickname live in this module's own data.
    d->host = coo_d_etat::makeHost([this] { return instancePersistencePath(); }, [] { return gk::deliveryTransport("coo_d_etat_core"); },
                               [] { return std::make_unique<gk::RlnClaim>("coo_d_etat_core", gk::ClaimTarget::fromEnv("COO_D_ETAT")); },
                               [] { return gk::mp::deliveryNet("coo_d_etat_core"); },
                               [](const std::string& id) { return gk::DeliveryNode::get("coo_d_etat_core").outcome(id); });
}
CooDEtatCoreImpl::~CooDEtatCoreImpl() { coo_d_etat::sound::stopAll(); delete d; }

std::string CooDEtatCoreImpl::snapshot() { return d->host->snapshot(); }
std::string CooDEtatCoreImpl::newGame(const std::string& optionsJson) { return d->host->newGame(optionsJson); }
std::string CooDEtatCoreImpl::track(const std::string& gameId) { return d->host->call("track", {gameId}); }
std::string CooDEtatCoreImpl::level(const std::string& gameId) { return d->host->call("level", {gameId}); }
std::string CooDEtatCoreImpl::frame(const std::string& gameId, const std::string& inputJson) { coo_d_etat::sound::alive(); return d->host->frame(gameId, inputJson); }
std::string CooDEtatCoreImpl::abandon(const std::string& gameId) { return d->host->abandon(gameId); }
std::string CooDEtatCoreImpl::record(const std::string& gameId) { return d->host->record(gameId); }
std::string CooDEtatCoreImpl::checkRecord(const std::string& seedHex, const std::string& recordJson) { return d->host->checkRecord(seedHex, recordJson); }
std::string CooDEtatCoreImpl::produce_auth(const std::string& requestJson) { return d->host->produceAuth(requestJson); }
std::string CooDEtatCoreImpl::verify_auth(const std::string& requestJson) { return d->host->verifyAuth(requestJson); }
std::string CooDEtatCoreImpl::postScore(const std::string& gameId) { return d->host->postScore(gameId); }
std::string CooDEtatCoreImpl::leaderboard() { return d->host->leaderboard(10); }
std::string CooDEtatCoreImpl::nickname() { return d->host->nickname(); }
std::string CooDEtatCoreImpl::setNickname(const std::string& name) { return d->host->setNickname(name); }
std::string CooDEtatCoreImpl::claim(const std::string& gameId) { return d->host->claim(gameId); }
std::string CooDEtatCoreImpl::claimStatus(const std::string& gameId) { return d->host->claimStatus(gameId); }
std::string CooDEtatCoreImpl::sound(const std::string& requestJson) {
    const auto q = nlohmann::json::parse(requestJson, nullptr, false);
    bool ok = false;
    if (q.is_object() && q.contains("folder") && q["folder"].is_string() && q.contains("name") && q["name"].is_string()
        && q.contains("loops") && q["loops"].is_number_integer())
        ok = coo_d_etat::sound::clip(q["folder"].get<std::string>(), q["name"].get<std::string>(), q["loops"].get<int>(), q.contains("impactTicks") && q["impactTicks"].is_number_integer() ? q["impactTicks"].get<int>() : 0);
    return nlohmann::json{{"ok", ok}}.dump();
}
