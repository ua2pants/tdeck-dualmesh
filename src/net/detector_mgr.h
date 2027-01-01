// SPDX-License-Identifier: MIT
// DualMesh – BLE + Wi-Fi passive detector manager, Track follower, SD CSV logger,
// and coexistence coordinator (pauses phone BLE bridge & Wi-Fi downloads during scan).
#pragma once
#include <cstdint>
#include "detector_logic.h"
#include "detector_sig.h"

namespace dm {

class Gps;
class SdStore;

class DetectorMgr {
 public:
  using VoidFn = void (*)();

  void begin(Gps* gps, SdStore* sd, VoidFn pause_net, VoidFn resume_net);
  void setBackgroundEnabled(bool on);
  bool backgroundEnabled() const { return bg_enabled_; }

  // Foreground screen open/close (Detector or Track screen)
  void setForeground(bool open);
  bool scanning() const { return running_; }

  // Track mode
  void startTrack(uint32_t id_hash);
  void stopTrack();
  bool tracking() const { return tracking_; }
  uint32_t trackedId() const { return track_id_; }
  void setBeepEnabled(bool on) { beep_on_ = on; }
  bool beepEnabled() const { return beep_on_; }
  bool markSpot();  // logs current GPS + RSSI to /sd/dualmesh/detector/spots.csv

  // Call from loop()
  void tick();

  const DetectorStore& store() const { return store_; }
  DetectorStore& store() { return store_; }
  TrackEstimate trackEstimate() const;
  const TrackEstimator& trackEstimator() const { return track_est_; }
  DetGpsSample currentGps() const;

  // Internal ingestion callback from BLE/Wi-Fi scan results
  void onBleRaw(const BleAdvInput& in);
  void onWifiRaw(const WifiFrameInput& in);

 private:
  void updateRunningState();
  void startHardwareScan();
  void stopHardwareScan();
  void logHitCsv(const DetRecord& r, const DetGpsSample& g);

  Gps* gps_ = nullptr;
  SdStore* sd_ = nullptr;
  VoidFn pause_net_ = nullptr;
  VoidFn resume_net_ = nullptr;

  DetectorStore store_;
  TrackEstimator track_est_;

  bool fg_open_ = false;
  bool bg_enabled_ = false;
  bool running_ = false;
  bool ble_inited_here_ = false;
  bool wifi_was_off_ = false;
  bool ble_busy_ = false;
  bool wifi_busy_ = false;
  uint32_t next_ble_ms_ = 0;
  uint32_t next_wifi_ms_ = 0;

  bool tracking_ = false;
  uint32_t track_id_ = 0;
  bool beep_on_ = true;
  uint32_t next_beep_ms_ = 0;
};

}  // namespace dm
