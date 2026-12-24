#pragma once
// What the tests set on a match, and the policies the bench compares, by name.
#include <string>

#ifdef COO_TUNE
template <class D> void tune(D& d, const std::string& policy) {
    d.threads = false;                                                        // simulated time has one thread
    if (policy == "whole") { d.policy.shot = false; d.policy.shares = 0; }    // one message a turn
    else if (policy == "shot") d.policy.shares = 0;                           // the shot, then the end
    else if (policy == "one") d.policy.shares = 1;
    else if (policy == "three") { d.policy.shares = 3; d.policy.shareTicks = 120; }
    else if (policy == "stream") { d.policy.shares = 9; d.policy.shareTicks = 60; d.policy.budget = 1000; }
}
// hurry: these players end their turn as soon as they may, and hold fast-forward all the time.
template <class D, class C> auto drawn(D& d, int input, const C& cfg, bool hurry = false) {
    return d.frame(input, hurry && d.game().phase() == coo_d_etat::Phase::Retreat, hurry, cfg);
}
#else
template <class D, class C> auto drawn(D& d, int input, const C& cfg, bool = false) { return d.frame(input, cfg); }   // 0.8.0
#endif
