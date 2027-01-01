// SPDX-License-Identifier: MIT
#include "detector_logic.h"

#include <cmath>
#include <cstdio>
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
}  // namespace

float gpsDistanceMeters(int32_t lat1_e7, int32_t lon1_e7, int32_t lat2_e7, int32_t lon2_e7) {
  float x = 0.0f, y = 0.0f;
  latLonToLocalMeters(lat1_e7, lon1_e7, lat2_e7, lon2_e7, x, y);
  return std::sqrt(x * x + y * y);
}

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

DetRecord* DetectorStore::ingest(const MatchResult& m, const uint8_t mac[6], int8_t rssi,
                                 uint32_t now_ms, const DetGpsSample& gps,
                                 bool* newly_following) {
  if (newly_following) *newly_following = false;
  if (!m.matched) return nullptr;

  DetRecord* rec = findById(m.stable_id_hash);
  // Heuristic for rotating-MAC trackers (e.g. AirTag/FindMy whose short frame lacks key bytes):
  // if no exact hash match, associate with a recently seen rotating tracker of the same label
  // within 18 minutes that wasn't seen in the last 10 seconds with a different MAC.
  if (!rec && m.rotating_mac) {
    for (int i = 0; i < n_; ++i) {
      if (recs_[i].rotating_mac && recs_[i].cat == m.cat &&
          std::strcmp(recs_[i].label, m.label) == 0 &&
          now_ms >= recs_[i].last_seen_ms &&
          (now_ms - recs_[i].last_seen_ms) <= 18u * 60u * 1000u &&
          (now_ms - recs_[i].last_seen_ms) >= 10u * 1000u &&
          std::memcmp(recs_[i].mac, mac, 6) != 0) {
        rec = &recs_[i];
        rec->id_hash = m.stable_id_hash;
        break;
      }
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

  if (gps.valid) {
    if (!rec->has_first_gps) {
      rec->has_first_gps = true;
      rec->first_lat_e7 = gps.lat_e7;
      rec->first_lon_e7 = gps.lon_e7;
    }
    rec->last_lat_e7 = gps.lat_e7;
    rec->last_lon_e7 = gps.lon_e7;
    const float d = gpsDistanceMeters(rec->first_lat_e7, rec->first_lon_e7, gps.lat_e7, gps.lon_e7);
    if (d > rec->max_travel_m) rec->max_travel_m = d;
  }

  // "Following you" rule: tracker category seen across >10 min AND >300 m of GPS travel.
  if (rec->cat == CatTracker && !rec->following && rec->has_first_gps) {
    const uint32_t elapsed = (now_ms >= rec->first_seen_ms) ? (now_ms - rec->first_seen_ms) : 0;
    if (elapsed >= kFollowMinMs && rec->max_travel_m >= kFollowMinMeters) {
      rec->following = true;
      if (!rec->following_alerted) {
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

  // Compute centroid, bounding span, and 2D OLS gradient of RSSI vs (x_east, y_north).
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
  // Span ~ 2 * max distance from centroid
  out.path_span_m = static_cast<float>(2.0 * std::sqrt(max_d2));

  // Need at least ~10 m of walked path and movement (or recent span) to estimate direction.
  if (out.path_span_m < 10.0f || current_gps.speed_kmh < 0.4f) {
    out.dir_conf = TrackConfNone;
    return out;
  }

  // Ridge-regularized 2x2 normal equations: (S + lambda*I) * g = sr
  // Ridge keeps collinear (straight-line) walks stable along the travel axis.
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
  if (gmag < 0.03) {  // weaker than 0.03 dB/m -> no reliable gradient
    out.dir_conf = TrackConfNone;
    return out;
  }

  // Compute R^2
  double ss_res = 0;
  for (int i = 0; i < path_n_; ++i) {
    const double pred = mr + gx * (path_[i].x_m - mx) + gy * (path_[i].y_m - my);
    const double err = path_[i].rssi - pred;
    ss_res += err * err;
  }
  const double r2 = (srr > 1e-6) ? std::max(0.0, 1.0 - ss_res / srr) : 0.0;
  out.r2 = static_cast<float>(r2);

  // Bearing in compass degrees (0 = North, +90 = East): atan2(east, north)
  double bearing_deg = std::atan2(gx, gy) * kRadToDeg;
  if (bearing_deg < 0.0) bearing_deg += 360.0;
  out.rel_angle_deg = wrap180(static_cast<float>(bearing_deg - current_gps.course_deg));

  // Check 2D spread via minor eigenvalue of covariance matrix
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
  float t = (ema_rssi - (-95.0f)) / 60.0f;  // -95..-35 dBm -> 0..1
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;
  return static_cast<uint32_t>(1400.0f - t * 1240.0f);  // 1400 ms .. 160 ms
}

}  // namespace dm
