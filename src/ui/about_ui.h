// SPDX-License-Identifier: MIT
// T.A.S.K. Deck – "About T.A.S.K. Deck" (Settings > System): version, credits, licenses and a
// QR code to the GitHub project. Text on the left; QR code drawn by LVGL on the right.
#pragma once
#include <cstdint>
#include <cstdio>

#include "ui/panel.h"
#include "ui/status_display.h"
#include "version.h"

namespace dm {

class AboutUi : public Panel {
 public:
  void setIds(const char* mc_id, const char* mt_id) {
    snprintf(mc_id_, sizeof(mc_id_), "%s", mc_id ? mc_id : "");
    snprintf(mt_id_, sizeof(mt_id_), "%s", mt_id ? mt_id : "");
  }
  const char* title() const override { return "About T.A.S.K. Deck"; }
  const char* qrText() const override { return DM_PROJECT_URL; }
  void view(PanelView& v, int) override {
    v.clear();
    snprintf(v.status, sizeof(v.status), "T.A.S.K. Deck %s", DM_FW_VERSION);
    snprintf(v.status2, sizeof(v.status2), "MeshCore v1.18.0 + Meshtastic 2.x");
    snprintf(v.status3, sizeof(v.status3), "LilyGo T-Deck Plus");
    v.info("Build", "%.16s  (%s)", DM_GIT_REV, __DATE__);
    v.info("License", "%s, open source", DM_LICENSE);
    v.info("Maps", "OSM & Natural Earth");
    v.add(PanelRow::Info, color::Green, "Based on DualMesh by GeekGarage (MIT)");
    if (mc_id_[0]) v.info("MeshCore", "%.20s", mc_id_);
    if (mt_id_[0]) v.info("Meshtastic", "%.12s", mt_id_);
    snprintf(v.note, sizeof(v.note), "%s", DM_PROJECT_URL_SHORT);
    v.note_fg = color::LightBlue;
    snprintf(v.hint, sizeof(v.hint), "Independent fork; not endorsed by DualMesh");
  }
  void key(char c) override {
    if (c == 0x08 || c == 0x7F || c == 0x1B || c == '\r' || c == '\n') requestClose();
  }
  void stepY(int) override {}
  void click() override { requestClose(); }

 private:
  char mc_id_[32] = "";
  char mt_id_[16] = "";
};

}  // namespace dm
