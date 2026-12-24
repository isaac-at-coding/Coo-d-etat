#pragma once
// What the tests set on a match, and the policies the bench compares, by name.
#include <cstdio>
#include <string>

#ifdef COO_TUNE
template <class D> void tune(D& d, const std::string& policy) {
    d.threads = false;                                                        // simulated time has one thread
    if (int least; std::sscanf(policy.c_str(), "least%d", &least) == 1) d.policy.least = least;
    if (policy == "whole") { d.policy.shot = false; d.policy.shares = 0; }    // one message a turn
    else if (policy == "shot") d.policy.shares = 0;                           // the shot, then the end
    // "5x36*125s7+200/10w450b45d40l240r90-110m60": at most five pieces, the first after 36 ticks, the later ones after 1.25
    // times more each, sooner after 7 tenths of that where the bird stands, the film held
    // for 200 ms; a piece when the player stops for 10 ticks; pauses up to 450 ms longer; 45 messages in ten
    // minutes; 40 damage a turn; double speed when 240 ticks behind; the film 90 % as fast when it may run out, 110 %
    // when it is late; one piece a turn at most from 60 messages on
    else if (int n, first, growth, stand, hold, quiet, wait, budget, damage, late, slow, quick, reserve; !policy.empty() &&
             std::sscanf(policy.c_str(), "%dx%d*%ds%d+%d/%dw%db%dd%dl%dr%d-%dm%d", &n, &first, &growth, &stand, &hold, &quiet, &wait, &budget, &damage, &late, &slow, &quick, &reserve) == 13) {
        d.policy.frugalAt = reserve;
        d.policy.slow = slow / 100.; d.policy.quick = quick / 100.;
        d.policy.damage = damage; d.policy.lateTicks = late;
        d.policy.shares = n; d.policy.firstTicks = first; d.policy.growth = growth / 100.; d.policy.standing = stand; d.policy.holdMs = hold; d.policy.quietTicks = quiet; d.policy.waitMs = wait; d.policy.budget = budget;
    }
}
// hurry: these players end their turn as soon as they may, and hold fast-forward all the time.
template <class D, class C> auto drawn(D& d, int input, const C& cfg, bool hurry = false) {
    return d.frame(input, hurry && d.game().phase() == coo_d_etat::Phase::Retreat, hurry, cfg);
}
#else
template <class D, class C> auto drawn(D& d, int input, const C& cfg, bool = false) { return d.frame(input, cfg); }   // 0.8.0
#endif
