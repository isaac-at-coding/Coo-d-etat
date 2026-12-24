// What an online match costs and how long each player waits, over a simulated link.
// usage: bench [matches per line] [policy] [more settings, as JSON] [how slowly they think; below 0: always on the move]
// LINKS="usu 30%" in the environment: only those, by their first three letters
#include "match.h"
#include <cmath>
#include <cstdio>
#include <cstring>

static double mean(const std::vector<double>& v) { double s = 0; for (double x : v) s += x; return v.empty() ? NAN : s / (double)v.size(); }
static double pct(std::vector<double> v, double p) { if (v.empty()) return NAN; std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, (size_t)(p * (double)v.size()))]; }

int main(int argc, char** argv) {
    const int games = argc > 1 ? std::atoi(argv[1]) : 6;
    nlohmann::json setup = {{"pvp", true}, {"playerPigeons", 3}, {"enemyPigeons", 3}};
    if (argc > 3) setup.update(nlohmann::json::parse(argv[3]));
    if (argc > 4) { coo_d_etat::thinking = std::fabs(std::atof(argv[4])); coo_d_etat::restless = std::atof(argv[4]) < 0; }
    struct Case { const char* name; sim::Conditions c; };
    std::vector<Case> cases(6);
    cases[0] = {"good: 0.1-0.3 s", {}};           cases[0].c.latencyMs = 100; cases[0].c.jitterMs = 200;
    cases[1] = {"usual: 0.4-1 s", {}};            cases[1].c.latencyMs = 400; cases[1].c.jitterMs = 600; cases[1].c.sendMs = 300;
    cases[2] = {"slow: 2-5 s", {}};               cases[2].c.latencyMs = 2000; cases[2].c.jitterMs = 3000; cases[2].c.sendMs = 300;
    cases[3] = {"10% lost, 10% twice", {}};       cases[3].c.latencyMs = 400; cases[3].c.jitterMs = 600; cases[3].c.loss = .1; cases[3].c.twice = .1; cases[3].c.sendMs = 300;
    cases[4] = {"30% lost, Store slow", {}};      cases[4].c.latencyMs = 400; cases[4].c.jitterMs = 2600; cases[4].c.loss = .3; cases[4].c.twice = .3; cases[4].c.storeAnswerMs = 4000; cases[4].c.storeSilent = .3; cases[4].c.sendMs = 300;
    cases[5] = {"nothing live, Store only", {}};  cases[5].c.loss = 1; cases[5].c.sendMs = 300;
    printf("%-26s %5s %6s | %6s %6s %6s = %4s %4s %4s | %6s %6s %6s | %6s %6s | %5s %5s %6s %5s | %5s %5s %5s %s\n", "link", "turns", "over", "idle", "p90", "longst", "none", "some", "shot", "shot", "p90", "handov", "p90", "min/20", "msg/t",
           "msg", "bytes", "10min", "host", "guest", "store", "trouble");
    for (auto& k : cases) {
        if (const char* only = std::getenv("LINKS"); only && !std::strstr(only, std::string(k.name).substr(0, 3).c_str())) continue;
#ifdef COO_TUNE
        k.c.sendMs = 0;   // sends have their own thread
#endif
        std::vector<double> idle, longest, shot, hand, connect, join, rival, first, still, excess, afterShot, midStep, frozen;
        double turns = 0, looks = 0, before = 0, between = 0, after = 0, messages = 0, bytes = 0, length = 0; int64_t worst = 0; int over = 0; std::string trouble; double largest = 0;
        for (int i = 0; i < games; i++) {
            auto r = sim::playMatch(k.c, 100 + (uint64_t)i, setup, 0
#ifdef COO_TUNE
                , [&](coo_d_etat::Duel& d) { COO_TUNE(d, argc > 2 ? argv[2] : ""); }
#endif
            );
            auto add = [](std::vector<double>& to, const std::vector<double>& v) { to.insert(to.end(), v.begin(), v.end()); };
            // idle: both seats of each turn; the one who plays has none, so the sum is the watcher's.
            for (size_t t = 0; t + 1 < r.idle.size(); t += 2) { idle.push_back(r.idle[t] + r.idle[t + 1]); longest.push_back(std::max(r.longest[t], r.longest[t + 1])); }
            add(shot, r.shotDelay); add(rival, r.rival); add(first, r.first); add(still, r.still); add(excess, r.excess); add(afterShot, r.excessAfter); add(midStep, r.midStep); add(frozen, r.frozen); add(hand, r.handover);
            connect.push_back((double)r.connectMs); join.push_back((double)r.joinMs);
            before += r.before; between += r.between; after += r.after;
            turns += r.turns; looks += (double)r.looks; messages += (double)(r.messages[0] + r.messages[1]); bytes += (double)(r.bytes[0] + r.bytes[1]);
            length += (double)r.lengthMs; worst = std::max(worst, r.worst10min); over += r.over; largest = std::max(largest, (double)r.largest);
            if (r.over && r.hash[0] != r.hash[1]) trouble += "HASH ";
            if (r.winner[0] != r.winner[1]) trouble += "WINNER ";
            if (!r.trouble.empty()) trouble += r.trouble;
        }
        printf("%-26s %5.1f %3d/%-2d | %6.1f %6.1f %6.1f = %4.1f %4.1f %4.1f | %6.1f %6.1f %6.1f | %6.1f %6.1f | %5.2f %5.0f %6.0f %5lld | %5.1f %5.1f %5.1f %s\n", k.name, turns / games, over, games,
               mean(idle) / 1000, pct(idle, .9) / 1000, mean(longest) / 1000, before / turns / 1000, between / turns / 1000, after / turns / 1000, mean(shot) / 1000, pct(shot, .9) / 1000, mean(hand) / 1000, pct(hand, .9) / 1000,
               length / turns * 20 / 60000, messages / turns, messages / games, bytes / games, (long long)worst, mean(connect) / 1000, mean(join) / 1000, looks / turns, trouble.substr(0, 200).c_str());
        printf("%-26s rival's turn: median %.1f s, p90 %.1f; longest standstill: median %.1f s, p90 %.1f\n", "", pct(rival, .5) / 1000, pct(rival, .9) / 1000, pct(longest, .5) / 1000, pct(longest, .9) / 1000);
        auto often = [](const std::vector<double>& v) { double n = 0; for (double x : v) n += x > 500; return v.empty() ? NAN : 100 * n / (double)v.size(); };
        printf("%-26s FLOW first key to first movement %.1f s, p90 %.1f | longest standstill after it %.1f, p90 %.1f | beyond the rival's own pause: to the shot %.1f, p90 %.1f, over 0.5 s in %.0f%% of turns; after it %.1f, p90 %.1f, %.0f%% | longest stop in mid-step %.1f, p90 %.1f, worst %.1f, over 0.3 s in %.0f%% | stopped in the air %zu, worst %.1f\n", "",
               pct(first, .5) / 1000, pct(first, .9) / 1000, pct(still, .5) / 1000, pct(still, .9) / 1000, pct(excess, .5) / 1000, pct(excess, .9) / 1000, often(excess), pct(afterShot, .5) / 1000, pct(afterShot, .9) / 1000, often(afterShot),
               pct(midStep, .5) / 1000, pct(midStep, .9) / 1000, pct(midStep, 1) / 1000, 100. * (double)std::count_if(midStep.begin(), midStep.end(), [](double x) { return x > 300; }) / (double)std::max<size_t>(1, midStep.size()), frozen.size(), frozen.empty() ? 0 : pct(frozen, 1) / 1000);
        fflush(stdout);
    }
}
