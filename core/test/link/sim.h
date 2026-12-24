#pragma once
// Two players of an online match in simulated time: a network with latency, loss, copies, reordering
// and a slow Store, and duel.h compiled against it. Nothing here waits: an hour of play takes seconds.
// Include this instead of duel.h (it swaps the clock and the threaded player for simulated ones).
#include "coo_d_etat.h"
#include "host.h"
#include "mp.h"
#include <sodium.h>
#include <sys/stat.h>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

namespace sim {

inline int64_t now = 1800000000000;   // unix ms, moved by World::run()

struct Conditions {
    int latencyMs = 300, jitterMs = 150;   // each delivery: latency, plus up to this much
    double loss = 0, twice = 0;            // a live delivery lost; delivered twice
    int storeLagMs = 500;                  // until the Store holds a message
    int storeAnswerMs = 700;               // until a Store query is answered
    double storeSilent = 0;                // a Store query nobody answers (asked again after 10 s)
    int subscribeLagMs = 1100;             // Delivery in Edge mode: a new subscription hears nothing before this
    int sendMs = 0;                        // how long Net::send holds its caller (a proof, a slow node)
};

struct Network {
    Conditions c;
    std::mt19937_64 rng;
    std::multimap<int64_t, std::function<void()>> queue;
    struct Stored { std::string topic, bytes; int64_t at; };
    std::vector<Stored> store;
    struct Sub { int net; std::string topic; gk::mp::Net::OnMessage on; int64_t from; };
    std::vector<Sub> subs;
    struct Side { int64_t messages = 0, looks = 0, bytes = 0, largest = 0, busyUntil = 0; bool offline = false; std::vector<int64_t> at; };
    std::map<int, Side> sides;
    std::function<void(int net, const std::string& bytes)> onSend;
    int nets = 0;

    explicit Network(Conditions conditions, uint64_t seed) : c(conditions), rng(seed) {}
    bool chance(double p) { return p > 0 && std::uniform_real_distribution<double>(0, 1)(rng) < p; }
    void after(int64_t ms, std::function<void()> f) { queue.emplace(now + ms, std::move(f)); }
    void run() {
        while (!queue.empty() && queue.begin()->first <= now) {
            auto f = std::move(queue.begin()->second);
            queue.erase(queue.begin());
            f();
        }
    }
    void put(int from, const std::string& topic, const std::string& bytes) {
        if (onSend) onSend(from, bytes);
        const int64_t at = now;
        after(c.storeLagMs, [this, topic, bytes, at] { store.push_back({topic, bytes, at}); });
        std::vector<int> to;
        for (auto& s : subs) if (s.topic == topic && s.net != from) to.push_back(s.net);
        for (int net : to) {
            if (chance(c.loss)) continue;
            for (int copies = chance(c.twice) ? 2 : 1; copies > 0; copies--) {
                const int64_t d = c.latencyMs + (c.jitterMs ? (int64_t)(rng() % (uint64_t)c.jitterMs) : 0);
                after(d, [this, net, topic, bytes] {
                    if (sides[net].offline) return;
                    for (auto& s : subs) if (s.net == net && s.topic == topic && now >= s.from) { auto on = s.on; on(bytes); return; }
                });
            }
        }
    }
};

struct Link : gk::mp::Net {
    std::shared_ptr<Network> n;
    int id;
    explicit Link(std::shared_ptr<Network> network, int fixed = -1) : n(std::move(network)), id(fixed >= 0 ? fixed : n->nets++) {}
    ~Link() override { n->subs.erase(std::remove_if(n->subs.begin(), n->subs.end(), [this](auto& s) { return s.net == id; }), n->subs.end()); }
    void subscribe(const std::string& topic, OnMessage on) override { n->subs.push_back({id, topic, std::move(on), now + n->c.subscribeLagMs}); }
    bool send(const std::string& topic, const std::string& bytes, std::string& why) override {
        auto& s = n->sides[id];
        s.busyUntil = std::max(s.busyUntil, now) + n->c.sendMs;
        if (s.offline) { why = "offline"; return false; }
        s.messages++;
        s.bytes += (int64_t)bytes.size();
        s.largest = std::max(s.largest, (int64_t)bytes.size());
        s.at.push_back(now);
        n->put(id, topic, bytes);
        return true;
    }
    // Like LivePlayer's fetch thread: asked now, answered later, asked again when nobody answers.
    bool history(const std::string& topic, int64_t since, OnMessage on) override {
        n->sides[id].looks++;
        std::weak_ptr<Network> w = n;
        const int me = id;
        auto ask = std::make_shared<std::function<void()>>();
        *ask = [w, me, topic, since, on, ask] {
            auto net = w.lock();
            if (!net || std::none_of(net->subs.begin(), net->subs.end(), [&](auto& s) { return s.net == me; })) return;
            if (net->sides[me].offline || net->chance(net->c.storeSilent)) { net->after(10000, *ask); return; }
            std::vector<std::string> got;
            for (size_t i = net->store.size(); i-- > 0;) if (net->store[i].topic == topic && net->store[i].at >= since) got.push_back(net->store[i].bytes);
            for (auto& b : got) on(b);
        };
        n->after(n->c.storeAnswerMs, *ask);
        return true;
    }
};

// LivePlayer without its threads: messages arrive when the network says, tick() comes from run().
class Player {
public:
    Player(gk::mp::Spec spec, gk::mp::Key key, std::unique_ptr<gk::mp::Net> net, std::string dir, gk::mp::Player::Clock = nullptr)
        : player_(std::move(spec), key, std::move(net), std::move(dir), [] { return now; }) { all().insert(this); }
    ~Player() { all().erase(this); }
    template <class F> auto with(F&& f) { return f(player_); }
    static std::set<Player*>& all() { static std::set<Player*> s; return s; }
    static void tickAll() { for (auto* p : std::set<Player*>(all())) if (all().count(p)) p->player_.tick(); }
private:
    gk::mp::Player player_;
};

}  // namespace sim

namespace std::chrono {
struct sim_clock {
    using duration = milliseconds;
    using rep = duration::rep;
    using period = duration::period;
    using time_point = chrono::time_point<sim_clock>;
    static time_point now() { return time_point(milliseconds(sim::now)); }
};
}
namespace gk::mp { using SimPlayer = ::sim::Player; }
#define LivePlayer SimPlayer
#define system_clock sim_clock
#include "duel.h"
#undef system_clock
#undef LivePlayer
