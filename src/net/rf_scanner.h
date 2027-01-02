// SPDX-License-Identifier: MIT
// DualMesh – 915 MHz SX1262 passive spectrum/waterfall scanner + 2.4 GHz Wi-Fi channel scanner.
// 915 MHz sweep runs inside radioTask while RadioScheduler is cleanly paused (no TX during scan).
// SOS or leaving the screen immediately stops the scan and restores the mesh radio.
#pragma once
#include <cstdint>

namespace dm {

class Sx1262Hal;

class RfScanner {
 public:
  static constexpr uint32_t kStartHz = 902000000u;
  static constexpr uint32_t kStepHz = 200000u;  // 200 kHz steps across 902..928 MHz
  static constexpr int kBins = 130;             // 902.0 .. 927.8 MHz
  static constexpr int kWfRows = 48;            // scrolling waterfall history
  static constexpr uint32_t kRadioNotifyBit = 1u << 28;

  void setPresetFreqs(uint32_t mt_hz, uint32_t mc_hz) {
    mt_freq_hz_ = mt_hz;
    mc_freq_hz_ = mc_hz;
  }
  uint32_t mtFreqHz() const { return mt_freq_hz_; }
  uint32_t mcFreqHz() const { return mc_freq_hz_; }

  // Called from loop() / UI
  void setRadioTaskHandle(void* task_handle) { radio_task_ = task_handle; }
  void start915();
  void stop915();
  void emergencyStopForSos();
  void setPaused(bool p) { paused_ = p; }
  bool paused() const { return paused_; }
  bool active915() const { return active_915_; }
  bool radioInScan() const { return radio_in_scan_; }

  // Called ONLY from radioTask()
  void runSweepStepFromRadioTask(Sx1262Hal& hal, const volatile bool& sos_flag);
  void setRadioInScan(bool v) { radio_in_scan_ = v; }

  // Read-only snapshots for UI
  int8_t spectrumBin(int i) const { return (i >= 0 && i < kBins) ? spec_[i] : -115; }
  // row 0 = newest, kWfRows-1 = oldest
  int8_t waterfallCell(int row, int bin) const;
  uint32_t sweepSeq() const { return sweep_seq_; }

  // Wi-Fi 2.4 GHz channel 1..13 scan (called from loop())
  void startWifi();
  void stopWifi();
  void tickWifi();
  // While the WiFi screen scans/connects, RF Scan's Wi-Fi scans are paused (v3.2.1).
  void setWifiHold(bool hold);
  bool wifiActive() const { return wifi_active_; }
  uint8_t wifiChCount(int ch1_13) const {
    return (ch1_13 >= 1 && ch1_13 <= 13) ? wifi_cnt_[ch1_13 - 1] : 0;
  }
  int8_t wifiChMaxRssi(int ch1_13) const {
    return (ch1_13 >= 1 && ch1_13 <= 13) ? wifi_rssi_[ch1_13 - 1] : -100;
  }
  uint16_t wifiTotal() const { return wifi_total_; }
  uint32_t wifiSeq() const { return wifi_seq_; }

 private:
  void notifyRadio();

  void* radio_task_ = nullptr;
  volatile bool active_915_ = false;
  volatile bool paused_ = false;
  volatile bool radio_in_scan_ = false;

  uint32_t mt_freq_hz_ = 906875000u;
  uint32_t mc_freq_hz_ = 910525000u;

  int8_t spec_[kBins] = {};
  int8_t wf_[kWfRows][kBins] = {};
  uint32_t wf_head_ = 0;
  volatile uint32_t sweep_seq_ = 0;

  bool wifi_active_ = false;
  bool wifi_scanning_ = false;
  bool wifi_hold_ = false;
  bool wifi_was_off_ = false;
  uint32_t wifi_next_ms_ = 0;
  uint8_t wifi_cnt_[13] = {};
  int8_t wifi_rssi_[13] = {};
  uint16_t wifi_total_ = 0;
  uint32_t wifi_seq_ = 0;
};

}  // namespace dm
