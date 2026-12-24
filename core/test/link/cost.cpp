// What the pieces of an online match cost on this machine: a step, a copy, a hash, checking a part, a received message.
#include "match.h"
#include <cstdio>
using namespace coo_d_etat;
template <class F> static double us(int n, F&& f) {
    auto t = std::chrono::steady_clock::now();
    for (int i = 0; i < n; i++) f();
    return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t).count() / n;
}
int main() {
    sim::seedRandom(9);
    Params p; p.pvp = true;
    const std::string room(64, 'a');
    CooDEtatGame g(room, p);
    volatile uint32_t sink = 0;
    printf("sizeof game %zu bytes\n", sizeof g);
    printf("copy            %8.2f us\n", us(2000, [&] { CooDEtatGame c = g; sink = sink + (uint32_t)c.tick(); }));
    printf("state hash      %8.2f us\n", us(2000, [&] { sink = sink + g.stateHash32(); }));
    // A whole match, part by part, through a Room as gk::mp does it.
    auto a = gk::mp::Key::make(), b = gk::mp::Key::make();
    gk::mp::OpenRules rules; rules.rules = duel::mpSpec().rulesVersion; rules.params = p.toJson();
    int64_t when = 1800000000000;
    const auto open = gk::mp::makeOpen(a, duel::kGame, rules, when);
    gk::mp::Room r(duel::mpSpec(), gk::mp::msgId(open));
    std::string why;
    r.add(open.dump(), when);
    r.add(r.composeRoster(a, {a.pub(), b.pub()}, when, why).dump(), when);
    Pilot pilots[2] = {Pilot(1), Pilot(2)};
    CooDEtatGame live(r.id(), p);
    double stepUs = 0; int64_t steps = 0; int parts = 0; double worst = 0;
    while (!duel::finished(live) && !r.over() && parts < 60) {
        const int t = live.turnsPlayed(), team = live.activeTeam();
        std::vector<int> keys;
        auto from = std::chrono::steady_clock::now();
        while (!duel::finished(live) && live.turnsPlayed() == t) { int k = pilots[team](live); keys.push_back(k); live.step(k, {}); }
        stepUs += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count(); steps += (int64_t)keys.size();
        const auto msg = r.compose(team ? b : a, "act", "turn", duel::encode(keys), -1, when += 1000, why).dump();
        const double t1 = us(1, [&] { r.add(msg, when); });
        worst = std::max(worst, t1);
        if (++parts % 10 == 0 || parts == 1) printf("message %3d      %8.0f us to take in (%zu bytes, %zu ticks)\n", parts, t1, msg.size(), keys.size());
    }
    printf("step            %8.2f us (%lld ticks)\n", stepUs / (double)steps, (long long)steps);
    printf("a copy again    %8.0f us\n", us(20, [&] { sink = sink + (uint32_t)r.add(r.messages().begin()->second.dump(), when).size(); }));
}
