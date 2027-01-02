// SPDX-License-Identifier: MIT
// DualMesh – 3x2 icon-grid Home Screen (pure LVGL, host-renderable).
#pragma once
#include <cstdint>
#include <lvgl.h>

namespace dm {

struct HomeState {
  char node_name[32] = "TASK-Deck";
  char time_str[8] = "--:--";
  int batt_pct = -1;       // 0..100 %, 101 = USB, -1 = unknown
  bool gps_enabled = false;
  bool gps_fix = false;
  uint8_t gps_sats = 0;
  bool mt_active = true;
  bool mc_active = true;
  uint32_t mt_unread = 0;
  uint32_t mc_unread = 0;
  bool sos_active = false;
  bool follower_alert = false;
  char follower_label[24] = "";
  int selected = 0;        // 0..5
};

enum HomeTile : int {
  HomeTileMessages = 0,
  HomeTileNodes = 1,
  HomeTileMap = 2,
  HomeTileContacts = 3,
  HomeTileSettings = 4,
  HomeTileMore = 5,
  HomeTileSos = 5,  // legacy alias
  HomeTileCount = 6,
};

class HomeScreen {
 public:
  void build(lv_obj_t* parent);
  void update(const HomeState& s);
  lv_obj_t* root() const { return root_; }
  // Hit-test screen coordinates (320x240):
  //   0..5 = tile index, -2 = top status bar (opens Status), -3 = follower banner, -1 = none.
  int hitTest(int x, int y) const;

 private:
  static constexpr int kW = 320;
  static constexpr int kH = 240;
  static constexpr int kTopH = 24;
  static constexpr int kBotH = 36;
  static constexpr int kTileW = 98;
  static constexpr int kTileH = 86;

  lv_obj_t* root_ = nullptr;
  // Top status bar
  lv_obj_t* top_ = nullptr;
  lv_obj_t* lbl_name_ = nullptr;
  lv_obj_t* gps_pill_ = nullptr;
  lv_obj_t* lbl_gps_ = nullptr;
  lv_obj_t* lbl_time_ = nullptr;
  lv_obj_t* batt_box_ = nullptr;
  lv_obj_t* lbl_batt_ = nullptr;
  // 3x2 tiles
  lv_obj_t* tile_[HomeTileCount] = {};
  lv_obj_t* tile_key_[HomeTileCount] = {};
  lv_obj_t* tile_icon_[HomeTileCount] = {};
  lv_obj_t* tile_lbl_[HomeTileCount] = {};
  lv_obj_t* msg_badge_ = nullptr;
  lv_obj_t* more_badge_ = nullptr;
  lv_obj_t* follow_bar_ = nullptr;
  lv_obj_t* follow_lbl_ = nullptr;
  lv_obj_t* sos_hint_[3] = {};
  bool follow_on_ = false;
  // Bottom status strip
  lv_obj_t* bot_ = nullptr;
  lv_obj_t* mt_dot_ = nullptr;
  lv_obj_t* mt_lbl_ = nullptr;
  lv_obj_t* mt_badge_ = nullptr;
  lv_obj_t* mc_dot_ = nullptr;
  lv_obj_t* mc_lbl_ = nullptr;
  lv_obj_t* mc_badge_ = nullptr;

  void buildIconMessages(lv_obj_t* box);
  void buildIconNodes(lv_obj_t* box);
  void buildIconMap(lv_obj_t* box);
  void buildIconContacts(lv_obj_t* box);
  void buildIconSettings(lv_obj_t* box);
  void buildIconSos(lv_obj_t* box);
};

}  // namespace dm
