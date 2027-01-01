// SPDX-License-Identifier: MIT
#include "ui/tile_dl_ui.h"

#include <Arduino.h>
#include <sys/stat.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "net/dl.h"
#include "storage/sd_log.h"

namespace dm {

namespace {
constexpr int kRadii[TileDlUi::kNumRadii] = {5, 10, 25, 50};
constexpr const char* kRadiiLbl[TileDlUi::kNumRadii] = {"5 km", "10 km", "25 km", "50 km"};
constexpr const char* kZoomLbl[TileDlUi::kNumZooms] = {
    "Max z10 (z8-10)", "Max z11 (z8-11)", "Max z12 (z8-12)", "Max z13 (z9-13)", "Max z14 (z10-14)"};
constexpr double kPi = 3.14159265358979323846;
constexpr const char* kResumePath = "/sd/dualmesh/maps/tile_dl_resume.ini";
constexpr const char* kTilesBase = "/sd/dualmesh/maps/tiles";

int32_t lon2x(double lon, int z) {
  const int32_t n = int32_t(1) << z;
  int32_t x = int32_t(std::floor((lon + 180.0) / 360.0 * double(n)));
  if (x < 0) x = 0;
  if (x >= n) x = n - 1;
  return x;
}

int32_t lat2y(double lat, int z) {
  if (lat > 85.0511) lat = 85.0511;
  if (lat < -85.0511) lat = -85.0511;
  const int32_t n = int32_t(1) << z;
  const double r = lat * kPi / 180.0;
  int32_t y = int32_t(std::floor((1.0 - std::log(std::tan(r) + 1.0 / std::cos(r)) / kPi) / 2.0 * double(n)));
  if (y < 0) y = 0;
  if (y >= n) y = n - 1;
  return y;
}

bool containsIcase(const char* hay, const char* needle) {
  if (!hay || !needle || !*needle) return false;
  const size_t nlen = std::strlen(needle);
  for (const char* p = hay; *p; ++p) {
    size_t i = 0;
    while (i < nlen && p[i]) {
      char a = p[i], b = needle[i];
      if (a >= 'A' && a <= 'Z') a = char(a + 32);
      if (b >= 'A' && b <= 'Z') b = char(b + 32);
      if (a != b) break;
      ++i;
    }
    if (i == nlen) return true;
  }
  return false;
}
}  // namespace

const char* TileDlUi::radiusLabel(int idx) {
  return (idx >= 0 && idx < kNumRadii) ? kRadiiLbl[idx] : "10 km";
}

const char* TileDlUi::zoomLabel(int idx) {
  return (idx >= 0 && idx < kNumZooms) ? kZoomLbl[idx] : "Max z13 (z9-13)";
}

void TileDlUi::toggleCenter() {
  if (running_) return;
  use_gps_ = !use_gps_;
  dirty_ = true;
}

void TileDlUi::setRadiusIndex(int idx) {
  if (running_ || idx < 0 || idx >= kNumRadii) return;
  radius_idx_ = idx;
  dirty_ = true;
}

void TileDlUi::setZoomIndex(int idx) {
  if (running_ || idx < 0 || idx >= kNumZooms) return;
  max_z_ = 10 + idx;
  dirty_ = true;
}

TileDlUi::Box TileDlUi::tilesForArea(double lat, double lon, int radius_km, int z) {
  const double dlat = double(radius_km) / 111.32;
  double cos_lat = std::cos(lat * kPi / 180.0);
  if (cos_lat < 0.05) cos_lat = 0.05;
  const double dlon = double(radius_km) / (111.32 * cos_lat);
  double lat0 = lat - dlat, lat1 = lat + dlat;
  if (lat0 < -85.0) lat0 = -85.0;
  if (lat1 > 85.0) lat1 = 85.0;
  double lon0 = lon - dlon, lon1 = lon + dlon;
  if (lon0 < -179.99) lon0 = -179.99;
  if (lon1 > 179.99) lon1 = 179.99;
  Box b;
  b.x0 = lon2x(lon0, z);
  b.x1 = lon2x(lon1, z);
  b.y0 = lat2y(lat1, z);
  b.y1 = lat2y(lat0, z);
  if (b.x1 < b.x0) b.x1 = b.x0;
  if (b.y1 < b.y0) b.y1 = b.y0;
  return b;
}

bool TileDlUi::isBlockedHost(const char* url) {
  return containsIcase(url, "tile.openstreetmap.org") ||
         containsIcase(url, "a.tile.openstreetmap.org") ||
         containsIcase(url, "b.tile.openstreetmap.org") ||
         containsIcase(url, "c.tile.openstreetmap.org");
}

bool TileDlUi::validTemplate(const char* url) {
  if (!url || !*url) return false;
  if (std::strncmp(url, "http://", 7) != 0 && std::strncmp(url, "https://", 8) != 0) return false;
  return std::strstr(url, "{z}") && std::strstr(url, "{x}") && std::strstr(url, "{y}");
}

bool TileDlUi::formatUrl(const char* tmpl, int z, int32_t x, int32_t y, char* out, size_t n) {
  size_t o = 0;
  for (const char* p = tmpl; *p && o + 1 < n; ) {
    if (p[0] == '{' && p[2] == '}' && (p[1] == 'z' || p[1] == 'x' || p[1] == 'y')) {
      char num[16];
      const int k = snprintf(num, sizeof(num), "%ld",
                             p[1] == 'z' ? (long)z : (p[1] == 'x' ? (long)x : (long)y));
      if (k <= 0 || o + size_t(k) >= n) return false;
      std::memcpy(out + o, num, size_t(k));
      o += size_t(k);
      p += 3;
    } else {
      out[o++] = *p++;
    }
  }
  out[o] = 0;
  return true;
}

bool TileDlUi::currentCenter(double& lat, double& lon) const {
  if (use_gps_) {
    int32_t la_e7 = 0, lo_e7 = 0, alt_m = 0;
    uint32_t age = 0;
    if (gps_ && gps_->lastPosition(la_e7, lo_e7, alt_m, age)) {
      lat = double(la_e7) / 1e7;
      lon = double(lo_e7) / 1e7;
      return true;
    }
    return false;
  }
  if (map_ && map_->centered()) {
    lat = map_->centerLat();
    lon = map_->centerLon();
    return true;
  }
  if (has_resume_) {
    lat = resume_lat_;
    lon = resume_lon_;
    return true;
  }
  return false;
}

int TileDlUi::estimateTiles(double lat, double lon, int radius_km, int min_z, int max_z) const {
  long sum = 0;
  for (int z = min_z; z <= max_z; ++z) {
    const Box b = tilesForArea(lat, lon, radius_km, z);
    sum += long(b.x1 - b.x0 + 1) * long(b.y1 - b.y0 + 1);
    if (sum > 99999) return 99999;
  }
  return int(sum);
}

void TileDlUi::saveResume() const {
  if (!store_ || !store_->mounted()) return;
  mkdir("/sd/dualmesh", 0775);
  mkdir("/sd/dualmesh/maps", 0775);
  FILE* f = fopen(kResumePath, "w");
  if (!f) return;
  fprintf(f, "lat=%.6f\nlon=%.6f\nradius=%d\nmax_z=%d\n", job_lat_, job_lon_, job_radius_, job_max_z_);
  fclose(f);
}

void TileDlUi::clearResume() const { ::remove(kResumePath); }

bool TileDlUi::loadResume() {
  has_resume_ = false;
  if (!store_ || !store_->mounted()) return false;
  FILE* f = fopen(kResumePath, "r");
  if (!f) return false;
  double la = 0, lo = 0;
  int r = 10, mz = 13, got = 0;
  char line[64];
  while (fgets(line, sizeof(line), f)) {
    if (sscanf(line, "lat=%lf", &la) == 1) got |= 1;
    else if (sscanf(line, "lon=%lf", &lo) == 1) got |= 2;
    else if (sscanf(line, "radius=%d", &r) == 1) got |= 4;
    else if (sscanf(line, "max_z=%d", &mz) == 1) got |= 8;
  }
  fclose(f);
  if ((got & 3) != 3) return false;
  has_resume_ = true;
  resume_lat_ = la;
  resume_lon_ = lo;
  for (int i = 0; i < kNumRadii; ++i)
    if (kRadii[i] == r) radius_idx_ = i;
  if (mz >= 10 && mz <= 14) max_z_ = mz;
  return true;
}

void TileDlUi::onOpen() {
  dirty_ = true;
  if (!running_) {
    loadResume();
    int32_t la_e7 = 0, lo_e7 = 0, alt_m = 0;
    uint32_t age = 0;
    use_gps_ = gps_ && gps_->lastPosition(la_e7, lo_e7, alt_m, age);
    note_[0] = 0;
  }
}

void TileDlUi::startDownload() {
  note_[0] = 0;
  note_hex_ = 0xFBBF24;
  if (!store_ || !store_->mounted()) {
    snprintf(note_, sizeof(note_), "No SD card mounted");
    note_hex_ = 0xF87171;
    dirty_ = true;
    return;
  }
  if (!wifi_ || wifi_->state() != WifiMgr::State::Connected) {
    snprintf(note_, sizeof(note_), "Connect WiFi first (Settings > WiFi)");
    note_hex_ = 0xF87171;
    dirty_ = true;
    return;
  }
  const char* tmpl = store_->get("map_tile_url");
  if (!tmpl || !*tmpl) {
    snprintf(note_, sizeof(note_), "Set map_tile_url in Settings > Map or settings.ini");
    note_hex_ = 0xF87171;
    dirty_ = true;
    return;
  }
  if (isBlockedHost(tmpl)) {
    snprintf(note_, sizeof(note_), "Blocked: tile.openstreetmap.org forbids bulk download");
    note_hex_ = 0xF87171;
    dirty_ = true;
    return;
  }
  if (!validTemplate(tmpl)) {
    snprintf(note_, sizeof(note_), "URL must be http(s) with {z}, {x}, {y}");
    note_hex_ = 0xF87171;
    dirty_ = true;
    return;
  }
  if (dl::busy()) {
    snprintf(note_, sizeof(note_), "Another download is already running");
    dirty_ = true;
    return;
  }
  double lat = 0, lon = 0;
  if (!currentCenter(lat, lon)) {
    snprintf(note_, sizeof(note_), "No center: wait for GPS or pan map");
    note_hex_ = 0xF87171;
    dirty_ = true;
    return;
  }
  const int rad = kRadii[radius_idx_];
  const int mz = max_z_;
  const int minz = minZoomFor(mz);
  const int est = estimateTiles(lat, lon, rad, minz, mz);
  if (est <= 0 || est > kMaxTiles) {
    snprintf(note_, sizeof(note_), "Exceeds %d tile cap: lower radius/zoom", kMaxTiles);
    note_hex_ = 0xF87171;
    dirty_ = true;
    return;
  }
  const uint64_t need_bytes = uint64_t(est) * kAvgTileBytes;
  const uint64_t free_b = dl::sdFree();
  if (free_b && free_b < need_bytes + 4ull * 1024 * 1024) {
    snprintf(note_, sizeof(note_), "Low SD space (%lu MB free)", (unsigned long)(free_b >> 20));
    note_hex_ = 0xF87171;
    dirty_ = true;
    return;
  }

  job_lat_ = lat;
  job_lon_ = lon;
  job_radius_ = rad;
  job_min_z_ = minz;
  job_max_z_ = mz;
  cur_z_ = minz;
  cur_box_ = tilesForArea(lat, lon, rad, cur_z_);
  cur_x_ = cur_box_.x0;
  cur_y_ = cur_box_.y0;
  total_ = est;
  done_ = saved_ = skipped_ = failed_ = 0;
  running_ = true;
  dl_inflight_ = false;
  last_req_ms_ = 0;
  saveResume();
  DLOG.printf("[MAPDL] start: %.5f,%.5f r=%dkm z=%d..%d (%d tiles)\n", lat, lon, rad, minz, mz, est);
  dirty_ = true;
}

void TileDlUi::cancelDownload() {
  if (running_) stopDownload("Cancelled (existing tiles kept; re-open to resume)");
}

void TileDlUi::stopDownload(const char* reason) {
  if (dl_inflight_) dl::cancel();
  running_ = false;
  dl_inflight_ = false;
  snprintf(note_, sizeof(note_), "%s", reason);
  note_hex_ = failed_ > 0 ? 0xFBBF24 : 0x4ADE80;
  if (saved_ > 0 && map_) {
    map_->scan(true);
    map_->invalidateTiles();
    if (!map_->centered()) map_->setCenter(job_lat_, job_lon_);
  }
  dirty_ = true;
}

void TileDlUi::advanceCursor() {
  ++done_;
  ++cur_y_;
  if (cur_y_ > cur_box_.y1) {
    ++cur_x_;
    cur_y_ = cur_box_.y0;
    if (cur_x_ > cur_box_.x1) {
      ++cur_z_;
      if (cur_z_ > job_max_z_) {
        clearResume();
        has_resume_ = false;
        char msg[80];
        snprintf(msg, sizeof(msg), "Done: %d saved, %d skipped, %d failed", saved_, skipped_, failed_);
        DLOG.printf("[MAPDL] %s\n", msg);
        stopDownload(msg);
        return;
      }
      cur_box_ = tilesForArea(job_lat_, job_lon_, job_radius_, cur_z_);
      cur_x_ = cur_box_.x0;
      cur_y_ = cur_box_.y0;
    }
  }
}

void TileDlUi::tick() {
  if (!running_) return;
  if (dl_inflight_) {
    char msg[80] = "";
    const dl::State st = dl::poll(msg, sizeof(msg));
    if (st == dl::State::Busy) return;
    dl_inflight_ = false;
    last_req_ms_ = millis();
    if (st == dl::State::Done) ++saved_;
    else ++failed_;
    advanceCursor();
    dirty_ = true;
    return;
  }

  for (int skip_budget = 0; skip_budget < 8 && running_; ++skip_budget) {
    char tpath[96];
    snprintf(tpath, sizeof(tpath), "%s/%d/%ld/%ld.png", kTilesBase, cur_z_, (long)cur_x_, (long)cur_y_);
    struct stat st;
    if (stat(tpath, &st) == 0 && st.st_size > 64) {
      ++skipped_;
      advanceCursor();
      dirty_ = true;
      continue;
    }
    if (last_req_ms_ && millis() - last_req_ms_ < kThrottleMs) return;
    if (!wifi_ || wifi_->state() != WifiMgr::State::Connected) {
      stopDownload("Paused: WiFi lost (re-open to resume)");
      return;
    }
    const char* tmpl = store_ ? store_->get("map_tile_url") : "";
    char url[256];
    if (!formatUrl(tmpl, cur_z_, cur_x_, cur_y_, url, sizeof(url))) {
      ++failed_;
      advanceCursor();
      return;
    }
    if (dl::startFile(url, tpath, false, 0)) {
      dl_inflight_ = true;
      last_req_ms_ = millis();
      dirty_ = true;
    }
    return;
  }
}

void TileDlUi::buildGrid(TileGridState& out, int selected) const {
  out = TileGridState{};
  snprintf(out.header, sizeof(out.header), "Download Map Area");
  out.page = 0;
  out.total_pages = 1;
  out.show_back = true;
  snprintf(out.back_label, sizeof(out.back_label), "Back");

  const uint64_t free_b = dl::sdFree();
  const unsigned long free_mb = (unsigned long)(free_b >> 20);

  if (running_) {
    const int pct = total_ > 0 ? (done_ * 100 / total_) : 0;
    snprintf(out.status, sizeof(out.status), "z%d  %d%% (%d/%d)  SD: %lu MB free",
             cur_z_, pct, done_, total_, free_mb);
    out.status_hex = 0x4ADE80;
    out.count = 3;
    out.selected = (selected >= 0 && selected < 3) ? selected : 2;

    snprintf(out.items[0].title, sizeof(out.items[0].title), "Progress");
    snprintf(out.items[0].subtitle, sizeof(out.items[0].subtitle), "%d%%  %d/%d", pct, done_, total_);
    out.items[0].accent_hex = 0x22C55E;
    out.items[0].active = true;

    snprintf(out.items[1].title, sizeof(out.items[1].title), "Tiles");
    snprintf(out.items[1].subtitle, sizeof(out.items[1].subtitle), "New:%d Skip:%d Err:%d", saved_, skipped_, failed_);
    out.items[1].accent_hex = 0x38BDF8;

    snprintf(out.items[2].title, sizeof(out.items[2].title), "Cancel");
    snprintf(out.items[2].subtitle, sizeof(out.items[2].subtitle), "Stop & keep saved");
    out.items[2].danger = true;
    return;
  }

  const char* tmpl = store_ ? store_->get("map_tile_url") : "";
  const bool url_empty = !tmpl || !*tmpl;
  const bool url_blocked = !url_empty && isBlockedHost(tmpl);
  const bool url_ok = !url_empty && !url_blocked && validTemplate(tmpl);
  const bool wifi_ok = wifi_ && wifi_->state() == WifiMgr::State::Connected;

  double lat = 0, lon = 0;
  const bool have_pos = currentCenter(lat, lon);
  const int rad = kRadii[radius_idx_];
  const int minz = minZoomFor(max_z_);
  const int est = have_pos ? estimateTiles(lat, lon, rad, minz, max_z_) : 0;
  const double est_mb = (double(est) * kAvgTileBytes) / (1024.0 * 1024.0);
  const bool over_cap = est > kMaxTiles;
  const bool low_sd = free_b > 0 && free_b < uint64_t(est) * kAvgTileBytes + 4ull * 1024 * 1024;
  const bool can_start = url_ok && wifi_ok && have_pos && est > 0 && !over_cap && !low_sd;

  if (note_[0]) {
    snprintf(out.status, sizeof(out.status), "%s", note_);
    out.status_hex = note_hex_;
  } else if (url_blocked) {
    snprintf(out.status, sizeof(out.status), "Blocked: tile.openstreetmap.org forbids bulk DL");
    out.status_hex = 0xF87171;
  } else if (url_empty) {
    snprintf(out.status, sizeof(out.status), "Set map_tile_url in Settings > Map / settings.ini");
    out.status_hex = 0xFBBF24;
  } else if (!wifi_ok) {
    snprintf(out.status, sizeof(out.status), "WiFi offline - connect in Settings > WiFi");
    out.status_hex = 0xFBBF24;
  } else if (over_cap) {
    snprintf(out.status, sizeof(out.status), "%d tiles > %d cap - reduce radius or zoom", est, kMaxTiles);
    out.status_hex = 0xF87171;
  } else if (low_sd) {
    snprintf(out.status, sizeof(out.status), "Low SD space (%lu MB free)", free_mb);
    out.status_hex = 0xF87171;
  } else {
    snprintf(out.status, sizeof(out.status), "Est: %d tiles (~%.1f MB)  |  SD: %lu MB free", est, est_mb, free_mb);
    out.status_hex = 0x4ADE80;
  }

  out.count = 6;
  out.selected = (selected >= 0 && selected < 6) ? selected : 0;

  // Tile 0: Center
  snprintf(out.items[0].title, sizeof(out.items[0].title), "Center");
  if (have_pos) snprintf(out.items[0].subtitle, sizeof(out.items[0].subtitle), "%s\n%.2f,%.2f", use_gps_ ? "GPS" : "Map", lat, lon);
  else snprintf(out.items[0].subtitle, sizeof(out.items[0].subtitle), "%s\n(no pos)", use_gps_ ? "GPS" : "Map");
  out.items[0].accent_hex = 0x38BDF8;

  // Tile 1: Radius (opens BigPicker)
  snprintf(out.items[1].title, sizeof(out.items[1].title), "Radius");
  snprintf(out.items[1].subtitle, sizeof(out.items[1].subtitle), "%d km", rad);
  out.items[1].accent_hex = 0xA78BFA;

  // Tile 2: Max Zoom (opens BigPicker)
  snprintf(out.items[2].title, sizeof(out.items[2].title), "Max Zoom");
  snprintf(out.items[2].subtitle, sizeof(out.items[2].subtitle), "z%d (z%d-%d)", max_z_, minz, max_z_);
  out.items[2].accent_hex = 0xFBBF24;

  // Tile 3: Wi-Fi shortcut
  snprintf(out.items[3].title, sizeof(out.items[3].title), "WiFi");
  snprintf(out.items[3].subtitle, sizeof(out.items[3].subtitle), wifi_ok ? "Connected" : "Connect...");
  out.items[3].accent_hex = wifi_ok ? 0x22C55E : 0xF59E0B;
  out.items[3].active = wifi_ok;

  // Tile 4: Estimate / SD info
  snprintf(out.items[4].title, sizeof(out.items[4].title), "Estimate");
  if (have_pos) snprintf(out.items[4].subtitle, sizeof(out.items[4].subtitle), "%d tiles\n~%.1f MB", est, est_mb);
  else snprintf(out.items[4].subtitle, sizeof(out.items[4].subtitle), "SD %lu MB", free_mb);
  out.items[4].accent_hex = (over_cap || low_sd) ? 0xEF4444 : 0x94A3B8;

  // Tile 5: Start / Resume
  snprintf(out.items[5].title, sizeof(out.items[5].title), has_resume_ ? "Resume" : "Start");
  snprintf(out.items[5].subtitle, sizeof(out.items[5].subtitle),
           can_start ? "Fetch PNGs" : (url_empty ? "Need URL" : (over_cap ? ">1500 cap" : "Not ready")));
  out.items[5].accent_hex = 0x22C55E;
  out.items[5].active = can_start;
  out.items[5].disabled = !can_start;
}

}  // namespace dm
