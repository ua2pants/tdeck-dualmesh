#include "ui/theme.h"
// SPDX-License-Identifier: MIT
#include "ui/tile_grid.h"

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

lv_obj_t* makeFootBtn(lv_obj_t* parent, int x, int w, int h, const char* txt, lv_obj_t** out_lbl = nullptr) {
  lv_obj_t* b = lv_obj_create(parent);
  clearStyle(b);
  lv_obj_set_pos(b, x, 3);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_radius(b, 8, 0);
  lv_obj_set_style_bg_color(b, hex(0x1E293B), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(b, 1, 0);
  lv_obj_set_style_border_color(b, hex(0x475569), 0);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, &dm_font_14, 0);
  lv_obj_set_style_text_color(l, hex(0xF8FAFC), 0);
  lv_obj_center(l);
  if (out_lbl) *out_lbl = l;
  return b;
}
}  // namespace

// ======================== TileGridScreen ========================

void TileGridScreen::build(lv_obj_t* parent) {
  root_ = lv_obj_create(parent);
  clearStyle(root_);
  lv_obj_set_pos(root_, 0, 0);
  lv_obj_set_size(root_, kW, kH);
  lv_obj_set_style_bg_color(root_, hex(0x0D131C), 0);
  lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);

  // Header (y=0..37)
  hdr_ = lv_obj_create(root_);
  clearStyle(hdr_);
  lv_obj_set_pos(hdr_, 0, 0);
  lv_obj_set_size(hdr_, kW, kHdrH);
  lv_obj_set_style_bg_color(hdr_, hex(0x151F2B), 0);
  lv_obj_set_style_bg_opa(hdr_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_side(hdr_, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_width(hdr_, 1, 0);
  lv_obj_set_style_border_color(hdr_, hex(0x28384A), 0);

  lbl_hdr_ = lv_label_create(hdr_);
  lv_obj_set_pos(lbl_hdr_, 8, 3);
  lv_obj_set_width(lbl_hdr_, 236);
  lv_label_set_long_mode(lbl_hdr_, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_font(lbl_hdr_, &dm_font_14, 0);
  lv_obj_set_style_text_color(lbl_hdr_, hex(0xF8FAFC), 0);

  lbl_page_ = lv_label_create(hdr_);
  lv_obj_set_pos(lbl_page_, 248, 4);
  lv_obj_set_width(lbl_page_, 64);
  lv_obj_set_style_text_align(lbl_page_, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_style_text_font(lbl_page_, &dm_font_12, 0);
  lv_obj_set_style_text_color(lbl_page_, hex(0x94A3B8), 0);

  lbl_stat_ = lv_label_create(hdr_);
  lv_obj_set_pos(lbl_stat_, 8, 21);
  lv_obj_set_width(lbl_stat_, 304);
  lv_label_set_long_mode(lbl_stat_, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_font(lbl_stat_, &dm_font_12, 0);
  lv_obj_set_style_text_color(lbl_stat_, hex(0x94A3B8), 0);

  // 3x2 Tiles (y=43..197)
  for (int i = 0; i < 6; ++i) {
    const int col = i % 3;
    const int row = i / 3;
    const int x = 7 + col * (kTileW + 6);
    const int y = 43 + row * (kTileH + 8);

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

    // Top accent strip
    lv_obj_t* bar = lv_obj_create(t);
    clearStyle(bar);
    lv_obj_set_pos(bar, 10, 6);
    lv_obj_set_size(bar, kTileW - 20, 4);
    lv_obj_set_style_radius(bar, 2, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    tile_bar_[i] = bar;

    lv_obj_t* tl = lv_label_create(t);
    lv_obj_set_pos(tl, 4, 20);
    lv_obj_set_width(tl, kTileW - 8);
    lv_label_set_long_mode(tl, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(tl, &dm_font_14, 0);
    lv_obj_set_style_text_color(tl, hex(0xF8FAFC), 0);
    tile_title_[i] = tl;

    lv_obj_t* sl = lv_label_create(t);
    lv_obj_set_pos(sl, 4, 42);
    lv_obj_set_width(sl, kTileW - 8);
    lv_label_set_long_mode(sl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(sl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(sl, &dm_font_12, 0);
    lv_obj_set_style_text_color(sl, hex(0x94A3B8), 0);
    tile_sub_[i] = sl;
  }

  // Footer (y=202..239) with large thumb buttons
  foot_ = lv_obj_create(root_);
  clearStyle(foot_);
  lv_obj_set_pos(foot_, 0, kH - kFootH);
  lv_obj_set_size(foot_, kW, kFootH);
  lv_obj_set_style_bg_color(foot_, hex(0x151F2B), 0);
  lv_obj_set_style_bg_opa(foot_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_side(foot_, LV_BORDER_SIDE_TOP, 0);
  lv_obj_set_style_border_width(foot_, 1, 0);
  lv_obj_set_style_border_color(foot_, hex(0x28384A), 0);

  btn_prev_ = makeFootBtn(foot_, 7, 94, 32, "< Prev");
  btn_back_ = makeFootBtn(foot_, 113, 94, 32, "Back", &lbl_back_);
  btn_next_ = makeFootBtn(foot_, 219, 94, 32, "Next >");
}

void TileGridScreen::update(const TileGridState& s) {
  if (!root_) return;
  shown_count_ = s.count > 6 ? 6 : (s.count < 0 ? 0 : s.count);
  page_ = s.page;
  total_pages_ = s.total_pages < 1 ? 1 : s.total_pages;

  setLbl(lbl_hdr_, s.header);
  setLbl(lbl_stat_, s.status);
  lv_obj_set_style_text_color(lbl_stat_, hex(s.status_hex), 0);
  if (total_pages_ > 1) {
    char pt[16];
    snprintf(pt, sizeof(pt), "Page %d/%d", page_ + 1, total_pages_);
    setLbl(lbl_page_, pt);
    lv_obj_clear_flag(lbl_page_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(lbl_page_, LV_OBJ_FLAG_HIDDEN);
  }

  for (int i = 0; i < 6; ++i) {
    if (i >= shown_count_) {
      lv_obj_add_flag(tile_[i], LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_clear_flag(tile_[i], LV_OBJ_FLAG_HIDDEN);
    const TileGridItem& it = s.items[i];
    const bool foc = (i == s.selected);
    setLbl(tile_title_[i], it.title);
    setLbl(tile_sub_[i], it.subtitle);
    lv_obj_set_style_bg_color(tile_bar_[i], hex(it.disabled ? 0x475569 : (it.danger ? 0xEF4444 : it.accent_hex)), 0);

    if (it.danger) {
      lv_obj_set_style_bg_color(tile_[i], hex(foc ? 0x7F1D1D : 0x4A1515), 0);
      lv_obj_set_style_border_color(tile_[i], hex(foc ? 0xFCA5A5 : 0xEF4444), 0);
      lv_obj_set_style_border_width(tile_[i], foc ? 3 : 1, 0);
    } else if (it.active) {
      lv_obj_set_style_bg_color(tile_[i], hex(foc ? 0x164E3B : 0x11362A), 0);
      lv_obj_set_style_border_color(tile_[i], hex(foc ? 0x38BDF8 : 0x22C55E), 0);
      lv_obj_set_style_border_width(tile_[i], foc ? 3 : 2, 0);
    } else if (foc) {
      lv_obj_set_style_bg_color(tile_[i], hex(0x223449), 0);
      lv_obj_set_style_border_color(tile_[i], hex(0x38BDF8), 0);
      lv_obj_set_style_border_width(tile_[i], 3, 0);
    } else {
      lv_obj_set_style_bg_color(tile_[i], hex(it.disabled ? 0x121A24 : 0x182330), 0);
      lv_obj_set_style_border_color(tile_[i], hex(0x2B3B4E), 0);
      lv_obj_set_style_border_width(tile_[i], 1, 0);
    }
    lv_obj_set_style_text_color(tile_title_[i], hex(it.disabled ? 0x64748B : 0xF8FAFC), 0);
    lv_obj_set_style_text_color(tile_sub_[i], hex(it.disabled ? 0x475569 : (it.active ? 0x86EFAC : 0x94A3B8)), 0);
  }

  setLbl(lbl_back_, s.back_label[0] ? s.back_label : "Back");
  if (s.show_back) lv_obj_clear_flag(btn_back_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(btn_back_, LV_OBJ_FLAG_HIDDEN);

  if (total_pages_ > 1 && page_ > 0) lv_obj_clear_flag(btn_prev_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(btn_prev_, LV_OBJ_FLAG_HIDDEN);

  if (total_pages_ > 1 && page_ + 1 < total_pages_) lv_obj_clear_flag(btn_next_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(btn_next_, LV_OBJ_FLAG_HIDDEN);
}

int TileGridScreen::hitTest(int x, int y) const {
  if (y >= kH - kFootH) {
    if (x < 107 && total_pages_ > 1 && page_ > 0) return 100;
    if (x >= 107 && x <= 213) return 101;
    if (x > 213 && total_pages_ > 1 && page_ + 1 < total_pages_) return 102;
    return -1;
  }
  for (int i = 0; i < shown_count_; ++i) {
    const int col = i % 3;
    const int row = i / 3;
    const int tx = 7 + col * (kTileW + 6);
    const int ty = 43 + row * (kTileH + 8);
    if (x >= tx && x < tx + kTileW && y >= ty && y < ty + kTileH) return i;
  }
  return -1;
}

// ======================== BigPickerScreen ========================

void BigPickerScreen::build(lv_obj_t* parent) {
  root_ = lv_obj_create(parent);
  clearStyle(root_);
  lv_obj_set_pos(root_, 0, 0);
  lv_obj_set_size(root_, kW, kH);
  lv_obj_set_style_bg_color(root_, hex(0x0D131C), 0);
  lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);

  lv_obj_t* hdr = lv_obj_create(root_);
  clearStyle(hdr);
  lv_obj_set_pos(hdr, 0, 0);
  lv_obj_set_size(hdr, kW, kHdrH);
  lv_obj_set_style_bg_color(hdr, hex(0x151F2B), 0);
  lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, 0);
  lv_obj_set_style_border_side(hdr, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_width(hdr, 1, 0);
  lv_obj_set_style_border_color(hdr, hex(0x28384A), 0);

  lbl_title_ = lv_label_create(hdr);
  lv_obj_set_pos(lbl_title_, 8, 7);
  lv_obj_set_width(lbl_title_, 232);
  lv_label_set_long_mode(lbl_title_, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_font(lbl_title_, &dm_font_14, 0);
  lv_obj_set_style_text_color(lbl_title_, hex(0xF8FAFC), 0);

  lbl_page_ = lv_label_create(hdr);
  lv_obj_set_pos(lbl_page_, 244, 8);
  lv_obj_set_width(lbl_page_, 68);
  lv_obj_set_style_text_align(lbl_page_, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_style_text_font(lbl_page_, &dm_font_12, 0);
  lv_obj_set_style_text_color(lbl_page_, hex(0x94A3B8), 0);

  // 2x2 huge option buttons (148x70 px each, 8px gaps)
  for (int i = 0; i < 4; ++i) {
    const int col = i % 2;
    const int row = i / 2;
    const int x = 8 + col * (kBtnW + 8);
    const int y = 39 + row * (kBtnH + 9);

    lv_obj_t* b = lv_obj_create(root_);
    clearStyle(b);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, kBtnW, kBtnH);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_bg_color(b, hex(0x182330), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, hex(0x2B3B4E), 0);
    opt_btn_[i] = b;

    lv_obj_t* tag = lv_label_create(b);
    lv_obj_set_pos(tag, 8, 5);
    lv_obj_set_style_text_font(tag, &dm_font_12, 0);
    lv_obj_set_style_text_color(tag, hex(0x4ADE80), 0);
    opt_tag_[i] = tag;

    for (int k = 0; k < 3; ++k) {
      lv_obj_t* sw = lv_obj_create(b);
      clearStyle(sw);
      lv_obj_set_pos(sw, 46 + k * 20, 6);
      lv_obj_set_size(sw, 16, 16);
      lv_obj_set_style_radius(sw, 8, 0);
      lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, 0);
      lv_obj_set_style_border_width(sw, 1, 0);
      lv_obj_set_style_border_color(sw, hex(0x94A3B8), 0);
      lv_obj_add_flag(sw, LV_OBJ_FLAG_HIDDEN);
      opt_sw_[i][k] = sw;
    }

    lv_obj_t* l = lv_label_create(b);
    lv_obj_set_pos(l, 8, 22);
    lv_obj_set_width(l, kBtnW - 16);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(l, &dm_font_14, 0);
    lv_obj_set_style_text_color(l, hex(0xF8FAFC), 0);
    opt_lbl_[i] = l;
  }

  // Footer (y=196..239) — 38px tall big buttons
  lv_obj_t* foot = lv_obj_create(root_);
  clearStyle(foot);
  lv_obj_set_pos(foot, 0, kH - kFootH);
  lv_obj_set_size(foot, kW, kFootH);
  lv_obj_set_style_bg_color(foot, hex(0x151F2B), 0);
  lv_obj_set_style_bg_opa(foot, LV_OPA_COVER, 0);
  lv_obj_set_style_border_side(foot, LV_BORDER_SIDE_TOP, 0);
  lv_obj_set_style_border_width(foot, 1, 0);
  lv_obj_set_style_border_color(foot, hex(0x28384A), 0);

  btn_prev_ = makeFootBtn(foot, 8, 94, 38, "< Prev");
  btn_back_ = makeFootBtn(foot, 113, 94, 38, "Back");
  btn_next_ = makeFootBtn(foot, 218, 94, 38, "Next >");
}

void BigPickerScreen::update(const BigPickerState& s) {
  if (!root_) return;
  page_count_ = s.page_count > 4 ? 4 : (s.page_count < 0 ? 0 : s.page_count);
  page_ = s.page;
  total_pages_ = (s.total_options + BigPickerState::kPerPage - 1) / BigPickerState::kPerPage;
  if (total_pages_ < 1) total_pages_ = 1;

  setLbl(lbl_title_, s.title);
  char pt[16];
  snprintf(pt, sizeof(pt), "Page %d/%d", page_ + 1, total_pages_);
  setLbl(lbl_page_, pt);

  for (int i = 0; i < 4; ++i) {
    if (i >= page_count_) {
      lv_obj_add_flag(opt_btn_[i], LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_clear_flag(opt_btn_[i], LV_OBJ_FLAG_HIDDEN);
    const bool cur = (s.global_idx[i] == s.current_idx);
    const bool foc = (i == s.focused_slot);
    setLbl(opt_lbl_[i], s.labels[i]);
    setLbl(opt_tag_[i], cur ? "CURRENT" : "");
    if (s.swatches) {  // swatches sit top-centre, so the CURRENT tag moves to the bottom-centre
      lv_obj_set_width(opt_tag_[i], kBtnW - 16);
      lv_obj_set_style_text_align(opt_tag_[i], LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(opt_tag_[i], 8, 48);
    } else {
      lv_obj_set_width(opt_tag_[i], LV_SIZE_CONTENT);
      lv_obj_set_style_text_align(opt_tag_[i], LV_TEXT_ALIGN_LEFT, 0);
      lv_obj_set_pos(opt_tag_[i], 8, 5);
    }
    for (int k = 0; k < 3; ++k) {
      if (!opt_sw_[i][k]) continue;
      if (s.swatches) {
        lv_obj_clear_flag(opt_sw_[i][k], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(opt_sw_[i][k], lv_color_hex(s.swatch[i][k]), 0);
      } else {
        lv_obj_add_flag(opt_sw_[i][k], LV_OBJ_FLAG_HIDDEN);
      }
    }
    if (cur) {
      lv_obj_set_style_bg_color(opt_btn_[i], hex(foc ? 0x16533D : 0x113B2C), 0);
      lv_obj_set_style_border_color(opt_btn_[i], hex(foc ? 0x38BDF8 : 0x22C55E), 0);
      lv_obj_set_style_border_width(opt_btn_[i], foc ? 3 : 2, 0);
    } else if (foc) {
      lv_obj_set_style_bg_color(opt_btn_[i], hex(0x223449), 0);
      lv_obj_set_style_border_color(opt_btn_[i], hex(0x38BDF8), 0);
      lv_obj_set_style_border_width(opt_btn_[i], 3, 0);
    } else {
      lv_obj_set_style_bg_color(opt_btn_[i], hex(0x182330), 0);
      lv_obj_set_style_border_color(opt_btn_[i], hex(0x2B3B4E), 0);
      lv_obj_set_style_border_width(opt_btn_[i], 1, 0);
    }
  }

  if (page_ > 0) lv_obj_clear_flag(btn_prev_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(btn_prev_, LV_OBJ_FLAG_HIDDEN);
  if (page_ + 1 < total_pages_) lv_obj_clear_flag(btn_next_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(btn_next_, LV_OBJ_FLAG_HIDDEN);
}

int BigPickerScreen::hitTest(int x, int y) const {
  if (y >= kH - kFootH) {
    if (x < 107 && page_ > 0) return 100;
    if (x >= 107 && x <= 213) return 101;
    if (x > 213 && page_ + 1 < total_pages_) return 102;
    return -1;
  }
  for (int i = 0; i < page_count_; ++i) {
    const int col = i % 2;
    const int row = i / 2;
    const int bx = 8 + col * (kBtnW + 8);
    const int by = 39 + row * (kBtnH + 9);
    if (x >= bx && x < bx + kBtnW && y >= by && y < by + kBtnH) return i;
  }
  return -1;
}

}  // namespace dm
