// SPDX-License-Identifier: MIT
// DualMesh – thumb-friendly Big-Tile Grid (3x2) and Full-Screen Big-Button Picker (2x2 / 2x3).
// Pure LVGL (zero Arduino/ESP32 deps) so it compiles identically on target and host previewer.
#pragma once
#include <cstdint>
#include <lvgl.h>

namespace dm {

// --- Reusable Paginated Big-Tile Grid (3 cols x 2 rows, >= 48x48 px touch targets) ---
struct TileGridItem {
  char title[28] = "";
  char subtitle[32] = "";
  uint32_t accent_hex = 0x38BDF8;
  bool active = false;    // highlighted / selected value
  bool disabled = false;  // dimmed
  bool danger = false;    // red accent (e.g. Cancel / SOS)
};

struct TileGridState {
  static constexpr int kPerPage = 6;
  char header[44] = "";
  char status[68] = "";
  uint32_t status_hex = 0x94A3B8;
  int count = 0;                 // 0..6 items on current page
  TileGridItem items[kPerPage];
  int selected = 0;              // 0..count-1, or -1 if footer focused
  int page = 0;                  // 0-based
  int total_pages = 1;
  bool show_back = true;
  char back_label[16] = "Back";
};

class TileGridScreen {
 public:
  void build(lv_obj_t* parent);
  void update(const TileGridState& s);
  lv_obj_t* root() const { return root_; }
  // Hit-test (320x240):
  //   0..5 = tile index, 100 = Prev page, 101 = Back, 102 = Next page, -1 = miss.
  int hitTest(int x, int y) const;

 private:
  static constexpr int kW = 320, kH = 240;
  static constexpr int kHdrH = 38;   // title + status subline
  static constexpr int kFootH = 38;  // big Prev / Back / Next buttons
  static constexpr int kTileW = 98;
  static constexpr int kTileH = 74;  // > 48px tall!

  lv_obj_t* root_ = nullptr;
  lv_obj_t* hdr_ = nullptr;
  lv_obj_t* lbl_hdr_ = nullptr;
  lv_obj_t* lbl_page_ = nullptr;
  lv_obj_t* lbl_stat_ = nullptr;
  lv_obj_t* tile_[6] = {};
  lv_obj_t* tile_bar_[6] = {};
  lv_obj_t* tile_title_[6] = {};
  lv_obj_t* tile_sub_[6] = {};
  lv_obj_t* foot_ = nullptr;
  lv_obj_t* btn_prev_ = nullptr;
  lv_obj_t* btn_back_ = nullptr;
  lv_obj_t* lbl_back_ = nullptr;
  lv_obj_t* btn_next_ = nullptr;
  int shown_count_ = 0;
  int page_ = 0, total_pages_ = 1;
};

// --- Reusable Full-Screen Big-Button Picker (replaces cramped dropdowns) ---
// Shows up to 4 large buttons per page (2x2, 148x64 px each — way above 48x48 px!)
// or 6 buttons (2x3, 148x46 px) with big Prev / Back / Next buttons at bottom.
struct BigPickerState {
  static constexpr int kPerPage = 4;  // 4 huge 148x66 px buttons per page!
  char title[44] = "";
  int total_options = 0;
  int page = 0;                       // 0-based
  int current_idx = -1;               // currently active value (highlighted green)
  int focused_slot = 0;               // 0..page_count-1
  int page_count = 0;                 // 0..4 items on this page
  char labels[kPerPage][36] = {};
  int global_idx[kPerPage] = {};
  bool swatches = false;             // theme picker: show color swatches
  uint32_t swatch[kPerPage][3] = {};  // bg, accent, focus (RGB888)
};

class BigPickerScreen {
 public:
  void build(lv_obj_t* parent);
  void update(const BigPickerState& s);
  lv_obj_t* root() const { return root_; }
  // Hit-test (320x240):
  //   0..3 = option slot on page, 100 = Prev, 101 = Back/Cancel, 102 = Next, -1 = miss.
  int hitTest(int x, int y) const;

 private:
  static constexpr int kW = 320, kH = 240;
  static constexpr int kHdrH = 32;
  static constexpr int kFootH = 44;
  static constexpr int kBtnW = 148;
  static constexpr int kBtnH = 70;  // generous 148x70 px thumb target!

  lv_obj_t* root_ = nullptr;
  lv_obj_t* lbl_title_ = nullptr;
  lv_obj_t* lbl_page_ = nullptr;
  lv_obj_t* opt_btn_[4] = {};
  lv_obj_t* opt_lbl_[4] = {};
  lv_obj_t* opt_tag_[4] = {};
  lv_obj_t* opt_sw_[4][3] = {};
  lv_obj_t* btn_prev_ = nullptr;
  lv_obj_t* btn_back_ = nullptr;
  lv_obj_t* btn_next_ = nullptr;
  int page_count_ = 0;
  int page_ = 0, total_pages_ = 1;
};

}  // namespace dm
