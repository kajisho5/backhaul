#include "video/display_rates.h"

namespace backhaul {
// Outside Windows there is no exact reading: the caller uses the window system's rounded figure.
std::vector<DisplayRate> readDisplayRates() { return {}; }
}  // namespace backhaul
