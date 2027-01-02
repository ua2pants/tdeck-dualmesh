// SPDX-License-Identifier: MIT
// T.A.S.K. Deck – Follower alert screens (pure LVGL 8.4, theme-aware, host-renderable).
#pragma once
#include <cstdint>
#include <lvgl.h>
#include "detector_logic.h"

namespace dm {

struct FollowerTopBar {
  char node_name[32] = "TASK-Deck";
  char time_str[8] = "--:--";
  int batt_pct = -1;
  bool gps_enabled = false;
  bool gps_fix = false;
  uint8_t gps_sats = 0;
};

struct FollowerTopWidgets {
  lv_obj_t* lbl_name = nullptr;
  lv_obj_t* gps_pill = nullptr;
  lv_obj_t* lbl_gps = nullptr;
  lv_obj_t* lbl_time = nullptr;
  lv_obj_t* batt_box = nullptr;
  lv_obj_t* lbl_batt = nullptr;
};

// ---- 1. Follower Alert Popup ----
struct FollowerAlertState {
  FollowerTopBar bar;
  uint32_t id_hash = 0;
  char device_name[32] = "";
  char short_id[8] = "#0000";
  int8_t rssi = -100;
  int place_count = 0;
  char summary[64] = "";  // e.g. "Seen at 4 places over 2.3 mi / 18 min"
  int focused = 2;        // 0=Send, 1=It's mine, 2=Details (default), 3=Dismiss
};

class FollowerAlertScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const FollowerAlertState& s);
  int hitTest(int x, int y) const;  // 0=Send, 1=Ignore, 2=Details, 3=Dismiss, -1=none
 private:
  lv_obj_t* root_ = nullptr;
  FollowerTopWidgets bar_;
  lv_obj_t* lbl_dev_ = nullptr;
  lv_obj_t* lbl_rssi_ = nullptr;
  lv_obj_t* lbl_sum_ = nullptr;
  lv_obj_t* btn_[4] = {};
  lv_obj_t* btn_lbl_[4] = {};
};

// ---- 2. Follower Details (Breadcrumb GPS Trail + Table) ----
struct FollowerPlaceRow {
  int32_t lat_e7 = 0;
  int32_t lon_e7 = 0;
  char time_str[8] = "--:--";
  int8_t rssi = -100;
};

struct FollowerDetailState {
  FollowerTopBar bar;
  uint32_t id_hash = 0;
  char device_name[32] = "";
  char short_id[8] = "#0000";
  int total_places = 0;
  FollowerPlaceRow places[4] = {};
  int shown_places = 0;
  int focused = 2;  // 0=Back, 1=It's mine, 2=Track (default)
};

class FollowerDetailScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const FollowerDetailState& s);
  int hitTest(int x, int y) const;  // 0=Back, 1=Ignore, 2=Track, -1=none
 private:
  lv_obj_t* root_ = nullptr;
  FollowerTopWidgets bar_;
  lv_obj_t* lbl_title_ = nullptr;
  lv_obj_t* lbl_places_ = nullptr;
  lv_obj_t* map_box_ = nullptr;
  lv_obj_t* trail_line_ = nullptr;
  lv_point_t trail_pts_[4] = {};
  lv_obj_t* ring_last_ = nullptr;
  lv_obj_t* dot_[4] = {};
  lv_obj_t* dot_lbl_[4] = {};
  lv_obj_t* row_dot_[4] = {};
  lv_obj_t* row_num_[4] = {};
  lv_obj_t* row_time_[4] = {};
  lv_obj_t* row_rssi_[4] = {};
  lv_obj_t* btn_[3] = {};
  lv_obj_t* btn_lbl_[3] = {};
};

// ---- 3. Send Confirm Screen (Default = PUBLIC, Cancel focused) ----
struct FollowerConfirmState {
  FollowerTopBar bar;
  uint8_t send_to = FollowerSendPublic;  // 0=Public, 1=Team, 2=Contacts
  char mt_dest[32] = "Meshtastic: Public";
  char mc_dest[32] = "MeshCore: Public";
  char coords[40] = "No GPS fix";
  char dev_line[64] = "";
  int focused = 3;  // 0=Public, 1=Team, 2=Contacts, 3=Cancel (default), 4=Send to both
};

class FollowerConfirmScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const FollowerConfirmState& s);
  int hitTest(int x, int y) const;  // 0=Public, 1=Team, 2=Contacts, 3=Cancel, 4=Send, -1=none
 private:
  lv_obj_t* root_ = nullptr;
  FollowerTopWidgets bar_;
  lv_obj_t* dest_btn_[3] = {};
  lv_obj_t* dest_t_[3] = {};
  lv_obj_t* dest_s_[3] = {};
  lv_obj_t* lbl_mt_ = nullptr;
  lv_obj_t* lbl_mc_ = nullptr;
  lv_obj_t* lbl_coords_ = nullptr;
  lv_obj_t* lbl_dev_ = nullptr;
  lv_obj_t* btn_[2] = {};
  lv_obj_t* btn_lbl_[2] = {};
};

// ---- 4. Alert Sent + 5-min Location Updates Toggle ----
struct FollowerSentState {
  FollowerTopBar bar;
  char mt_status[28] = "Sent to Public";
  char mc_status[28] = "Sent to Public";
  bool mt_ok = true;
  bool mc_ok = true;
  bool resend_on = false;      // OFF by default
  char countdown[36] = "Off - tap to enable";
  int focused = 0;             // 0=Resend card, 1=Stop sharing, 2=Done
};

class FollowerSentScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const FollowerSentState& s);
  int hitTest(int x, int y) const;  // 0=Toggle resend, 1=Stop sharing, 2=Done, -1=none
 private:
  lv_obj_t* root_ = nullptr;
  FollowerTopWidgets bar_;
  lv_obj_t* lbl_mt_ = nullptr;
  lv_obj_t* lbl_mc_ = nullptr;
  lv_obj_t* card_resend_ = nullptr;
  lv_obj_t* pill_resend_ = nullptr;
  lv_obj_t* pill_lbl_ = nullptr;
  lv_obj_t* lbl_count_ = nullptr;
  lv_obj_t* btn_[2] = {};
  lv_obj_t* btn_lbl_[2] = {};
};

// ---- 5. My Devices Ignore List + Learn (2 min) + Review ----
struct MyDevicesTile {
  char name[32] = "";
  char sub[32] = "";
  bool selected = true;  // used in Review mode
};

struct MyDevicesState {
  FollowerTopBar bar;
  uint8_t mode = 0;  // 0=List, 1=Learning, 2=Review, 3=CancelledMoved
  int page = 0;
  int total_pages = 1;
  MyDevicesTile tiles[2] = {};
  int tile_count = 0;
  int learn_found = 0;
  int learn_selected = 0;
  char learn_time[16] = "2:00";
  int focused = 2;  // List: 0=Rm0, 1=Rm1, 2=Learn, 3=Back, 4=Alerts, 5=Next; Learn: 0=Cancel, 1=Review; Review: 0=T0, 1=T1, 2=Cancel, 3=Save, 4=Next
};

class MyDevicesScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const MyDevicesState& s);
  int hitTest(int x, int y, uint8_t mode) const;
 private:
  lv_obj_t* root_ = nullptr;
  FollowerTopWidgets bar_;
  lv_obj_t* lbl_hdr_ = nullptr;
  lv_obj_t* lbl_right_ = nullptr;
  // Tiles (shared by List and Review)
  lv_obj_t* tile_[2] = {};
  lv_obj_t* tile_name_[2] = {};
  lv_obj_t* tile_sub_[2] = {};
  lv_obj_t* tile_btn_[2] = {};
  lv_obj_t* tile_btn_lbl_[2] = {};
  lv_obj_t* lbl_empty_ = nullptr;
  // Learn scanning box
  lv_obj_t* learn_box_ = nullptr;
  lv_obj_t* learn_t1_ = nullptr;
  lv_obj_t* learn_t2_ = nullptr;
  lv_obj_t* learn_t3_ = nullptr;
  // Primary mid button (Learn my devices)
  lv_obj_t* btn_learn_ = nullptr;
  lv_obj_t* btn_learn_lbl_ = nullptr;
  // Bottom 3 buttons
  lv_obj_t* bot_btn_[3] = {};
  lv_obj_t* bot_lbl_[3] = {};
};

// ---- 6. Follower Alert Settings (2 pages, NO Vibe, Send to Public/Team/Contacts) ----
struct FollowerSettingsState {
  FollowerTopBar bar;
  int page = 0;  // 0 or 1
  FollowerConfig cfg;
  int ignored_count = 0;
  bool has_gps = true;
  int focused = 0;
  // Page 0 focus: 0=On, 1=Off, 2=Low, 3=Med, 4=High, 5=Places, 6=Distance, 7=Back, 8=Next
  // Page 1 focus: 0=Public, 1=Team, 2=Contacts, 3=Window, 4=Sound, 5=Auto-send, 6=My Devices, 7=Prev, 8=Done
};

class FollowerSettingsScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const FollowerSettingsState& s);
  int hitTest(int x, int y, int page) const;
 private:
  lv_obj_t* root_ = nullptr;
  FollowerTopWidgets bar_;
  // Page 0 widgets
  lv_obj_t* p0_ = nullptr;
  lv_obj_t* lbl_gps_warn_ = nullptr;
  lv_obj_t* p0_btn_[9] = {};
  lv_obj_t* p0_lbl_[9] = {};
  lv_obj_t* p0_sub_[2] = {};  // sub-labels for Places & Distance
  // Page 1 widgets
  lv_obj_t* p1_ = nullptr;
  lv_obj_t* p1_btn_[9] = {};
  lv_obj_t* p1_lbl_[9] = {};
  lv_obj_t* p1_sub_[4] = {};  // sub-labels for Window, Sound, Auto-send, My Devices
};

}  // namespace dm
