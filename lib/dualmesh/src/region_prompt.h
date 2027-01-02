// SPDX-License-Identifier: MIT
// One-time prompt: Meshtastic left on EU_868 while MeshCore is USA or GPS is in North America.
#pragma once
#include <cstdint>
#include <cstring>

namespace dm {
namespace regionprompt {

inline bool meshcoreIsUsa(const char* preset) {
  return preset && std::strcmp(preset, "USA") == 0;
}

// Rough North America box: Alaska through Panama, including Canada, the US and Mexico.
inline bool inNorthAmerica(int32_t lat_e7, int32_t lon_e7) {
  const int32_t lat = lat_e7 / 10000000;
  const int32_t lon = lon_e7 / 10000000;
  return lat >= 7 && lat <= 84 && lon >= -170 && lon <= -50;
}

inline bool shouldPrompt(bool alreadyAnswered, const char* mtRegion, const char* mcPreset,
                         bool gpsFix, int32_t lat_e7, int32_t lon_e7) {
  if (alreadyAnswered) return false;
  if (!mtRegion || std::strcmp(mtRegion, "EU_868") != 0) return false;
  if (meshcoreIsUsa(mcPreset)) return true;
  return gpsFix && inNorthAmerica(lat_e7, lon_e7);
}

}  // namespace regionprompt
}  // namespace dm
