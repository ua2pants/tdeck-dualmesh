// SPDX-License-Identifier: MIT
// T.A.S.K. Deck - Wi-Fi driver start with an internal-RAM check (v3.2.2).
// esp_wifi_init needs a large contiguous block of internal DRAM. When it cannot get it,
// Arduino logs "esp_wifi_init 257" (ESP_ERR_NO_MEM). Call wifiEnsureDriver() before any
// WiFi.mode / scanNetworks so a failure is recorded once and background code does not
// retry the init every few seconds.
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>

#include "storage/sd_log.h"

namespace dm {

inline void logInternalHeap(const char* where) {
  constexpr uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  DLOG.printf("[MEM] %s: internal free %u bytes, largest block %u bytes, min free %u bytes, PSRAM free %u KB\n",
              where, unsigned(heap_caps_get_free_size(caps)),
              unsigned(heap_caps_get_largest_free_block(caps)),
              unsigned(heap_caps_get_minimum_free_size(caps)),
              unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}

struct WifiDriverState {
  bool started = false;
  bool low_mem = false;
  uint32_t fail_ms = 0;
  uint32_t fails = 0;
};

inline WifiDriverState& wifiDriverState() {
  static WifiDriverState s;
  return s;
}

inline bool wifiDriverLowMem() { return wifiDriverState().low_mem && !wifiDriverState().started; }

// Start the Wi-Fi driver if it is not running. Background callers pass force=false and
// are refused for 60 s after a low-memory failure. A user action passes force=true.
inline bool wifiEnsureDriver(const char* who, bool force) {
  WifiDriverState& s = wifiDriverState();
  if (s.started) return true;
  if (WiFi.getMode() != WIFI_OFF) {
    s.started = true;
    s.low_mem = false;
    return true;
  }
  const uint32_t now = millis();
  if (s.low_mem && !force && uint32_t(now - s.fail_ms) < 60000u) return false;
  logInternalHeap(who);
  const bool ok = WiFi.mode(WIFI_STA);
  if (!ok || WiFi.getMode() == WIFI_OFF) {
    s.low_mem = true;
    s.fail_ms = now ? now : 1;
    ++s.fails;
    constexpr uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    DLOG.printf("[WIFI] driver did not start (%s): internal free %u, largest block %u bytes. "
                "Background retries paused for 60 s\n",
                who, unsigned(heap_caps_get_free_size(caps)),
                unsigned(heap_caps_get_largest_free_block(caps)));
    return false;
  }
  s.started = true;
  s.low_mem = false;
  logInternalHeap("after Wi-Fi driver start");
  return true;
}

}  // namespace dm
