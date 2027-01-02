// SPDX-License-Identifier: MIT
// DualMesh / T.A.S.K. Deck – BLE + Wi-Fi passive detector manager, Follower alert
// coordinator, My Devices ignore list (SD persisted), Learn session, and Track follower.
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

  // Follower alert config & state
  void setFollowerConfig(const FollowerConfig& cfg);
  const FollowerConfig& followerConfig() const { return follower_cfg_; }
  bool isMoving() const { return mover_.isMoving(); }
  bool hasGpsFix() const { return currentGps().valid; }

  // Returns newly triggered alert id_hash once (and clears the wake flag).
  uint32_t takeNewAlertId();
  const DetRecord* pendingAlert() const { return store_.firstPendingAlert(); }
  void dismissAlert(uint32_t id_hash);
  bool ignoreDevice(uint32_t id_hash);
  bool removeIgnored(int idx);
  const IgnoreList& ignores() const { return ignores_; }

  // Learn my devices (default 2 min while stationary)
  void startLearn(uint32_t duration_ms = 120000u);
  void finishLearnScan();
  void cancelLearn();
  int commitLearnSelected();
  LearnSession& learn() { return learn_; }
  const LearnSession& learn() const { return learn_; }

  // Wi-Fi radio hold: while the WiFi screen scans or connects, the detector stops its
  // own Wi-Fi scans, turns promiscuous (sniffer) mode off and pauses BLE scans, so the
  // user scan has the 2.4 GHz radio to itself. Released afterwards.
  void setRadioHold(bool hold);
  bool radioHold() const { return radio_hold_; }
  // Lets the detector know whether the WiFi manager wants Wi-Fi on, so stopping the
  // detector never switches off Wi-Fi that the user turned on.
  void setWifiWantedFn(bool (*fn)()) { wifi_wanted_fn_ = fn; }

  // Foreground screen open/close (Detector, Track, or Learn screen)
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
  void loadIgnores();
  void saveIgnores();
  void handleNewFollow(const DetRecord& r);

  Gps* gps_ = nullptr;
  SdStore* sd_ = nullptr;
  VoidFn pause_net_ = nullptr;
  VoidFn resume_net_ = nullptr;

  DetectorStore store_;
  TrackEstimator track_est_;
  FollowerConfig follower_cfg_;
  IgnoreList ignores_;
  MovingDetector mover_;
  LearnSession learn_;
  uint32_t new_alert_id_ = 0;

  bool fg_open_ = false;
  bool bg_enabled_ = false;
  bool running_ = false;
  bool ble_inited_here_ = false;
  bool wifi_was_off_ = false;
  bool radio_hold_ = false;
  bool (*wifi_wanted_fn_)() = nullptr;
  bool ble_busy_ = false;
  bool wifi_busy_ = false;
  uint32_t next_ble_ms_ = 0;
  uint32_t next_wifi_ms_ = 0;
  uint32_t next_move_ms_ = 0;

  bool tracking_ = false;
  uint32_t track_id_ = 0;
  bool beep_on_ = true;
  uint32_t next_beep_ms_ = 0;
};

}  // namespace dm
