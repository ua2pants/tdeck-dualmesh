// SPDX-License-Identifier: MIT
#include "detector_logic.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace dm {

namespace {
constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
constexpr double kRadToDeg = 180.0 / 3.14159265358979323846;
constexpr double kMetersPerDegLat = 111320.0;

void latLonToLocalMeters(int32_t orig_lat_e7, int32_t orig_lon_e7,
                         int32_t lat_e7, int32_t lon_e7,
                         float& out_x_east, float& out_y_north) {
  const double dlat = (lat_e7 - orig_lat_e7) * 1e-7;
  const double dlon = (lon_e7 - orig_lon_e7) * 1e-7;
  const double cos_lat = std::cos((orig_lat_e7 * 1e-7) * kDegToRad);
  out_y_north = static_cast<float>(dlat * kMetersPerDegLat);
  out_x_east = static_cast<float>(dlon * kMetersPerDegLat * cos_lat);
}

float wrap180(float deg) {
  while (deg > 180.0f) deg -= 360.0f;
  while (deg <= -180.0f) deg += 360.0f;
  return deg;
}

bool macEqual(const uint8_t a[6], const uint8_t b[6]) {
  return std::memcmp(a, b, 6) == 0;
}

bool macNonZero(const uint8_t a[6]) {
  for (int i = 0; i < 6; ++i) if (a[i] != 0) return true;
  return false;
}

int hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool parseMacStr(const char* s, uint8_t out[6]) {
  std::memset(out, 0, 6);
  if (!s) return false;
  for (int i = 0; i < 6; ++i) {
    const int hi = hexNibble(s[i * 3]);
    const int lo = hexNibble(s[i * 3 + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = static_cast<uint8_t>((hi << 4) | lo);
    if (i < 5 && s[i * 3 + 2] != ':') return false;
  }
  return true;
}

void prunePlaces(DetRecord& r, uint32_t now_ms, uint32_t window_ms) {
  int keep = 0;
  for (int i = 0; i < r.place_count; ++i) {
    if (now_ms >= r.places[i].seen_ms && (now_ms - r.places[i].seen_ms) <= window_ms) {
      if (keep != i) r.places[keep] = r.places[i];
      ++keep;
    }
  }
  r.place_count = keep;
}

float maxPairwiseSpan(const DetRecord& r) {
  float best = 0.0f;
  for (int i = 0; i < r.place_count; ++i) {
    for (int j = i + 1; j < r.place_count; ++j) {
      const float d = gpsDistanceMeters(r.places[i].lat_e7, r.places[i].lon_e7,
                                        r.places[j].lat_e7, r.places[j].lon_e7);
      if (d > best) best = d;
    }
  }
  return best;
}
}  // namespace

float gpsDistanceMeters(int32_t lat1_e7, int32_t lon1_e7, int32_t lat2_e7, int32_t lon2_e7) {
  float x = 0.0f, y = 0.0f;
  latLonToLocalMeters(lat1_e7, lon1_e7, lat2_e7, lon2_e7, x, y);
  return std::sqrt(x * x + y * y);
}

void fmtShortId(uint32_t id_hash, char* out, size_t n) {
  std::snprintf(out, n, "#%04X", unsigned(id_hash & 0xFFFFu));
}

// ======================== MovingDetector ========================

void MovingDetector::reset() {
  moving_ = false;
  has_gps_ = false;
  has_last_ = false;
  has_anchor_ = false;
  fast_since_ms_ = 0;
  slow_since_ms_ = 0;
}

bool MovingDetector::update(const DetGpsSample& gps, uint32_t now_ms) {
  if (!gps.valid) {
    has_gps_ = false;
    moving_ = false;
    fast_since_ms_ = 0;
    return false;
  }
  has_gps_ = true;

  // Reject impossible GPS teleport/jumps
  if (has_last_ && now_ms > last_ms_) {
    const float dt_s = float(now_ms - last_ms_) / 1000.0f;
    const float d_m = gpsDistanceMeters(last_lat_e7_, last_lon_e7_, gps.lat_e7, gps.lon_e7);
    if (dt_s > 0.05f) {
      const float implied_kmh = (d_m / dt_s) * 3.6f;
      if (implied_kmh > kMaxPlausibleKmh && d_m > 200.0f) {
        return moving_;
      }
    }
  }
  last_lat_e7_ = gps.lat_e7;
  last_lon_e7_ = gps.lon_e7;
  last_ms_ = now_ms;
  has_last_ = true;

  if (!has_anchor_ || (now_ms >= anchor_ms_ && (now_ms - anchor_ms_) > kDispWindowMs && !moving_)) {
    anchor_lat_e7_ = gps.lat_e7;
    anchor_lon_e7_ = gps.lon_e7;
    anchor_ms_ = now_ms;
    has_anchor_ = true;
  }

  // Speed gate: >1.5 mph sustained for 10 s
  if (gps.speed_kmh >= kMoveSpeedKmh) {
    if (fast_since_ms_ == 0) fast_since_ms_ = now_ms;
    slow_since_ms_ = 0;
    if (now_ms >= fast_since_ms_ && (now_ms - fast_since_ms_) >= kMoveHoldMs) {
      moving_ = true;
    }
  } else {
    fast_since_ms_ = 0;
  }

  // Displacement gate: >150 m from stationary anchor within 5 min
  if (has_anchor_ && now_ms >= anchor_ms_ && (now_ms - anchor_ms_) <= kDispWindowMs) {
    const float disp = gpsDistanceMeters(anchor_lat_e7_, anchor_lon_e7_, gps.lat_e7, gps.lon_e7);
    if (disp >= kMoveDispM) {
      moving_ = true;
      slow_since_ms_ = 0;
      anchor_lat_e7_ = gps.lat_e7;
      anchor_lon_e7_ = gps.lon_e7;
      anchor_ms_ = now_ms;
    }
  }

  // Return to stationary after 60 s below 1.0 mph
  if (moving_) {
    if (gps.speed_kmh < kStillSpeedKmh) {
      if (slow_since_ms_ == 0) slow_since_ms_ = now_ms;
      if (now_ms >= slow_since_ms_ && (now_ms - slow_since_ms_) >= kStillHoldMs) {
        moving_ = false;
        slow_since_ms_ = 0;
        anchor_lat_e7_ = gps.lat_e7;
        anchor_lon_e7_ = gps.lon_e7;
        anchor_ms_ = now_ms;
      }
    } else {
      slow_since_ms_ = 0;
    }
  }

  return moving_;
}

// ======================== IgnoreList ========================

bool IgnoreList::isIgnored(uint32_t id_hash, const uint8_t mac[6]) const {
  const bool have_mac = mac && macNonZero(mac);
  for (int i = 0; i < n_; ++i) {
    if (items_[i].id_hash != 0 && items_[i].id_hash == id_hash) return true;
    if (!items_[i].rotating_mac && have_mac && macNonZero(items_[i].mac) &&
        macEqual(items_[i].mac, mac)) {
      return true;
    }
  }
  return false;
}

bool IgnoreList::add(uint32_t id_hash, const uint8_t mac[6], const char* name,
                     const char* type_str, bool rotating_mac) {
  if (isIgnored(id_hash, mac)) return true;
  if (n_ >= kMaxIgnored) return false;
  IgnoredDevice& d = items_[n_++];
  d = IgnoredDevice{};
  d.id_hash = id_hash;
  if (mac) std::memcpy(d.mac, mac, 6);
  std::snprintf(d.name, sizeof(d.name), "%s", (name && name[0]) ? name : "Device");
  std::snprintf(d.type_str, sizeof(d.type_str), "%s", (type_str && type_str[0]) ? type_str : "");
  d.rotating_mac = rotating_mac;
  return true;
}

bool IgnoreList::remove(int idx) {
  if (idx < 0 || idx >= n_) return false;
  for (int i = idx; i + 1 < n_; ++i) items_[i] = items_[i + 1];
  --n_;
  return true;
}

bool IgnoreList::removeById(uint32_t id_hash) {
  for (int i = 0; i < n_; ++i) {
    if (items_[i].id_hash == id_hash) return remove(i);
  }
  return false;
}

size_t IgnoreList::serialize(char* out, size_t cap) const {
  if (!out || cap == 0) return 0;
  size_t pos = 0;
  out[0] = 0;
  for (int i = 0; i < n_; ++i) {
    const IgnoredDevice& d = items_[i];
    const int w = std::snprintf(
        out + pos, cap - pos, "%08lX\t%02X:%02X:%02X:%02X:%02X:%02X\t%d\t%s\t%s\n",
        (unsigned long)d.id_hash,
        d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5],
        d.rotating_mac ? 1 : 0, d.name, d.type_str);
    if (w <= 0 || pos + size_t(w) >= cap) break;
    pos += size_t(w);
  }
  return pos;
}

void IgnoreList::parse(const char* text) {
  clear();
  if (!text) return;
  const char* p = text;
  while (*p && n_ < kMaxIgnored) {
    const char* nl = std::strchr(p, '\n');
    size_t len = nl ? size_t(nl - p) : std::strlen(p);
    while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == ' ')) --len;
    if (len > 0 && p[0] != '#') {
      char line[160];
      if (len >= sizeof(line)) len = sizeof(line) - 1;
      std::memcpy(line, p, len);
      line[len] = 0;
      char* f[5] = {};
      int nf = 0;
      char* cur = line;
      while (cur && nf < 5) {
        f[nf++] = cur;
        char* tab = std::strchr(cur, '\t');
        if (tab) { *tab = 0; cur = tab + 1; } else break;
      }
      if (nf >= 4) {
        const uint32_t id = static_cast<uint32_t>(std::strtoul(f[0], nullptr, 16));
        uint8_t mac[6] = {};
        parseMacStr(f[1], mac);
        const bool rot = (std::atoi(f[2]) != 0);
        const char* nm = f[3];
        const char* tp = (nf >= 5) ? f[4] : "";
        add(id, mac, nm, tp, rot);
      }
    }
    if (!nl) break;
    p = nl + 1;
  }
}

// ======================== LearnSession ========================

void LearnSession::start(uint32_t now_ms, uint32_t duration_ms, const DetGpsSample& gps) {
  state_ = Scanning;
  start_ms_ = now_ms;
  duration_ms_ = duration_ms > 0 ? duration_ms : 120000u;
  n_ = 0;
  has_origin_ = gps.valid;
  orig_lat_e7_ = gps.lat_e7;
  orig_lon_e7_ = gps.lon_e7;
}

void LearnSession::cancel() {
  state_ = Idle;
  n_ = 0;
}

void LearnSession::finishScan() {
  if (state_ == Scanning) state_ = Review;
}

void LearnSession::tick(uint32_t now_ms, const DetGpsSample& gps, bool moving) {
  if (state_ != Scanning) return;
  if (moving) {
    state_ = CancelledMoved;
    return;
  }
  if (gps.valid) {
    if (!has_origin_) {
      has_origin_ = true;
      orig_lat_e7_ = gps.lat_e7;
      orig_lon_e7_ = gps.lon_e7;
    } else if (gpsDistanceMeters(orig_lat_e7_, orig_lon_e7_, gps.lat_e7, gps.lon_e7) > kCancelMoveM) {
      state_ = CancelledMoved;
      return;
    }
  }
  if (now_ms >= start_ms_ && (now_ms - start_ms_) >= duration_ms_) {
    state_ = Review;
  }
}

void LearnSession::observe(const MatchResult& m, const uint8_t mac[6], int8_t rssi,
                           const IgnoreList& ignores) {
  if (state_ != Scanning || !m.matched) return;
  if (ignores.isIgnored(m.stable_id_hash, mac)) return;
  for (int i = 0; i < n_; ++i) {
    if (cands_[i].id_hash == m.stable_id_hash) {
      cands_[i].last_rssi = rssi;
      return;
    }
  }
  if (n_ >= kMaxCandidates) return;
  LearnCandidate& c = cands_[n_++];
  c = LearnCandidate{};
  c.id_hash = m.stable_id_hash;
  if (mac) std::memcpy(c.mac, mac, 6);
  std::snprintf(c.name, sizeof(c.name), "%s", m.label);
  std::snprintf(c.type_str, sizeof(c.type_str), "%s", m.type_str);
  c.rotating_mac = m.rotating_mac;
  c.last_rssi = rssi;
  c.selected = true;
}

int LearnSession::commitSelected(IgnoreList& ignores) {
  int saved = 0;
  for (int i = 0; i < n_; ++i) {
    if (cands_[i].selected) {
      if (ignores.add(cands_[i].id_hash, cands_[i].mac, cands_[i].name,
                      cands_[i].type_str, cands_[i].rotating_mac)) {
        ++saved;
      }
    }
  }
  state_ = Idle;
  n_ = 0;
  return saved;
}

uint32_t LearnSession::remainingMs(uint32_t now_ms) const {
  if (state_ != Scanning) return 0;
  const uint32_t elapsed = (now_ms >= start_ms_) ? (now_ms - start_ms_) : 0;
  return (elapsed >= duration_ms_) ? 0 : (duration_ms_ - elapsed);
}

int LearnSession::selectedCount() const {
  int c = 0;
  for (int i = 0; i < n_; ++i) if (cands_[i].selected) ++c;
  return c;
}

// ======================== DetectorStore ========================

DetRecord* DetectorStore::findById(uint32_t id_hash) {
  for (int i = 0; i < n_; ++i) {
    if (recs_[i].id_hash == id_hash) return &recs_[i];
  }
  return nullptr;
}

const DetRecord* DetectorStore::findById(uint32_t id_hash) const {
  for (int i = 0; i < n_; ++i) {
    if (recs_[i].id_hash == id_hash) return &recs_[i];
  }
  return nullptr;
}

void DetectorStore::dismissAlert(uint32_t id_hash, uint32_t now_ms) {
  DetRecord* r = findById(id_hash);
  if (!r) return;
  r->alert_pending = false;
  r->dismissed_until_ms = now_ms + kDismissSnoozeMs;
  version_++;
}

void DetectorStore::markIgnored(uint32_t id_hash, bool ign) {
  DetRecord* r = findById(id_hash);
  if (!r) return;
  r->ignored = ign;
  if (ign) {
    r->alert_pending = false;
    r->following = false;
  }
  version_++;
}

const DetRecord* DetectorStore::firstPendingAlert() const {
  const DetRecord* best = nullptr;
  for (int i = 0; i < n_; ++i) {
    if (!recs_[i].alert_pending || recs_[i].ignored) continue;
    if (!best || recs_[i].last_seen_ms > best->last_seen_ms) best = &recs_[i];
  }
  return best;
}

DetRecord* DetectorStore::ingest(const MatchResult& m, const uint8_t mac[6], int8_t rssi,
                                 uint32_t now_ms, const DetGpsSample& gps,
                                 bool* newly_following,
                                 const FollowerConfig* cfg_in,
                                 bool moving,
                                 const IgnoreList* ignores) {
  if (newly_following) *newly_following = false;
  if (!m.matched) return nullptr;

  FollowerConfig def_cfg;
  const FollowerConfig& cfg = cfg_in ? *cfg_in : def_cfg;
  const uint32_t window_ms = uint32_t(cfg.window_min > 0 ? cfg.window_min : 60) * 60u * 1000u;

  DetRecord* rec = findById(m.stable_id_hash);

  // Strict rotating-MAC linking: only when rotating_mac is true, no exact payload/MAC hash match,
  // and EXACTLY ONE same-type candidate disappeared 10..60 s ago with similar RSSI (<=12 dB diff).
  // Never merge when 2+ candidates fit.
  if (!rec && m.rotating_mac) {
    int match_idx = -1;
    int match_cnt = 0;
    for (int i = 0; i < n_; ++i) {
      const DetRecord& c = recs_[i];
      if (!c.rotating_mac || c.cat != m.cat) continue;
      if (std::strcmp(c.label, m.label) != 0) continue;
      if (macEqual(c.mac, mac)) continue;
      if (now_ms < c.last_seen_ms) continue;
      const uint32_t gap = now_ms - c.last_seen_ms;
      if (gap < kRotateMinGapMs || gap > kRotateMaxGapMs) continue;
      const int diff = std::abs(int(rssi) - int(c.last_rssi));
      if (diff > kRotateMaxRssiDiff) continue;
      match_idx = i;
      ++match_cnt;
    }
    if (match_cnt == 1 && match_idx >= 0) {
      rec = &recs_[match_idx];
      rec->id_hash = m.stable_id_hash;
      rec->low_conf_link = true;
    }
  }

  if (!rec) {
    int slot = n_;
    if (n_ < kMaxRecords) {
      slot = n_++;
    } else {
      // Evict oldest non-following record
      int oldest = 0;
      for (int i = 1; i < n_; ++i) {
        if (recs_[i].alert_pending && !recs_[oldest].alert_pending) continue;
        if (!recs_[i].alert_pending && recs_[oldest].alert_pending) { oldest = i; continue; }
        if (recs_[i].following && !recs_[oldest].following) continue;
        if (!recs_[i].following && recs_[oldest].following) { oldest = i; continue; }
        if (recs_[i].last_seen_ms < recs_[oldest].last_seen_ms) oldest = i;
      }
      slot = oldest;
    }
    rec = &recs_[slot];
    *rec = DetRecord{};
    rec->id_hash = m.stable_id_hash;
    rec->cat = m.cat;
    rec->conf = m.conf;
    rec->src = m.src;
    rec->rotating_mac = m.rotating_mac;
    std::snprintf(rec->label, sizeof(rec->label), "%s", m.label);
    std::snprintf(rec->type_str, sizeof(rec->type_str), "%s", m.type_str);
    std::snprintf(rec->reason, sizeof(rec->reason), "%s", m.reason);
    rec->first_seen_ms = now_ms;
    rec->peak_rssi = rssi;
  }

  std::memcpy(rec->mac, mac, 6);
  rec->last_seen_ms = now_ms;
  rec->last_rssi = rssi;
  if (rssi > rec->peak_rssi) rec->peak_rssi = rssi;
  if (m.conf > rec->conf) rec->conf = m.conf;
  rec->hit_count++;

  if (ignores) {
    rec->ignored = ignores->isIgnored(rec->id_hash, mac);
    if (rec->ignored) {
      rec->alert_pending = false;
      rec->following = false;
    }
  }

  // Prune places outside the rolling window
  prunePlaces(*rec, now_ms, window_ms);

  // Only add GPS places when we have a valid GPS fix
  if (gps.valid) {
    if (rec->has_first_gps) {
      const float step = gpsDistanceMeters(rec->last_lat_e7, rec->last_lon_e7, gps.lat_e7, gps.lon_e7);
      if (step >= 5.0f && step < 5000.0f) rec->trail_m += step;
    } else {
      rec->has_first_gps = true;
      rec->first_lat_e7 = gps.lat_e7;
      rec->first_lon_e7 = gps.lon_e7;
    }
    rec->last_lat_e7 = gps.lat_e7;
    rec->last_lon_e7 = gps.lon_e7;

    bool add_place = false;
    if (rec->place_count == 0) {
      add_place = true;
    } else {
      const DetPlace& prev = rec->places[rec->place_count - 1];
      const bool time_ok = (now_ms >= prev.seen_ms) && ((now_ms - prev.seen_ms) >= kPlaceMinGapMs);
      bool dist_ok = true;
      for (int i = 0; i < rec->place_count; ++i) {
        if (gpsDistanceMeters(rec->places[i].lat_e7, rec->places[i].lon_e7,
                              gps.lat_e7, gps.lon_e7) < kPlaceMinDistM) {
          dist_ok = false;
          break;
        }
      }
      add_place = time_ok && dist_ok;
    }

    if (add_place) {
      if (rec->place_count >= DetRecord::kMaxPlaces) {
        for (int i = 1; i < DetRecord::kMaxPlaces; ++i) rec->places[i - 1] = rec->places[i];
        rec->place_count = DetRecord::kMaxPlaces - 1;
      }
      DetPlace& p = rec->places[rec->place_count++];
      p.lat_e7 = gps.lat_e7;
      p.lon_e7 = gps.lon_e7;
      p.seen_ms = now_ms;
      p.wall_ts = gps.wall_ts;
      p.rssi = rssi;
    }

    rec->max_travel_m = maxPairwiseSpan(*rec);
  }

  // Follower alert scoring:
  // requires enabled, valid GPS fix, moving, not ignored, not snoozed,
  // place_count >= min_places, max pairwise span >= min_dist_m,
  // and oldest-to-newest place span >= min_time_min within the rolling window.
  const bool snoozed = (rec->dismissed_until_ms != 0 && now_ms < rec->dismissed_until_ms);
  if (cfg.enabled && gps.valid && moving && !rec->ignored && !snoozed && rec->place_count >= cfg.min_places) {
    const uint32_t oldest_ms = rec->places[0].seen_ms;
    const uint32_t newest_ms = rec->places[rec->place_count - 1].seen_ms;
    const uint32_t span_ms = (newest_ms >= oldest_ms) ? (newest_ms - oldest_ms) : 0;
    const uint32_t min_time_ms = uint32_t(cfg.min_time_min) * 60u * 1000u;
    if (rec->max_travel_m >= float(cfg.min_dist_m) && span_ms >= min_time_ms) {
      rec->following = true;
      if (!rec->alert_pending) {
        rec->alert_pending = true;
        rec->following_alerted = true;
        if (newly_following) *newly_following = true;
      }
    }
  }

  version_++;
  return rec;
}

// ======================== TrackEstimator ========================

void TrackEstimator::reset() {
  has_sig_ = false;
  raw_rssi_ = -100;
  ema_rssi_ = -100.0f;
  slow_ema_ = -100.0f;
  peak_rssi_ = -100;
  spark_head_ = 0;
  spark_n_ = 0;
  has_origin_ = false;
  path_head_ = 0;
  path_n_ = 0;
}

void TrackEstimator::addSample(int8_t rssi, uint32_t /*now_ms*/, const DetGpsSample& gps) {
  raw_rssi_ = rssi;
  if (!has_sig_) {
    has_sig_ = true;
    ema_rssi_ = float(rssi);
    slow_ema_ = float(rssi);
    peak_rssi_ = rssi;
  } else {
    ema_rssi_ = 0.28f * float(rssi) + 0.72f * ema_rssi_;
    slow_ema_ = 0.08f * float(rssi) + 0.92f * slow_ema_;
    if (rssi > peak_rssi_) peak_rssi_ = rssi;
  }

  spark_[spark_head_] = rssi;
  spark_head_ = (spark_head_ + 1) % kSparkCap;
  if (spark_n_ < kSparkCap) ++spark_n_;

  if (gps.valid) {
    if (!has_origin_) {
      has_origin_ = true;
      orig_lat_e7_ = gps.lat_e7;
      orig_lon_e7_ = gps.lon_e7;
    }
    float xm = 0.0f, ym = 0.0f;
    latLonToLocalMeters(orig_lat_e7_, orig_lon_e7_, gps.lat_e7, gps.lon_e7, xm, ym);
    path_[path_head_] = {xm, ym, float(rssi)};
    path_head_ = (path_head_ + 1) % kPathCap;
    if (path_n_ < kPathCap) ++path_n_;
  }
}

int8_t TrackEstimator::sparkAt(int i) const {
  if (i < 0 || i >= spark_n_) return -100;
  const int start = (spark_n_ < kSparkCap) ? 0 : spark_head_;
  return spark_[(start + i) % kSparkCap];
}

TrackEstimate TrackEstimator::estimate(const DetGpsSample& current_gps) const {
  TrackEstimate out;
  out.has_signal = has_sig_;
  out.raw_rssi = raw_rssi_;
  out.ema_rssi = ema_rssi_;
  out.peak_rssi = peak_rssi_;
  if (!has_sig_) return out;

  const float delta = ema_rssi_ - slow_ema_;
  if (delta > 1.2f) out.trend = TrendCloser;
  else if (delta < -1.2f) out.trend = TrendAway;
  else out.trend = TrendSteady;

  if (!current_gps.valid || path_n_ < 5) {
    out.dir_conf = TrackConfNone;
    return out;
  }

  double mx = 0, my = 0, mr = 0;
  for (int i = 0; i < path_n_; ++i) {
    mx += path_[i].x_m;
    my += path_[i].y_m;
    mr += path_[i].rssi;
  }
  mx /= path_n_;
  my /= path_n_;
  mr /= path_n_;

  double sxx = 0, syy = 0, sxy = 0, sxr = 0, syr = 0, srr = 0;
  double max_d2 = 0;
  for (int i = 0; i < path_n_; ++i) {
    const double dx = path_[i].x_m - mx;
    const double dy = path_[i].y_m - my;
    const double dr = path_[i].rssi - mr;
    sxx += dx * dx;
    syy += dy * dy;
    sxy += dx * dy;
    sxr += dx * dr;
    syr += dy * dr;
    srr += dr * dr;
    const double d2 = dx * dx + dy * dy;
    if (d2 > max_d2) max_d2 = d2;
  }
  out.path_span_m = static_cast<float>(2.0 * std::sqrt(max_d2));

  if (out.path_span_m < 10.0f || current_gps.speed_kmh < 0.4f) {
    out.dir_conf = TrackConfNone;
    return out;
  }

  const double lambda = 1.0;
  const double a11 = sxx + lambda;
  const double a22 = syy + lambda;
  const double det = a11 * a22 - sxy * sxy;
  if (std::fabs(det) < 1e-6) {
    out.dir_conf = TrackConfNone;
    return out;
  }
  const double gx = (a22 * sxr - sxy * syr) / det;
  const double gy = (-sxy * sxr + a11 * syr) / det;
  const double gmag = std::sqrt(gx * gx + gy * gy);
  if (gmag < 0.03) {
    out.dir_conf = TrackConfNone;
    return out;
  }

  double ss_res = 0;
  for (int i = 0; i < path_n_; ++i) {
    const double pred = mr + gx * (path_[i].x_m - mx) + gy * (path_[i].y_m - my);
    const double err = path_[i].rssi - pred;
    ss_res += err * err;
  }
  const double r2 = (srr > 1e-6) ? std::max(0.0, 1.0 - ss_res / srr) : 0.0;
  out.r2 = static_cast<float>(r2);

  double bearing_deg = std::atan2(gx, gy) * kRadToDeg;
  if (bearing_deg < 0.0) bearing_deg += 360.0;
  out.rel_angle_deg = wrap180(static_cast<float>(bearing_deg - current_gps.course_deg));

  const double tr = sxx + syy;
  const double disc = std::sqrt(std::max(0.0, (sxx - syy) * (sxx - syy) + 4.0 * sxy * sxy));
  const double lam_min = 0.5 * (tr - disc);
  const double spread_2d_m = std::sqrt(std::max(0.0, lam_min / path_n_));

  if (out.path_span_m >= 35.0f && spread_2d_m >= 4.0 && r2 >= 0.55) {
    out.dir_conf = TrackConfHigh;
  } else if (out.path_span_m >= 20.0f && spread_2d_m >= 2.0 && r2 >= 0.35) {
    out.dir_conf = TrackConfMed;
  } else if (r2 >= 0.15) {
    out.dir_conf = TrackConfLow;
  } else {
    out.dir_conf = TrackConfNone;
  }
  return out;
}

uint32_t TrackEstimator::beepIntervalMs(float ema_rssi) {
  float t = (ema_rssi - (-95.0f)) / 60.0f;
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;
  return static_cast<uint32_t>(1400.0f - t * 1240.0f);
}

}  // namespace dm
