// DisplayRate on the Windows display configuration (CCD). The refresh rate of a path is
// kept by Windows as a fraction (DISPLAYCONFIG_RATIONAL); DEVMODE and the window system
// round it to whole Hz, which cannot tell 59.94 from 60.
#include <windows.h>

#include <cstdint>
#include <vector>

#include "video/display_rates.h"

namespace backhaul {
namespace {

bool sameRate(const DisplayRate& a, const DISPLAYCONFIG_RATIONAL& b) {
  return std::uint64_t{a.numerator} * b.Denominator == std::uint64_t{b.Numerator} * a.denominator;
}

}  // namespace

std::vector<DisplayRate> readDisplayRates() {
  std::vector<DISPLAYCONFIG_PATH_INFO> paths;
  std::vector<DISPLAYCONFIG_MODE_INFO> modes;
  LONG result = ERROR_SUCCESS;
  do {  // the configuration can change between the two calls: ask again until it fits
    UINT32 pathCount = 0, modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) return {};
    paths.resize(pathCount);
    modes.resize(modeCount);
    result = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr);
    paths.resize(pathCount);
    modes.resize(modeCount);
  } while (result == ERROR_INSUFFICIENT_BUFFER);
  if (result != ERROR_SUCCESS) return {};

  std::vector<DisplayRate> out;
  for (const DISPLAYCONFIG_PATH_INFO& path : paths) {
    DISPLAYCONFIG_SOURCE_DEVICE_NAME source = {};
    source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
    source.header.size = sizeof(source);
    source.header.adapterId = path.sourceInfo.adapterId;
    source.header.id = path.sourceInfo.id;
    if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS) continue;  // no name: cannot be matched to a monitor
    // The signal's own vertical rate when the target mode is there; the path's otherwise.
    DISPLAYCONFIG_RATIONAL rate = path.targetInfo.refreshRate;
    const UINT32 index = path.targetInfo.modeInfoIdx;
    if (index != DISPLAYCONFIG_PATH_MODE_IDX_INVALID && index < modes.size() &&
        modes[index].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET) {
      rate = modes[index].targetMode.targetVideoSignalInfo.vSyncFreq;
    }
    const std::wstring name(source.viewGdiDeviceName);
    DisplayRate* known = nullptr;
    for (DisplayRate& r : out) {
      if (r.name == name) known = &r;
    }
    if (known == nullptr) {
      out.push_back({name, rate.Numerator, rate.Denominator});
    } else if (known->denominator != 0 && !sameRate(*known, rate)) {
      known->numerator = known->denominator = 0;  // one desktop on monitors at different rates
    }
  }
  return out;
}

}  // namespace backhaul
