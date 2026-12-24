#pragma once
#include <functional>
#include <memory>
#include <string>
#include "host.h"
#include "mp.h"

namespace coo_d_etat {
class Duel;
class MatchHost final : public gk::Host {
    gk::HostConfig practiceConfig_;
    std::shared_ptr<Duel> duel_;
    std::function<std::unique_ptr<gk::mp::Net>()> mpNet_;
    std::function<std::string()> dataDir_;
    std::shared_ptr<gk::Host> practice_;
public:
    MatchHost(const gk::HostConfig& cfg,std::function<std::unique_ptr<gk::mp::Net>()> mpNet)
        :gk::Host(cfg),practiceConfig_(cfg),mpNet_(std::move(mpNet)),dataDir_(cfg.dataDir){
        practiceConfig_.claimer={};
        practiceConfig_.dataDir={};
        practiceConfig_.scoreTransport={};
    }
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
    std::function<std::unique_ptr<gk::mp::Net>()> mpNet = {}
);
} // namespace coo_d_etat
