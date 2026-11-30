// The refresh rate of each monitor output, read as a fraction so that 59.94Hz (60000/1001)
// and 60.00Hz can be told apart. The Windows implementation (the display configuration,
// QueryDisplayConfig) lives in display_rates_win.cpp; nothing else sees its types.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace backhaul {

struct DisplayRate {
  // The system's name of the output, as the window system gives it for the same monitor
  // (on Windows the GDI name, "\\.\DISPLAY2").
  std::wstring name;
  // The rate is numerator / denominator Hz. 0/0 when the output drives several monitors
  // (a copy of the desktop) that do not all run at the same rate: no one answer is right.
  std::uint32_t numerator = 0, denominator = 0;
};

// One entry per active output. Empty where the system cannot say (not Windows, or the
// display configuration could not be read); the caller then has only the rounded figure.
std::vector<DisplayRate> readDisplayRates();

}  // namespace backhaul
