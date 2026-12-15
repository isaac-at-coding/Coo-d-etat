#pragma once
#include <string>

// Plays the game's own clips from the engine: Basecamp keeps QtMultimedia away from views.
namespace coo_d_etat::sound {

// loops: 0 plays once, -1 repeats until stopped, -2 stops. The clip is <folder>/<name>.wav and
// name must be one of the game's clips. False when the clip is unknown or this system has no player.
bool clip(const std::string& folder, const std::string& name, int loops, int impactTicks=0);

// The view is still drawing. Without this for a while everything falls silent, until it returns.
void alive();

void stopAll();

}
