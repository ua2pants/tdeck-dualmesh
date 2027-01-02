#include "src/extra/libs/qrcode/lv_qrcode.h"
#include "src/widgets/lv_canvas.h"
// SPDX-License-Identifier: MIT
#include "ui/theme.h"

#include <cstring>

#include "lvgl.h"

namespace dm {
namespace theme {

enum Role : uint8_t {
  R_BG, R_SURFACE, R_SURFACE2, R_SEL, R_BORDER, R_TEXT, R_MUTED, R_ACCENT, R_FOCUS,
  R_DANGER, R_OK, R_MT, R_MC, R_WARN, R_PURPLE, R_PINK, R_ORANGE, R_DARKTEXT,
  R_MTBG, R_MCBG, R_DANGERBG, R_WARNBG, R_COUNT
};

struct Entry { uint32_t classic; uint8_t role; };

// Classic palette values used by the UI (RGB888), grouped by role.
static const Entry kMap[] = {
  // backgrounds
  {0x000000, R_BG}, {0x0D131C, R_BG}, {0x0B1220, R_BG}, {0x0F172A, R_BG},
  // surfaces
  {0x182330, R_SURFACE}, {0x111B28, R_SURFACE}, {0x111B2E, R_SURFACE}, {0x121A24, R_SURFACE},
  {0x151F2B, R_SURFACE}, {0x1B2836, R_SURFACE}, {0x212428, R_SURFACE},
  // surface 2 / bars
  {0x1E293B, R_SURFACE2}, {0x162634, R_SURFACE2}, {0x27384B, R_SURFACE2},
  // selected fill
  {0x223449, R_SEL},
  {0x28384A, R_BORDER},
  // borders
  {0x2B3B4E, R_BORDER}, {0x334155, R_BORDER}, {0x475569, R_BORDER},
  // text
  {0xFFFFFF, R_TEXT}, {0xF8FAFC, R_TEXT}, {0xF1F5F9, R_TEXT}, {0xE2E8F0, R_TEXT}, {0xE0F2FE, R_TEXT}, {0xC4D4E8, R_TEXT},
  // muted
  {0x94A3B8, R_MUTED}, {0xA6B4C5, R_MUTED}, {0xCBD5E1, R_MUTED}, {0x64748B, R_MUTED}, {0x8292A6, R_MUTED}, {0x848284, R_MUTED},
  // focus / accent blues of the classic look
  {0x38BDF8, R_FOCUS}, {0x7DD3FC, R_FOCUS}, {0x00FFFF, R_FOCUS},
  {0x60A5FA, R_ACCENT}, {0x93C5FD, R_ACCENT},
  // ok / meshtastic greens
  {0x22C55E, R_MT}, {0x4ADE80, R_MT}, {0x34D399, R_MT}, {0x00FF00, R_MT}, {0xA8FC28, R_OK},
  {0x86EFAC, R_OK}, {0xA7F3D0, R_OK}, {0xBBF7D0, R_OK},
  // meshcore blues
  {0x0284C7, R_MC}, {0x0369A1, R_MC}, {0x5DB3FC, R_MC},
  // network tag backgrounds
  {0x14532D, R_MTBG}, {0x064E3B, R_MTBG}, {0x0F291E, R_MTBG}, {0x164E3B, R_MTBG}, {0x16533D, R_MTBG},
  {0x113B2C, R_MTBG}, {0x11362A, R_MTBG}, {0x2E7D5B, R_MTBG}, {0x15803D, R_MTBG},
  {0x0C4A6E, R_MCBG}, {0x164E75, R_MCBG}, {0x164E78, R_MCBG}, {0x1E3A5F, R_MCBG}, {0x102746, R_MCBG},
  {0x1B536E, R_MCBG}, {0x155E75, R_MCBG}, {0x146B91, R_MCBG}, {0x2185B5, R_MCBG},
  // amber / warning
  {0xFBBF24, R_WARN}, {0xFACC15, R_WARN}, {0xF59E0B, R_WARN}, {0xFFFF00, R_WARN}, {0xFFD500, R_WARN},
  {0xFDE047, R_WARN}, {0xFDE68A, R_WARN}, {0xFCD77A, R_WARN}, {0xFFB000, R_WARN},
  {0x2B2110, R_WARNBG}, {0x2B2416, R_WARNBG}, {0x3B261B, R_WARNBG}, {0x6B4028, R_WARNBG},
  // danger
  {0xEF4444, R_DANGER}, {0xDC2626, R_DANGER}, {0xFF0000, R_DANGER}, {0xD00000, R_DANGER}, {0xE00000, R_DANGER},
  {0xF87171, R_DANGER}, {0xFCA5A5, R_DANGER}, {0xFF6460, R_DANGER},
  {0x991B1B, R_DANGERBG}, {0x7F1D1D, R_DANGERBG}, {0x5C1515, R_DANGERBG}, {0x4A1515, R_DANGERBG},
  // decorative accents
  {0xA78BFA, R_PURPLE}, {0xC4B5FD, R_PURPLE}, {0xE9D5FF, R_PURPLE}, {0x7C3AED, R_PURPLE}, {0x6D3FA0, R_PURPLE},
  {0xA020F0, R_PURPLE}, {0x8020C0, R_PURPLE}, {0x6578B8, R_PURPLE},
  {0xF472B6, R_PINK}, {0xF9A8D4, R_PINK}, {0xFBCFE8, R_PINK}, {0xC2418C, R_PINK}, {0x9D4C78, R_PINK}, {0xFF80C0, R_PINK},
  {0xFB923C, R_ORANGE}, {0xF97316, R_ORANGE}, {0xFDBA74, R_ORANGE}, {0xFED7AA, R_ORANGE}, {0xFFA500, R_ORANGE},
  {0xFFB680, R_ORANGE}, {0xFFA0A0, R_DANGER},
};

// Role colors per theme (RGB888).
static const uint32_t kRole[Count][R_COUNT] = {
  // Task
  {0x0F1316, 0x182027, 0x212B33, 0x2C3943, 0x3A4752, 0xE8EDF1, 0xA9B4BD, 0xE3A33B, 0xFFD479,
   0xFF8A80, 0x8FD694, 0x8FD694, 0x8FC1E3, 0xE3A33B, 0xCDB4F0, 0xF0A8CC, 0xF2B27A, 0x0F1316,
   0x1E3328, 0x1B2E3C, 0x3A2222, 0x33291A},
  // Neon
  {0x05070C, 0x0C121C, 0x121C2A, 0x16283C, 0x1E3A55, 0xEAF6FF, 0x9EC4E0, 0x2EA8FF, 0x7CC8FF,
   0xFF8A80, 0x8FD694, 0x6FE3A8, 0x2EA8FF, 0xFFD479, 0xC4B5FD, 0xF9A8D4, 0xFDBA74, 0x05070C,
   0x0E2A22, 0x0B2440, 0x3A1620, 0x2E2612},
  // Night Ops (red on black)
  {0x000000, 0x140000, 0x220000, 0x330000, 0x6E1A1A, 0xFF7070, 0xFF4848, 0xFF5555, 0xFF5555,
   0xFF5555, 0xFF5555, 0xFF6060, 0xE84848, 0xFF5555, 0xFF5555, 0xFF5555, 0xFF5555, 0x000000,
   0x2A0000, 0x1E0000, 0x3A0000, 0x2A0000},
  // OLED Black
  {0x000000, 0x0A0A0A, 0x161616, 0x242424, 0x4A4A4A, 0xD6D6D6, 0xA6A6A6, 0xE0E0E0, 0xFFFFFF,
   0xFF9A90, 0xB8D8B8, 0xA8D8A8, 0xA8C8E8, 0xE0D0A0, 0xC8C0E0, 0xE0C0D0, 0xE0C8B0, 0x000000,
   0x142014, 0x101820, 0x2A1414, 0x24200E},
  // Classic: filled at runtime with identity (unused)
  {0},
};

static Id g_cur = Task;

static uint16_t to565(uint32_t c) {
  return uint16_t(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}
static uint32_t from565(uint16_t v) {
  const uint32_t r = uint32_t((v >> 11) & 0x1F) * 255 / 31;
  const uint32_t g = uint32_t((v >> 5) & 0x3F) * 255 / 63;
  const uint32_t b = uint32_t(v & 0x1F) * 255 / 31;
  return (r << 16) | (g << 8) | b;
}

static int roleOf(uint32_t classic) {
  for (const Entry& e : kMap)
    if (e.classic == classic) return e.role;
  return -1;
}

static uint32_t roleColor(Id id, int role, uint32_t classic) {
  if (id == Classic || role < 0) return classic;
  return kRole[id][role];
}

uint32_t map(uint32_t c) {
  if (g_cur == Classic) return c;
  return roleColor(g_cur, roleOf(c & 0xFFFFFF), c);
}

uint16_t map565(uint16_t v) {
  if (g_cur == Classic) return v;
  const uint32_t c = from565(v);
  const int role = roleOf(c);
  if (role < 0) return v;
  return to565(kRole[g_cur][role]);
}

Id fromKey(const char* k) {
  if (!k) return Task;
  if (!std::strcmp(k, "neon")) return Neon;
  if (!std::strcmp(k, "night")) return NightOps;
  if (!std::strcmp(k, "oled")) return Oled;
  if (!std::strcmp(k, "classic")) return Classic;
  return Task;
}
const char* key(Id id) {
  switch (id) {
    case Neon: return "neon";
    case NightOps: return "night";
    case Oled: return "oled";
    case Classic: return "classic";
    default: return "task";
  }
}
const char* name(Id id) {
  switch (id) {
    case Neon: return "Neon";
    case NightOps: return "Night Ops";
    case Oled: return "OLED Black";
    case Classic: return "Classic";
    default: return "T.A.S.K.";
  }
}
void swatch(Id id, uint32_t& bg, uint32_t& accent, uint32_t& focus) {
  if (id == Classic) {
    bg = 0x0D131C; accent = 0x22C55E; focus = 0x38BDF8;
    return;
  }
  bg = kRole[id][R_BG];
  accent = kRole[id][R_ACCENT];
  focus = kRole[id][R_FOCUS];
}

Id current() { return g_cur; }
bool set(Id id) {
  if (id >= Count) id = Task;
  if (id == g_cur) return false;
  g_cur = id;
  return true;
}

uint8_t brightnessFor(uint8_t level) {
  if (g_cur == NightOps && level > 5) return 5;
  return level;
}

// Find the role of a displayed color under theme 'from'. Displayed colors are quantized to RGB565.
static int roleOfShown(Id from, uint16_t shown565) {
  if (from == Classic) {
    // compare quantized classic values
    for (const Entry& e : kMap)
      if (to565(e.classic) == shown565) return e.role;
    return -1;
  }
  for (int r = 0; r < R_COUNT; ++r)
    if (to565(kRole[from][r]) == shown565) return r;
  return -1;
}

static const lv_style_prop_t kProps[] = {
  LV_STYLE_BG_COLOR, LV_STYLE_BG_GRAD_COLOR, LV_STYLE_BORDER_COLOR, LV_STYLE_TEXT_COLOR,
  LV_STYLE_LINE_COLOR, LV_STYLE_OUTLINE_COLOR, LV_STYLE_SHADOW_COLOR, LV_STYLE_ARC_COLOR,
  LV_STYLE_IMG_RECOLOR,
};

static void recolorObj(lv_obj_t* o, Id from) {
  if (lv_obj_check_type(o, &lv_img_class) || lv_obj_check_type(o, &lv_canvas_class) ||
      lv_obj_check_type(o, &lv_qrcode_class)) return;  // map tiles, canvases, QR codes keep their pixels
  const uint32_t n = o->style_cnt;
  for (uint32_t i = 0; i < n; ++i) {
    lv_style_t* st = o->styles[i].style;
    if (!st || o->styles[i].is_trans) continue;
    for (lv_style_prop_t p : kProps) {
      lv_style_value_t v;
      if (lv_style_get_prop(st, p, &v) != LV_STYLE_RES_FOUND) continue;
      const lv_color_t c = v.color;
      const uint16_t s565 = lv_color_to16(c);
      const int role = roleOfShown(from, s565);
      if (role < 0) continue;
      uint32_t rgb;
      if (g_cur == Classic) {
        // restore a classic value of this role
        rgb = 0;
        bool found = false;
        for (const Entry& e : kMap)
          if (e.role == role) { rgb = e.classic; found = true; break; }
        if (!found) continue;
      } else {
        rgb = kRole[g_cur][role];
      }
      v.color = lv_color_hex(rgb);
      lv_style_set_prop(st, p, v);
    }
  }
  lv_obj_refresh_style(o, LV_PART_ANY, LV_STYLE_PROP_ANY);
  const uint32_t kids = lv_obj_get_child_cnt(o);
  for (uint32_t k = 0; k < kids; ++k) recolorObj(lv_obj_get_child(o, k), from);
}

void recolorTree(void* root, Id from) {
  if (!root || from == g_cur) return;
  recolorObj(static_cast<lv_obj_t*>(root), from);
  lv_obj_invalidate(static_cast<lv_obj_t*>(root));
}

}  // namespace theme
}  // namespace dm
