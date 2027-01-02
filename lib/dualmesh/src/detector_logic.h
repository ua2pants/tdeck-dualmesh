// SPDX-License-Identifier: MIT
// DualMesh / T.A.S.K. Deck – Detector hit store, Follower alert scoring,
// My Devices ignore list, Learn session, and GPS-walk RSSI gradient estimator.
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
  uint32_t wall_ts = 0;     // optional epoch seconds (0 = unknown)
};

enum FollowerSendTo : uint8_t {
  FollowerSendPublic = 0,
  FollowerSendTeam = 1,
  FollowerSendContacts = 2
};

enum FollowerSens : uint8_t {
  FollowerSensLow = 0,
  FollowerSensMed = 1,
  FollowerSensHigh = 2
};

struct FollowerConfig {
  bool enabled = true;
  uint8_t sensitivity = FollowerSensMed;  // 0=Low, 1=Med, 2=High
  uint8_t min_places = 3;                 // distinct places >= 150m apart
  uint16_t min_dist_m = 500;              // min straight-line span between farthest places
  uint16_t min_time_min = 10;             // min minutes from oldest to newest place in window
  uint16_t window_min = 60;               // rolling lookback window (minutes)
  bool auto_send = false;                 // default OFF
  bool sound = true;                      // default ON (short sharp triple beep)
  uint8_t send_to = FollowerSendPublic;   // default PUBLIC

  void applySensitivity(uint8_t sens) {
    sensitivity = sens > uint8_t(FollowerSensHigh) ? uint8_t(FollowerSensMed) : sens;
    if (sensitivity == FollowerSensLow) {
      min_places = 4; min_dist_m = 1000; min_time_min = 15;
    } else if (sensitivity == FollowerSensHigh) {
      min_places = 2; min_dist_m = 300; min_time_min = 5;
    } else {
      min_places = 3; min_dist_m = 500; min_time_min = 10;
    }
  }
};

struct DetPlace {
  int32_t lat_e7 = 0;
  int32_t lon_e7 = 0;
  uint32_t seen_ms = 0;
  uint32_t wall_ts = 0;
  int8_t rssi = -100;
};

struct DetRecord {
  static constexpr int kMaxPlaces = 8;

  uint32_t id_hash = 0;
  uint8_t mac[6] = {};
  DetCategory cat = CatTracker;
  DetConfidence conf = ConfLow;
  DetSource src = SrcBle;
  bool rotating_mac = false;
  bool low_conf_link = false;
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
  float max_travel_m = 0.0f;  // max pairwise span between places in window
  float trail_m = 0.0f;       // accumulated GPS trail distance between sightings

  DetPlace places[kMaxPlaces] = {};
  int place_count = 0;

  int8_t last_rssi = -100;
  int8_t peak_rssi = -100;
  uint32_t hit_count = 0;
  bool following = false;
  bool following_alerted = false;
  bool alert_pending = false;
  bool ignored = false;
  uint32_t dismissed_until_ms = 0;
};

// Distance in meters between two lat/lon points in 1e-7 degrees.
float gpsDistanceMeters(int32_t lat1_e7, int32_t lon1_e7, int32_t lat2_e7, int32_t lon2_e7);

// Format short 4-hex display ID like "#3C9A".
void fmtShortId(uint32_t id_hash, char* out, size_t n);

// Determines whether the user is moving based on GPS speed (>1.5 mph for 10 s)
// or displacement (>150 m from stationary anchor within 5 min).
class MovingDetector {
 public:
  static constexpr float kMoveSpeedKmh = 2.414f;    // ~1.5 mph
  static constexpr float kStillSpeedKmh = 1.609f;   // ~1.0 mph
  static constexpr uint32_t kMoveHoldMs = 10000u;   // 10 s sustained speed
  static constexpr uint32_t kStillHoldMs = 60000u;  // 60 s below 1 mph -> stationary
  static constexpr float kMoveDispM = 150.0f;       // >150 m displacement
  static constexpr uint32_t kDispWindowMs = 5u * 60u * 1000u;
  static constexpr float kMaxPlausibleKmh = 250.0f; // reject GPS jumps

  void reset();
  // Returns true if currently moving. If !gps.valid, moving becomes false.
  bool update(const DetGpsSample& gps, uint32_t now_ms);
  bool isMoving() const { return moving_; }
  bool hasGps() const { return has_gps_; }

 private:
  bool moving_ = false;
  bool has_gps_ = false;
  bool has_last_ = false;
  int32_t last_lat_e7_ = 0;
  int32_t last_lon_e7_ = 0;
  uint32_t last_ms_ = 0;

  bool has_anchor_ = false;
  int32_t anchor_lat_e7_ = 0;
  int32_t anchor_lon_e7_ = 0;
  uint32_t anchor_ms_ = 0;

  uint32_t fast_since_ms_ = 0;
  uint32_t slow_since_ms_ = 0;
};

struct IgnoredDevice {
  uint32_t id_hash = 0;
  uint8_t mac[6] = {};
  char name[32] = "";
  char type_str[32] = "";
  bool rotating_mac = false;
};

class IgnoreList {
 public:
  static constexpr int kMaxIgnored = 48;

  void clear() { n_ = 0; }
  int count() const { return n_; }
  const IgnoredDevice& at(int i) const { return items_[i]; }

  bool isIgnored(uint32_t id_hash, const uint8_t mac[6]) const;
  bool add(uint32_t id_hash, const uint8_t mac[6], const char* name,
           const char* type_str, bool rotating_mac);
  bool remove(int idx);
  bool removeById(uint32_t id_hash);

  // Plain-text line serialization for SD persistence (/sd/dualmesh/detector/my_devices.txt).
  // Format per line: <hex_id>\t<MAC>\t<rot 0|1>\t<name>\t<type>\n
  size_t serialize(char* out, size_t cap) const;
  void parse(const char* text);

 private:
  IgnoredDevice items_[kMaxIgnored];
  int n_ = 0;
};

struct LearnCandidate {
  uint32_t id_hash = 0;
  uint8_t mac[6] = {};
  char name[32] = "";
  char type_str[32] = "";
  bool rotating_mac = false;
  int8_t last_rssi = -100;
  bool selected = true;
};

class LearnSession {
 public:
  static constexpr int kMaxCandidates = 24;
  static constexpr float kCancelMoveM = 50.0f;

  enum State : uint8_t { Idle = 0, Scanning = 1, Review = 2, CancelledMoved = 3 };

  void start(uint32_t now_ms, uint32_t duration_ms, const DetGpsSample& gps);
  void cancel();
  void finishScan();  // move from Scanning -> Review early
  void tick(uint32_t now_ms, const DetGpsSample& gps, bool moving);
  void observe(const MatchResult& m, const uint8_t mac[6], int8_t rssi, const IgnoreList& ignores);
  int commitSelected(IgnoreList& ignores);

  State state() const { return state_; }
  uint32_t remainingMs(uint32_t now_ms) const;
  int count() const { return n_; }
  const LearnCandidate& at(int i) const { return cands_[i]; }
  void toggle(int i) { if (i >= 0 && i < n_) cands_[i].selected = !cands_[i].selected; }
  int selectedCount() const;

 private:
  State state_ = Idle;
  uint32_t start_ms_ = 0;
  uint32_t duration_ms_ = 120000u;
  bool has_origin_ = false;
  int32_t orig_lat_e7_ = 0;
  int32_t orig_lon_e7_ = 0;
  LearnCandidate cands_[kMaxCandidates];
  int n_ = 0;
};

class DetectorStore {
 public:
  static constexpr int kMaxRecords = 48;
  static constexpr float kPlaceMinDistM = 150.0f;
  static constexpr uint32_t kPlaceMinGapMs = 60u * 1000u;      // 60 s between new places
  static constexpr uint32_t kDismissSnoozeMs = 30u * 60u * 1000u;  // 30 min snooze
  static constexpr uint32_t kRotateMinGapMs = 10u * 1000u;     // never seen together (<10s)
  static constexpr uint32_t kRotateMaxGapMs = 60u * 1000u;     // disappeared within 60s
  static constexpr int8_t kRotateMaxRssiDiff = 12;

  void clear() { n_ = 0; version_++; }

  // Ingest a matched detection with follower config, moving state, and optional ignore list.
  // Sets *newly_following = true on transition into pending alert state.
  DetRecord* ingest(const MatchResult& m, const uint8_t mac[6], int8_t rssi,
                    uint32_t now_ms, const DetGpsSample& gps,
                    bool* newly_following = nullptr,
                    const FollowerConfig* cfg = nullptr,
                    bool moving = true,
                    const IgnoreList* ignores = nullptr);

  void dismissAlert(uint32_t id_hash, uint32_t now_ms);
  void markIgnored(uint32_t id_hash, bool ign);
  const DetRecord* firstPendingAlert() const;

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
