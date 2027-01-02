#include "ui/theme.h"
// SPDX-License-Identifier: MIT
#include "ui/v2_screens.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef ARDUINO
#include <esp_heap_caps.h>
#endif

namespace dm {

namespace {
constexpr int kW = 320, kH = 240;
constexpr double kPi = 3.14159265358979323846;

constexpr uint32_t kBg = 0x0D131C, kBar = 0x151F2B, kTile = 0x182330, kBorder = 0x2B3B4E;
constexpr uint32_t kWhite = 0xF8FAFC, kMuted = 0xA6B4C5, kBlue = 0x38BDF8, kGreen = 0x4ADE80;
constexpr uint32_t kAmber = 0xFBBF24, kPurple = 0xC4B5FD, kRed = 0xEF4444;

inline lv_color_t hex(uint32_t c) { return lv_color_hex(dm::theme::map(c)); }

lv_color_t* allocCanvas(size_t pixels) {
#ifdef ARDUINO
  void* p = heap_caps_malloc(pixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = std::malloc(pixels * sizeof(lv_color_t));
  return static_cast<lv_color_t*>(p);
#else
  return static_cast<lv_color_t*>(std::malloc(pixels * sizeof(lv_color_t)));
#endif
}

void clearStyle(lv_obj_t* o) {
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_set_style_pad_gap(o, 0, 0);
  lv_obj_set_style_shadow_width(o, 0, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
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

lv_obj_t* makeRect(lv_obj_t* p, int x, int y, int w, int h, uint32_t bg, int rad = 0) {
  lv_obj_t* o = lv_obj_create(p);
  clearStyle(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, hex(bg), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (rad) lv_obj_set_style_radius(o, rad, 0);
  return o;
}

lv_obj_t* makeCircle(lv_obj_t* p, int x, int y, int d, uint32_t bg) {
  return makeRect(p, x, y, d, d, bg, LV_RADIUS_CIRCLE);
}

lv_obj_t* makeRing(lv_obj_t* p, int x, int y, int d, uint32_t c, int bw = 2) {
  lv_obj_t* o = lv_obj_create(p);
  clearStyle(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, d, d);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(o, bw, 0);
  lv_obj_set_style_border_color(o, hex(c), 0);
  return o;
}

void setBorder(lv_obj_t* o, uint32_t c, int w) {
  lv_obj_set_style_border_width(o, w, 0);
  lv_obj_set_style_border_color(o, hex(c), 0);
  lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
}

const lv_font_t* fontOf(int fs) {
  return fs == 20 ? &dm_font_20 : (fs == 14 ? &dm_font_14 : &dm_font_12);
}

lv_obj_t* makeLbl(lv_obj_t* p, int x, int y, int w, const char* txt, int fs = 12,
                  uint32_t col = kWhite, lv_text_align_t al = LV_TEXT_ALIGN_LEFT) {
  lv_obj_t* l = lv_label_create(p);
  lv_obj_set_style_text_font(l, fontOf(fs), 0);
  lv_obj_set_style_text_color(l, hex(col), 0);
  lv_obj_set_style_text_line_space(l, 0, 0);
  lv_obj_set_pos(l, x, y);
  if (w > 0) lv_obj_set_width(l, w);
  lv_obj_set_style_text_align(l, al, 0);
  lv_label_set_text(l, txt);
  return l;
}

void setLbl(lv_obj_t* l, const char* t) {
  const char* cur = lv_label_get_text(l);
  if (!cur || std::strcmp(cur, t) != 0) lv_label_set_text(l, t);
}

lv_obj_t* makeBtn(lv_obj_t* p, int x, int y, int w, int h, const char* txt,
                  bool active = false, bool focus = false, int fs = 14, lv_obj_t** out_lbl = nullptr) {
  lv_obj_t* b = makeRect(p, x, y, w, h, active ? 0x164E75 : 0x1E293B, 8);
  setBorder(b, focus ? kBlue : (active ? kBlue : 0x475569), focus ? 3 : (active ? 2 : 1));
  lv_obj_t* l = lv_label_create(b);
  lv_obj_set_style_text_font(l, fontOf(fs), 0);
  lv_obj_set_style_text_color(l, hex(kWhite), 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  if (out_lbl) *out_lbl = l;
  return b;
}

void styleBtn(lv_obj_t* b, bool active, bool focus) {
  lv_obj_set_style_bg_color(b, hex(active ? 0x164E75 : 0x1E293B), 0);
  setBorder(b, focus ? kBlue : (active ? kBlue : 0x475569), focus ? 3 : (active ? 2 : 1));
}

// Canvas pixel helpers
void cFill(lv_color_t* buf, int w, int h, uint32_t col) {
  const lv_color_t c = hex(col);
  for (int i = 0; i < w * h; ++i) buf[i] = c;
}
void cPx(lv_color_t* buf, int w, int h, int x, int y, uint32_t col) {
  if (x >= 0 && y >= 0 && x < w && y < h) buf[y * w + x] = hex(col);
}
void cSeg(lv_color_t* buf, int w, int h, double x1, double y1, double x2, double y2, uint32_t col, int th = 1) {
  const int n = std::max(1, int(std::ceil(std::max(std::fabs(x2 - x1), std::fabs(y2 - y1)))));
  for (int i = 0; i <= n; ++i) {
    const double t = double(i) / n;
    const int x = int(std::lround(x1 + (x2 - x1) * t));
    const int y = int(std::lround(y1 + (y2 - y1) * t));
    for (int a = 0; a < th; ++a)
      for (int d = 0; d < th; ++d) cPx(buf, w, h, x + a - th / 2, y + d - th / 2, col);
  }
}
void cTri(lv_color_t* buf, int w, int h, double x1, double y1, double x2, double y2, double x3, double y3, uint32_t col) {
  auto edge = [](double ax, double ay, double bx, double by, double cx, double cy) {
    return (cx - ax) * (by - ay) - (cy - ay) * (bx - ax);
  };
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const double a = edge(x1, y1, x2, y2, x + 0.5, y + 0.5);
      const double b = edge(x2, y2, x3, y3, x + 0.5, y + 0.5);
      const double d = edge(x3, y3, x1, y1, x + 0.5, y + 0.5);
      if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) cPx(buf, w, h, x, y, col);
    }
  }
}

uint32_t mixHex(uint32_t a, uint32_t b, double t) {
  if (t < 0.0) t = 0.0;
  if (t > 1.0) t = 1.0;
  const int r = int(((a >> 16) & 255) * (1.0 - t) + ((b >> 16) & 255) * t);
  const int g = int(((a >> 8) & 255) * (1.0 - t) + ((b >> 8) & 255) * t);
  const int bl = int((a & 255) * (1.0 - t) + (b & 255) * t);
  return (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(bl);
}

uint32_t heatColor(double v) {
  static constexpr uint32_t cs[8] = {0x0B1220, 0x102746, 0x164E78, 0x146B91,
                                     0x6D3FA0, 0xC2418C, 0xF97316, 0xFDE047};
  if (v < 0.0) v = 0.0;
  if (v > 0.999) v = 0.999;
  const double s = v * 7.0;
  const int i = int(s);
  return mixHex(cs[i], cs[i + 1], s - i);
}

void drawDial(lv_color_t* buf, int w, int h, bool show_arrow, float deg, bool dim_arrow) {
  cFill(buf, w, h, kTile);
  const double cx = w / 2.0, cy = h / 2.0 - 1.0, rad = (std::min(w, h) / 2.0) - 3.0;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const double dx = x - cx, dy = y - cy, d = std::sqrt(dx * dx + dy * dy);
      if (d <= rad) cPx(buf, w, h, x, y, 0x111B28);
      if (d <= rad && d >= rad - 1.6) cPx(buf, w, h, x, y, 0x64748B);
    }
  }
  for (int k = 0; k < 12; ++k) {
    const double a = k * kPi / 6.0;
    const double r1 = (k % 3 == 0) ? (rad - 8.0) : (rad - 5.0);
    cSeg(buf, w, h, cx + std::sin(a) * r1, cy - std::cos(a) * r1,
         cx + std::sin(a) * (rad - 2.0), cy - std::cos(a) * (rad - 2.0),
         (k % 3 == 0) ? 0xCBD5E1 : 0x64748B, 1);
  }
  if (show_arrow) {
    const double a = deg * kPi / 180.0;
    auto rot = [&](double x, double y, double& ox, double& oy) {
      ox = cx + x * std::cos(a) - y * std::sin(a);
      oy = cy + x * std::sin(a) + y * std::cos(a);
    };
    const double sc = rad / 47.0;
    double hx, hy, lx, ly, rx, ry, tx, ty;
    rot(0, -36 * sc, hx, hy);
    rot(-14 * sc, 10 * sc, lx, ly);
    rot(14 * sc, 10 * sc, rx, ry);
    rot(0, 25 * sc, tx, ty);
    cTri(buf, w, h, hx, hy, lx, ly, cx, cy + 2 * sc, dim_arrow ? 0x64748B : kAmber);
    cTri(buf, w, h, hx, hy, rx, ry, cx, cy + 2 * sc, dim_arrow ? 0x475569 : 0xF59E0B);
    cTri(buf, w, h, lx, ly, tx, ty, rx, ry, 0x64748B);
    cTri(buf, w, h, lx, ly, rx, ry, cx, cy, 0x334155);
  }
}

void fmtAge(uint32_t s, char* out, size_t n) {
  if (s < 60) std::snprintf(out, n, "%lus", (unsigned long)s);
  else if (s < 3600) std::snprintf(out, n, "%lum", (unsigned long)(s / 60));
  else std::snprintf(out, n, "%luh", (unsigned long)(s / 3600));
}

// Static LVGL line points for More icons
static const lv_point_t kShareShaft[2] = {{28, 13}, {42, 13}};
static const lv_point_t kShareHead[3] = {{36, 7}, {42, 13}, {36, 19}};
static const lv_point_t kShareUnder[2] = {{27, 26}, {40, 26}};
static const lv_point_t kCompN[2] = {{22, 2}, {22, 6}};
static const lv_point_t kCompS[2] = {{22, 30}, {22, 34}};
static const lv_point_t kCompW[2] = {{6, 18}, {10, 18}};
static const lv_point_t kCompE[2] = {{34, 18}, {38, 18}};
static const lv_point_t kCompDia[5] = {{22, 8}, {27, 18}, {22, 28}, {17, 18}, {22, 8}};
static const lv_point_t kCompTip[2] = {{22, 9}, {22, 18}};
static const lv_point_t kTrackPath[6] = {{8, 30}, {8, 22}, {18, 18}, {31, 18}, {35, 12}, {35, 6}};
static const lv_point_t kRadarSweep[2] = {{22, 18}, {35, 7}};

void addLine(lv_obj_t* p, const lv_point_t* pts, uint16_t n, uint32_t col, int w = 2) {
  lv_obj_t* l = lv_line_create(p);
  lv_line_set_points(l, pts, n);
  lv_obj_set_pos(l, 0, 0);
  lv_obj_set_style_line_width(l, w, 0);
  lv_obj_set_style_line_color(l, hex(col), 0);
  lv_obj_set_style_line_rounded(l, true, 0);
}

void buildMoreIcon(lv_obj_t* p, int idx) {
  switch (idx) {
    case 0:  // Channels
      for (int k = 0; k < 3; ++k) {
        makeRect(p, 4, 3 + k * 11, 36, 8, k == 1 ? kBlue : 0x155E75, 3);
        makeCircle(p, 8, 5 + k * 11, 4, k == 1 ? 0x0F172A : 0x7DD3FC);
        makeRect(p, 16, 6 + k * 11, k == 2 ? 12 : 18, 2, k == 1 ? 0x0F172A : 0x7DD3FC, 1);
      }
      break;
    case 1:  // Share Location
      for (int j = 0; j < 16; ++j) {
        const int half = int(std::lround(9.0 * (1.0 - j / 16.0)));
        makeRect(p, 15 - half, 19 + j, half * 2 + 1, 1, 0xA78BFA);
      }
      makeCircle(p, 4, 1, 23, 0xA78BFA);
      makeCircle(p, 11, 8, 9, kTile);
      addLine(p, kShareShaft, 2, 0xE9D5FF, 2);
      addLine(p, kShareHead, 3, 0xE9D5FF, 2);
      addLine(p, kShareUnder, 2, 0xA78BFA, 2);
      break;
    case 2:  // GPS & Compass
      makeRing(p, 5, 1, 34, 0x60A5FA, 2);
      addLine(p, kCompN, 2, 0xE2E8F0, 2);
      addLine(p, kCompS, 2, 0xE2E8F0, 2);
      addLine(p, kCompW, 2, 0xE2E8F0, 2);
      addLine(p, kCompE, 2, 0xE2E8F0, 2);
      addLine(p, kCompDia, 5, 0x93C5FD, 2);
      addLine(p, kCompTip, 2, kAmber, 3);
      makeCircle(p, 20, 16, 4, kWhite);
      break;
    case 3:  // Tracks
      addLine(p, kTrackPath, 6, 0x34D399, 3);
      makeCircle(p, 3, 25, 10, 0x34D399);
      makeCircle(p, 30, 1, 11, kTile);
      makeRing(p, 30, 1, 11, 0xA7F3D0, 2);
      makeCircle(p, 18, 15, 6, 0xA7F3D0);
      break;
    case 4: {  // RF Scan
      static constexpr int hs[9] = {8, 14, 23, 31, 20, 12, 18, 27, 11};
      for (int k = 0; k < 9; ++k)
        makeRect(p, 3 + k * 4 + (k / 3), 33 - hs[k], 3, hs[k],
                 (k == 3 || k == 7) ? kAmber : 0xF59E0B, 1);
      makeRect(p, 2, 34, 40, 2, 0x64748B);
      break;
    }
    case 5:  // Detector
      makeRing(p, 6, 1, 33, 0xF472B6, 2);
      makeRing(p, 14, 9, 17, 0x9D4C78, 1);
      addLine(p, kRadarSweep, 2, 0xF9A8D4, 2);
      makeCircle(p, 20, 16, 5, 0xF9A8D4);
      makeCircle(p, 10, 23, 5, 0xF472B6);
      makeCircle(p, 29, 23, 4, 0xFBCFE8);
      break;
  }
}

}  // namespace

// ======================== MoreScreen ========================
void MoreScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  makeRect(root_, 0, 0, kW, 42, kBar);
  makeRect(root_, 0, 41, kW, 1, 0x28384A);
  makeLbl(root_, 10, 8, 160, "More", 20, kWhite);
  makeBtn(root_, 207, 3, 106, 35, "Home", false, false, 14);

  static const char* kNames[6] = {
      "Channels", "Share\nLocation", "GPS &\nCompass", "Tracks", "RF Scan", "Detector"};
  for (int i = 0; i < 6; ++i) {
    const int x = 7 + (i % 3) * 104, y = 47 + (i / 3) * 94;
    lv_obj_t* t = makeRect(root_, x, y, 98, 86, kTile, 10);
    setBorder(t, kBorder, 1);
    tiles_[i] = t;
    char n[2] = {char('1' + i), 0};
    keys_[i] = makeLbl(t, 6, 3, 14, n, 12, 0x8292A6);
    lv_obj_t* ic = makeRect(t, 27, 8, 44, 36, kTile);
    lv_obj_set_style_bg_opa(ic, LV_OPA_TRANSP, 0);
    buildMoreIcon(ic, i);
    const bool two = (i == 1 || i == 2);
    lv_obj_t* l = makeLbl(t, 2, two ? 46 : 60, 94, kNames[i], 14, kWhite, LV_TEXT_ALIGN_CENTER);
    if (two) lv_obj_set_style_text_line_space(l, -2, 0);
  }
  setSelected(0);
}

void MoreScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void MoreScreen::setSelected(int idx) {
  for (int i = 0; i < 6; ++i) {
    const bool f = (i == idx);
    lv_obj_set_style_bg_color(tiles_[i], hex(f ? 0x223449 : kTile), 0);
    setBorder(tiles_[i], f ? kBlue : kBorder, f ? 3 : 1);
    lv_obj_set_style_text_color(keys_[i], hex(f ? 0x7DD3FC : 0x8292A6), 0);
  }
}

int MoreScreen::hitTest(int x, int y) const {
  if (y < 42 && x >= 195) return 100;
  for (int i = 0; i < 6; ++i) {
    const int tx = 7 + (i % 3) * 104, ty = 47 + (i / 3) * 94;
    if (x >= tx && x < tx + 98 && y >= ty && y < ty + 86) return i;
  }
  return -1;
}

// ======================== GpsCompassScreen ========================
void GpsCompassScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  makeRect(root_, 0, 0, kW, 38, kBar);
  makeRect(root_, 0, 37, kW, 1, 0x28384A);
  makeLbl(root_, 10, 7, 190, "GPS & Compass", 14, kWhite);
  makeBtn(root_, 214, 3, 100, 32, "Back", false, false, 14);

  lv_obj_t* left = makeRect(root_, 6, 44, 174, 188, kTile, 10);
  setBorder(left, kBorder, 1);
  lbl_stat_ = makeLbl(left, 10, 8, 156, "GPS ...", 14, kAmber);
  lbl_lat_  = makeLbl(left, 10, 34, 156, "Lat: --", 14, kWhite);
  lbl_lon_  = makeLbl(left, 10, 58, 156, "Lon: --", 14, kWhite);
  lbl_alt_  = makeLbl(left, 10, 86, 156, "Alt: --", 14, kMuted);
  lbl_spd_  = makeLbl(left, 10, 110, 156, "Speed: --", 14, kMuted);
  lbl_crs_  = makeLbl(left, 10, 134, 156, "Course: --", 14, kBlue);
  lbl_age_  = makeLbl(left, 10, 160, 156, "Fix age: --", 12, kMuted);

  lv_obj_t* right = makeRect(root_, 186, 44, 128, 188, kTile, 10);
  setBorder(right, kBorder, 1);
  makeLbl(right, 4, 8, 120, "GPS Course", 12, kMuted, LV_TEXT_ALIGN_CENTER);
  makeLbl(right, 4, 24, 120, "N", 12, 0xCBD5E1, LV_TEXT_ALIGN_CENTER);
  dial_buf_ = allocCanvas(104 * 104);
  dial_ = lv_canvas_create(right);
  clearStyle(dial_);
  lv_obj_set_pos(dial_, 12, 42);
  if (dial_buf_) {
    lv_canvas_set_buffer(dial_, dial_buf_, 104, 104, LV_IMG_CF_TRUE_COLOR);
    drawDial(dial_buf_, 104, 104, false, 0, true);
  }
  makeLbl(right, 4, 154, 120, "Move for heading", 12, kMuted, LV_TEXT_ALIGN_CENTER);
}

void GpsCompassScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void GpsCompassScreen::update(const GpsCompassState& s) {
  char buf[48];
  if (!s.enabled) {
    setLbl(lbl_stat_, "GPS OFF");
    lv_obj_set_style_text_color(lbl_stat_, hex(kMuted), 0);
  } else if (s.fix) {
    std::snprintf(buf, sizeof(buf), "FIX  %u sats", unsigned(s.sats));
    setLbl(lbl_stat_, buf);
    lv_obj_set_style_text_color(lbl_stat_, hex(kGreen), 0);
  } else {
    std::snprintf(buf, sizeof(buf), "Searching (%u sats)", unsigned(s.sats));
    setLbl(lbl_stat_, buf);
    lv_obj_set_style_text_color(lbl_stat_, hex(kAmber), 0);
  }
  if (s.fix || s.lat_e7 != 0 || s.lon_e7 != 0) {
    std::snprintf(buf, sizeof(buf), "Lat %.5f", s.lat_e7 / 1e7); setLbl(lbl_lat_, buf);
    std::snprintf(buf, sizeof(buf), "Lon %.5f", s.lon_e7 / 1e7); setLbl(lbl_lon_, buf);
    std::snprintf(buf, sizeof(buf), "Alt %.0f m", s.alt_dm / 10.0f); setLbl(lbl_alt_, buf);
    std::snprintf(buf, sizeof(buf), "Spd %.1f km/h", s.speed_kmh); setLbl(lbl_spd_, buf);
    std::snprintf(buf, sizeof(buf), "Hdg %.0f deg", s.course_deg); setLbl(lbl_crs_, buf);
    char ageb[16]; fmtAge(s.age_s, ageb, sizeof(ageb));
    std::snprintf(buf, sizeof(buf), "Fix age: %s", ageb); setLbl(lbl_age_, buf);
  } else {
    setLbl(lbl_lat_, "Lat: --"); setLbl(lbl_lon_, "Lon: --");
    setLbl(lbl_alt_, "Alt: --"); setLbl(lbl_spd_, "Spd: --");
    setLbl(lbl_crs_, "Hdg: --"); setLbl(lbl_age_, "Fix age: none");
  }
  if (dial_buf_) {
    const bool moving = s.fix && s.speed_kmh >= 0.8f;
    drawDial(dial_buf_, 104, 104, moving, s.course_deg, !moving);
    lv_obj_invalidate(dial_);
  }
}

int GpsCompassScreen::hitTest(int x, int y) const {
  return (y < 42 && x >= 200) ? 100 : -1;
}

// ======================== RadiosScreen ========================
void RadiosScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  makeRect(root_, 0, 0, kW, 38, kBar);
  makeRect(root_, 0, 37, kW, 1, 0x28384A);
  makeLbl(root_, 10, 7, 190, "Radios", 14, kWhite);
  btn_back_ = makeBtn(root_, 214, 3, 100, 32, "Back", false, false, 14);

  const char* titles[2] = {"Meshtastic", "MeshCore"};
  const uint32_t acc[2] = {kGreen, kBlue};
  for (int i = 0; i < 2; ++i) {
    lv_obj_t* c = makeRect(root_, 8, 42 + i * 62, 304, 58, kTile, 10);
    setBorder(c, kBorder, 1);
    card_[i] = c;
    makeRect(c, 6, 8, 5, 42, acc[i], 2);
    makeLbl(c, 18, 4, 160, titles[i], 18, kWhite);
    state_lbl_[i] = makeLbl(c, 190, 6, 104, "ON", 14, acc[i], LV_TEXT_ALIGN_RIGHT);
    desc_lbl_[i]  = makeLbl(c, 18, 28, 200, "", 12, 0xCBD5E1);
    rx_lbl_[i]    = makeLbl(c, 150, 28, 146, "", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  }
  btn_region_ = makeRect(root_, 8, 168, 304, 32, kTile, 8);
  setBorder(btn_region_, kGreen, 1);
  region_lbl_ = makeLbl(btn_region_, 10, 6, 284, "Meshtastic region", 16, kWhite);
  btn_preset_ = makeRect(root_, 8, 204, 304, 32, kTile, 8);
  setBorder(btn_preset_, kBlue, 1);
  preset_lbl_ = makeLbl(btn_preset_, 10, 6, 284, "MeshCore preset", 16, kWhite);
}

void RadiosScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void RadiosScreen::update(const RadiosState& s) {
  const bool on[2] = {s.mt_on, s.mc_on};
  const char* desc[2] = {s.mt_desc, s.mc_desc};
  const bool has[2] = {s.mt_has_rx, s.mc_has_rx};
  const int16_t rssi[2] = {s.mt_rssi, s.mc_rssi};
  const float snr[2] = {s.mt_snr, s.mc_snr};
  const uint32_t acc[2] = {kGreen, kBlue};
  for (int i = 0; i < 2; ++i) {
    const bool foc = (s.selected == i);
    lv_obj_set_style_bg_color(card_[i], hex(foc ? 0x223449 : (on[i] ? 0x162634 : 0x121A24)), 0);
    setBorder(card_[i], foc ? kBlue : (on[i] ? acc[i] : kBorder), foc ? 3 : 1);
    setLbl(state_lbl_[i], on[i] ? "ON (tap)" : "OFF (tap)");
    lv_obj_set_style_text_color(state_lbl_[i], hex(on[i] ? acc[i] : kMuted), 0);
    setLbl(desc_lbl_[i], desc[i][0] ? desc[i] : "US 915 MHz");
    char rb[48];
    if (has[i]) std::snprintf(rb, sizeof(rb), "%d dBm  SNR %.1f", int(rssi[i]), snr[i]);
    else std::snprintf(rb, sizeof(rb), "no RX yet");
    setLbl(rx_lbl_[i], rb);
  }
  char line[64];
  std::snprintf(line, sizeof(line), "Meshtastic region: %s", s.mt_region[0] ? s.mt_region : "US");
  setLbl(region_lbl_, line);
  std::snprintf(line, sizeof(line), "MeshCore preset: %s", s.mc_preset[0] ? s.mc_preset : "USA");
  setLbl(preset_lbl_, line);
  lv_obj_set_style_bg_color(btn_region_, hex(s.selected == 2 ? 0x223449 : 0x162634), 0);
  setBorder(btn_region_, s.selected == 2 ? kBlue : kGreen, s.selected == 2 ? 3 : 1);
  lv_obj_set_style_bg_color(btn_preset_, hex(s.selected == 3 ? 0x223449 : 0x162634), 0);
  setBorder(btn_preset_, s.selected == 3 ? kBlue : kBlue, s.selected == 3 ? 3 : 1);
  styleBtn(btn_back_, false, s.selected == 4);
}

int RadiosScreen::hitTest(int x, int y) const {
  if (y < 42 && x >= 200) return 100;
  if (y >= 42 && y < 100) return 0;
  if (y >= 104 && y < 162) return 1;
  if (y >= 168 && y < 200) return 2;
  if (y >= 204 && y < 236) return 3;
  return -1;
}

// ======================== DeviceStatusScreen ========================
void DeviceStatusScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  makeRect(root_, 0, 0, kW, 38, kBar);
  makeRect(root_, 0, 37, kW, 1, 0x28384A);
  makeLbl(root_, 10, 7, 190, "Device Status", 14, kWhite);
  makeBtn(root_, 214, 3, 100, 32, "Back", false, false, 14);

  const uint32_t acc[5] = {kGreen, kAmber, kBlue, kPurple, 0x94A3B8};
  for (int i = 0; i < 5; ++i) {
    lv_obj_t* r = makeRect(root_, 8, 44 + i * 38, 304, 34, kTile, 8);
    setBorder(r, kBorder, 1);
    makeRect(r, 5, 6, 4, 22, acc[i], 2);
    lbl_[i] = makeLbl(r, 15, 7, 282, "--", 14, kWhite);
  }
}

void DeviceStatusScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void DeviceStatusScreen::update(const DeviceStatusState& s) {
  char b[64];
  std::snprintf(b, sizeof(b), "Battery: %d%% (%.2fV, %s)", s.batt_pct, s.batt_v, s.power_src);
  setLbl(lbl_[0], b);
  if (s.sd_ok) std::snprintf(b, sizeof(b), "SD Card: %lu MB free / %lu MB", (unsigned long)s.sd_free_mb, (unsigned long)s.sd_total_mb);
  else std::snprintf(b, sizeof(b), "SD Card: Not mounted");
  setLbl(lbl_[1], b);
  std::snprintf(b, sizeof(b), "WiFi: %s  |  BT: %s", s.wifi_str, s.bt_str);
  setLbl(lbl_[2], b);
  const uint32_t hrs = s.uptime_s / 3600, mins = (s.uptime_s % 3600) / 60, secs = s.uptime_s % 60;
  std::snprintf(b, sizeof(b), "Uptime: %luh %02lum %02lus", (unsigned long)hrs, (unsigned long)mins, (unsigned long)secs);
  setLbl(lbl_[3], b);
  std::snprintf(b, sizeof(b), "Firmware: %s", s.fw_ver[0] ? s.fw_ver : "T.A.S.K. Deck");
  setLbl(lbl_[4], b);
}

int DeviceStatusScreen::hitTest(int x, int y) const {
  return (y < 42 && x >= 200) ? 100 : -1;
}

// ======================== RfScanScreen ========================
void RfScanScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  tab_[0] = makeBtn(root_, 5, 3, 152, 32, "915 MHz", true, false, 14);
  tab_[1] = makeBtn(root_, 163, 3, 152, 32, "Wi-Fi 2.4", false, false, 14);
  btn_[0] = makeBtn(root_, 5, 197, 152, 40, "Pause", false, true, 14, &btn_lbl_[0]);
  btn_[1] = makeBtn(root_, 163, 197, 152, 40, "Home", false, false, 14, &btn_lbl_[1]);

  // 915 MHz container
  grp915_ = makeRect(root_, 0, 36, kW, 160, kBg);
  makeRect(grp915_, 39, 7, 9, 3, kGreen, 1);
  lbl_mt_ = makeLbl(grp915_, 52, 0, 88, "MT 906.875", 12, 0x86EFAC);
  makeRect(grp915_, 140, 7, 9, 3, kBlue, 1);
  lbl_mc_ = makeLbl(grp915_, 153, 0, 90, "MC 910.525", 12, 0x7DD3FC);
  makeLbl(grp915_, 244, 0, 70, "dBm", 12, kMuted, LV_TEXT_ALIGN_RIGHT);

  makeLbl(grp915_, 2, 12, 33, "-40", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  makeLbl(grp915_, 2, 35, 33, "-75", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  makeLbl(grp915_, 2, 57, 33, "-110", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  makeLbl(grp915_, 1, 76, 34, "Now", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  makeLbl(grp915_, 1, 104, 34, "Old", 12, kMuted, LV_TEXT_ALIGN_RIGHT);

  sp_buf_ = allocCanvas(kPW * kSH);
  sp_canvas_ = lv_canvas_create(grp915_);
  clearStyle(sp_canvas_);
  lv_obj_set_pos(sp_canvas_, 39, 20);
  if (sp_buf_) {
    lv_canvas_set_buffer(sp_canvas_, sp_buf_, kPW, kSH, LV_IMG_CF_TRUE_COLOR);
    cFill(sp_buf_, kPW, kSH, 0x111B28);
  }

  wf_buf_ = allocCanvas(kPW * kWH);
  wf_canvas_ = lv_canvas_create(grp915_);
  clearStyle(wf_canvas_);
  lv_obj_set_pos(wf_canvas_, 39, 74);
  if (wf_buf_) {
    lv_canvas_set_buffer(wf_canvas_, wf_buf_, kPW, kWH, LV_IMG_CF_TRUE_COLOR);
    cFill(wf_buf_, kPW, kWH, 0x0B1220);
  }

  makeLbl(grp915_, 39, 123, 36, "902", 12, kMuted, LV_TEXT_ALIGN_LEFT);
  makeLbl(grp915_, 92, 123, 64, "910 MHz", 12, kMuted, LV_TEXT_ALIGN_CENTER);
  makeLbl(grp915_, 190, 123, 36, "918", 12, kMuted, LV_TEXT_ALIGN_CENTER);
  makeLbl(grp915_, 278, 123, 36, "928", 12, kMuted, LV_TEXT_ALIGN_RIGHT);

  lv_obj_t* notice = makeRect(grp915_, 5, 140, 310, 18, 0x2B2416, 4);
  makeLbl(notice, 4, 1, 302, "Mesh paused while scanning", 12, 0xFCD77A, LV_TEXT_ALIGN_CENTER);

  // Wi-Fi 2.4 GHz container
  grp_wifi_ = makeRect(root_, 0, 36, kW, 160, kBg);
  makeRect(grp_wifi_, 31, 7, 9, 8, kBlue, 2);
  makeLbl(grp_wifi_, 45, 2, 175, "Networks per channel", 12, 0xE2E8F0);
  makeLbl(grp_wifi_, 230, 2, 84, "Count", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  for (int k = 0; k <= 4; ++k) {
    const int y = 21 + kWfiH - k * kWfiH / 4;
    makeRect(grp_wifi_, 31, y, kWfiW, 1, k == 0 ? 0x64748B : 0x28384A);
    char lb[8]; std::snprintf(lb, sizeof(lb), "%d", k * 2);
    makeLbl(grp_wifi_, 2, y - 8, 24, lb, 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  }
  const double step = double(kWfiW) / 13.0;
  for (int i = 0; i < 13; ++i) {
    const int cx = 31 + int(std::lround((i + 0.5) * step));
    wifi_bars_[i] = makeRect(grp_wifi_, cx - 7, 21 + kWfiH, 14, 0,
                             (i == 0 || i == 5 || i == 10) ? kBlue : 0x6578B8, 2);
    wifi_cnt_lbl_[i] = makeLbl(grp_wifi_, cx - 10, 21, 20, "", 12, kWhite, LV_TEXT_ALIGN_CENTER);
    char ch[8]; std::snprintf(ch, sizeof(ch), "%d", i + 1);
    makeLbl(grp_wifi_, cx - 10, 21 + kWfiH + 3, 20, ch, 12, kMuted, LV_TEXT_ALIGN_CENTER);
  }
  lv_obj_t* wsum = makeRect(grp_wifi_, 5, 139, 310, 19, kBar, 4);
  wifi_sum_ = makeLbl(wsum, 4, 1, 302, "Scanning Wi-Fi channels 1-13...", 12, 0xCBD5E1, LV_TEXT_ALIGN_CENTER);
  lv_obj_add_flag(grp_wifi_, LV_OBJ_FLAG_HIDDEN);
}

void RfScanScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void RfScanScreen::update(const RfScanUiState& s) {
  styleBtn(tab_[0], s.tab == 0, false);
  styleBtn(tab_[1], s.tab == 1, false);
  styleBtn(btn_[0], false, s.focused_btn == 0);
  styleBtn(btn_[1], false, s.focused_btn == 1);
  setLbl(btn_lbl_[0], s.paused ? "Resume" : "Pause");

  if (s.tab == 0) {
    lv_obj_clear_flag(grp915_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(grp_wifi_, LV_OBJ_FLAG_HIDDEN);

    char mb[24];
    std::snprintf(mb, sizeof(mb), "MT %.3f", s.mt_freq_hz / 1e6); setLbl(lbl_mt_, mb);
    std::snprintf(mb, sizeof(mb), "MC %.3f", s.mc_freq_hz / 1e6); setLbl(lbl_mc_, mb);

    auto fx = [&](uint32_t hz) {
      double t = (double(hz) - 902000000.0) / 26000000.0;
      if (t < 0) t = 0;
      if (t > 1) t = 1;
      return int(std::lround(t * (kPW - 1)));
    };
    const int x_mt = fx(s.mt_freq_hz);
    const int x_mc = fx(s.mc_freq_hz);

    if (sp_buf_ && s.spec_bins && s.n_bins > 0) {
      cFill(sp_buf_, kPW, kSH, 0x111B28);
      for (int k = 0; k <= 2; ++k) {
        const int y = k * (kSH - 1) / 2;
        for (int x = 0; x < kPW; ++x) if ((x & 3) < 2) cPx(sp_buf_, kPW, kSH, x, y, kBorder);
      }
      for (int x = 0; x < kPW; ++x) {
        const int bi = (x * s.n_bins) / kPW;
        const int db = s.spec_bins[bi < s.n_bins ? bi : s.n_bins - 1];
        int h = int(std::lround((db + 110.0) / 70.0 * (kSH - 1)));
        if (h < 1) h = 1;
        if (h >= kSH) h = kSH - 1;
        for (int j = 0; j < h; ++j)
          cPx(sp_buf_, kPW, kSH, x, kSH - 1 - j, db > -85 ? 0x2185B5 : 0x1B536E);
        cPx(sp_buf_, kPW, kSH, x, kSH - 1 - h, 0x7DD3FC);
      }
      for (int y = 0; y < kSH; ++y) {
        if ((y % 5) < 3) {
          cPx(sp_buf_, kPW, kSH, x_mt, y, kGreen);
          cPx(sp_buf_, kPW, kSH, x_mc, y, kBlue);
        }
      }
      lv_obj_invalidate(sp_canvas_);
    }
    if (wf_buf_ && s.wf_at && s.n_bins > 0) {
      for (int y = 0; y < kWH; ++y) {
        for (int x = 0; x < kPW; ++x) {
          const int bi = (x * s.n_bins) / kPW;
          const int db = s.wf_at(y, bi < s.n_bins ? bi : s.n_bins - 1, s.wf_ctx);
          cPx(wf_buf_, kPW, kWH, x, y, heatColor((db + 112.0) / 72.0));
        }
        if ((y % 6) < 2) {
          cPx(wf_buf_, kPW, kWH, x_mt, y, kGreen);
          cPx(wf_buf_, kPW, kWH, x_mc, y, kBlue);
        }
      }
      lv_obj_invalidate(wf_canvas_);
    }
  } else {
    lv_obj_add_flag(grp915_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(grp_wifi_, LV_OBJ_FLAG_HIDDEN);
    uint8_t max_c = 8;
    for (int i = 0; i < 13; ++i) if (s.wifi_cnt[i] > max_c) max_c = s.wifi_cnt[i];
    for (int i = 0; i < 13; ++i) {
      const int c = s.wifi_cnt[i];
      const int h = (c * kWfiH) / max_c;
      lv_obj_set_height(wifi_bars_[i], h);
      lv_obj_set_y(wifi_bars_[i], 21 + kWfiH - h);
      if (c > 0) {
        char cb[8]; std::snprintf(cb, sizeof(cb), "%d", c);
        setLbl(wifi_cnt_lbl_[i], cb);
        lv_obj_set_y(wifi_cnt_lbl_[i], 21 + kWfiH - h - 15);
        lv_obj_clear_flag(wifi_cnt_lbl_[i], LV_OBJ_FLAG_HIDDEN);
      } else {
        lv_obj_add_flag(wifi_cnt_lbl_[i], LV_OBJ_FLAG_HIDDEN);
      }
    }
    char sb[64];
    std::snprintf(sb, sizeof(sb), "%u networks found on Wi-Fi channels 1-13", unsigned(s.wifi_total));
    setLbl(wifi_sum_, sb);
  }
}

int RfScanScreen::hitTest(int x, int y) const {
  if (y < 38) return x < 160 ? 10 : 11;
  if (y >= 194) return x < 160 ? 20 : 21;
  return -1;
}

// ======================== DetectorScreen ========================
void DetectorScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  makeRect(root_, 0, 0, kW, 25, kBar);
  makeRect(root_, 0, 24, kW, 1, 0x28384A);
  makeCircle(root_, 8, 9, 8, kBlue);
  lbl_hdr_  = makeLbl(root_, 20, 3, 146, "Scanning", 14, kWhite);
  lbl_hits_ = makeLbl(root_, 166, 4, 42, "0", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  makeBtn(root_, 212, 2, 50, 21, "Mine", false, false, 12);
  makeBtn(root_, 265, 2, 51, 21, "Home", false, false, 12);

  // Horizontally scrollable container of BIGGER category filter buttons
  chip_strip_ = makeRect(root_, 4, 27, 312, 38, kBg);
  lv_obj_add_flag(chip_strip_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(chip_strip_, LV_DIR_HOR);
  lv_obj_set_scrollbar_mode(chip_strip_, LV_SCROLLBAR_MODE_OFF);
  static const char* kChips[CatCount] = {"Trackers", "Body cams", "Cameras", "Drones", "Glasses"};
  for (int i = 0; i < CatCount; ++i) {
    chip_btn_[i] = makeBtn(chip_strip_, i * (kChipW + kChipGap), 0, kChipW, 36, kChips[i], true, false, 12);
  }

  // 3 large hit cards
  for (int i = 0; i < 3; ++i) {
    const int y = 68 + i * 50;
    lv_obj_t* c = makeRect(root_, 4, y, 312, 46, kTile, 7);
    setBorder(c, kBorder, 1);
    card_[i] = c;
    card_accent_[i] = makeRect(c, 6, 7, 4, 30, kBlue, 2);
    card_name_[i]   = makeLbl(c, 17, 2, 175, "", 14, kWhite);
    card_detail_[i] = makeLbl(c, 17, 20, 205, "", 12, kMuted);
    for (int k = 0; k < 4; ++k) {
      const int bh = 4 + k * 3;
      card_bars_[i][k] = makeRect(c, 216 + k * 5, 5 + 13 - bh, 3, bh, 0x475569, 1);
    }
    card_dbm_[i] = makeLbl(c, 238, 3, 65, "", 12, kWhite, LV_TEXT_ALIGN_RIGHT);
    card_age_[i] = makeLbl(c, 248, 20, 55, "", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
    card_prog_bg_[i] = makeRect(c, 9, 39, 294, 4, 0x6B4028, 2);
    card_prog_fg_[i] = makeRect(c, 9, 39, 0, 4, 0xFDE68A, 2);
    lv_obj_add_flag(card_prog_bg_[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(card_prog_fg_[i], LV_OBJ_FLAG_HIDDEN);
  }
  lbl_empty_ = makeLbl(root_, 16, 120, 288, "Listening for BLE & Wi-Fi devices...", 14, kMuted, LV_TEXT_ALIGN_CENTER);

  // Footer hint: "Hold card or press ● to track"
  const char* h1 = "Hold card or press";
  const char* h2 = "to track";
  const int wa = lv_txt_get_width(h1, std::strlen(h1), &dm_font_12, 0, LV_TEXT_FLAG_NONE);
  const int wb = lv_txt_get_width(h2, std::strlen(h2), &dm_font_12, 0, LV_TEXT_FLAG_NONE);
  const int hx = (kW - (wa + 4 + 7 + 4 + wb)) / 2;
  makeLbl(root_, hx, 222, wa + 2, h1, 12, kMuted);
  makeCircle(root_, hx + wa + 4, 226, 7, kMuted);
  makeLbl(root_, hx + wa + 4 + 7 + 4, 222, wb + 2, h2, 12, kMuted);
}

void DetectorScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void DetectorScreen::update(const DetectorUiState& s) {
  setLbl(lbl_hdr_, !s.has_gps ? "Needs GPS" : (s.scanning ? "Scanning BLE+WiFi" : "Detector paused"));
  char hb[20];
  std::snprintf(hb, sizeof(hb), "%d hit%s", s.total_hits, s.total_hits == 1 ? "" : "s");
  setLbl(lbl_hits_, hb);

  for (int i = 0; i < CatCount; ++i) {
    styleBtn(chip_btn_[i], s.cat_on[i], false);
  }
  lv_obj_scroll_to_x(chip_strip_, s.chip_scroll_x, LV_ANIM_OFF);

  static constexpr uint32_t kCatAcc[CatCount] = {0xFB923C, kBlue, kPurple, kGreen, 0xF472B6};
  if (s.n_cards == 0) lv_obj_clear_flag(lbl_empty_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(lbl_empty_, LV_OBJ_FLAG_HIDDEN);

  for (int i = 0; i < 3; ++i) {
    if (i >= s.n_cards) {
      lv_obj_add_flag(card_[i], LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_clear_flag(card_[i], LV_OBJ_FLAG_HIDDEN);
    const DetectorCardView& c = s.cards[i];
    const bool foc = (i == s.focused_card);
    const bool warn = c.following;
    lv_obj_set_style_bg_color(card_[i], hex(warn ? 0x3B261B : (foc ? 0x223449 : kTile)), 0);
    setBorder(card_[i], foc ? kBlue : (warn ? 0xF97316 : kBorder), (foc || warn) ? 2 : 1);
    lv_obj_set_style_bg_color(card_accent_[i], hex(warn ? 0xFB923C : kCatAcc[c.cat < CatCount ? c.cat : 0]), 0);
    setLbl(card_name_[i], c.name);
    lv_obj_set_style_text_color(card_name_[i], hex(warn ? 0xFED7AA : kWhite), 0);
    setLbl(card_detail_[i], c.detail);
    lv_obj_set_style_text_color(card_detail_[i], hex(warn ? 0xFDBA74 : kMuted), 0);

    const int lvl = c.rssi >= -55 ? 4 : (c.rssi >= -68 ? 3 : (c.rssi >= -80 ? 2 : 1));
    for (int k = 0; k < 4; ++k) {
      lv_obj_set_style_bg_color(card_bars_[i][k], hex(k < lvl ? (warn ? 0xFB923C : 0xCBD5E1) : 0x475569), 0);
    }
    char db[16]; std::snprintf(db, sizeof(db), "%d dBm", int(c.rssi));
    setLbl(card_dbm_[i], db);
    char ag[16]; fmtAge(c.age_s, ag, sizeof(ag));
    setLbl(card_age_[i], ag);
    lv_obj_set_style_text_color(card_age_[i], hex(warn ? 0xFDBA74 : kMuted), 0);

    if (i == s.held_card && s.hold_pct > 0) {
      lv_obj_clear_flag(card_prog_bg_[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(card_prog_fg_[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_width(card_prog_fg_[i], (294 * s.hold_pct) / 100);
    } else {
      lv_obj_add_flag(card_prog_bg_[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(card_prog_fg_[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
}

int DetectorScreen::hitTest(int x, int y, int chip_scroll_x) const {
  if (y < 26 && x >= 262) return 100;
  if (y < 26 && x >= 208) return 101;
  if (y >= 26 && y < 66) {
    const int rx = (x - 4) + chip_scroll_x;
    const int idx = rx / (kChipW + kChipGap);
    if (idx >= 0 && idx < CatCount) return 10 + idx;
    return -1;
  }
  for (int i = 0; i < 3; ++i) {
    const int cy = 68 + i * 50;
    if (y >= cy && y < cy + 46) return i;
  }
  return -1;
}

// ======================== DetectorDetailScreen ========================
void DetectorDetailScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  makeRect(root_, 0, 0, kW, 32, kBar);
  makeRect(root_, 0, 31, kW, 1, 0x28384A);
  lbl_title_ = makeLbl(root_, 10, 6, 300, "Device Details", 14, kWhite);
  lv_obj_t* box = makeRect(root_, 6, 38, 308, 150, kTile, 10);
  setBorder(box, kBorder, 1);
  lbl_body_ = makeLbl(box, 10, 8, 288, "", 12, 0xE2E8F0);
  lv_label_set_long_mode(lbl_body_, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(lbl_body_, 3, 0);

  btn_track_ = makeBtn(root_, 6,   194, 99, 42, "Track",     true,  true,  14);
  btn_mine_  = makeBtn(root_, 110, 194, 100, 42, "It's mine", false, false, 14);
  btn_back_  = makeBtn(root_, 215, 194, 99, 42, "Back",      false, false, 14);
}

void DetectorDetailScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void DetectorDetailScreen::update(const DetectorDetailState& s) {
  char hdr[64];
  std::snprintf(hdr, sizeof(hdr), "%s  (%s)", s.name, s.cat_str);
  setLbl(lbl_title_, hdr);
  char a1[16], a2[16], body[320];
  fmtAge(s.first_age_s, a1, sizeof(a1));
  fmtAge(s.last_age_s, a2, sizeof(a2));
  std::snprintf(body, sizeof(body),
                "Type: %s  |  Conf: %s\n"
                "MAC: %s\n"
                "Signal: %d dBm  (Peak %d dBm)\n"
                "First seen: %s ago  |  Last: %s ago\n"
                "Hits: %lu  |  Travel: %.0f m%s\n"
                "Match: %s",
                s.type_str, s.conf_str, s.mac_str, int(s.rssi), int(s.peak_rssi),
                a1, a2, (unsigned long)s.hit_count, s.travel_m,
                s.following ? " [FOLLOWING]" : "", s.reason);
  setLbl(lbl_body_, body);
  styleBtn(btn_track_, true,  s.focused_btn == 0);
  styleBtn(btn_mine_,  false, s.focused_btn == 1);
  styleBtn(btn_back_,  false, s.focused_btn == 2);
}

int DetectorDetailScreen::hitTest(int x, int y) const {
  if (y >= 190) {
    if (x < 108) return 0;
    if (x < 212) return 1;
    return 2;
  }
  return -1;
}

// ======================== TrackScreen ========================
void TrackScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  makeRect(root_, 0, 0, kW, 30, kBar);
  makeRect(root_, 0, 29, kW, 1, 0x28384A);
  lbl_name_ = makeLbl(root_, 8, 5, 92, "Device", 14, kWhite);
  lbl_type_ = makeLbl(root_, 102, 6, 134, "Tracker", 12, kMuted);

  beep_pill_ = makeRect(root_, 242, 4, 73, 22, 0x164E3B, 11);
  setBorder(beep_pill_, 0x2E7D5B, 1);
  makeLbl(beep_pill_, 6, 3, 40, "Beep", 12, 0xBBF7D0);
  makeRect(beep_pill_, 45, 5, 22, 12, kGreen, 6);
  beep_knob_ = makeCircle(beep_pill_, 56, 6, 10, 0x0F291E);

  lv_obj_t* lp = makeRect(root_, 5, 34, 164, 143, kTile, 9);
  setBorder(lp, kBorder, 1);
  lv_obj_t* rp = makeRect(root_, 174, 34, 141, 143, kTile, 9);
  setBorder(rp, kBorder, 1);

  lbl_trend_ = makeLbl(lp, 10, 4, 144, "Steady", 12, kGreen);
  lbl_dbm_   = makeLbl(lp, 8, 19, 148, "-- dBm", 20, kWhite);

  meter_buf_ = allocCanvas(kMeterW * kMeterH);
  meter_c_ = lv_canvas_create(lp);
  clearStyle(meter_c_);
  lv_obj_set_pos(meter_c_, 8, 50);
  if (meter_buf_) {
    lv_canvas_set_buffer(meter_c_, meter_buf_, kMeterW, kMeterH, LV_IMG_CF_TRUE_COLOR);
    cFill(meter_buf_, kMeterW, kMeterH, kTile);
  }
  makeLbl(lp, 8, 68, 65, "Colder", 12, kMuted);
  makeLbl(lp, 89, 68, 67, "Hotter", 12, kMuted, LV_TEXT_ALIGN_RIGHT);
  lbl_peak_ = makeLbl(lp, 8, 85, 148, "Peak -- dBm", 12, 0xE2E8F0);

  spark_buf_ = allocCanvas(kSparkW * kSparkH);
  spark_c_ = lv_canvas_create(lp);
  clearStyle(spark_c_);
  lv_obj_set_pos(spark_c_, 8, 106);
  if (spark_buf_) {
    lv_canvas_set_buffer(spark_c_, spark_buf_, kSparkW, kSparkH, LV_IMG_CF_TRUE_COLOR);
    cFill(spark_buf_, kSparkW, kSparkH, 0x111B28);
  }

  lbl_dir_ = makeLbl(rp, 2, 2, 137, "GPS direction", 12, kMuted, LV_TEXT_ALIGN_CENTER);
  dial_buf_ = allocCanvas(kDialW * kDialH);
  dial_c_ = lv_canvas_create(rp);
  clearStyle(dial_c_);
  lv_obj_set_pos(dial_c_, 19, 21);
  if (dial_buf_) {
    lv_canvas_set_buffer(dial_c_, dial_buf_, kDialW, kDialH, LV_IMG_CF_TRUE_COLOR);
    drawDial(dial_buf_, kDialW, kDialH, false, 0, true);
  }
  lbl_conf_ = makeLbl(rp, 2, 121, 137, "Walk to aim", 12, kAmber, LV_TEXT_ALIGN_CENTER);

  makeLbl(root_, 4, 178, 312, "Walk slowly - arrow improves as you move", 12, kMuted, LV_TEXT_ALIGN_CENTER);

  btn_[0] = makeBtn(root_, 4, 197, 68, 40, "Stop", false, false, 14);
  btn_[1] = makeBtn(root_, 76, 197, 88, 40, "Mark spot", false, true, 14);
  btn_[2] = makeBtn(root_, 168, 197, 76, 40, "Details", false, false, 14);
  btn_[3] = makeBtn(root_, 248, 197, 68, 40, "Back", false, false, 14);
}

void TrackScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void TrackScreen::update(const TrackUiState& s) {
  setLbl(lbl_name_, s.name);
  setLbl(lbl_type_, s.type_str);

  lv_obj_set_style_bg_color(beep_pill_, hex(s.beep_on ? 0x164E3B : 0x1E293B), 0);
  lv_obj_set_x(beep_knob_, s.beep_on ? 56 : 46);

  const TrackEstimate& e = s.est;
  if (e.trend == TrendCloser) {
    setLbl(lbl_trend_, "^ Getting closer");
    lv_obj_set_style_text_color(lbl_trend_, hex(0x86EFAC), 0);
  } else if (e.trend == TrendAway) {
    setLbl(lbl_trend_, "v Moving away");
    lv_obj_set_style_text_color(lbl_trend_, hex(0xFCA5A5), 0);
  } else {
    setLbl(lbl_trend_, "- Steady signal");
    lv_obj_set_style_text_color(lbl_trend_, hex(kMuted), 0);
  }

  char b[32];
  if (e.has_signal) {
    std::snprintf(b, sizeof(b), "%d dBm", int(std::lround(e.ema_rssi)));
    setLbl(lbl_dbm_, b);
    std::snprintf(b, sizeof(b), "Peak %d dBm", int(e.peak_rssi));
    setLbl(lbl_peak_, b);
  } else {
    setLbl(lbl_dbm_, "-- dBm");
    setLbl(lbl_peak_, "Peak -- dBm");
  }

  if (meter_buf_) {
    cFill(meter_buf_, kMeterW, kMeterH, kTile);
    int cur_x = int(std::lround((e.ema_rssi + 100.0f) / 65.0f * (kMeterW - 1)));
    if (cur_x < 0) cur_x = 0;
    if (cur_x >= kMeterW) cur_x = kMeterW - 1;
    int pk_x = int(std::lround((e.peak_rssi + 100.0f) / 65.0f * (kMeterW - 1)));
    if (pk_x < 0) pk_x = 0;
    if (pk_x >= kMeterW - 2) pk_x = kMeterW - 2;
    for (int x = 0; x < kMeterW; ++x) {
      const double t = double(x) / (kMeterW - 1);
      const uint32_t col = t < 0.5 ? mixHex(kBlue, kGreen, t * 2.0) : mixHex(kGreen, 0xF97316, (t - 0.5) * 2.0);
      for (int y = 3; y < 15; ++y)
        cPx(meter_buf_, kMeterW, kMeterH, x, y, (e.has_signal && x <= cur_x) ? col : 0x334155);
    }
    if (e.has_signal) {
      for (int y = 0; y < kMeterH; ++y) {
        cPx(meter_buf_, kMeterW, kMeterH, pk_x, y, kWhite);
        cPx(meter_buf_, kMeterW, kMeterH, pk_x + 1, y, kWhite);
      }
    }
    lv_obj_invalidate(meter_c_);
  }

  if (spark_buf_) {
    cFill(spark_buf_, kSparkW, kSparkH, 0x111B28);
    if (s.spark_n >= 2) {
      for (int i = 1; i < s.spark_n; ++i) {
        const double x1 = (i - 1) * double(kSparkW - 1) / (s.spark_n - 1);
        const double x2 = i * double(kSparkW - 1) / (s.spark_n - 1);
        auto sy = [&](int8_t v) {
          double y = 2.0 + (-35.0 - v) / 60.0 * (kSparkH - 5.0);
          if (y < 1) y = 1;
          if (y > kSparkH - 2) y = kSparkH - 2;
          return y;
        };
        cSeg(spark_buf_, kSparkW, kSparkH, x1, sy(s.spark[i - 1]), x2, sy(s.spark[i]), kBlue, 1);
      }
    }
    lv_obj_invalidate(spark_c_);
  }

  const bool have_dir = (e.dir_conf != TrackConfNone);
  if (have_dir) {
    const float a = e.rel_angle_deg;
    const char* dir_txt = (a > -25 && a < 25) ? "GPS: ahead"
                        : (a >= 25 && a < 70) ? "GPS: ahead-right"
                        : (a >= 70 && a < 115) ? "GPS: right"
                        : (a <= -25 && a > -70) ? "GPS: ahead-left"
                        : (a <= -70 && a > -115) ? "GPS: left"
                        : "GPS: behind";
    setLbl(lbl_dir_, dir_txt);
  } else {
    setLbl(lbl_dir_, "GPS direction");
  }
  if (dial_buf_) {
    drawDial(dial_buf_, kDialW, kDialH, have_dir, e.rel_angle_deg, !have_dir);
    lv_obj_invalidate(dial_c_);
  }
  if (e.dir_conf == TrackConfHigh) {
    setLbl(lbl_conf_, "High confidence");
    lv_obj_set_style_text_color(lbl_conf_, hex(kGreen), 0);
  } else if (e.dir_conf == TrackConfMed) {
    setLbl(lbl_conf_, "Med - keep walking");
    lv_obj_set_style_text_color(lbl_conf_, hex(kBlue), 0);
  } else if (e.dir_conf == TrackConfLow) {
    setLbl(lbl_conf_, "Low - keep walking");
    lv_obj_set_style_text_color(lbl_conf_, hex(kAmber), 0);
  } else {
    setLbl(lbl_conf_, "Walk 10m+ for arrow");
    lv_obj_set_style_text_color(lbl_conf_, hex(kMuted), 0);
  }

  for (int i = 0; i < 4; ++i) styleBtn(btn_[i], false, i == s.focused_btn);
}

int TrackScreen::hitTest(int x, int y) const {
  if (y < 32 && x >= 234) return 50;
  if (y >= 194) {
    if (x < 74) return 0;
    if (x < 166) return 1;
    if (x < 246) return 2;
    return 3;
  }
  return -1;
}


// =============================================================================
// US Maps by State Picker
// =============================================================================
void UsStatePickerScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  makeLbl(root_, 10, 6, 200, "US Maps by State", 14, kWhite);
  lbl_page_ = makeLbl(root_, 226, 8, 84, "1 / 1", 12, 0x94A3B8, LV_TEXT_ALIGN_RIGHT);
  lbl_status_ = makeLbl(root_, 10, 96, 300, "", 12, kAmber, LV_TEXT_ALIGN_CENTER);

  for (int i = 0; i < 4; ++i) {
    row_[i] = makeRect(root_, 8, 32 + i * 41, 304, 37, 0x111B2E, 8);
    setBorder(row_[i], 0x1E293B, 1);
    row_name_[i] = makeLbl(row_[i], 10, 9, 195, "", 14, kWhite);
    lv_label_set_long_mode(row_name_[i], LV_LABEL_LONG_CLIP);
    row_meta_[i] = makeLbl(row_[i], 204, 10, 90, "", 12, kBlue, LV_TEXT_ALIGN_RIGHT);
  }

  btn_[0] = makeBtn(root_, 8, 200, 96, 34, "Prev", false, false, 14);
  btn_[1] = makeBtn(root_, 112, 200, 96, 34, "Next", false, false, 14);
  btn_[2] = makeBtn(root_, 216, 200, 96, 34, "Back", false, false, 14);
}

void UsStatePickerScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void UsStatePickerScreen::update(const UsStatePickerState& s) {
  char pg[20];
  std::snprintf(pg, sizeof(pg), "%d / %d", s.page + 1, s.total_pages > 0 ? s.total_pages : 1);
  setLbl(lbl_page_, pg);

  const bool empty = s.loading || s.row_count == 0;
  if (empty) {
    setLbl(lbl_status_, s.loading ? "Loading US state catalog..." : (s.status[0] ? s.status : "No states loaded"));
    lv_obj_clear_flag(lbl_status_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(lbl_status_, LV_OBJ_FLAG_HIDDEN);
  }

  for (int i = 0; i < 4; ++i) {
    if (i < s.row_count && !s.loading) {
      lv_obj_clear_flag(row_[i], LV_OBJ_FLAG_HIDDEN);
      setLbl(row_name_[i], s.rows[i].name);
      setLbl(row_meta_[i], s.rows[i].meta);
      const bool f = (s.focused == i);
      setBorder(row_[i], f ? kBlue : 0x1E293B, f ? 2 : 1);
    } else {
      lv_obj_add_flag(row_[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
  for (int b = 0; b < 3; ++b) {
    styleBtn(btn_[b], false, s.focused == 4 + b);
  }
}

int UsStatePickerScreen::hitTest(int x, int y) const {
  if (y >= 32 && y < 196 && x >= 6 && x < 314) {
    int idx = (y - 32) / 41;
    if (idx >= 0 && idx < 4) return idx;
  }
  if (y >= 198 && y <= 238) {
    if (x < 108) return 4;
    if (x < 212) return 5;
    return 6;
  }
  return -1;
}

// =============================================================================
// US State Packs Detail & Downloader
// =============================================================================
void UsStatePacksScreen::build(lv_obj_t* parent) {
  root_ = makeRoot(parent);
  lbl_title_ = makeLbl(root_, 10, 5, 185, "State", 14, kWhite);
  lv_label_set_long_mode(lbl_title_, LV_LABEL_LONG_CLIP);
  lbl_sd_ = makeLbl(root_, 195, 7, 115, "SD: --", 12, kGreen, LV_TEXT_ALIGN_RIGHT);
  lbl_summary_ = makeLbl(root_, 10, 26, 300, "", 12, 0x94A3B8);
  lv_label_set_long_mode(lbl_summary_, LV_LABEL_LONG_CLIP);

  bar_dl_ = makeRect(root_, 10, 44, 300, 6, 0x1E293B, 3);
  bar_fill_ = makeRect(bar_dl_, 0, 0, 1, 6, kGreen, 3);
  lv_obj_add_flag(bar_dl_, LV_OBJ_FLAG_HIDDEN);

  for (int i = 0; i < 3; ++i) {
    row_[i] = makeRect(root_, 8, 54 + i * 47, 304, 43, 0x111B2E, 8);
    setBorder(row_[i], 0x1E293B, 1);
    row_title_[i] = makeLbl(row_[i], 8, 5, 286, "", 12, kWhite);
    lv_label_set_long_mode(row_title_[i], LV_LABEL_LONG_CLIP);
    row_sub_[i] = makeLbl(row_[i], 8, 22, 165, "", 12, 0x94A3B8);
    row_badge_[i] = makeLbl(row_[i], 184, 22, 110, "", 12, kGreen, LV_TEXT_ALIGN_RIGHT);
  }

  btn_[0] = makeBtn(root_, 8, 198, 134, 36, "Download All", true, false, 14, &btn_lbl_[0]);
  btn_[1] = makeBtn(root_, 148, 198, 82, 36, "1 / 1", false, false, 14, &btn_lbl_[1]);
  btn_[2] = makeBtn(root_, 236, 198, 76, 36, "Back", false, false, 14, &btn_lbl_[2]);
}

void UsStatePacksScreen::setVisible(bool v) {
  if (!root_) return;
  if (v) lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void UsStatePacksScreen::update(const UsStatePacksState& s) {
  setLbl(lbl_title_, s.state_name[0] ? s.state_name : "State Packs");
  setLbl(lbl_sd_, s.sd_label);
  lv_obj_set_style_text_color(lbl_sd_, hex(s.low_space ? kAmber : kGreen), 0);

  setLbl(lbl_summary_, s.loading ? "Loading state packs..." : s.summary);
  lv_obj_set_style_text_color(lbl_summary_, hex(s.low_space && !s.downloading ? kAmber : 0xCBD5E1), 0);

  if (s.downloading) {
    int fw = (300 * int(s.dl_pct)) / 100;
    if (fw < 2) fw = 2;
    lv_obj_set_width(bar_fill_, fw);
    lv_obj_clear_flag(bar_dl_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(bar_dl_, LV_OBJ_FLAG_HIDDEN);
  }

  for (int i = 0; i < 3; ++i) {
    if (i < s.row_count && !s.loading) {
      lv_obj_clear_flag(row_[i], LV_OBJ_FLAG_HIDDEN);
      setLbl(row_title_[i], s.rows[i].title);
      setLbl(row_sub_[i], s.rows[i].sub);
      setLbl(row_badge_[i], s.rows[i].badge);
      lv_obj_set_style_text_color(row_badge_[i], hex(s.rows[i].badge_hex), 0);
      const bool f = (s.focused == i);
      setBorder(row_[i], s.rows[i].active ? kGreen : (f ? kBlue : 0x1E293B), (f || s.rows[i].active) ? 2 : 1);
    } else {
      lv_obj_add_flag(row_[i], LV_OBJ_FLAG_HIDDEN);
    }
  }

  setLbl(btn_lbl_[0], s.downloading ? "Cancel" : "Download All");
  lv_obj_set_style_bg_color(btn_[0], hex(s.downloading ? 0x991B1B : 0x15803D), 0);
  setBorder(btn_[0], s.focused == 3 ? kBlue : (s.downloading ? kRed : kGreen), s.focused == 3 ? 3 : 1);

  char pg[16];
  std::snprintf(pg, sizeof(pg), "%d / %d", s.page + 1, s.total_pages > 0 ? s.total_pages : 1);
  setLbl(btn_lbl_[1], pg);
  styleBtn(btn_[1], false, s.focused == 4);
  styleBtn(btn_[2], false, s.focused == 5);
}

int UsStatePacksScreen::hitTest(int x, int y) const {
  if (y >= 54 && y < 195 && x >= 6 && x < 314) {
    int idx = (y - 54) / 47;
    if (idx >= 0 && idx < 3) return idx;
  }
  if (y >= 196 && y <= 238) {
    if (x < 145) return 3;
    if (x < 233) return 4;
    return 5;
  }
  return -1;
}

}  // namespace dm
