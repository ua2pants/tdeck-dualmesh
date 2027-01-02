// SPDX-License-Identifier: MIT
#include "net/rf_scanner.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/sx1262_hal.h"
#include "storage/sd_log.h"
#include "net/wifi_driver.h"

namespace dm {

void RfScanner::notifyRadio() {
  if (radio_task_) {
    xTaskNotify(static_cast<TaskHandle_t>(radio_task_), kRadioNotifyBit, eSetBits);
  }
}

void RfScanner::start915() {
  if (!active_915_) {
    std::memset(spec_, -115, sizeof(spec_));
    std::memset(wf_, -115, sizeof(wf_));
    wf_head_ = 0;
  }
  paused_ = false;
  active_915_ = true;
  notifyRadio();
  DLOG.println("[RFSCAN] 915 MHz scan requested (pausing mesh)");
}

void RfScanner::stop915() {
  if (!active_915_) return;
  active_915_ = false;
  paused_ = false;
  notifyRadio();
  DLOG.println("[RFSCAN] 915 MHz scan stopped (resuming mesh)");
}

void RfScanner::emergencyStopForSos() {
  if (!active_915_) return;
  active_915_ = false;
  paused_ = false;
  notifyRadio();
  DLOG.println("[RFSCAN] INTERRUPTED by SOS - resuming mesh immediately");
}

void RfScanner::runSweepStepFromRadioTask(Sx1262Hal& hal, const volatile bool& sos_flag) {
  if (!active_915_ || sos_flag || paused_) return;
  int8_t row[kBins];
  for (int i = 0; i < kBins; ++i) {
    if (!active_915_ || sos_flag || paused_) return;
    const uint32_t f = kStartHz + uint32_t(i) * kStepHz;
    int16_t dbm = hal.sampleFreqRssiDbm(f);
    if (dbm < -120) dbm = -120;
    if (dbm > -25) dbm = -25;
    row[i] = int8_t(dbm);
    spec_[i] = int8_t(dbm);
    if ((i & 7) == 7) taskYIELD();
  }
  if (!active_915_ || sos_flag) return;
  const uint32_t idx = wf_head_ % kWfRows;
  std::memcpy(wf_[idx], row, kBins);
  wf_head_++;
  sweep_seq_ = sweep_seq_ + 1;
}

int8_t RfScanner::waterfallCell(int row, int bin) const {
  if (row < 0 || row >= kWfRows || bin < 0 || bin >= kBins || wf_head_ == 0) return -115;
  if (uint32_t(row) >= wf_head_) return -115;
  const uint32_t idx = (wf_head_ - 1 - uint32_t(row)) % kWfRows;
  return wf_[idx][bin];
}

void RfScanner::startWifi() {
  if (wifi_active_) return;
  wifi_active_ = true;
  paused_ = false;
  wifi_was_off_ = (WiFi.getMode() == WIFI_OFF);
  if (wifi_was_off_) {
    if (wifiEnsureDriver("RF scan", false)) WiFi.disconnect(false, false);
  }
  wifi_scanning_ = false;
  wifi_next_ms_ = 0;
  DLOG.println("[RFSCAN] Wi-Fi 2.4 GHz scan started");
}

void RfScanner::stopWifi() {
  if (!wifi_active_) return;
  wifi_active_ = false;
  if (wifi_scanning_) {
    WiFi.scanDelete();
    wifi_scanning_ = false;
  }
  if (wifi_was_off_) {
    WiFi.mode(WIFI_OFF);
    wifi_was_off_ = false;
  }
  DLOG.println("[RFSCAN] Wi-Fi 2.4 GHz scan stopped");
}

void RfScanner::setWifiHold(bool hold) {
  if (hold == wifi_hold_) return;
  wifi_hold_ = hold;
  if (hold && wifi_scanning_) {
    esp_wifi_scan_stop();
    WiFi.scanDelete();
    wifi_scanning_ = false;
  }
  if (!hold) wifi_next_ms_ = millis() + 1500;
}

void RfScanner::tickWifi() {
  if (!wifi_active_ || paused_ || wifi_hold_) return;
  const uint32_t now = millis();
  if (wifi_scanning_) {
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    wifi_scanning_ = false;
    std::memset(wifi_cnt_, 0, sizeof(wifi_cnt_));
    std::memset(wifi_rssi_, -100, sizeof(wifi_rssi_));
    wifi_total_ = 0;
    if (n > 0) {
      for (int i = 0; i < n; ++i) {
        const int ch = WiFi.channel(i);
        const int rssi = WiFi.RSSI(i);
        if (ch >= 1 && ch <= 13) {
          if (wifi_cnt_[ch - 1] < 255) wifi_cnt_[ch - 1]++;
          if (rssi > wifi_rssi_[ch - 1]) wifi_rssi_[ch - 1] = int8_t(rssi);
          wifi_total_++;
        }
      }
    }
    WiFi.scanDelete();
    wifi_seq_++;
    wifi_next_ms_ = now + 2500;
    return;
  }
  if (now >= wifi_next_ms_) {
    // Async scan, show hidden SSIDs, passive=false, 100ms/ch
    if (WiFi.getMode() == WIFI_OFF && !wifiEnsureDriver("RF scan", false)) {
      wifi_next_ms_ = now + 60000;
    } else if (WiFi.scanNetworks(true, true, false, 100) == WIFI_SCAN_RUNNING) {
      wifi_scanning_ = true;
    } else {
      wifi_next_ms_ = now + 1500;
    }
  }
}

}  // namespace dm
