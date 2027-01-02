// SPDX-License-Identifier: MIT
// T.A.S.K. Deck - Wi-Fi connect fallback ladder (v3.2.4).
// Rungs:
//  0 plain: WiFi.mode(STA) + WiFi.begin(ssid, pass), no security overrides
//  1 PMF capable, SAE PWE both
//  2 SAE hunt-and-peck only, PMF capable
//  3 WPA2-PSK: PMF not capable, threshold WPA2
//  4 lock to the scanned BSSID and channel, all-channel scan
#pragma once
#include <cstdint>

namespace dm {
namespace wifiladder {

constexpr int kRungs = 5;

inline bool shouldAdvance(uint16_t reason) {
  return reason == 2 || reason == 15 || reason == 204 || reason == 202;
}

struct Ladder {
  uint8_t order[kRungs] = {0, 1, 2, 3, 4};
  int step = 0;

  void begin(int preferred) {
    if (preferred < 0 || preferred >= kRungs) preferred = 0;
    int n = 0;
    order[n++] = uint8_t(preferred);
    for (int r = 0; r < kRungs; ++r)
      if (r != preferred) order[n++] = uint8_t(r);
    step = 0;
  }

  int rung() const { return order[step]; }

  bool advance() {
    if (step + 1 >= kRungs) return false;
    ++step;
    return true;
  }
};

inline const char* rungName(int rung) {
  switch (rung) {
    case 0: return "plain WiFi.begin";
    case 1: return "PMF capable, SAE both";
    case 2: return "SAE hunt-and-peck";
    case 3: return "WPA2-PSK, PMF off";
    case 4: return "lock BSSID/channel";
    default: return "?";
  }
}

inline const char* authName(uint8_t auth) {
  switch (auth) {
    case 0: return "open";
    case 1: return "WEP";
    case 2: return "WPA";
    case 3: return "WPA2";
    case 4: return "WPA/WPA2";
    case 5: return "WPA2-EAP";
    case 6: return "WPA3";
    case 7: return "WPA2/WPA3";
    default: return "secured";
  }
}

inline int parseRung(const char* field) {
  if (!field || field[0] < '0' || field[0] > '4' || field[1] != 0) return 0;
  return field[0] - '0';
}

}  // namespace wifiladder
}  // namespace dm
