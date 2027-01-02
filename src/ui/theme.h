// SPDX-License-Identifier: MIT
// T.A.S.K. Deck - theme system. UI code keeps using the "Classic" palette values; every color
// passes through theme::map() which translates Classic colors to the active theme.
// Palette of the default "T.A.S.K." theme: TASK console theme.py (BG #0f1316, SURFACE #182027,
// SURFACE_2 #212b33, BORDER #3a4752, TEXT #e8edf1, MUTED #a9b4bd, ACCENT #e3a33b, FOCUS #ffd479,
// DANGER #ff8a80, OK #8fd694).
#pragma once
#include <cstdint>

namespace dm {
namespace theme {

enum Id : uint8_t { Task = 0, Neon, NightOps, Oled, Classic, Count };

// settings.ini value ("task", "neon", "night", "oled", "classic"). Unknown = Task.
Id fromKey(const char* key);
const char* key(Id id);
const char* name(Id id);
// Swatch colors (RGB888) for the theme picker: background, accent, focus.
void swatch(Id id, uint32_t& bg, uint32_t& accent, uint32_t& focus);

Id current();
// Switch theme. Returns true if it changed. Call recolorTree() on the LVGL screen afterwards.
bool set(Id id);

// Classic RGB888 -> active theme RGB888 (unchanged for colors that are not UI palette colors).
uint32_t map(uint32_t classic_rgb);
// Classic RGB565 -> active theme RGB565.
uint16_t map565(uint16_t classic565);

// Night Ops lowers the backlight: returns the brightness level to use (1..16).
uint8_t brightnessFor(uint8_t level);

// Re-map the colors of every object under root (and root itself) from theme 'from' to the
// current theme. Image pixels (maps, logo) are not touched.
void recolorTree(void* lv_obj_root, Id from);

}  // namespace theme
}  // namespace dm
