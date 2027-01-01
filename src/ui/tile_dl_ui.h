// SPDX-License-Identifier: MIT
// DualMesh – on-device Wi-Fi PNG map tile downloader ("Download area").
// Saves tiles to /sd/dualmesh/maps/tiles/{z}/{x}/{y}.png (same folder MapView reads).
// Rendered by AppUi using Big-Tile Grid + Full-Screen Big-Button Pickers.
#pragma once
#include <cstdint>

#include "hal/gps.h"
#include "map/map_view.h"
#include "net/wifi_mgr.h"
#include "storage/sd_store.h"
#include "ui/tile_grid.h"

namespace dm {

class TileDlUi {
 public:
  static constexpr int kMaxTiles = 1500;
  static constexpr uint32_t kThrottleMs = 250;
  static constexpr uint32_t kAvgTileBytes = 25 * 1024;
  static constexpr int kNumRadii = 4;
  static constexpr int kNumZooms = 5;

  void begin(MapView* map, Gps* gps, WifiMgr* wifi, SdStore* store) {
    map_ = map;
    gps_ = gps;
    wifi_ = wifi;
    store_ = store;
  }

  void onOpen();
  void tick();
  bool running() const { return running_; }
  bool takeDirty() { bool d = dirty_; dirty_ = false; return d; }

  // Populate big-tile grid state for rendering.
  void buildGrid(TileGridState& out, int selected) const;

  // Actions from tiles / pickers:
  void toggleCenter();
  int radiusIndex() const { return radius_idx_; }
  void setRadiusIndex(int idx);
  static const char* radiusLabel(int idx);
  int zoomIndex() const { return max_z_ - 10; }
  void setZoomIndex(int idx);
  static const char* zoomLabel(int idx);

  void startDownload();
  void cancelDownload();

 private:
  struct Box { int32_t x0 = 0, x1 = 0, y0 = 0, y1 = 0; };
  static Box tilesForArea(double lat, double lon, int radius_km, int z);
  static int minZoomFor(int max_z) { return max_z >= 12 ? max_z - 4 : 8; }
  static bool isBlockedHost(const char* url);
  static bool validTemplate(const char* url);
  static bool formatUrl(const char* tmpl, int z, int32_t x, int32_t y, char* out, size_t n);

  bool currentCenter(double& lat, double& lon) const;
  int estimateTiles(double lat, double lon, int radius_km, int min_z, int max_z) const;
  void stopDownload(const char* reason);
  void advanceCursor();
  void saveResume() const;
  void clearResume() const;
  bool loadResume();

  MapView* map_ = nullptr;
  Gps* gps_ = nullptr;
  WifiMgr* wifi_ = nullptr;
  SdStore* store_ = nullptr;

  bool use_gps_ = true;
  int radius_idx_ = 1;  // 0=5, 1=10, 2=25, 3=50 km
  int max_z_ = 13;      // 10..14
  bool dirty_ = false;
  bool has_resume_ = false;
  double resume_lat_ = 0, resume_lon_ = 0;

  bool running_ = false;
  bool dl_inflight_ = false;
  double job_lat_ = 0, job_lon_ = 0;
  int job_radius_ = 10;
  int job_min_z_ = 9, job_max_z_ = 13;
  int cur_z_ = 9;
  int32_t cur_x_ = 0, cur_y_ = 0;
  Box cur_box_{};
  int total_ = 0, done_ = 0, saved_ = 0, skipped_ = 0, failed_ = 0;
  uint32_t last_req_ms_ = 0;
  char note_[80] = "";
  uint32_t note_hex_ = 0x94A3B8;
};

}  // namespace dm
