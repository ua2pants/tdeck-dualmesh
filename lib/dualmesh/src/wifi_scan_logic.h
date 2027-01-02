// SPDX-License-Identifier: MIT
// T.A.S.K. Deck - pure logic for the user-initiated Wi-Fi network scan (host-testable).
//
// The Arduino WiFi scan API is one global async scan shared by every user of the radio
// (the WiFi screen, the detector/follower background scan, the RF Scan Wi-Fi tab).
// These helpers decide who owns a scan and turn raw scan results into the list shown
// on the WiFi screen (hidden SSIDs kept, duplicates merged, strongest first).
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace dm {
namespace wifiscan {

// Same values as Arduino's WiFiScan: -1 = still running, -2 = failed / not started.
constexpr int kRunning = -1;
constexpr int kFailed = -2;

// Result of asking the driver to start an async scan.
enum class StartResult : uint8_t {
  Started,    // our scan is now running
  Busy,       // somebody else's scan is running; nothing of ours was started
  Failed,     // driver refused (e.g. WiFi not in STA mode, or connecting)
};

// scanNetworks(async=true) returns WIFI_SCAN_RUNNING both when it started our scan AND
// when another scan was already running. Only the first case means we own the scan.
inline StartResult classifyStart(bool other_scan_running, int ret) {
  if (other_scan_running) return StartResult::Busy;
  if (ret == kRunning || ret >= 0) return StartResult::Started;
  return StartResult::Failed;
}

enum class Poll : uint8_t { Running, Done, Failed };

// Classify scanComplete() for a scan we own.
inline Poll classifyPoll(int n) {
  if (n == kRunning) return Poll::Running;
  if (n >= 0) return Poll::Done;
  return Poll::Failed;
}

struct Ap {
  char ssid[33];
  uint8_t bssid[6];
  int8_t rssi;
  uint8_t channel;
  bool secure;
  bool hidden;  // empty SSID (the AP does not broadcast its name)
  uint8_t auth = 0;   // wifi_auth_mode_t from the scan
  uint8_t phy = 0;    // bit0 11b, bit1 11g, bit2 11n
};

inline bool ssidIsHidden(const char* ssid) {
  if (!ssid || !ssid[0]) return true;
  for (const char* p = ssid; *p; ++p)
    if (*p != ' ') return false;
  return true;  // all spaces: shown like a hidden network
}

// Insert one raw result into a list kept sorted by RSSI (strongest first).
// Named networks with the same SSID are merged (strongest kept). Hidden networks are
// kept separately per BSSID. Returns the new count.
inline int insertAp(Ap* list, int n, int cap, const Ap& in) {
  Ap e = in;
  e.hidden = ssidIsHidden(e.ssid);
  if (e.hidden) e.ssid[0] = 0;
  for (int i = 0; i < n; ++i) {
    const bool same = e.hidden ? (list[i].hidden && std::memcmp(list[i].bssid, e.bssid, 6) == 0)
                               : (!list[i].hidden && std::strcmp(list[i].ssid, e.ssid) == 0);
    if (!same) continue;
    if (e.rssi <= list[i].rssi) return n;
    // Replace and re-sort below.
    for (int k = i; k + 1 < n; ++k) list[k] = list[k + 1];
    --n;
    break;
  }
  if (n >= cap) {
    // Full: drop the weakest if the new one is stronger.
    if (n == 0 || e.rssi <= list[n - 1].rssi) return n;
    --n;
  }
  int pos = n;
  while (pos > 0 && list[pos - 1].rssi < e.rssi) {
    list[pos] = list[pos - 1];
    --pos;
  }
  list[pos] = e;
  return n + 1;
}

// Label for the list: hidden networks show "(hidden) xx:xx:xx" (last 3 BSSID bytes).
inline void apLabel(const Ap& a, char* out, int n) {
  if (!a.hidden) {
    std::snprintf(out, size_t(n), "%s", a.ssid);
    return;
  }
  std::snprintf(out, size_t(n), "(hidden) %02X:%02X:%02X", a.bssid[3], a.bssid[4], a.bssid[5]);
}

// Retry policy for a user scan that could not start or failed.
// Up to kMaxAttempts tries, kRetryGapMs apart; after that show the failure message.
constexpr int kMaxAttempts = 3;
constexpr uint32_t kRetryGapMs = 700;
constexpr uint32_t kScanTimeoutMs = 15000;  // hard timeout for one user scan

inline bool shouldRetry(int attempts_done) { return attempts_done < kMaxAttempts; }

}  // namespace wifiscan
}  // namespace dm
