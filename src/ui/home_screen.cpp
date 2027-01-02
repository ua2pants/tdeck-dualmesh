#include "ui/theme.h"
// SPDX-License-Identifier: MIT
// DualMesh – 3x2 icon-grid Home Screen (pure LVGL shapes, original icons).
#include "ui/home_screen.h"

#include <cstdio>
#include <cstring>

namespace dm {

namespace {

inline lv_color_t hex(uint32_t c) { return lv_color_hex(dm::theme::map(c)); }

void clearStyle(lv_obj_t* o) {
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_set_style_pad_gap(o, 0, 0);
  lv_obj_set_style_shadow_width(o, 0, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

void setLbl(lv_obj_t* l, const char* t) {
  const char* cur = lv_label_get_text(l);
  if (!cur || std::strcmp(cur, t) != 0) lv_label_set_text(l, t);
}

lv_obj_t* makeRect(lv_obj_t* p, int x, int y, int w, int h, uint32_t bg, int radius = 0) {
  lv_obj_t* o = lv_obj_create(p);
  clearStyle(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, hex(bg), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (radius) lv_obj_set_style_radius(o, radius, 0);
  return o;
}

lv_obj_t* makeCircle(lv_obj_t* p, int x, int y, int d, uint32_t bg, uint32_t border = 0, int bw = 0) {
  lv_obj_t* o = makeRect(p, x, y, d, d, bg, LV_RADIUS_CIRCLE);
  if (bw > 0) {
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_color(o, hex(border), 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
  }
  return o;
}

// Static line points for the Nodes mesh triangle icon.
static const lv_point_t kNodeLine1[2] = {{22, 8}, {10, 28}};
static const lv_point_t kNodeLine2[2] = {{22, 8}, {34, 28}};
static const lv_point_t kNodeLine3[2] = {{10, 28}, {34, 28}};

}  // namespace

void HomeScreen::buildIconMessages(lv_obj_t* box) {
  // Back subtle bubble (dual-network hint)
  lv_obj_t* back = makeRect(box, 14, 3, 24, 16, 0x0369A1, 5);
  lv_obj_set_style_border_width(back, 1, 0);
  lv_obj_set_style_border_color(back, hex(0x38BDF8), 0);
  // Front bright speech bubble
  makeRect(box, 5, 10, 28, 19, 0x38BDF8, 6);
  // Speech tail
  makeRect(box, 9, 28, 7, 5, 0x38BDF8, 2);
  makeRect(box, 7, 31, 4, 3, 0x38BDF8, 1);
  // Crisp text lines inside front bubble
  makeRect(box, 10, 15, 17, 2, 0x0F172A, 1);
  makeRect(box, 10, 20, 12, 2, 0x0F172A, 1);
}

void HomeScreen::buildIconNodes(lv_obj_t* box) {
  auto addEdge = [&](const lv_point_t* pts) {
    lv_obj_t* ln = lv_line_create(box);
    lv_line_set_points(ln, pts, 2);
    lv_obj_set_style_line_width(ln, 2, 0);
    lv_obj_set_style_line_color(ln, hex(0x34D399), 0);
    lv_obj_set_style_line_opa(ln, LV_OPA_COVER, 0);
  };
  addEdge(kNodeLine1);
  addEdge(kNodeLine2);
  addEdge(kNodeLine3);
  // Three mesh nodes + center relay dot
  makeCircle(box, 16, 2, 12, 0x064E3B, 0x34D399, 2);
  makeCircle(box, 4, 22, 12, 0x064E3B, 0x34D399, 2);
  makeCircle(box, 28, 22, 12, 0x064E3B, 0x34D399, 2);
  makeCircle(box, 19, 17, 6, 0xA7F3D0);
}

void HomeScreen::buildIconMap(lv_obj_t* box) {
  // Folded map card
  lv_obj_t* card = makeRect(box, 4, 13, 36, 21, 0x1E3A5F, 4);
  lv_obj_set_style_border_width(card, 1, 0);
  lv_obj_set_style_border_color(card, hex(0x60A5FA), 0);
  // Terrain stripes & fold creases
  makeRect(box, 6, 25, 32, 4, 0x22C55E, 1);
  makeRect(box, 16, 14, 1, 19, 0x38BDF8, 0);
  makeRect(box, 28, 14, 1, 19, 0x38BDF8, 0);
  // Location pin on top
  makeRect(box, 20, 17, 4, 9, 0xEF4444, 2);
  makeCircle(box, 14, 3, 16, 0xEF4444, 0xFCA5A5, 1);
  makeCircle(box, 19, 8, 6, 0xF8FAFC);
}

void HomeScreen::buildIconContacts(lv_obj_t* box) {
  // Secondary contact behind-right
  makeCircle(box, 25, 6, 10, 0x7C3AED);
  makeRect(box, 21, 18, 18, 11, 0x7C3AED, 5);
  // Primary contact front-left
  makeCircle(box, 11, 4, 13, 0xC4B5FD, 0x182330, 1);
  makeRect(box, 5, 19, 25, 14, 0xA78BFA, 6);
}

void HomeScreen::buildIconSettings(lv_obj_t* box) {
  // Three clean equalizer sliders
  makeRect(box, 5, 7, 34, 3, 0x475569, 2);
  makeCircle(box, 12, 4, 9, 0x38BDF8, 0xE0F2FE, 1);

  makeRect(box, 5, 18, 34, 3, 0x475569, 2);
  makeCircle(box, 25, 15, 9, 0xE2E8F0, 0x94A3B8, 1);

  makeRect(box, 5, 29, 34, 3, 0x475569, 2);
  makeCircle(box, 15, 26, 9, 0x38BDF8, 0xE0F2FE, 1);
}

void HomeScreen::buildIconSos(lv_obj_t* box) {
  // More: original 2x2 grid of rounded squares.
  makeRect(box, 6, 3, 14, 14, 0xC4D4E8, 4);
  makeRect(box, 24, 3, 14, 14, 0x94A3B8, 4);
  makeRect(box, 6, 21, 14, 14, 0x94A3B8, 4);
  makeRect(box, 24, 21, 14, 14, 0xC4D4E8, 4);
}

void HomeScreen::build(lv_obj_t* parent) {
  root_ = lv_obj_create(parent);
  clearStyle(root_);
  lv_obj_set_pos(root_, 0, 0);
  lv_obj_set_size(root_, kW, kH);
  lv_obj_set_style_bg_color(root_, hex(0x0D131C), 0);
  lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);

  // --- Top status bar (y=0..23) ---
  top_ = lv_obj_create(root_);
  clearStyle(top_);
  lv_obj_set_pos(top_, 0, 0);
  lv_obj_set_size(top_, kW, kTopH);
  lv_obj_set_style_bg_color(top_, hex(0x151F2B), 0);
  lv_obj_set_style_bg_opa(top_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_side(top_, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_width(top_, 1, 0);
  lv_obj_set_style_border_color(top_, hex(0x28384A), 0);

  lbl_name_ = lv_label_create(top_);
  lv_obj_set_pos(lbl_name_, 7, 4);
  lv_obj_set_width(lbl_name_, 136);
  lv_label_set_long_mode(lbl_name_, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_font(lbl_name_, &dm_font_14, 0);
  lv_obj_set_style_text_color(lbl_name_, hex(0xF1F5F9), 0);

  gps_pill_ = lv_obj_create(top_);
  clearStyle(gps_pill_);
  lv_obj_set_pos(gps_pill_, 146, 4);
  lv_obj_set_size(gps_pill_, 64, 16);
  lv_obj_set_style_radius(gps_pill_, 4, 0);
  lv_obj_set_style_bg_color(gps_pill_, hex(0x1E293B), 0);
  lv_obj_set_style_bg_opa(gps_pill_, LV_OPA_COVER, 0);
  lbl_gps_ = lv_label_create(gps_pill_);
  lv_obj_set_style_text_font(lbl_gps_, &dm_font_12, 0);
  lv_obj_center(lbl_gps_);

  lbl_time_ = lv_label_create(top_);
  lv_obj_set_pos(lbl_time_, 214, 4);
  lv_obj_set_width(lbl_time_, 46);
  lv_obj_set_style_text_align(lbl_time_, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_style_text_font(lbl_time_, &dm_font_14, 0);
  lv_obj_set_style_text_color(lbl_time_, hex(0xE2E8F0), 0);

  batt_box_ = lv_obj_create(top_);
  clearStyle(batt_box_);
  lv_obj_set_pos(batt_box_, 266, 3);
  lv_obj_set_size(batt_box_, 48, 18);
  lv_obj_set_style_bg_opa(batt_box_, LV_OPA_TRANSP, 0);
  lbl_batt_ = lv_label_create(batt_box_);
  lv_obj_set_pos(lbl_batt_, 2, 1);
  lv_obj_set_size(lbl_batt_, 38, 16);
  lv_obj_set_style_text_font(lbl_batt_, &dm_font_12, 0);
  lv_obj_set_style_text_align(lbl_batt_, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_border_width(lbl_batt_, 1, 0);
  lv_obj_set_style_border_color(lbl_batt_, hex(0x94A3B8), 0);
  lv_obj_set_style_radius(lbl_batt_, 3, 0);
  lv_obj_set_style_bg_color(lbl_batt_, hex(0xDC2626), 0);
  lv_obj_set_style_bg_opa(lbl_batt_, LV_OPA_TRANSP, 0);
  makeRect(batt_box_, 40, 5, 3, 8, 0x94A3B8, 1);

  // --- 3x2 Tile Grid (y=29..209) ---
  static const char* kLabels[HomeTileCount] = {
      "Crossmesh", "Nodes", "Map", "Contacts", "Settings", "More"};
  for (int i = 0; i < HomeTileCount; ++i) {
    const int col = i % 3;
    const int row = i / 3;
    const int x = 7 + col * (kTileW + 6);
    const int y = 26 + row * (kTileH + 4);

    lv_obj_t* t = lv_obj_create(root_);
    clearStyle(t);
    lv_obj_set_pos(t, x, y);
    lv_obj_set_size(t, kTileW, kTileH);
    lv_obj_set_style_radius(t, 10, 0);
    lv_obj_set_style_bg_color(t, hex(0x182330), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(t, 1, 0);
    lv_obj_set_style_border_color(t, hex(0x2B3B4E), 0);
    tile_[i] = t;

    // Shortcut number 1..6
    char num[2] = {char('1' + i), 0};
    lv_obj_t* k = lv_label_create(t);
    lv_label_set_text(k, num);
    lv_obj_set_pos(k, 6, 3);
    lv_obj_set_style_text_font(k, &dm_font_12, 0);
    lv_obj_set_style_text_color(k, hex(0x64748B), 0);
    tile_key_[i] = k;

    // Original icon container (44x38 centered horizontally)
    lv_obj_t* icon = lv_obj_create(t);
    tile_icon_[i] = icon;
    clearStyle(icon);
    lv_obj_set_pos(icon, (kTileW - 44) / 2, 16);
    lv_obj_set_size(icon, 44, 38);
    lv_obj_set_style_bg_opa(icon, LV_OPA_TRANSP, 0);
    switch (i) {
      case HomeTileMessages: buildIconMessages(icon); break;
      case HomeTileNodes:    buildIconNodes(icon); break;
      case HomeTileMap:      buildIconMap(icon); break;
      case HomeTileContacts: buildIconContacts(icon); break;
      case HomeTileSettings: buildIconSettings(icon); break;
      case HomeTileSos:      buildIconSos(icon); break;
    }

    // Tile label
    lv_obj_t* lbl = lv_label_create(t);
    lv_label_set_text(lbl, kLabels[i]);
    lv_obj_set_pos(lbl, 0, 61);
    lv_obj_set_width(lbl, kTileW);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(lbl, &dm_font_14, 0);
    lv_obj_set_style_text_color(lbl, hex(0xF8FAFC), 0);
    tile_lbl_[i] = lbl;

    if (i == HomeTileMessages) {
      msg_badge_ = lv_label_create(t);
      lv_obj_align(msg_badge_, LV_ALIGN_TOP_RIGHT, -5, 4);
      lv_obj_set_style_text_font(msg_badge_, &dm_font_12, 0);
      lv_obj_set_style_text_color(msg_badge_, hex(0x000000), 0);
      lv_obj_set_style_bg_color(msg_badge_, hex(0xFACC15), 0);
      lv_obj_set_style_bg_opa(msg_badge_, LV_OPA_COVER, 0);
      lv_obj_set_style_radius(msg_badge_, 7, 0);
      lv_obj_set_style_pad_hor(msg_badge_, 5, 0);
      lv_obj_set_style_pad_ver(msg_badge_, 1, 0);
      lv_obj_add_flag(msg_badge_, LV_OBJ_FLAG_HIDDEN);
    }
    if (i == HomeTileMore) {
      more_badge_ = lv_label_create(t);
      lv_label_set_text(more_badge_, "!");
      lv_obj_align(more_badge_, LV_ALIGN_TOP_RIGHT, -5, 4);
      lv_obj_set_size(more_badge_, 17, 17);
      lv_obj_set_style_text_align(more_badge_, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_style_text_font(more_badge_, &dm_font_12, 0);
      lv_obj_set_style_text_color(more_badge_, hex(0x000000), 0);
      lv_obj_set_style_bg_color(more_badge_, hex(0xEF4444), 0);
      lv_obj_set_style_bg_opa(more_badge_, LV_OPA_COVER, 0);
      lv_obj_set_style_radius(more_badge_, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_pad_top(more_badge_, 1, 0);
      lv_obj_add_flag(more_badge_, LV_OBJ_FLAG_HIDDEN);
    }
  }

  // Non-blocking follower alert banner (hidden unless a follower alert is pending)
  follow_bar_ = lv_obj_create(root_);
  clearStyle(follow_bar_);
  lv_obj_set_pos(follow_bar_, 7, 176);
  lv_obj_set_size(follow_bar_, 306, 31);
  lv_obj_set_style_radius(follow_bar_, 7, 0);
  lv_obj_set_style_bg_color(follow_bar_, hex(0x2B2110), 0);
  lv_obj_set_style_bg_opa(follow_bar_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(follow_bar_, 1, 0);
  lv_obj_set_style_border_color(follow_bar_, hex(0xFBBF24), 0);
  lv_obj_t* fdot = makeCircle(follow_bar_, 7, 7, 17, 0xEF4444);
  lv_obj_t* fbang = lv_label_create(fdot);
  lv_label_set_text(fbang, "!");
  lv_obj_set_style_text_font(fbang, &dm_font_12, 0);
  lv_obj_set_style_text_color(fbang, hex(0x000000), 0);
  lv_obj_center(fbang);
  follow_lbl_ = lv_label_create(follow_bar_);
  lv_obj_set_pos(follow_lbl_, 29, 7);
  lv_obj_set_width(follow_lbl_, 214);
  lv_label_set_long_mode(follow_lbl_, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_font(follow_lbl_, &dm_font_14, 0);
  lv_obj_set_style_text_color(follow_lbl_, hex(0x38BDF8), 0);
  lv_obj_t* fopen_lbl = lv_label_create(follow_bar_);
  lv_label_set_text(fopen_lbl, "Open >");
  lv_obj_set_pos(fopen_lbl, 244, 8);
  lv_obj_set_width(fopen_lbl, 54);
  lv_obj_set_style_text_align(fopen_lbl, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_style_text_font(fopen_lbl, &dm_font_12, 0);
  lv_obj_set_style_text_color(fopen_lbl, hex(0xF8FAFC), 0);
  lv_obj_add_flag(follow_bar_, LV_OBJ_FLAG_HIDDEN);

  // --- Bottom dual-network status strip (y=214..239) ---
  bot_ = lv_obj_create(root_);
  clearStyle(bot_);
  lv_obj_set_pos(bot_, 0, 204);
  lv_obj_set_size(bot_, kW, 36);
  lv_obj_set_style_bg_color(bot_, hex(0x151F2B), 0);
  lv_obj_set_style_bg_opa(bot_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_side(bot_, LV_BORDER_SIDE_TOP, 0);
  lv_obj_set_style_border_width(bot_, 1, 0);
  lv_obj_set_style_border_color(bot_, hex(0x28384A), 0);

  auto makeNetPill = [&](int x, lv_obj_t*& dot, lv_obj_t*& lbl, lv_obj_t*& badge) {
    lv_obj_t* p = lv_obj_create(bot_);
    clearStyle(p);
    lv_obj_set_pos(p, x, 2);
    lv_obj_set_size(p, 151, 18);
    lv_obj_set_style_radius(p, 5, 0);
    lv_obj_set_style_bg_color(p, hex(0x1B2836), 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, hex(0x27384B), 0);

    dot = makeCircle(p, 7, 4, 8, 0x475569);

    lbl = lv_label_create(p);
    lv_obj_set_pos(lbl, 19, 0);
    lv_obj_set_style_text_font(lbl, &dm_font_12, 0);

    badge = lv_label_create(p);
    lv_obj_align(badge, LV_ALIGN_RIGHT_MID, -5, 0);
    lv_obj_set_style_text_font(badge, &dm_font_12, 0);
    lv_obj_set_style_radius(badge, 6, 0);
    lv_obj_set_style_pad_hor(badge, 5, 0);
    lv_obj_set_style_pad_ver(badge, 0, 0);
  };

  makeNetPill(6, mt_dot_, mt_lbl_, mt_badge_);
  makeNetPill(163, mc_dot_, mc_lbl_, mc_badge_);
  const int wa = lv_txt_get_width("Hold", 4, &dm_font_12, 0, LV_TEXT_FLAG_NONE);
  const int wb = lv_txt_get_width("5s = SOS", 8, &dm_font_12, 0, LV_TEXT_FLAG_NONE);
  const int hx = (kW - (wa + 4 + 7 + 4 + wb)) / 2;
  lv_obj_t* hint = lv_label_create(bot_);
  sos_hint_[0] = hint;
  lv_label_set_text(hint, "Hold");
  lv_obj_set_style_text_font(hint, &dm_font_12, 0);
  lv_obj_set_style_text_color(hint, hex(0x94A3B8), 0);
  lv_obj_set_pos(hint, hx, 19);
  sos_hint_[1] = makeCircle(bot_, hx + wa + 4, 23, 7, 0x94A3B8);
  lv_obj_t* hint2 = lv_label_create(bot_);
  sos_hint_[2] = hint2;
  lv_label_set_text(hint2, "5s = SOS");
  lv_obj_set_style_text_font(hint2, &dm_font_12, 0);
  lv_obj_set_style_text_color(hint2, hex(0x94A3B8), 0);
  lv_obj_set_pos(hint2, hx + wa + 4 + 7 + 4, 19);
}

void HomeScreen::update(const HomeState& s) {
  if (!root_) return;
  setLbl(lbl_name_, s.node_name[0] ? s.node_name : "TASK-Deck");
  setLbl(lbl_time_, s.time_str[0] ? s.time_str : "--:--");

  // GPS status pill
  char gtxt[16];
  if (!s.gps_enabled) {
    snprintf(gtxt, sizeof(gtxt), "GPS OFF");
    lv_obj_set_style_bg_color(gps_pill_, hex(0x1E293B), 0);
    lv_obj_set_style_text_color(lbl_gps_, hex(0x64748B), 0);
  } else if (s.gps_fix) {
    snprintf(gtxt, sizeof(gtxt), "GPS %u", unsigned(s.gps_sats));
    lv_obj_set_style_bg_color(gps_pill_, hex(0x0F291E), 0);
    lv_obj_set_style_text_color(lbl_gps_, hex(0x4ADE80), 0);
  } else {
    snprintf(gtxt, sizeof(gtxt), "GPS ...");
    lv_obj_set_style_bg_color(gps_pill_, hex(0x2B2110), 0);
    lv_obj_set_style_text_color(lbl_gps_, hex(0xFBBF24), 0);
  }
  setLbl(lbl_gps_, gtxt);

  // Battery
  if (s.batt_pct < 0) {
    lv_obj_add_flag(batt_box_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(batt_box_, LV_OBJ_FLAG_HIDDEN);
    char bt[8];
    if (s.batt_pct > 100) snprintf(bt, sizeof(bt), "USB");
    else snprintf(bt, sizeof(bt), "%d%%", s.batt_pct);
    setLbl(lbl_batt_, bt);
    const bool low = s.batt_pct <= 15;
    lv_obj_set_style_bg_opa(lbl_batt_, low ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(lbl_batt_, low ? hex(0xFFFFFF) : hex(0xE2E8F0), 0);
    lv_obj_set_style_border_color(lbl_batt_, hex(low ? 0xEF4444 : 0x94A3B8), 0);
  }

  // Tiles focus + SOS highlight
  const int sel = (s.selected >= 0 && s.selected < HomeTileCount) ? s.selected : 0;
  for (int i = 0; i < HomeTileCount; ++i) {
    const bool focused = (i == sel);
    const bool sos_on = (i == HomeTileSos && s.sos_active);
    if (sos_on) {
      lv_obj_set_style_bg_color(tile_[i], hex(focused ? 0x7F1D1D : 0x5C1515), 0);
      lv_obj_set_style_border_color(tile_[i], hex(focused ? 0xFCA5A5 : 0xEF4444), 0);
      lv_obj_set_style_border_width(tile_[i], 3, 0);
    } else if (focused) {
      lv_obj_set_style_bg_color(tile_[i], hex(0x223449), 0);
      lv_obj_set_style_border_color(tile_[i], hex(0x38BDF8), 0);
      lv_obj_set_style_border_width(tile_[i], 3, 0);
    } else {
      lv_obj_set_style_bg_color(tile_[i], hex(0x182330), 0);
      lv_obj_set_style_border_color(tile_[i], hex(0x2B3B4E), 0);
      lv_obj_set_style_border_width(tile_[i], 1, 0);
    }
    lv_obj_set_style_text_color(tile_key_[i], hex(focused ? 0x7DD3FC : 0x64748B), 0);
  }

  // Total unread badge on Messages tile
  const uint32_t total_unread = s.mt_unread + s.mc_unread;
  if (total_unread > 0) {
    char ub[8];
    if (total_unread > 99) snprintf(ub, sizeof(ub), "99+");
    else snprintf(ub, sizeof(ub), "%lu", (unsigned long)total_unread);
    setLbl(msg_badge_, ub);
    lv_obj_clear_flag(msg_badge_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(msg_badge_, LV_OBJ_FLAG_HIDDEN);
  }

  // Bottom strip: Meshtastic (left) & MeshCore (right)
  auto updateNet = [](lv_obj_t* dot, lv_obj_t* lbl, lv_obj_t* badge,
                      const char* tag, bool on, uint32_t on_col, uint32_t txt_col, uint32_t unread) {
    lv_obj_set_style_bg_color(dot, hex(on ? on_col : 0x475569), 0);
    char t[24];
    snprintf(t, sizeof(t), "%s %s", tag, on ? "ON" : "OFF");
    setLbl(lbl, t);
    lv_obj_set_style_text_color(lbl, hex(on ? txt_col : 0x64748B), 0);
    char ub[12];
    if (unread > 0) {
      if (unread > 99) snprintf(ub, sizeof(ub), "99+");
      else snprintf(ub, sizeof(ub), "%lu", (unsigned long)unread);
      setLbl(badge, ub);
      lv_obj_set_style_bg_color(badge, hex(0xFACC15), 0);
      lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
      lv_obj_set_style_text_color(badge, hex(0x000000), 0);
    } else {
      setLbl(badge, "0");
      lv_obj_set_style_bg_opa(badge, LV_OPA_TRANSP, 0);
      lv_obj_set_style_text_color(badge, hex(0x64748B), 0);
    }
  };

  updateNet(mt_dot_, mt_lbl_, mt_badge_, "Meshtastic", s.mt_active, 0x22C55E, 0x86EFAC, s.mt_unread);
  updateNet(mc_dot_, mc_lbl_, mc_badge_, "MeshCore", s.mc_active, 0x38BDF8, 0x7DD3FC, s.mc_unread);

  // Non-blocking follower alert banner layout
  follow_on_ = s.follower_alert;
  const int th = s.follower_alert ? 72 : kTileH;
  const int row_step = s.follower_alert ? 75 : (kTileH + 4);
  for (int i = 0; i < HomeTileCount; ++i) {
    const int col = i % 3;
    const int row = i / 3;
    const int off = (i == sel || (i == HomeTileSos && s.sos_active)) ? 2 : 0;
    lv_obj_set_pos(tile_[i], 7 + col * (kTileW + 6), 26 + row * row_step);
    lv_obj_set_size(tile_[i], kTileW, th);
    lv_obj_set_y(tile_key_[i], 3 - (s.follower_alert ? off : 0));
    lv_obj_set_y(tile_icon_[i], (s.follower_alert ? 8 : 16) - (s.follower_alert ? off : 0));
    lv_obj_set_y(tile_lbl_[i], (s.follower_alert ? 49 : 61) - (s.follower_alert ? off : 0));
  }
  if (s.follower_alert) {
    char fb[48];
    snprintf(fb, sizeof(fb), "Possible follower - %s", s.follower_label[0] ? s.follower_label : "Tracker");
    setLbl(follow_lbl_, fb);
    lv_obj_clear_flag(follow_bar_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(more_badge_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(bot_, 0, 211);
    lv_obj_set_size(bot_, kW, 29);
    for (int k = 0; k < 3; ++k) if (sos_hint_[k]) lv_obj_add_flag(sos_hint_[k], LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(follow_bar_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(more_badge_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(bot_, 0, 204);
    lv_obj_set_size(bot_, kW, 36);
    for (int k = 0; k < 3; ++k) if (sos_hint_[k]) lv_obj_clear_flag(sos_hint_[k], LV_OBJ_FLAG_HIDDEN);
  }
}

int HomeScreen::hitTest(int x, int y) const {
  if (y < kTopH) return -2;
  if (follow_on_ && y >= 175 && y < 209) return -3;
  const int th = follow_on_ ? 72 : kTileH;
  const int row_step = follow_on_ ? 75 : (kTileH + 4);
  for (int i = 0; i < HomeTileCount; ++i) {
    const int col = i % 3;
    const int row = i / 3;
    const int tx = 7 + col * (kTileW + 6);
    const int ty = 26 + row * row_step;
    if (x >= tx && x < tx + kTileW && y >= ty && y < ty + th) return i;
  }
  return -1;
}

}  // namespace dm
