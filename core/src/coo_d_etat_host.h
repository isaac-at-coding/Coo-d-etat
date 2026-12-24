#pragma once
#include <functional>
#include <memory>
#include <string>
#include "host.h"
#include "mp.h"

namespace coo_d_etat {
class Duel;
namespace duel { class Sent; }
class MatchHost final : public gk::Host {
    gk::HostConfig practiceConfig_;
    std::shared_ptr<Duel> duel_;
    std::function<std::unique_ptr<gk::mp::Net>()> mpNet_;
    std::function<std::string(const std::string&)> mpOutcome_;
    std::function<std::string()> dataDir_;
    std::shared_ptr<gk::Host> practice_;
    std::shared_ptr<duel::Sent> sent_;   // online messages of all matches
    void setDuel(std::shared_ptr<Duel> next);
public:
    MatchHost(const gk::HostConfig& cfg,std::function<std::unique_ptr<gk::mp::Net>()> mpNet,std::function<std::string(const std::string&)> mpOutcome)
        :gk::Host(cfg),practiceConfig_(cfg),mpNet_(std::move(mpNet)),mpOutcome_(std::move(mpOutcome)),dataDir_(cfg.dataDir){
        practiceConfig_.claimer={};
        practiceConfig_.dataDir={};
        practiceConfig_.scoreTransport={};
    }
    ~MatchHost();
    std::string snapshot();   // gk::Host's, and "rejoin": the invite of an online match that was cut off
    std::string newGame(const std::string& options);
    std::string call(const std::string& method,const std::vector<std::string>& args);
    std::string frame(const std::string& id,const std::string& input){return call("frame",{id,input});}
    std::string abandon(const std::string& id){return call("abandon",{id});}
    std::string record(const std::string& id){return call("record",{id});}
    std::string checkRecord(const std::string& seed,const std::string& data){return call("checkRecord",{seed,data});}
};

std::unique_ptr<MatchHost> makeHost(
    std::function<std::string()> dataDir = {},
    std::function<std::unique_ptr<gk::ScoreTransport>()> transport = {},
    std::function<std::unique_ptr<gk::Claimer>()> claimer = {},
    // Online matches (gk::mp): the network they run on.
    std::function<std::unique_ptr<gk::mp::Net>()> mpNet = {},
    // What became of a message that network took: "" = not known yet, "sent", or what went wrong.
    std::function<std::string(const std::string& id)> mpOutcome = {}
);
} // namespace coo_d_etat
