#pragma once
// The policies the bench compares, by name.
#include <string>
template <class D> void tune(D& d, const std::string& policy) {
    d.threads = false;
    if (policy == "whole") { d.pace.shot = false; d.pace.shares = 0; }        // one message a turn, as before
    else if (policy == "shot") d.pace.shares = 0;                             // the shot, then the end
    else if (policy == "one") d.pace.shares = 1;
    else if (policy == "three") { d.pace.shares = 3; d.pace.shareTicks = 120; }
    else if (policy == "stream") { d.pace.shares = 9; d.pace.shareTicks = 60; d.pace.budget = 1000; }
}
