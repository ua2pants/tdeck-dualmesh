// SPDX-License-Identifier: MIT
// DualMesh – LVGL connected to the screen (phase 4). LVGL draws into a buffer in PSRAM (320 x 40
// pixels at a time), and StatusDisplay::pushRect sends it in small chunks over the shared
// SPI bus. Started only when it is used (saves RAM otherwise).
#pragma once

namespace dm {
class StatusDisplay;

namespace lvport {
bool begin(StatusDisplay* d);  // can be called several times; true = ready
bool ready();
void handle();
void setRefreshPaused(bool on);
bool refreshPaused();      // lv_timer_handler(): call often while LVGL owns the screen
void showWifiTest(const char* headline, const char* detail, int kind);  // kind: 0 wait, 1 connected, 2 failed
void hideWifiTest();
bool wifiTestVisible();
void invalidate();  // redraw the whole screen
}  // namespace lvport
}  // namespace dm
