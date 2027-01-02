// SPDX-License-Identifier: MIT
// DualMesh v2 – LVGL 8.4 big-touch screens matching the approved mockups:
// More, GPS & Compass, Radios, Device Status, RF Scan (915 + Wi-Fi),
// Detector (scrollable big filters + hit cards + hold bar), Detector Details, and Track.
#pragma once
#include <cstdint>
#include <lvgl.h>
#include "detector_logic.h"
#include "detector_sig.h"

namespace dm {

// ---- More (3x2 big-tile grid) ----
class MoreScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void setSelected(int idx);
  int hitTest(int x, int y) const;  // 0..5 tiles, 100 = Home, -1 = none
 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* tiles_[6] = {};
  lv_obj_t* keys_[6] = {};
};

// ---- GPS & Compass ----
struct GpsCompassState {
  bool enabled = false;
  bool fix = false;
  int32_t lat_e7 = 0, lon_e7 = 0;
  int32_t alt_dm = 0;
  uint8_t sats = 0;
  float speed_kmh = 0.0f;
  float course_deg = 0.0f;
  uint32_t age_s = 0;
};

class GpsCompassScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const GpsCompassState& s);
  int hitTest(int x, int y) const;  // 100 = Back/Home
 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* lbl_stat_ = nullptr;
  lv_obj_t* lbl_lat_ = nullptr;
  lv_obj_t* lbl_lon_ = nullptr;
  lv_obj_t* lbl_alt_ = nullptr;
  lv_obj_t* lbl_spd_ = nullptr;
  lv_obj_t* lbl_crs_ = nullptr;
  lv_obj_t* lbl_age_ = nullptr;
  lv_obj_t* dial_ = nullptr;
  lv_color_t* dial_buf_ = nullptr;
};

// ---- Settings > Radios ----
struct RadiosState {
  bool mt_on = true;
  bool mc_on = true;
  char mt_desc[48] = "";
  char mc_desc[48] = "";
  int16_t mt_rssi = 0;
  float mt_snr = 0.0f;
  bool mt_has_rx = false;
  int16_t mc_rssi = 0;
  float mc_snr = 0.0f;
  bool mc_has_rx = false;
  int selected = 0;  // 0 = MT, 1 = MC, 2 = Meshtastic region, 3 = MeshCore preset, 4 = Back
  char mt_region[24] = "";
  char mc_preset[28] = "";
};

class RadiosScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const RadiosState& s);
  int hitTest(int x, int y) const;  // 0 = toggle MT, 1 = toggle MC, 2 = MT region, 3 = MC preset, 100 = Back
 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* card_[2] = {};
  lv_obj_t* state_lbl_[2] = {};
  lv_obj_t* desc_lbl_[2] = {};
  lv_obj_t* rx_lbl_[2] = {};
  lv_obj_t* btn_back_ = nullptr;
  lv_obj_t* btn_region_ = nullptr;
  lv_obj_t* btn_preset_ = nullptr;
  lv_obj_t* region_lbl_ = nullptr;
  lv_obj_t* preset_lbl_ = nullptr;
};

// ---- Settings > Device Status ----
struct DeviceStatusState {
  int batt_pct = 0;
  float batt_v = 0.0f;
  char power_src[16] = "battery";
  bool sd_ok = false;
  uint32_t sd_free_mb = 0;
  uint32_t sd_total_mb = 0;
  char wifi_str[28] = "Off";
  char bt_str[28] = "Off";
  uint32_t uptime_s = 0;
  char fw_ver[32] = "";
};

class DeviceStatusScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const DeviceStatusState& s);
  int hitTest(int x, int y) const;  // 100 = Back
 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* lbl_[5] = {};
};

// ---- RF Scan (915 MHz + Wi-Fi 2.4 GHz) ----
struct RfScanUiState {
  int tab = 0;  // 0 = 915 MHz, 1 = Wi-Fi 2.4
  bool paused = false;
  int focused_btn = 0;  // 0 = Pause, 1 = Home
  uint32_t mt_freq_hz = 906875000u;
  uint32_t mc_freq_hz = 910525000u;
  const int8_t* spec_bins = nullptr;  // 130 bins
  int n_bins = 130;
  // Waterfall reader callback: (row 0..47, bin 0..129) -> dBm
  int8_t (*wf_at)(int row, int bin, void* ctx) = nullptr;
  void* wf_ctx = nullptr;
  uint8_t wifi_cnt[13] = {};
  uint16_t wifi_total = 0;
};

class RfScanScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const RfScanUiState& s);
  int hitTest(int x, int y) const;  // 10 = 915 tab, 11 = WiFi tab, 20 = Pause, 21 = Home
 private:
  static constexpr int kPW = 275, kSH = 46, kWH = 47;
  static constexpr int kWfiW = 283, kWfiH = 92;
  lv_obj_t* root_ = nullptr;
  lv_obj_t* tab_[2] = {};
  lv_obj_t* btn_[2] = {};
  lv_obj_t* btn_lbl_[2] = {};
  // 915 group
  lv_obj_t* grp915_ = nullptr;
  lv_obj_t* lbl_mt_ = nullptr;
  lv_obj_t* lbl_mc_ = nullptr;
  lv_obj_t* sp_canvas_ = nullptr;
  lv_obj_t* wf_canvas_ = nullptr;
  lv_color_t* sp_buf_ = nullptr;
  lv_color_t* wf_buf_ = nullptr;
  // WiFi group
  lv_obj_t* grp_wifi_ = nullptr;
  lv_obj_t* wifi_bars_[13] = {};
  lv_obj_t* wifi_cnt_lbl_[13] = {};
  lv_obj_t* wifi_sum_ = nullptr;
};

// ---- Detector ----
struct DetectorCardView {
  uint32_t id_hash = 0;
  DetCategory cat = CatTracker;
  char name[32] = "";
  char detail[48] = "";
  int8_t rssi = -100;
  uint32_t age_s = 0;
  bool following = false;
};

struct DetectorUiState {
  bool scanning = true;
  bool has_gps = true;
  int total_hits = 0;
  bool cat_on[CatCount] = {true, true, true, true, true};
  int chip_scroll_x = 0;
  DetectorCardView cards[3];
  int n_cards = 0;
  int focused_card = 0;   // 0..2
  int held_card = -1;     // -1 = none, 0..2 = touch-holding
  uint8_t hold_pct = 0;   // 0..100 fill progress
};

class DetectorScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const DetectorUiState& s);
  int hitTest(int x, int y, int chip_scroll_x) const;
  // Returns: 100 = Back/Home, 10..14 = filter chip 0..4, 0..2 = hit card 0..2, -1 = none
  static constexpr int kChipW = 86;
  static constexpr int kChipGap = 5;
  static constexpr int kMaxChipScroll = (CatCount * (kChipW + kChipGap)) - 312;
 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* lbl_hdr_ = nullptr;
  lv_obj_t* lbl_hits_ = nullptr;
  lv_obj_t* chip_strip_ = nullptr;
  lv_obj_t* chip_btn_[CatCount] = {};
  lv_obj_t* card_[3] = {};
  lv_obj_t* card_accent_[3] = {};
  lv_obj_t* card_name_[3] = {};
  lv_obj_t* card_detail_[3] = {};
  lv_obj_t* card_dbm_[3] = {};
  lv_obj_t* card_age_[3] = {};
  lv_obj_t* card_bars_[3][4] = {};
  lv_obj_t* card_prog_bg_[3] = {};
  lv_obj_t* card_prog_fg_[3] = {};
  lv_obj_t* lbl_empty_ = nullptr;
};

// ---- Detector Details ----
struct DetectorDetailState {
  char name[32] = "";
  char type_str[32] = "";
  char cat_str[20] = "";
  char conf_str[16] = "";
  char mac_str[20] = "";
  char reason[64] = "";
  int8_t rssi = -100;
  int8_t peak_rssi = -100;
  uint32_t first_age_s = 0;
  uint32_t last_age_s = 0;
  uint32_t hit_count = 0;
  float travel_m = 0.0f;
  bool following = false;
  int focused_btn = 0;  // 0 = Track, 1 = It's mine, 2 = Back
};

class DetectorDetailScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const DetectorDetailState& s);
  int hitTest(int x, int y) const;  // 0 = Track, 1 = It's mine, 2 = Back
 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* lbl_title_ = nullptr;
  lv_obj_t* lbl_body_ = nullptr;
  lv_obj_t* btn_track_ = nullptr;
  lv_obj_t* btn_mine_ = nullptr;
  lv_obj_t* btn_back_ = nullptr;
};

// ---- Track ----
struct TrackUiState {
  char name[32] = "";
  char type_str[32] = "";
  bool beep_on = true;
  TrackEstimate est;
  int8_t spark[TrackEstimator::kSparkCap] = {};
  int spark_n = 0;
  int focused_btn = 1;  // 0 = Stop, 1 = Mark spot, 2 = Details, 3 = Back
};

class TrackScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const TrackUiState& s);
  int hitTest(int x, int y) const;  // 50 = Beep toggle, 0 = Stop, 1 = Mark spot, 2 = Details, 3 = Back
 private:
  static constexpr int kMeterW = 148, kMeterH = 17;
  static constexpr int kSparkW = 148, kSparkH = 29;
  static constexpr int kDialW = 103, kDialH = 100;
  lv_obj_t* root_ = nullptr;
  lv_obj_t* lbl_name_ = nullptr;
  lv_obj_t* lbl_type_ = nullptr;
  lv_obj_t* beep_pill_ = nullptr;
  lv_obj_t* beep_knob_ = nullptr;
  lv_obj_t* lbl_trend_ = nullptr;
  lv_obj_t* lbl_dbm_ = nullptr;
  lv_obj_t* lbl_peak_ = nullptr;
  lv_obj_t* lbl_dir_ = nullptr;
  lv_obj_t* lbl_conf_ = nullptr;
  lv_obj_t* meter_c_ = nullptr;
  lv_obj_t* spark_c_ = nullptr;
  lv_obj_t* dial_c_ = nullptr;
  lv_color_t* meter_buf_ = nullptr;
  lv_color_t* spark_buf_ = nullptr;
  lv_color_t* dial_buf_ = nullptr;
  lv_obj_t* btn_[4] = {};
};


// ---- US Maps by State Picker ----
struct UsStateRowUi {
  char name[36] = "";
  char meta[24] = "";
};

struct UsStatePickerState {
  UsStateRowUi rows[4] = {};
  int row_count = 0;
  int page = 0;
  int total_pages = 1;
  int focused = 0;          // 0..3 = row, 4 = Prev, 5 = Next, 6 = Back
  bool loading = false;
  char status[72] = "";
};

class UsStatePickerScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const UsStatePickerState& s);
  int hitTest(int x, int y) const;  // 0..3 = row, 4 = Prev, 5 = Next, 6 = Back, -1 = none
 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* lbl_page_ = nullptr;
  lv_obj_t* lbl_status_ = nullptr;
  lv_obj_t* row_[4] = {};
  lv_obj_t* row_name_[4] = {};
  lv_obj_t* row_meta_[4] = {};
  lv_obj_t* btn_[3] = {};
};

// ---- US State Packs Detail & Downloader ----
struct UsPackRowUi {
  char title[48] = "";
  char sub[32] = "";
  char badge[20] = "";
  uint32_t badge_hex = 0x94A3B8;
  bool active = false;
};

struct UsStatePacksState {
  char state_name[36] = "";
  char sd_label[28] = "";
  bool low_space = false;
  bool loading = false;
  bool downloading = false;
  uint8_t dl_pct = 0;
  char summary[80] = "";
  UsPackRowUi rows[3] = {};
  int row_count = 0;
  int page = 0;
  int total_pages = 1;
  int focused = 3;          // 0..2 = pack row, 3 = Download All / Cancel, 4 = Next page, 5 = Back
};

class UsStatePacksScreen {
 public:
  void build(lv_obj_t* parent);
  void setVisible(bool v);
  lv_obj_t* root() const { return root_; }
  void update(const UsStatePacksState& s);
  int hitTest(int x, int y) const;  // 0..2 = pack, 3 = Download/Cancel, 4 = Page, 5 = Back, -1 = none
 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* lbl_title_ = nullptr;
  lv_obj_t* lbl_sd_ = nullptr;
  lv_obj_t* lbl_summary_ = nullptr;
  lv_obj_t* bar_dl_ = nullptr;
  lv_obj_t* bar_fill_ = nullptr;
  lv_obj_t* row_[3] = {};
  lv_obj_t* row_title_[3] = {};
  lv_obj_t* row_sub_[3] = {};
  lv_obj_t* row_badge_[3] = {};
  lv_obj_t* btn_[3] = {};
  lv_obj_t* btn_lbl_[3] = {};
};

}  // namespace dm
