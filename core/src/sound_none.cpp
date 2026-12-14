#include "sound.h"

// No player for this system yet: the view stays silent.
namespace coo_d_etat::sound {
bool clip(const std::string&, const std::string&, int) { return false; }
void alive() {}
void stopAll() {}
}
