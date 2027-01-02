// SPDX-License-Identifier: MIT
#include "net/detector_mgr.h"

#include <Arduino.h>
#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include <sys/stat.h>

#include <cstdio>
#include <cstring>

#include "hal/gps.h"
#include "hal/speaker.h"
#include "storage/sd_log.h"
#include "net/wifi_driver.h"
#include "storage/sd_store.h"
#include "util/wall_clock.h"

namespace dm {

namespace {
DetectorMgr* g_inst = nullptr;
BLEScan* g_ble_scan = nullptr;
volatile bool g_ble_scan_done = false;
bool g_promisc_on = false;

// Small lock-free ring for promiscuous Wi-Fi management frames (ISR/WiFi task -> loop())
struct PromiscItem {
  uint8_t mac[6];
  int8_t rssi;
  uint8_t ch;
  char ssid[33];
  uint8_t vie[32];
  uint8_t vie_len;
};
constexpr int kPromCap = 16;
PromiscItem g_prom[kPromCap];
volatile uint8_t g_prom_head = 0, g_prom_tail = 0;

void IRAM_ATTR wifiPromiscCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT || !buf) return;
  const auto* pkt = static_cast<const wifi_promiscuous_pkt_t*>(buf);
  const int len = pkt->rx_ctrl.sig_len;
  if (len < 28) return;
  const uint8_t* p = pkt->payload;
  const uint8_t subtype = (p[0] >> 4) & 0x0F;
  // Probe Request (4) or Beacon (8)
  if (subtype != 4 && subtype != 8) return;

  const uint8_t next = (g_prom_head + 1) % kPromCap;
  if (next == g_prom_tail) return;  // ring full

  PromiscItem& it = g_prom[g_prom_head];
  std::memcpy(it.mac, p + 10, 6);  // Transmitter Address (SA)
  it.rssi = int8_t(pkt->rx_ctrl.rssi);
  it.ch = uint8_t(pkt->rx_ctrl.channel);
  it.ssid[0] = 0;
  it.vie_len = 0;

  int pos = (subtype == 8) ? 36 : 24;  // Beacon has 12-byte fixed params
  while (pos + 2 <= len) {
    const uint8_t id = p[pos];
    const uint8_t elen = p[pos + 1];
    pos += 2;
    if (pos + elen > len) break;
    if (id == 0 && elen > 0 && elen < sizeof(it.ssid)) {
      std::memcpy(it.ssid, p + pos, elen);
      it.ssid[elen] = 0;
    } else if (id == 221 && elen >= 4 && it.vie_len == 0) {
      // Check ASD-STAN FA:0B:BC or Parrot 90:3A:E6
      if ((p[pos] == 0xFA && p[pos + 1] == 0x0B && p[pos + 2] == 0xBC) ||
          (p[pos] == 0x90 && p[pos + 1] == 0x3A && p[pos + 2] == 0xE6)) {
        const uint8_t n = elen > sizeof(it.vie) ? sizeof(it.vie) : elen;
        std::memcpy(it.vie, p + pos, n);
        it.vie_len = n;
      }
    }
    pos += elen;
  }
  g_prom_head = next;
}

class DetBleCb : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice dev) override {
    if (!g_inst) return;
    BleAdvInput in{};
    esp_bd_addr_t* addr = dev.getAddress().getNative();
    if (addr) std::memcpy(in.mac, *addr, 6);
    in.rssi = int8_t(dev.getRSSI());
    std::string nm = dev.haveName() ? dev.getName() : "";
    in.name = nm.empty() ? nullptr : nm.c_str();

    std::string mfg;
    if (dev.haveManufacturerData()) {
      mfg = dev.getManufacturerData();
      if (mfg.size() >= 2) {
        in.company_id = uint16_t(uint8_t(mfg[0])) | (uint16_t(uint8_t(mfg[1])) << 8);
        in.mfg_data = reinterpret_cast<const uint8_t*>(mfg.data()) + 2;
        in.mfg_len = mfg.size() - 2;
      }
    }

    uint16_t uuids[8];
    size_t nu = 0;
    const int sc = dev.getServiceUUIDCount();
    for (int i = 0; i < sc && nu < 8; ++i) {
      const esp_bt_uuid_t* u = dev.getServiceUUID(i).getNative();
      if (u && u->len == ESP_UUID_LEN_16) uuids[nu++] = u->uuid.uuid16;
    }
    in.svc_uuids16 = uuids;
    in.n_uuids16 = nu;

    std::string sdata;
    if (dev.haveServiceData()) {
      const esp_bt_uuid_t* su = dev.getServiceDataUUID().getNative();
      if (su && su->len == ESP_UUID_LEN_16) {
        in.svc_data_uuid16 = su->uuid.uuid16;
        sdata = dev.getServiceData();
        in.svc_data = reinterpret_cast<const uint8_t*>(sdata.data());
        in.svc_data_len = sdata.size();
      }
    }
    g_inst->onBleRaw(in);
  }
};

DetBleCb g_ble_cb;

void onBleScanDone(BLEScanResults) {
  g_ble_scan_done = true;
}

void ensureDetDir() {
  mkdir("/sd/dualmesh", 0775);
  mkdir("/sd/dualmesh/detector", 0775);
}

void fmtMac(const uint8_t mac[6], char* out, size_t n) {
  snprintf(out, n, "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}
}  // namespace

void DetectorMgr::begin(Gps* gps, SdStore* sd, VoidFn pause_net, VoidFn resume_net) {
  gps_ = gps;
  sd_ = sd;
  pause_net_ = pause_net;
  resume_net_ = resume_net;
  g_inst = this;
  loadIgnores();
}

void DetectorMgr::setBackgroundEnabled(bool on) {
  bg_enabled_ = on;
  updateRunningState();
}

void DetectorMgr::setFollowerConfig(const FollowerConfig& cfg) {
  follower_cfg_ = cfg;
  updateRunningState();
}

void DetectorMgr::setForeground(bool open) {
  fg_open_ = open;
  updateRunningState();
}

void DetectorMgr::updateRunningState() {
  const bool learning = (learn_.state() == LearnSession::Scanning);
  const bool want = fg_open_ || bg_enabled_ || follower_cfg_.enabled || learning;
  if (want && !running_) startHardwareScan();
  else if (!want && running_) stopHardwareScan();
}

void DetectorMgr::startHardwareScan() {
  running_ = true;
  if (pause_net_) pause_net_();

  if (!BLEDevice::getInitialized()) {
    BLEDevice::init("TASK-Deck");
    ble_inited_here_ = true;
  }
  g_ble_scan = BLEDevice::getScan();
  if (g_ble_scan) {
    g_ble_scan->setAdvertisedDeviceCallbacks(&g_ble_cb, true);
    g_ble_scan->setActiveScan(false);  // passive BLE scan (lower power & quieter)
    g_ble_scan->setInterval(80);
    g_ble_scan->setWindow(60);
  }
  ble_busy_ = false;
  g_ble_scan_done = false;
  next_ble_ms_ = 0;

  wifi_was_off_ = (WiFi.getMode() == WIFI_OFF);
  if (wifi_was_off_ && !radio_hold_) {
    if (wifiEnsureDriver("detector start", false)) WiFi.disconnect(false, false);
  }
  wifi_busy_ = false;
  next_wifi_ms_ = millis() + 400;

  // Never turn promiscuous (sniffer) mode on while the WiFi screen owns the radio.
  if (!radio_hold_ && WiFi.getMode() != WIFI_OFF && WiFi.status() != WL_CONNECTED) {
    wifi_promiscuous_filter_t flt{};
    flt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
    esp_wifi_set_promiscuous_filter(&flt);
    esp_wifi_set_promiscuous_rx_cb(wifiPromiscCb);
    esp_wifi_set_promiscuous(true);
    g_promisc_on = true;
  }
  DLOG.println("[DETECT] BLE + WiFi detector started");
}

void DetectorMgr::stopHardwareScan() {
  running_ = false;
  if (g_ble_scan) {
    g_ble_scan->stop();
    g_ble_scan->clearResults();
  }
  ble_busy_ = false;
  if (g_promisc_on) {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    g_promisc_on = false;
  }
  if (wifi_busy_) {
    WiFi.scanDelete();
    wifi_busy_ = false;
  }
  if (wifi_was_off_) {
    // Do not switch Wi-Fi off if the user turned it on (WiFi screen) or it is connected,
    // and never in the middle of a user scan/connect.
    const bool user_wifi = wifi_wanted_fn_ && wifi_wanted_fn_();
    if (!user_wifi && !radio_hold_ && WiFi.status() != WL_CONNECTED) WiFi.mode(WIFI_OFF);
    wifi_was_off_ = false;
  }
  if (resume_net_) resume_net_();
  DLOG.println("[DETECT] BLE + WiFi detector stopped (BLE/WiFi restored)");
}


void DetectorMgr::setRadioHold(bool hold) {
  if (hold == radio_hold_) return;
  radio_hold_ = hold;
  if (!running_) return;
  if (hold) {
    if (wifi_busy_) {
      esp_wifi_scan_stop();
      WiFi.scanDelete();
      wifi_busy_ = false;
    }
    if (g_promisc_on) {
      esp_wifi_set_promiscuous(false);
      g_promisc_on = false;
    }
    if (ble_busy_ && g_ble_scan) {
      g_ble_scan->stop();
      ble_busy_ = false;
      g_ble_scan_done = false;
    }
    DLOG.println("[DETECT] radio held for the WiFi screen (WiFi/BLE scans paused, sniffer off)");
  } else {
    if (wifi_was_off_ && WiFi.getMode() == WIFI_OFF) {
      if (wifiEnsureDriver("detector resume", false)) WiFi.disconnect(false, false);
    }
    if (!g_promisc_on && WiFi.status() != WL_CONNECTED && WiFi.getMode() != WIFI_OFF) {
      wifi_promiscuous_filter_t flt{};
      flt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
      esp_wifi_set_promiscuous_filter(&flt);
      esp_wifi_set_promiscuous_rx_cb(wifiPromiscCb);
      esp_wifi_set_promiscuous(true);
      g_promisc_on = true;
    }
    const uint32_t now = millis();
    next_wifi_ms_ = now + 3000u;
    next_ble_ms_ = now + 1500u;
    DLOG.println("[DETECT] radio released, detector scans resume");
  }
}

void DetectorMgr::loadIgnores() {
  if (!sd_ || !sd_->mounted()) return;
  FILE* f = fopen("/sd/dualmesh/detector/my_devices.txt", "r");
  if (!f) return;
  static char* buf = static_cast<char*>(heap_caps_malloc(4096, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!buf) return;
  const size_t n = fread(buf, 1, 4095, f);
  fclose(f);
  buf[n] = 0;
  ignores_.parse(buf);
  DLOG.printf("[DETECT] Loaded %d ignored device(s)\n", ignores_.count());
}

void DetectorMgr::saveIgnores() {
  if (!sd_ || !sd_->mounted()) return;
  ensureDetDir();
  static char* buf = static_cast<char*>(heap_caps_malloc(4096, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!buf) return;
  const size_t n = ignores_.serialize(buf, 4096);
  FILE* f = fopen("/sd/dualmesh/detector/my_devices.txt", "w");
  if (!f) return;
  if (n > 0) fwrite(buf, 1, n, f);
  fclose(f);
}

uint32_t DetectorMgr::takeNewAlertId() {
  const uint32_t id = new_alert_id_;
  new_alert_id_ = 0;
  return id;
}

void DetectorMgr::dismissAlert(uint32_t id_hash) {
  store_.dismissAlert(id_hash, millis());
  if (new_alert_id_ == id_hash) new_alert_id_ = 0;
}

bool DetectorMgr::ignoreDevice(uint32_t id_hash) {
  const DetRecord* r = store_.findById(id_hash);
  if (!r) return false;
  const bool ok = ignores_.add(r->id_hash, r->mac, r->label, r->type_str, r->rotating_mac);
  store_.markIgnored(id_hash, true);
  if (new_alert_id_ == id_hash) new_alert_id_ = 0;
  if (ok) saveIgnores();
  return ok;
}

bool DetectorMgr::removeIgnored(int idx) {
  if (idx < 0 || idx >= ignores_.count()) return false;
  const uint32_t id = ignores_.at(idx).id_hash;
  if (!ignores_.remove(idx)) return false;
  store_.markIgnored(id, false);
  saveIgnores();
  return true;
}

void DetectorMgr::startLearn(uint32_t duration_ms) {
  learn_.start(millis(), duration_ms, currentGps());
  updateRunningState();
}

void DetectorMgr::finishLearnScan() {
  learn_.finishScan();
  updateRunningState();
}

void DetectorMgr::cancelLearn() {
  learn_.cancel();
  updateRunningState();
}

int DetectorMgr::commitLearnSelected() {
  const int saved = learn_.commitSelected(ignores_);
  if (saved > 0) {
    for (int i = 0; i < ignores_.count(); ++i) {
      store_.markIgnored(ignores_.at(i).id_hash, true);
    }
    saveIgnores();
  }
  updateRunningState();
  return saved;
}

void DetectorMgr::handleNewFollow(const DetRecord& r) {
  new_alert_id_ = r.id_hash;
  if (follower_cfg_.sound) {
    speaker::tripleBeep();
  }
  DLOG.printf("[FOLLOWER] Possible follower: %s #%04X (%d places, %.0fm)\n",
              r.label, unsigned(r.id_hash & 0xFFFFu), r.place_count, r.max_travel_m);
}

DetGpsSample DetectorMgr::currentGps() const {
  DetGpsSample g{};
  if (!gps_) return g;
  const GpsFix& f = gps_->fix();
  if (f.valid && f.fix_ms > 0 && (millis() - f.fix_ms) < 15000) {
    g.valid = true;
    g.lat_e7 = f.lat_e7;
    g.lon_e7 = f.lon_e7;
    g.speed_kmh = f.speed_kmh_x10 / 10.0f;
    g.course_deg = f.course_x10 / 10.0f;
    g.wall_ts = wallclock::now();
  }
  return g;
}

void DetectorMgr::onBleRaw(const BleAdvInput& in) {
  const MatchResult m = matchBle(in);
  if (!m.matched) return;
  if (learn_.state() == LearnSession::Scanning) {
    learn_.observe(m, in.mac, in.rssi, ignores_);
  }
  const uint32_t now = millis();
  const DetGpsSample g = currentGps();
  const bool moving = mover_.update(g, now);
  bool newly_follow = false;
  DetRecord* rec = store_.ingest(m, in.mac, in.rssi, now, g, &newly_follow,
                                 &follower_cfg_, moving, &ignores_);
  if (!rec) return;
  if (tracking_ && rec->id_hash == track_id_) {
    track_est_.addSample(in.rssi, now, g);
  }
  if (newly_follow) handleNewFollow(*rec);
  if (rec->hit_count == 1 || newly_follow) {
    logHitCsv(*rec, g);
  }
}

void DetectorMgr::onWifiRaw(const WifiFrameInput& in) {
  const MatchResult m = matchWifi(in);
  if (!m.matched) return;
  if (learn_.state() == LearnSession::Scanning) {
    learn_.observe(m, in.mac, in.rssi, ignores_);
  }
  const uint32_t now = millis();
  const DetGpsSample g = currentGps();
  const bool moving = mover_.update(g, now);
  bool newly_follow = false;
  DetRecord* rec = store_.ingest(m, in.mac, in.rssi, now, g, &newly_follow,
                                 &follower_cfg_, moving, &ignores_);
  if (!rec) return;
  if (tracking_ && rec->id_hash == track_id_) {
    track_est_.addSample(in.rssi, now, g);
  }
  if (newly_follow) handleNewFollow(*rec);
  if (rec->hit_count == 1 || newly_follow) {
    logHitCsv(*rec, g);
  }
}

void DetectorMgr::startTrack(uint32_t id_hash) {
  track_id_ = id_hash;
  tracking_ = true;
  track_est_.reset();
  next_beep_ms_ = 0;
  const DetRecord* r = store_.findById(id_hash);
  if (r) {
    track_est_.addSample(r->last_rssi, millis(), currentGps());
  }
}

void DetectorMgr::stopTrack() {
  tracking_ = false;
  track_id_ = 0;
}

TrackEstimate DetectorMgr::trackEstimate() const {
  return track_est_.estimate(currentGps());
}

void DetectorMgr::logHitCsv(const DetRecord& r, const DetGpsSample& g) {
  if (!sd_ || !sd_->mounted()) return;
  ensureDetDir();
  const char* path = "/sd/dualmesh/detector/hits.csv";
  struct stat st{};
  const bool exists = (stat(path, &st) == 0);
  FILE* f = fopen(path, "a");
  if (!f) return;
  if (!exists) {
    fprintf(f, "unix,category,label,mac,rssi,lat,lon,following,reason\n");
  }
  char macs[20];
  fmtMac(r.mac, macs, sizeof(macs));
  fprintf(f, "%lu,%s,%s,%s,%d,%.6f,%.6f,%d,\"%s\"\n",
          (unsigned long)wallclock::now(), categoryName(r.cat), r.label, macs,
          int(r.last_rssi), g.valid ? g.lat_e7 / 1e7 : 0.0, g.valid ? g.lon_e7 / 1e7 : 0.0,
          r.following ? 1 : 0, r.reason);
  fclose(f);
}

bool DetectorMgr::markSpot() {
  if (!sd_ || !sd_->mounted()) return false;
  const DetRecord* r = store_.findById(track_id_);
  if (!r) return false;
  const DetGpsSample g = currentGps();
  const TrackEstimate te = trackEstimate();
  ensureDetDir();
  const char* path = "/sd/dualmesh/detector/spots.csv";
  struct stat st{};
  const bool exists = (stat(path, &st) == 0);
  FILE* f = fopen(path, "a");
  if (!f) return false;
  if (!exists) {
    fprintf(f, "unix,label,mac,rssi,peak_rssi,lat,lon\n");
  }
  char macs[20];
  fmtMac(r->mac, macs, sizeof(macs));
  fprintf(f, "%lu,%s,%s,%d,%d,%.6f,%.6f\n",
          (unsigned long)wallclock::now(), r->label, macs,
          int(te.raw_rssi), int(te.peak_rssi),
          g.valid ? g.lat_e7 / 1e7 : 0.0, g.valid ? g.lon_e7 / 1e7 : 0.0);
  fclose(f);
  DLOG.printf("[DETECT] Marked spot for %s (%d dBm)\n", r->label, int(te.raw_rssi));
  return true;
}

void DetectorMgr::tick() {
  const uint32_t now = millis();
  if (now >= next_move_ms_) {
    next_move_ms_ = now + 1000u;
    const DetGpsSample g = currentGps();
    const bool mv = mover_.update(g, now);
    if (learn_.state() == LearnSession::Scanning) {
      learn_.tick(now, g, mv);
      if (learn_.state() != LearnSession::Scanning) updateRunningState();
    }
  }
  if (!running_) return;

  const bool fast = fg_open_ || tracking_ || (learn_.state() == LearnSession::Scanning);

  // The WiFi screen owns the radio: no detector Wi-Fi or BLE scans until it is done.
  if (radio_hold_) {
    if (g_promisc_on) {
      esp_wifi_set_promiscuous(false);
      g_promisc_on = false;
    }
    return;
  }

  // 1. Drain promiscuous Wi-Fi management frames
  while (g_prom_tail != g_prom_head) {
    const PromiscItem& it = g_prom[g_prom_tail];
    WifiFrameInput w{};
    std::memcpy(w.mac, it.mac, 6);
    w.rssi = it.rssi;
    w.channel = it.ch;
    w.ssid = it.ssid[0] ? it.ssid : nullptr;
    w.vendor_ie = it.vie_len ? it.vie : nullptr;
    w.vendor_ie_len = it.vie_len;
    onWifiRaw(w);
    g_prom_tail = (g_prom_tail + 1) % kPromCap;
  }

  // 2. Periodic async BLE scan (short duty-cycled interval when in background)
  if (ble_busy_) {
    if (g_ble_scan_done) {
      g_ble_scan_done = false;
      ble_busy_ = false;
      if (g_ble_scan) g_ble_scan->clearResults();
      next_ble_ms_ = now + (tracking_ ? 400u : (fast ? 1200u : 10000u));
    }
  } else if (g_ble_scan && now >= next_ble_ms_) {
    g_ble_scan_done = false;
    if (g_ble_scan->start(1, onBleScanDone, false)) {
      ble_busy_ = true;
    } else {
      next_ble_ms_ = now + 2000u;
    }
  }

  // 3. Periodic async Wi-Fi active/passive scan (duty-cycled in background)
  if (wifi_busy_) {
    const int n = WiFi.scanComplete();
    if (n != WIFI_SCAN_RUNNING) {
      wifi_busy_ = false;
      if (n > 0) {
        for (int i = 0; i < n; ++i) {
          WifiFrameInput w{};
          const uint8_t* bssid = WiFi.BSSID(i);
          if (bssid) std::memcpy(w.mac, bssid, 6);
          w.rssi = int8_t(WiFi.RSSI(i));
          w.channel = uint8_t(WiFi.channel(i));
          String ss = WiFi.SSID(i);
          w.ssid = ss.length() ? ss.c_str() : nullptr;
          onWifiRaw(w);
        }
      }
      WiFi.scanDelete();
      next_wifi_ms_ = now + (tracking_ ? 3000u : (fast ? 5000u : 20000u));
    }
  } else if (now >= next_wifi_ms_) {
    // Do not keep calling scanNetworks when the driver failed to start: that retries
    // esp_wifi_init and logs ESP_ERR_NO_MEM about every 5 s.
    if (WiFi.getMode() == WIFI_OFF && !wifiEnsureDriver("detector scan", false)) {
      next_wifi_ms_ = now + 60000u;
    } else if (WiFi.scanNetworks(true, true, true, 90) == WIFI_SCAN_RUNNING) {
      wifi_busy_ = true;
    } else {
      next_wifi_ms_ = now + 5000u;
    }
  }

  // 4. Track screen Geiger-style beep scaling with signal strength
  if (tracking_ && beep_on_) {
    const TrackEstimate te = trackEstimate();
    if (te.has_signal && now >= next_beep_ms_) {
      const uint32_t period = TrackEstimator::beepIntervalMs(te.ema_rssi);
      const uint16_t pitch = uint16_t(700 + (te.ema_rssi + 95) * 14);
      speaker::beep(pitch < 600 ? 600 : (pitch > 1900 ? 1900 : pitch), 35);
      next_beep_ms_ = now + period;
    }
  }
}

}  // namespace dm
