// SPDX-License-Identifier: MIT
#include "ui/lv/lv_port.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include "storage/sd_log.h"
#include "ui/status_display.h"
#include "ui/font8x16.h"
#include <cstring>
#include <cstdio>

namespace dm {
namespace lvport {

static constexpr int kW = 320, kH = 240, kBufRows = 40;
static StatusDisplay* g_d = nullptr;
static bool g_ready = false;
static lv_disp_draw_buf_t g_buf;
static lv_disp_drv_t g_drv;

static void flush(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
  const size_t n = size_t(a->x2 - a->x1 + 1) * size_t(a->y2 - a->y1 + 1) * sizeof(lv_color_t);
  if (g_d) g_d->pushRect(a->x1, a->y1, a->x2, a->y2, reinterpret_cast<const uint8_t*>(px), n);
  lv_disp_flush_ready(drv);
}

bool begin(StatusDisplay* d) {
  if (g_ready) return true;
  g_d = d;
  const uint32_t t0 = millis();
  lv_init();
  void* buf = heap_caps_malloc(kW * kBufRows * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) {
    DLOG.println("[LVGL] no PSRAM for the draw buffer");
    return false;
  }
  lv_disp_draw_buf_init(&g_buf, buf, nullptr, kW * kBufRows);
  lv_disp_drv_init(&g_drv);
  g_drv.hor_res = kW;
  g_drv.ver_res = kH;
  g_drv.flush_cb = flush;
  g_drv.draw_buf = &g_buf;
  lv_disp_t* disp = lv_disp_drv_register(&g_drv);
  lv_theme_t* th = lv_theme_default_init(disp, lv_color_hex(0x00FFFF), lv_color_hex(0x5DB3FF), true,
                                         &dm_font_14);
  lv_disp_set_theme(disp, th);
  g_ready = true;
  DLOG.printf("[LVGL] started (v%d.%d.%d) in %lu ms, internal RAM %u KB free\n", LVGL_VERSION_MAJOR,
              LVGL_VERSION_MINOR, LVGL_VERSION_PATCH, (unsigned long)(millis() - t0),
              unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
  return true;
}

bool ready() { return g_ready; }

static bool g_refresh_paused = false;
void setRefreshPaused(bool on) { g_refresh_paused = on; }
bool refreshPaused() { return g_refresh_paused; }

void handle() {
  if (g_ready && !g_refresh_paused) lv_timer_handler();
}

static lv_obj_t* g_test_overlay = nullptr;
static char g_test_head[48] = "";
static char g_test_detail[96] = "";
static int g_test_kind = 0;

static void drawTestText(lv_draw_ctx_t* ctx, const lv_area_t* base, const char* text, int y, int scale, uint32_t col) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = lv_color_hex(col);
  d.bg_opa = LV_OPA_COVER;
  const int len = int(std::strlen(text));
  while (scale > 1 && len * 8 * scale > kW - 8) --scale;
  const int x0 = base->x1 + (kW - len * 8 * scale) / 2;
  for (int i = 0; i < len; ++i) {
    const unsigned char c = (unsigned char)text[i];
    if (c <= 32 || c >= 127) continue;
    const uint8_t* g = font::kGlyphs[c - 32];
    for (int row = 0; row < 16; ++row) {
      int bit = 0;
      while (bit < 8) {
        if (!(g[row] & (0x80 >> bit))) { ++bit; continue; }
        const int start = bit;
        while (bit < 8 && (g[row] & (0x80 >> bit))) ++bit;
        lv_area_t a;
        a.x1 = x0 + (i * 8 + start) * scale;
        a.x2 = x0 + (i * 8 + bit) * scale - 1;
        a.y1 = base->y1 + y + row * scale;
        a.y2 = a.y1 + scale - 1;
        lv_area_t clipped;
        if (_lv_area_intersect(&clipped, &a, ctx->clip_area)) lv_draw_rect(ctx, &d, &a);
      }
    }
  }
}

static void testOverlayEvent(lv_event_t* e) {
  const lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_CLICKED) {
    hideWifiTest();
  } else if (code == LV_EVENT_DRAW_MAIN_END) {
    lv_draw_ctx_t* ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target(e), &a);
    const uint32_t col = g_test_kind == 1 ? 0x40FF60 : g_test_kind == 2 ? 0xFF5050 : 0xFFE040;
    drawTestText(ctx, &a, "Wi-Fi minimal test", 20, 1, 0xFFFFFF);
    drawTestText(ctx, &a, g_test_head, 70, 3, col);
    char detail[96];
    std::snprintf(detail, sizeof(detail), "%s", g_test_detail);
    char* nl = std::strchr(detail, '\n');
    if (nl) {
      *nl = 0;
      drawTestText(ctx, &a, nl + 1, 158, 1, 0xFFFFFF);
    }
    drawTestText(ctx, &a, detail, 124, g_test_kind == 1 ? 2 : 1, 0xFFFFFF);
    if (g_test_kind != 0)
      drawTestText(ctx, &a, "Press any key or tap to close", 212, 1, 0xB0B0B0);
  }
}

void hideWifiTest() {
  if (g_test_overlay) {
    lv_obj_del_async(g_test_overlay);
    g_test_overlay = nullptr;
  }
}

bool wifiTestVisible() { return g_test_overlay != nullptr; }

void showWifiTest(const char* headline, const char* detail, int kind) {
  if (!g_ready) return;
  std::snprintf(g_test_head, sizeof(g_test_head), "%s", headline ? headline : "");
  std::snprintf(g_test_detail, sizeof(g_test_detail), "%s", detail ? detail : "");
  g_test_kind = kind;
  if (!g_test_overlay) {
    g_test_overlay = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(g_test_overlay);
    lv_obj_set_size(g_test_overlay, kW, kH);
    lv_obj_set_pos(g_test_overlay, 0, 0);
    lv_obj_set_style_bg_color(g_test_overlay, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(g_test_overlay, LV_OPA_COVER, 0);
    lv_obj_clear_flag(g_test_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(g_test_overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_test_overlay, testOverlayEvent, LV_EVENT_ALL, nullptr);
  }
  lv_obj_invalidate(g_test_overlay);
  if (!g_refresh_paused) lv_refr_now(nullptr);
}

void invalidate() {
  if (g_ready) lv_obj_invalidate(lv_scr_act());
}

}  // namespace lvport
}  // namespace dm
