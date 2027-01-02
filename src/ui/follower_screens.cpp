// SPDX-License-Identifier: MIT
// T.A.S.K. Deck – Follower alert screens (pure LVGL 8.4, theme-aware via dm::theme::map).
#include "ui/follower_screens.h"
#include "ui/theme.h"

#include <cstdio>
#include <cstring>
#include <cmath>

namespace dm {

namespace {

constexpr int kW = 320;
constexpr int kH = 240;

// Classic palette keys -> automatically mapped to active theme (Task, Neon, NightOps, Oled, Classic).
constexpr uint32_t kBg       = 0x0D131C;  // Task #0f1316
constexpr uint32_t kSurface  = 0x182330;  // Task #182027
constexpr uint32_t kSurface2 = 0x1E293B;  // Task #212b33
constexpr uint32_t kBorder   = 0x2B3B4E;  // Task #3a4752
constexpr uint32_t kText     = 0xF8FAFC;  // Task #e8edf1
constexpr uint32_t kMuted    = 0x94A3B8;  // Task #a9b4bd
constexpr uint32_t kAccent   = 0xFBBF24;  // Task #e3a33b
constexpr uint32_t kFocus    = 0x38BDF8;  // Task #ffd479
constexpr uint32_t kDanger   = 0xEF4444;  // Task #ff8a80
constexpr uint32_t kOk       = 0x4ADE80;  // Task #8fd694
constexpr uint32_t kMc       = 0x0284C7;  // Task #8fc1e3
constexpr uint32_t kDarkTxt  = 0x000000;  // Task #0f1316
constexpr uint32_t kOkBg     = 0x0F291E;  // Task #1e3328
constexpr uint32_t kMcBg     = 0x0C4A6E;  // Task #1b2e3c
constexpr uint32_t kDangerBg = 0x4A1515;  // Task #3a2222
constexpr uint32_t kWarnBg   = 0x2B2110;  // Task #33291a

inline lv_color_t hex(uint32_t c) { return lv_color_hex(theme::map(c)); }

const lv_font_t* fontFor(int sz) {
  switch (sz) {
    case 12: return &dm_font_12;
    case 20: return &dm_font_20;
    default: return &dm_font_14;
  }
}

void clearStyle(lv_obj_t* o) {
  lv_obj_remove_style_all(o);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

void setLbl(lv_obj_t* l, const char* t) {
  if (!l) return;
  const char* cur = lv_label_get_text(l);
  if (!cur || std::strcmp(cur, t) != 0) lv_label_set_text(l, t);
}

lv_obj_t* makeRoot(lv_obj_t* parent) {
  lv_obj_t* r = lv_obj_create(parent);
  clearStyle(r);
  lv_obj_set_pos(r, 0, 0);
  lv_obj_set_size(r, kW, kH);
  lv_obj_set_style_bg_color(r, hex(kBg), 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
  lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
  return r;
}

lv_obj_t* makeRect(lv_obj_t* p, int x, int y, int w, int h, uint32_t bg, int r = 8,
                   uint32_t bd = kBorder, int bw = 0) {
  lv_obj_t* o = lv_obj_create(p);
  clearStyle(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, hex(bg), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (r) lv_obj_set_style_radius(o, r, 0);
  if (bw > 0) {
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_color(o, hex(bd), 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
  }
  return o;
}

lv_obj_t* makeDot(lv_obj_t* p, int cx, int cy, int d, uint32_t bg, uint32_t bd = 0, int bw = 0) {
  return makeRect(p, cx - d / 2, cy - d / 2, d, d, bg, LV_RADIUS_CIRCLE, bd, bw);
}

lv_obj_t* makeLbl(lv_obj_t* p, int x, int y, int w, const char* s, int sz = 14,
                  uint32_t col = kText, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  lv_obj_t* l = lv_label_create(p);
  clearStyle(l);
  lv_label_set_text(l, s);
  lv_obj_set_pos(l, x, y);
  lv_obj_set_width(l, w);
  lv_obj_set_style_text_font(l, fontFor(sz), 0);
  lv_obj_set_style_text_color(l, hex(col), 0);
  lv_obj_set_style_text_align(l, align, 0);
  lv_obj_set_style_text_line_space(l, 2, 0);
  return l;
}

enum BtnKind : uint8_t { BkNormal, BkPrimary, BkSelected, BkDanger, BkQuiet };

void styleBtn(lv_obj_t* o, lv_obj_t* lbl, lv_obj_t* sub, BtnKind kind, bool focus) {
  uint32_t bg = kSurface2, fg = kText, sc = kMuted, bd = kBorder;
  if (kind == BkPrimary)  { bg = kAccent;  fg = kDarkTxt; sc = kDarkTxt; bd = kAccent; }
  if (kind == BkSelected) { bg = kWarnBg;  fg = kFocus;   sc = kText;    bd = kAccent; }
  if (kind == BkDanger)   { bg = kDangerBg; fg = kDanger; sc = kText;    bd = kDanger; }
  if (kind == BkQuiet)    { bg = kSurface; fg = kText;    sc = kMuted;   bd = kBorder; }
  lv_obj_set_style_bg_color(o, hex(bg), 0);
  lv_obj_set_style_border_color(o, hex(focus ? kFocus : bd), 0);
  lv_obj_set_style_border_width(o, focus ? 3 : 1, 0);
  if (lbl) lv_obj_set_style_text_color(lbl, hex(fg), 0);
  if (sub) lv_obj_set_style_text_color(sub, hex(sc), 0);
}

lv_obj_t* makeBtn(lv_obj_t* p, int x, int y, int w, int h, const char* s, int sz,
                  lv_obj_t** out_lbl, const char* sub = nullptr, lv_obj_t** out_sub = nullptr) {
  lv_obj_t* o = makeRect(p, x, y, w, h, kSurface2, 8, kBorder, 1);
  if (!sub) {
    lv_obj_t* l = makeLbl(o, 4, (h - fontFor(sz)->line_height) / 2, w - 8, s, sz, kText, LV_TEXT_ALIGN_CENTER);
    if (out_lbl) *out_lbl = l;
  } else {
    const int lh = fontFor(sz)->line_height;
    const int sh = fontFor(12)->line_height;
    const int top = (h - lh - sh) / 2;
    lv_obj_t* l = makeLbl(o, 4, top, w - 8, s, sz, kText, LV_TEXT_ALIGN_CENTER);
    lv_obj_t* sl = makeLbl(o, 4, top + lh, w - 8, sub, 12, kMuted, LV_TEXT_ALIGN_CENTER);
    if (out_lbl) *out_lbl = l;
    if (out_sub) *out_sub = sl;
  }
  return o;
}

void buildTopBar(lv_obj_t* root, FollowerTopWidgets& w) {
  lv_obj_t* top = makeRect(root, 0, 0, kW, 24, 0x151F2B, 0);
  lv_obj_set_style_border_side(top, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_width(top, 1, 0);
  lv_obj_set_style_border_color(top, hex(0x28384A), 0);

  w.lbl_name = makeLbl(top, 7, 4, 136, "TASK-Deck", 14, 0xF1F5F9);
  lv_label_set_long_mode(w.lbl_name, LV_LABEL_LONG_DOT);

  w.gps_pill = makeRect(top, 146, 4, 64, 16, 0x1E293B, 4);
  w.lbl_gps = lv_label_create(w.gps_pill);
  clearStyle(w.lbl_gps);
  lv_obj_set_style_text_font(w.lbl_gps, &dm_font_12, 0);
  lv_obj_center(w.lbl_gps);

  w.lbl_time = makeLbl(top, 214, 4, 46, "--:--", 14, 0xE2E8F0, LV_TEXT_ALIGN_RIGHT);

  w.batt_box = lv_obj_create(top);
  clearStyle(w.batt_box);
  lv_obj_set_pos(w.batt_box, 266, 3);
  lv_obj_set_size(w.batt_box, 48, 18);
  w.lbl_batt = lv_label_create(w.batt_box);
  clearStyle(w.lbl_batt);
  lv_obj_set_pos(w.lbl_batt, 2, 1);
  lv_obj_set_size(w.lbl_batt, 38, 16);
  lv_obj_set_style_text_font(w.lbl_batt, &dm_font_12, 0);
  lv_obj_set_style_text_align(w.lbl_batt, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_border_width(w.lbl_batt, 1, 0);
  lv_obj_set_style_border_color(w.lbl_batt, hex(0x94A3B8), 0);
  lv_obj_set_style_radius(w.lbl_batt, 3, 0);
  makeRect(w.batt_box, 40, 5, 3, 8, 0x94A3B8, 1);
}

void updateTopBar(FollowerTopWidgets& w, const FollowerTopBar& s) {
  setLbl(w.lbl_name, s.node_name[0] ? s.node_name : "TASK-Deck");
  setLbl(w.lbl_time, s.time_str[0] ? s.time_str : "--:--");
  char gtxt[16];
  if (!s.gps_enabled) {
    std::snprintf(gtxt, sizeof(gtxt), "GPS OFF");
    lv_obj_set_style_bg_color(w.gps_pill, hex(0x1E293B), 0);
    lv_obj_set_style_text_color(w.lbl_gps, hex(0x64748B), 0);
  } else if (s.gps_fix) {
    std::snprintf(gtxt, sizeof(gtxt), "GPS %u", unsigned(s.gps_sats));
    lv_obj_set_style_bg_color(w.gps_pill, hex(0x0F291E), 0);
    lv_obj_set_style_text_color(w.lbl_gps, hex(0x4ADE80), 0);
  } else {
    std::snprintf(gtxt, sizeof(gtxt), "GPS ...");
    lv_obj_set_style_bg_color(w.gps_pill, hex(0x2B2110), 0);
    lv_obj_set_style_text_color(w.lbl_gps, hex(0xFBBF24), 0);
  }
  setLbl(w.lbl_gps, gtxt);

  if (s.batt_pct < 0) {
    lv_obj_add_flag(w.batt_box, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(w.batt_box, LV_OBJ_FLAG_HIDDEN);
    char bt[8];
    if (s.batt_pct > 100) std::snprintf(bt, sizeof(bt), "USB");
    else std::snprintf(bt, sizeof(bt), "%d%%", s.batt_pct);
    setLbl(w.lbl_batt, bt);
    const bool low = s.batt_pct <= 15;
    lv_obj_set_style_bg_color(w.lbl_batt, hex(0xDC2626), 0);
    lv_obj_set_style_bg_opa(w.lbl_batt, low ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(w.lbl_batt, hex(low ? 0xFFFFFF : 0xE2E8F0), 0);
    lv_obj_set_style_border_color(w.lbl_batt, hex(low ? 0xEF4444 : 0x94A3B8), 0);
  }
}

void setVis(lv_obj_t* r, bool v) {
  if (!r) return;
  if (v) lv_obj_clear_flag(r, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
}

}  // namespace

// ======================== 1. FollowerAlertScreen ========================

void FollowerAlertScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  buildTopBar(root_, bar_);

  lv_obj_t* d = makeDot(root_, 17, 40, 18, kDanger);
  lv_obj_t* bang = makeLbl(d, 0, 1, 18, "!", 14, kDarkTxt, LV_TEXT_ALIGN_CENTER);
  (void)bang;
  makeLbl(root_, 32, 28, 279, "Possible follower", 20, kDanger);

  lv_obj_t* card = makeRect(root_, 7, 55, 306, 55, kSurface, 8, kBorder, 1);
  lbl_dev_  = makeLbl(card, 9, 4, 198, "", 16, kText);
  lv_label_set_long_mode(lbl_dev_, LV_LABEL_LONG_DOT);
  lbl_rssi_ = makeLbl(card, 208, 7, 88, "", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  lbl_sum_  = makeLbl(card, 9, 27, 288, "", 14, kMuted);
  lv_label_set_long_mode(lbl_sum_, LV_LABEL_LONG_DOT);

  btn_[0] = makeBtn(root_, 7, 115, 306, 38, "Send \"I'm being followed\"", 16, &btn_lbl_[0]);
  btn_[1] = makeBtn(root_, 7, 157, 151, 38, "It's mine (ignore)", 14, &btn_lbl_[1]);
  btn_[2] = makeBtn(root_, 162, 157, 151, 38, "Details", 14, &btn_lbl_[2]);
  btn_[3] = makeBtn(root_, 7, 199, 306, 37, "Dismiss", 14, &btn_lbl_[3]);
}

void FollowerAlertScreen::setVisible(bool v) { setVis(root_, v); }

void FollowerAlertScreen::update(const FollowerAlertState& s) {
  updateTopBar(bar_, s.bar);
  char dev[48];
  std::snprintf(dev, sizeof(dev), "%s  %s", s.device_name, s.short_id);
  setLbl(lbl_dev_, dev);
  char rs[16];
  std::snprintf(rs, sizeof(rs), "%d dBm", int(s.rssi));
  setLbl(lbl_rssi_, rs);
  setLbl(lbl_sum_, s.summary);

  styleBtn(btn_[0], btn_lbl_[0], nullptr, BkPrimary, s.focused == 0);
  styleBtn(btn_[1], btn_lbl_[1], nullptr, BkNormal,  s.focused == 1);
  styleBtn(btn_[2], btn_lbl_[2], nullptr, BkNormal,  s.focused == 2);
  styleBtn(btn_[3], btn_lbl_[3], nullptr, BkQuiet,   s.focused == 3);
}

int FollowerAlertScreen::hitTest(int x, int y) const {
  if (y >= 115 && y < 153) return 0;
  if (y >= 157 && y < 195) return (x < 160) ? 1 : 2;
  if (y >= 199 && y < 238) return 3;
  return -1;
}

// ======================== 2. FollowerDetailScreen ========================

void FollowerDetailScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  buildTopBar(root_, bar_);

  lbl_title_  = makeLbl(root_, 9, 28, 210, "", 16, kText);
  lv_label_set_long_mode(lbl_title_, LV_LABEL_LONG_DOT);
  lbl_places_ = makeLbl(root_, 218, 31, 93, "", 12, kMuted, LV_TEXT_ALIGN_RIGHT);

  // Left: North-up GPS trail box
  map_box_ = makeRect(root_, 7, 51, 174, 139, kSurface, 8, kBorder, 1);
  // Subtle grid lines
  makeRect(map_box_, 44, 4, 2, 130, kSurface2, 0);
  makeRect(map_box_, 126, 4, 2, 130, kSurface2, 0);
  makeRect(map_box_, 4, 48, 166, 2, kSurface2, 0);
  makeRect(map_box_, 4, 98, 166, 2, kSurface2, 0);
  makeLbl(map_box_, 8, 4, 22, "N", 12, kText, LV_TEXT_ALIGN_CENTER);
  makeLbl(map_box_, 8, 16, 22, "^", 12, kMuted, LV_TEXT_ALIGN_CENTER);
  makeLbl(map_box_, 74, 121, 92, "Your GPS trail", 12, kMuted, LV_TEXT_ALIGN_RIGHT);

  trail_line_ = lv_line_create(map_box_);
  lv_obj_set_style_line_color(trail_line_, hex(kMc), 0);
  lv_obj_set_style_line_width(trail_line_, 3, 0);
  lv_obj_set_style_line_rounded(trail_line_, true, 0);

  ring_last_ = makeDot(map_box_, 0, 0, 24, kSurface, kFocus, 2);
  lv_obj_add_flag(ring_last_, LV_OBJ_FLAG_HIDDEN);

  for (int i = 0; i < 4; ++i) {
    dot_[i] = makeDot(map_box_, 0, 0, 17, kAccent, kBg, 1);
    dot_lbl_[i] = makeLbl(dot_[i], 0, 0, 17, "", 12, kDarkTxt, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(dot_[i], LV_OBJ_FLAG_HIDDEN);
  }

  // Right: Sighting time & dBm table
  lv_obj_t* tbl = makeRect(root_, 186, 51, 127, 139, kSurface, 8, kBorder, 1);
  makeLbl(tbl, 8, 4, 50, "Time", 12, kMuted);
  makeLbl(tbl, 62, 4, 57, "dBm", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  for (int i = 0; i < 4; ++i) {
    const int y = 24 + i * 28;
    row_dot_[i] = makeDot(tbl, 16, y + 8, 16, kAccent);
    row_num_[i] = makeLbl(row_dot_[i], 0, 0, 16, "", 12, kDarkTxt, LV_TEXT_ALIGN_CENTER);
    row_time_[i] = makeLbl(tbl, 29, y, 46, "", 12, kText);
    row_rssi_[i] = makeLbl(tbl, 74, y, 45, "", 12, kText, LV_TEXT_ALIGN_RIGHT);
    lv_obj_add_flag(row_dot_[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(row_time_[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(row_rssi_[i], LV_OBJ_FLAG_HIDDEN);
  }

  btn_[0] = makeBtn(root_, 7, 196, 76, 40, "Back", 14, &btn_lbl_[0]);
  btn_[1] = makeBtn(root_, 88, 196, 105, 40, "It's mine", 14, &btn_lbl_[1]);
  btn_[2] = makeBtn(root_, 198, 196, 115, 40, "Track", 14, &btn_lbl_[2]);
}

void FollowerDetailScreen::setVisible(bool v) { setVis(root_, v); }

void FollowerDetailScreen::update(const FollowerDetailState& s) {
  updateTopBar(bar_, s.bar);
  char hdr[48];
  std::snprintf(hdr, sizeof(hdr), "%s  %s", s.device_name, s.short_id);
  setLbl(lbl_title_, hdr);
  char pl[20];
  std::snprintf(pl, sizeof(pl), "%d place%s", s.total_places, s.total_places == 1 ? "" : "s");
  setLbl(lbl_places_, pl);

  const int n = s.shown_places > 4 ? 4 : (s.shown_places < 0 ? 0 : s.shown_places);
  if (n > 0) {
    int32_t min_la = s.places[0].lat_e7, max_la = min_la;
    int32_t min_lo = s.places[0].lon_e7, max_lo = min_lo;
    for (int i = 1; i < n; ++i) {
      if (s.places[i].lat_e7 < min_la) min_la = s.places[i].lat_e7;
      if (s.places[i].lat_e7 > max_la) max_la = s.places[i].lat_e7;
      if (s.places[i].lon_e7 < min_lo) min_lo = s.places[i].lon_e7;
      if (s.places[i].lon_e7 > max_lo) max_lo = s.places[i].lon_e7;
    }
    const double dlat = double(max_la - min_la);
    const double dlon = double(max_lo - min_lo);
    const double span = (dlat > dlon ? dlat : dlon);
    for (int i = 0; i < n; ++i) {
      int px = 87, py = 70;
      if (span > 1.0) {
        const double nx = (double(s.places[i].lon_e7 - min_lo) + (span - dlon) * 0.5) / span;
        const double ny = (double(s.places[i].lat_e7 - min_la) + (span - dlat) * 0.5) / span;
        px = 26 + int(nx * 124.0);
        py = 108 - int(ny * 84.0);
      } else {
        px = 30 + i * 38;
        py = 96 - i * 20;
      }
      trail_pts_[i] = {lv_coord_t(px), lv_coord_t(py)};
      const bool last = (i == n - 1);
      const uint32_t col = last ? kDanger : kAccent;
      lv_obj_set_pos(dot_[i], px - 8, py - 8);
      lv_obj_set_style_bg_color(dot_[i], hex(col), 0);
      char nb[4];
      std::snprintf(nb, sizeof(nb), "%d", i + 1);
      setLbl(dot_lbl_[i], nb);
      lv_obj_clear_flag(dot_[i], LV_OBJ_FLAG_HIDDEN);
      if (last) {
        lv_obj_set_pos(ring_last_, px - 12, py - 12);
        lv_obj_clear_flag(ring_last_, LV_OBJ_FLAG_HIDDEN);
      }

      lv_obj_set_style_bg_color(row_dot_[i], hex(col), 0);
      setLbl(row_num_[i], nb);
      setLbl(row_time_[i], s.places[i].time_str);
      char db[10];
      std::snprintf(db, sizeof(db), "%d", int(s.places[i].rssi));
      setLbl(row_rssi_[i], db);
      lv_obj_clear_flag(row_dot_[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(row_time_[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(row_rssi_[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_line_set_points(trail_line_, trail_pts_, n);
    lv_obj_clear_flag(trail_line_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(trail_line_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ring_last_, LV_OBJ_FLAG_HIDDEN);
  }
  for (int i = n; i < 4; ++i) {
    lv_obj_add_flag(dot_[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(row_dot_[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(row_time_[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(row_rssi_[i], LV_OBJ_FLAG_HIDDEN);
  }

  styleBtn(btn_[0], btn_lbl_[0], nullptr, BkQuiet,   s.focused == 0);
  styleBtn(btn_[1], btn_lbl_[1], nullptr, BkNormal,  s.focused == 1);
  styleBtn(btn_[2], btn_lbl_[2], nullptr, BkPrimary, s.focused == 2);
}

int FollowerDetailScreen::hitTest(int x, int y) const {
  if (y >= 194) {
    if (x < 85) return 0;
    if (x < 195) return 1;
    return 2;
  }
  return -1;
}

// ======================== 3. FollowerConfirmScreen ========================

void FollowerConfirmScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  buildTopBar(root_, bar_);

  makeLbl(root_, 9, 28, 200, "Confirm alert", 16, kText);
  makeLbl(root_, 210, 31, 101, "Both networks", 12, kMuted, LV_TEXT_ALIGN_RIGHT);

  // Big recipient buttons: Public (default) | Team | Contacts
  dest_btn_[0] = makeBtn(root_, 7,   51, 98, 40, "Public",   14, &dest_t_[0], "Everyone", &dest_s_[0]);
  dest_btn_[1] = makeBtn(root_, 111, 51, 98, 40, "Team",     14, &dest_t_[1], "Private",  &dest_s_[1]);
  dest_btn_[2] = makeBtn(root_, 215, 51, 98, 40, "Contacts", 14, &dest_t_[2], "Direct",   &dest_s_[2]);

  lv_obj_t* card = makeRect(root_, 7, 96, 306, 95, kSurface, 8, kBorder, 1);
  lbl_mt_ = makeLbl(card, 8, 4, 144, "Meshtastic: Public", 12, kOk);
  lbl_mc_ = makeLbl(card, 154, 4, 144, "MeshCore: Public", 12, kMc, LV_TEXT_ALIGN_RIGHT);
  makeRect(card, 7, 22, 292, 1, kBorder, 0);
  makeLbl(card, 8, 26, 290, "I'm being followed.", 14, kText);
  lbl_coords_ = makeLbl(card, 8, 44, 290, "", 14, kText);
  lbl_dev_    = makeLbl(card, 8, 63, 290, "", 12, kMuted);
  lv_label_set_long_mode(lbl_dev_, LV_LABEL_LONG_DOT);

  btn_[0] = makeBtn(root_, 7,   196, 112, 40, "Cancel",       14, &btn_lbl_[0]);
  btn_[1] = makeBtn(root_, 124, 196, 189, 40, "Send to both", 14, &btn_lbl_[1]);
}

void FollowerConfirmScreen::setVisible(bool v) { setVis(root_, v); }

void FollowerConfirmScreen::update(const FollowerConfirmState& s) {
  updateTopBar(bar_, s.bar);
  for (int i = 0; i < 3; ++i) {
    styleBtn(dest_btn_[i], dest_t_[i], dest_s_[i],
             (s.send_to == uint8_t(i)) ? BkSelected : BkNormal, s.focused == i);
  }
  setLbl(lbl_mt_, s.mt_dest);
  setLbl(lbl_mc_, s.mc_dest);
  setLbl(lbl_coords_, s.coords);
  setLbl(lbl_dev_, s.dev_line);

  styleBtn(btn_[0], btn_lbl_[0], nullptr, BkQuiet,   s.focused == 3);
  styleBtn(btn_[1], btn_lbl_[1], nullptr, BkPrimary, s.focused == 4);
}

int FollowerConfirmScreen::hitTest(int x, int y) const {
  if (y >= 49 && y < 93) {
    if (x < 108) return 0;
    if (x < 212) return 1;
    return 2;
  }
  if (y >= 194) return (x < 122) ? 3 : 4;
  return -1;
}

// ======================== 4. FollowerSentScreen ========================

void FollowerSentScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  buildTopBar(root_, bar_);

  makeLbl(root_, 9, 28, 302, "Alert sent", 20, kOk);

  lv_obj_t* c1 = makeRect(root_, 7, 55, 151, 39, kOkBg, 8);
  makeLbl(c1, 8, 2, 135, "Meshtastic", 12, kMuted);
  lbl_mt_ = makeLbl(c1, 8, 18, 135, "Sent to Public", 14, kOk);
  lv_label_set_long_mode(lbl_mt_, LV_LABEL_LONG_DOT);

  lv_obj_t* c2 = makeRect(root_, 162, 55, 151, 39, kMcBg, 8);
  makeLbl(c2, 8, 2, 135, "MeshCore", 12, kMuted);
  lbl_mc_ = makeLbl(c2, 8, 18, 135, "Sent to Public", 14, kMc);
  lv_label_set_long_mode(lbl_mc_, LV_LABEL_LONG_DOT);

  card_resend_ = makeRect(root_, 7, 99, 306, 91, kSurface, 8, kFocus, 3);
  makeLbl(card_resend_, 10, 6, 220, "Resend location", 16, kText);
  makeLbl(card_resend_, 10, 26, 220, "every 5 min", 16, kText);
  pill_resend_ = makeRect(card_resend_, 240, 11, 54, 32, kSurface2, 7, kBorder, 1);
  pill_lbl_ = makeLbl(pill_resend_, 0, 7, 54, "OFF", 14, kText, LV_TEXT_ALIGN_CENTER);

  makeRect(card_resend_, 9, 49, 288, 1, kBorder, 0);
  lbl_count_ = makeLbl(card_resend_, 10, 52, 286, "Off - tap to enable", 14, kText);
  makeLbl(card_resend_, 10, 70, 286, "Stops after 30 minutes", 12, kMuted);

  btn_[0] = makeBtn(root_, 7,   196, 151, 40, "Stop sharing", 14, &btn_lbl_[0]);
  btn_[1] = makeBtn(root_, 162, 196, 151, 40, "Done",         14, &btn_lbl_[1]);
}

void FollowerSentScreen::setVisible(bool v) { setVis(root_, v); }

void FollowerSentScreen::update(const FollowerSentState& s) {
  updateTopBar(bar_, s.bar);
  setLbl(lbl_mt_, s.mt_status);
  lv_obj_set_style_text_color(lbl_mt_, hex(s.mt_ok ? kOk : kDanger), 0);
  setLbl(lbl_mc_, s.mc_status);
  lv_obj_set_style_text_color(lbl_mc_, hex(s.mc_ok ? kMc : kDanger), 0);

  lv_obj_set_style_border_color(card_resend_, hex(s.focused == 0 ? kFocus : kBorder), 0);
  lv_obj_set_style_border_width(card_resend_, s.focused == 0 ? 3 : 1, 0);
  lv_obj_set_style_bg_color(pill_resend_, hex(s.resend_on ? kAccent : kSurface2), 0);
  lv_obj_set_style_border_width(pill_resend_, s.resend_on ? 0 : 1, 0);
  setLbl(pill_lbl_, s.resend_on ? "ON" : "OFF");
  lv_obj_set_style_text_color(pill_lbl_, hex(s.resend_on ? kDarkTxt : kText), 0);
  setLbl(lbl_count_, s.countdown);

  styleBtn(btn_[0], btn_lbl_[0], nullptr, BkDanger, s.focused == 1);
  styleBtn(btn_[1], btn_lbl_[1], nullptr, BkNormal, s.focused == 2);
}

int FollowerSentScreen::hitTest(int x, int y) const {
  if (y >= 98 && y < 192) return 0;
  if (y >= 194) return (x < 160) ? 1 : 2;
  return -1;
}

// ======================== 5. MyDevicesScreen ========================

void MyDevicesScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  buildTopBar(root_, bar_);

  lbl_hdr_   = makeLbl(root_, 9, 29, 215, "My Devices", 16, kText);
  lbl_right_ = makeLbl(root_, 220, 31, 91, "Page 1/1", 12, kMuted, LV_TEXT_ALIGN_RIGHT);

  for (int i = 0; i < 2; ++i) {
    const int x = 7 + i * 155;
    tile_[i] = makeRect(root_, x, 51, 151, 98, kSurface, 9, kBorder, 1);
    tile_name_[i] = makeLbl(tile_[i], 9, 6, 133, "", 14, kText);
    lv_label_set_long_mode(tile_name_[i], LV_LABEL_LONG_DOT);
    tile_sub_[i]  = makeLbl(tile_[i], 9, 25, 133, "", 12, kOk);
    lv_label_set_long_mode(tile_sub_[i], LV_LABEL_LONG_DOT);
    tile_btn_[i]  = makeBtn(tile_[i], 6, 52, 139, 39, "Remove", 14, &tile_btn_lbl_[i]);
  }
  lbl_empty_ = makeLbl(root_, 14, 86, 292, "No ignored devices yet.\nUse Learn or tap It's mine.",
                       14, kMuted, LV_TEXT_ALIGN_CENTER);

  learn_box_ = makeRect(root_, 7, 51, 306, 138, kSurface, 9, kAccent, 1);
  learn_t1_ = makeLbl(learn_box_, 12, 14, 282, "Stay still at home...", 16, kText, LV_TEXT_ALIGN_CENTER);
  learn_t2_ = makeLbl(learn_box_, 12, 50, 282, "0 nearby devices found", 14, kFocus, LV_TEXT_ALIGN_CENTER);
  learn_t3_ = makeLbl(learn_box_, 12, 86, 282, "Cancels if movement is detected.\nYou review before saving.",
                      12, kMuted, LV_TEXT_ALIGN_CENTER);
  lv_obj_add_flag(learn_box_, LV_OBJ_FLAG_HIDDEN);

  btn_learn_ = makeBtn(root_, 7, 154, 306, 38, "Learn my devices (2 min)", 14, &btn_learn_lbl_);

  bot_btn_[0] = makeBtn(root_, 7,   197, 98, 39, "Back",   14, &bot_lbl_[0]);
  bot_btn_[1] = makeBtn(root_, 111, 197, 98, 39, "Alerts", 14, &bot_lbl_[1]);
  bot_btn_[2] = makeBtn(root_, 215, 197, 98, 39, "Next >", 14, &bot_lbl_[2]);
}

void MyDevicesScreen::setVisible(bool v) { setVis(root_, v); }

void MyDevicesScreen::update(const MyDevicesState& s) {
  updateTopBar(bar_, s.bar);

  if (s.mode == 1 || s.mode == 3) {
    // Learning or CancelledMoved
    setLbl(lbl_hdr_, s.mode == 1 ? "Learning devices" : "Learn cancelled");
    setLbl(lbl_right_, s.mode == 1 ? s.learn_time : "Moved");
    lv_obj_clear_flag(learn_box_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(tile_[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(tile_[1], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(lbl_empty_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(btn_learn_, LV_OBJ_FLAG_HIDDEN);

    if (s.mode == 1) {
      setLbl(learn_t1_, "Stay still while scanning...");
      char fb[40];
      std::snprintf(fb, sizeof(fb), "%d nearby device%s found", s.learn_found, s.learn_found == 1 ? "" : "s");
      setLbl(learn_t2_, fb);
      setLbl(learn_t3_, "Cancels if GPS detects movement.\nYou will review before saving.");
    } else {
      setLbl(learn_t1_, "Movement detected");
      setLbl(learn_t2_, "Learn was cancelled.");
      setLbl(learn_t3_, "Stay stationary at home to learn\nyour own devices safely.");
    }

    lv_obj_set_pos(bot_btn_[0], 7, 197);   lv_obj_set_size(bot_btn_[0], 151, 39);
    lv_obj_set_pos(bot_btn_[1], 162, 197); lv_obj_set_size(bot_btn_[1], 151, 39);
    lv_obj_add_flag(bot_btn_[2], LV_OBJ_FLAG_HIDDEN);
    setLbl(bot_lbl_[0], "Cancel");
    setLbl(bot_lbl_[1], s.mode == 1 ? "Review now" : "Try again");
    lv_obj_set_width(bot_lbl_[0], 143);
    lv_obj_set_width(bot_lbl_[1], 143);
    styleBtn(bot_btn_[0], bot_lbl_[0], nullptr, BkQuiet,   s.focused == 0);
    styleBtn(bot_btn_[1], bot_lbl_[1], nullptr, BkPrimary, s.focused == 1);
    return;
  }

  // Mode 0 (List) or Mode 2 (Review)
  lv_obj_add_flag(learn_box_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(bot_btn_[2], LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_pos(bot_btn_[0], 7,   197); lv_obj_set_size(bot_btn_[0], 98, 39); lv_obj_set_width(bot_lbl_[0], 90);
  lv_obj_set_pos(bot_btn_[1], 111, 197); lv_obj_set_size(bot_btn_[1], 98, 39); lv_obj_set_width(bot_lbl_[1], 90);
  lv_obj_set_pos(bot_btn_[2], 215, 197); lv_obj_set_size(bot_btn_[2], 98, 39); lv_obj_set_width(bot_lbl_[2], 90);

  const bool rev = (s.mode == 2);
  setLbl(lbl_hdr_, rev ? "Review found" : "My Devices");
  char pg[16];
  std::snprintf(pg, sizeof(pg), "Page %d/%d", s.page + 1, s.total_pages > 0 ? s.total_pages : 1);
  setLbl(lbl_right_, pg);

  for (int i = 0; i < 2; ++i) {
    if (i < s.tile_count) {
      lv_obj_clear_flag(tile_[i], LV_OBJ_FLAG_HIDDEN);
      setLbl(tile_name_[i], s.tiles[i].name);
      setLbl(tile_sub_[i], s.tiles[i].sub);
      if (rev) {
        setLbl(tile_btn_lbl_[i], s.tiles[i].selected ? "SAVE" : "SKIP");
        styleBtn(tile_btn_[i], tile_btn_lbl_[i], nullptr,
                 s.tiles[i].selected ? BkSelected : BkQuiet, s.focused == i);
      } else {
        setLbl(tile_btn_lbl_[i], "Remove");
        styleBtn(tile_btn_[i], tile_btn_lbl_[i], nullptr, BkNormal, s.focused == i);
      }
    } else {
      lv_obj_add_flag(tile_[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
  if (s.tile_count == 0) {
    setLbl(lbl_empty_, rev ? "No new devices found." : "No ignored devices yet.\nUse Learn or tap It's mine.");
    lv_obj_clear_flag(lbl_empty_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(lbl_empty_, LV_OBJ_FLAG_HIDDEN);
  }

  if (rev) {
    lv_obj_clear_flag(btn_learn_, LV_OBJ_FLAG_HIDDEN);
    char sb[32];
    std::snprintf(sb, sizeof(sb), "Save selected (%d)", s.learn_selected);
    setLbl(btn_learn_lbl_, sb);
    styleBtn(btn_learn_, btn_learn_lbl_, nullptr, BkPrimary, s.focused == 2);
    setLbl(bot_lbl_[0], "Cancel");
    setLbl(bot_lbl_[1], "< Prev");
    setLbl(bot_lbl_[2], "Next >");
    styleBtn(bot_btn_[0], bot_lbl_[0], nullptr, BkQuiet,  s.focused == 3);
    styleBtn(bot_btn_[1], bot_lbl_[1], nullptr, BkNormal, s.focused == 4);
    styleBtn(bot_btn_[2], bot_lbl_[2], nullptr, BkNormal, s.focused == 5);
  } else {
    lv_obj_clear_flag(btn_learn_, LV_OBJ_FLAG_HIDDEN);
    setLbl(btn_learn_lbl_, "Learn my devices (2 min)");
    styleBtn(btn_learn_, btn_learn_lbl_, nullptr, BkPrimary, s.focused == 2);
    setLbl(bot_lbl_[0], "Back");
    setLbl(bot_lbl_[1], "Alerts");
    setLbl(bot_lbl_[2], (s.page + 1 < s.total_pages) ? "Next >" : "< Prev");
    styleBtn(bot_btn_[0], bot_lbl_[0], nullptr, BkQuiet,  s.focused == 3);
    styleBtn(bot_btn_[1], bot_lbl_[1], nullptr, BkNormal, s.focused == 4);
    styleBtn(bot_btn_[2], bot_lbl_[2], nullptr, BkNormal, s.focused == 5);
  }
}

int MyDevicesScreen::hitTest(int x, int y, uint8_t mode) const {
  if (mode == 1 || mode == 3) {
    if (y >= 194) return (x < 160) ? 0 : 1;
    return -1;
  }
  if (y >= 51 && y < 150) return (x < 160) ? 0 : 1;
  if (y >= 153 && y < 193) return 2;
  if (y >= 195) {
    if (x < 108) return 3;
    if (x < 212) return 4;
    return 5;
  }
  return -1;
}

// ======================== 6. FollowerSettingsScreen ========================

void FollowerSettingsScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  buildTopBar(root_, bar_);

  // ---- Page 0: On/Off, Sensitivity, Min places, Min distance ----
  p0_ = lv_obj_create(root_);
  clearStyle(p0_);
  lv_obj_set_pos(p0_, 0, 24);
  lv_obj_set_size(p0_, kW, kH - 24);

  makeLbl(p0_, 9, 9, 153, "Follower alerts", 16, kText);
  lbl_gps_warn_ = makeLbl(p0_, 9, 28, 153, "Needs GPS fix", 12, kDanger);
  lv_obj_add_flag(lbl_gps_warn_, LV_OBJ_FLAG_HIDDEN);

  p0_btn_[0] = makeBtn(p0_, 166, 3, 71, 34, "On",  14, &p0_lbl_[0]);
  p0_btn_[1] = makeBtn(p0_, 242, 3, 71, 34, "Off", 14, &p0_lbl_[1]);

  makeLbl(p0_, 9, 41, 302, "Sensitivity", 12, kMuted);
  p0_btn_[2] = makeBtn(p0_, 7,   58, 98, 36, "Low",    14, &p0_lbl_[2]);
  p0_btn_[3] = makeBtn(p0_, 111, 58, 98, 36, "Medium", 14, &p0_lbl_[3]);
  p0_btn_[4] = makeBtn(p0_, 215, 58, 98, 36, "High",   14, &p0_lbl_[4]);

  p0_btn_[5] = makeBtn(p0_, 7,   99, 151, 67, "3 places", 16, &p0_lbl_[5], "Minimum places",   &p0_sub_[0]);
  p0_btn_[6] = makeBtn(p0_, 162, 99, 151, 67, "500 m",    16, &p0_lbl_[6], "Minimum distance", &p0_sub_[1]);

  p0_btn_[7] = makeBtn(p0_, 7,   172, 151, 40, "Back",   14, &p0_lbl_[7]);
  p0_btn_[8] = makeBtn(p0_, 162, 172, 151, 40, "Next >", 14, &p0_lbl_[8]);

  // ---- Page 1: Send to (Public/Team/Contacts), Window, Sound, Auto-send, My Devices (NO Vibe) ----
  p1_ = lv_obj_create(root_);
  clearStyle(p1_);
  lv_obj_set_pos(p1_, 0, 24);
  lv_obj_set_size(p1_, kW, kH - 24);
  lv_obj_add_flag(p1_, LV_OBJ_FLAG_HIDDEN);

  makeLbl(p1_, 9, 4, 210, "Send alerts to", 16, kText);
  makeLbl(p1_, 220, 7, 91, "Page 2/2", 12, kMuted, LV_TEXT_ALIGN_RIGHT);

  p1_btn_[0] = makeBtn(p1_, 7,   27, 98, 36, "Public",   14, &p1_lbl_[0]);
  p1_btn_[1] = makeBtn(p1_, 111, 27, 98, 36, "Team",     14, &p1_lbl_[1]);
  p1_btn_[2] = makeBtn(p1_, 215, 27, 98, 36, "Contacts", 14, &p1_lbl_[2]);

  p1_btn_[3] = makeBtn(p1_, 7,   68, 151, 47, "60 min",        14, &p1_lbl_[3], "Time window", &p1_sub_[0]);
  p1_btn_[4] = makeBtn(p1_, 162, 68, 151, 47, "Sound: ON",     14, &p1_lbl_[4], "Triple beep", &p1_sub_[1]);

  p1_btn_[5] = makeBtn(p1_, 7,   120, 151, 47, "Auto-send: OFF", 14, &p1_lbl_[5], "Ask first",   &p1_sub_[2]);
  p1_btn_[6] = makeBtn(p1_, 162, 120, 151, 47, "My Devices",     14, &p1_lbl_[6], "0 ignored",   &p1_sub_[3]);

  p1_btn_[7] = makeBtn(p1_, 7,   172, 151, 40, "< Prev", 14, &p1_lbl_[7]);
  p1_btn_[8] = makeBtn(p1_, 162, 172, 151, 40, "Done",   14, &p1_lbl_[8]);
}

void FollowerSettingsScreen::setVisible(bool v) { setVis(root_, v); }

void FollowerSettingsScreen::update(const FollowerSettingsState& s) {
  updateTopBar(bar_, s.bar);
  if (s.page == 0) {
    lv_obj_clear_flag(p0_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(p1_, LV_OBJ_FLAG_HIDDEN);
    if (!s.has_gps) lv_obj_clear_flag(lbl_gps_warn_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(lbl_gps_warn_, LV_OBJ_FLAG_HIDDEN);

    styleBtn(p0_btn_[0], p0_lbl_[0], nullptr, s.cfg.enabled ? BkSelected : BkNormal, s.focused == 0);
    styleBtn(p0_btn_[1], p0_lbl_[1], nullptr, !s.cfg.enabled ? BkSelected : BkNormal, s.focused == 1);
    for (int i = 0; i < 3; ++i) {
      styleBtn(p0_btn_[2 + i], p0_lbl_[2 + i], nullptr,
               s.cfg.sensitivity == uint8_t(i) ? BkSelected : BkNormal, s.focused == 2 + i);
    }
    char pl[20], dm_s[20];
    std::snprintf(pl, sizeof(pl), "%u places", unsigned(s.cfg.min_places));
    std::snprintf(dm_s, sizeof(dm_s), "%u m", unsigned(s.cfg.min_dist_m));
    setLbl(p0_lbl_[5], pl);
    setLbl(p0_lbl_[6], dm_s);
    styleBtn(p0_btn_[5], p0_lbl_[5], p0_sub_[0], BkQuiet,  s.focused == 5);
    styleBtn(p0_btn_[6], p0_lbl_[6], p0_sub_[1], BkQuiet,  s.focused == 6);
    styleBtn(p0_btn_[7], p0_lbl_[7], nullptr,    BkQuiet,  s.focused == 7);
    styleBtn(p0_btn_[8], p0_lbl_[8], nullptr,    BkNormal, s.focused == 8);
  } else {
    lv_obj_add_flag(p0_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(p1_, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < 3; ++i) {
      styleBtn(p1_btn_[i], p1_lbl_[i], nullptr,
               s.cfg.send_to == uint8_t(i) ? BkSelected : BkNormal, s.focused == i);
    }
    char wb[20], sb[20], ab[24], ib[24];
    std::snprintf(wb, sizeof(wb), "%u min", unsigned(s.cfg.window_min));
    std::snprintf(sb, sizeof(sb), "Sound: %s", s.cfg.sound ? "ON" : "OFF");
    std::snprintf(ab, sizeof(ab), "Auto-send: %s", s.cfg.auto_send ? "ON" : "OFF");
    std::snprintf(ib, sizeof(ib), "%d ignored", s.ignored_count);
    setLbl(p1_lbl_[3], wb);
    setLbl(p1_lbl_[4], sb);
    setLbl(p1_lbl_[5], ab);
    setLbl(p1_sub_[3], ib);
    styleBtn(p1_btn_[3], p1_lbl_[3], p1_sub_[0], BkQuiet, s.focused == 3);
    styleBtn(p1_btn_[4], p1_lbl_[4], p1_sub_[1], s.cfg.sound ? BkSelected : BkQuiet, s.focused == 4);
    styleBtn(p1_btn_[5], p1_lbl_[5], p1_sub_[2], s.cfg.auto_send ? BkSelected : BkQuiet, s.focused == 5);
    styleBtn(p1_btn_[6], p1_lbl_[6], p1_sub_[3], BkNormal, s.focused == 6);
    styleBtn(p1_btn_[7], p1_lbl_[7], nullptr,    BkQuiet,  s.focused == 7);
    styleBtn(p1_btn_[8], p1_lbl_[8], nullptr,    BkNormal, s.focused == 8);
  }
}

int FollowerSettingsScreen::hitTest(int x, int y, int page) const {
  const int ry = y - 24;
  if (ry < 0) return -1;
  if (page == 0) {
    if (ry >= 2 && ry < 40) {
      if (x >= 164 && x < 240) return 0;
      if (x >= 240) return 1;
    }
    if (ry >= 56 && ry < 96) {
      if (x < 108) return 2;
      if (x < 212) return 3;
      return 4;
    }
    if (ry >= 97 && ry < 168) return (x < 160) ? 5 : 6;
    if (ry >= 170) return (x < 160) ? 7 : 8;
    return -1;
  }
  if (ry >= 25 && ry < 65) {
    if (x < 108) return 0;
    if (x < 212) return 1;
    return 2;
  }
  if (ry >= 66 && ry < 117) return (x < 160) ? 3 : 4;
  if (ry >= 118 && ry < 169) return (x < 160) ? 5 : 6;
  if (ry >= 170) return (x < 160) ? 7 : 8;
  return -1;
}

}  // namespace dm
