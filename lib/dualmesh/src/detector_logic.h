// SPDX-License-Identifier: MIT
// DualMesh – Detector hit store, "Following you" tracker logic, and
// GPS-walk RSSI gradient direction estimator (no magnetometer).
#pragma once
#include <cstddef>
#include <cstdint>
#include "detector_sig.h"

namespace dm {

struct DetGpsSample {
  bool valid = false;
  int32_t lat_e7 = 0;
  int32_t lon_e7 = 0;
  float speed_kmh = 0.0f;
  float course_deg = 0.0f;  // 0..360 deg true north
};

struct DetRecord {
  uint32_t id_hash = 0;
  uint8_t mac[6] = {};
  DetCategory cat = CatTracker;
  DetConfidence conf = ConfLow;
  DetSource src = SrcBle;
  bool rotating_mac = false;
  char label[32] = "";
  char type_str[32] = "";
  char reason[64] = "";

  uint32_t first_seen_ms = 0;
  uint32_t last_seen_ms = 0;
  bool has_first_gps = false;
  int32_t first_lat_e7 = 0;
  int32_t first_lon_e7 = 0;
  int32_t last_lat_e7 = 0;
  int32_t last_lon_e7 = 0;
  float max_travel_m = 0.0f;

  int8_t last_rssi = -100;
  int8_t peak_rssi = -100;
  uint32_t hit_count = 0;
  bool following = false;
  bool following_alerted = false;
};

// Distance in meters between two lat/lon points in 1e-7 degrees.
float gpsDistanceMeters(int32_t lat1_e7, int32_t lon1_e7, int32_t lat2_e7, int32_t lon2_e7);

class DetectorStore {
 public:
  static constexpr int kMaxRecords = 48;
  static constexpr uint32_t kFollowMinMs = 10u * 60u * 1000u;  // 10 minutes
  static constexpr float kFollowMinMeters = 300.0f;            // 300 meters

  void clear() { n_ = 0; version_++; }

  // Ingest a matched detection. Returns pointer to updated/created record (or nullptr if full).
  // sets *newly_following = true on the transition into following state.
  DetRecord* ingest(const MatchResult& m, const uint8_t mac[6], int8_t rssi,
                    uint32_t now_ms, const DetGpsSample& gps,
                    bool* newly_following = nullptr);

  int count() const { return n_; }
  const DetRecord& at(int i) const { return recs_[i]; }
  DetRecord* findById(uint32_t id_hash);
  const DetRecord* findById(uint32_t id_hash) const;
  uint32_t version() const { return version_; }

 private:
  DetRecord recs_[kMaxRecords];
  int n_ = 0;
  uint32_t version_ = 0;
};

enum TrackConf : uint8_t {
  TrackConfNone = 0,
  TrackConfLow = 1,
  TrackConfMed = 2,
  TrackConfHigh = 3
};

enum TrackTrend : uint8_t {
  TrendSteady = 0,
  TrendCloser = 1,
  TrendAway = 2
};

struct TrackEstimate {
  bool has_signal = false;
  int8_t raw_rssi = -100;
  float ema_rssi = -100.0f;
  int8_t peak_rssi = -100;
  TrackTrend trend = TrendSteady;
  TrackConf dir_conf = TrackConfNone;
  float rel_angle_deg = 0.0f;  // -180..+180 relative to walking course (0 = ahead, +90 = right)
  float path_span_m = 0.0f;
  float r2 = 0.0f;
};

class TrackEstimator {
 public:
  static constexpr int kSparkCap = 32;
  static constexpr int kPathCap = 48;

  void reset();
  void addSample(int8_t rssi, uint32_t now_ms, const DetGpsSample& gps);

  TrackEstimate estimate(const DetGpsSample& current_gps) const;

  int sparkCount() const { return spark_n_; }
  int8_t sparkAt(int i) const;  // oldest = 0 .. newest = sparkCount()-1

  // Beep interval in ms scaling with smoothed signal (-95 dBm -> 1400 ms, -35 dBm -> 160 ms).
  static uint32_t beepIntervalMs(float ema_rssi);

 private:
  struct PathSample {
    float x_m;  // east meters from origin
    float y_m;  // north meters from origin
    float rssi;
  };

  bool has_sig_ = false;
  int8_t raw_rssi_ = -100;
  float ema_rssi_ = -100.0f;
  float slow_ema_ = -100.0f;
  int8_t peak_rssi_ = -100;

  int8_t spark_[kSparkCap] = {};
  int spark_head_ = 0;
  int spark_n_ = 0;

  bool has_origin_ = false;
  int32_t orig_lat_e7_ = 0;
  int32_t orig_lon_e7_ = 0;
  PathSample path_[kPathCap] = {};
  int path_head_ = 0;
  int path_n_ = 0;
};

}  // namespace dm
