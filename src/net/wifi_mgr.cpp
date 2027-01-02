// SPDX-License-Identifier: MIT
#include "net/wifi_mgr.h"
#include "wifi_reason.h"
#include "wifi_ladder.h"
#include "net/wifi_driver.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include <esp_coexist.h>

#include "wifi_scan_logic.h"

#include <cstdio>
#include <cstring>
#include <ctime>

#include "storage/sd_crypt.h"
#include "storage/sd_log.h"
#include "util/mem_log.h"
#include "storage/sd_store.h"
#include "util/wall_clock.h"

namespace dm {

namespace {
constexpr const char* kFile = "/sd/dualmesh/wifi.txt";
constexpr const char* kTmp = "/sd/dualmesh/wifi.tmp";
constexpr uint32_t kConnectTimeoutMs = 20000;
volatile bool g_ntp_synced = false;
// From WiFi events (runs in the WiFi task): the latest disconnect reason and whether we managed to get
// associated (so a missing IP can be told apart from a rejection).
volatile uint16_t g_reason = 0;
volatile bool g_associated = false;
volatile bool g_log_all_events = false;
volatile bool g_min_recording = false;
volatile uint16_t g_min_reason = 0;

struct WifiEvNote {
  uint8_t ev;
  uint8_t reason;
  uint32_t free_heap;
  uint32_t largest;
};
constexpr int kEvNotes = 24;
WifiEvNote g_ev_notes[kEvNotes];
volatile uint8_t g_ev_head = 0;
volatile uint8_t g_ev_tail = 0;
volatile uint16_t g_ev_dropped = 0;
portMUX_TYPE g_ev_mux = portMUX_INITIALIZER_UNLOCKED;

void noteWifiEvent(arduino_event_id_t ev, int reason) {
  portENTER_CRITICAL(&g_ev_mux);
  const uint8_t next = uint8_t((g_ev_head + 1) % kEvNotes);
  if (next == g_ev_tail) {
    ++g_ev_dropped;
  } else {
    g_ev_notes[g_ev_head] = {uint8_t(ev), uint8_t(reason),
                             heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                             heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)};
    g_ev_head = next;
  }
  portEXIT_CRITICAL(&g_ev_mux);
}

bool popWifiEvent(WifiEvNote& out) {
  bool ok = false;
  portENTER_CRITICAL(&g_ev_mux);
  if (g_ev_tail != g_ev_head) {
    out = g_ev_notes[g_ev_tail];
    g_ev_tail = uint8_t((g_ev_tail + 1) % kEvNotes);
    ok = true;
  }
  portEXIT_CRITICAL(&g_ev_mux);
  return ok;
}

void logWifiHeap(const char* step) {
  DLOG.printf("[WIFI] heap %s: internal free %u, largest %u, min %u\n", step,
              unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
              unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
              unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
}

void onWifiEvent(arduino_event_id_t ev, arduino_event_info_t info) {
  if (g_log_all_events && (ev <= ARDUINO_EVENT_WIFI_FTM_REPORT ||
                           (ev >= ARDUINO_EVENT_WPS_ER_SUCCESS && ev <= ARDUINO_EVENT_WPS_ER_PBC_OVERLAP))) {
    int reason = 0;
    if (ev == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) reason = info.wifi_sta_disconnected.reason;
    else if (ev == ARDUINO_EVENT_WIFI_SCAN_DONE) reason = int(info.wifi_scan_done.status);
    else if (ev == ARDUINO_EVENT_WPS_ER_FAILED) reason = int(info.wps_fail_reason);
    // The Arduino event task has a small stack. Queue the event and print it from loop().
    noteWifiEvent(ev, reason);
    if (g_min_recording && ev == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      // Arduino's automatic retry disconnects locally (reason 8); keep the actual error if there was one.
      if (reason != WIFI_REASON_ASSOC_LEAVE || g_min_reason == 0) g_min_reason = uint16_t(reason);
    }
  } else {
    if (ev == ARDUINO_EVENT_WIFI_STA_START) logWifiHeap("STA_START");
    else if (ev == ARDUINO_EVENT_WIFI_STA_CONNECTED) logWifiHeap("STA_CONNECTED");
    else if (ev == ARDUINO_EVENT_WIFI_STA_GOT_IP) logWifiHeap("GOT_IP");
  }
  if (ev == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    g_reason = info.wifi_sta_disconnected.reason;
    if (!g_log_all_events)
      DLOG.printf("[WIFI] event disconnected reason %u, internal free %u, largest %u\n",
                  unsigned(g_reason),
                  unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                  unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
  }
  else if (ev == ARDUINO_EVENT_WIFI_STA_CONNECTED) g_associated = true;
}

void onNtpSync(struct timeval*) { g_ntp_synced = true; }

void copyStr(char* out, size_t n, const char* s) { snprintf(out, n, "%s", s ? s : ""); }

void wipe(char* p, size_t n) {  // overwrite a password in RAM (volatile, so it is not optimized away)
  volatile char* v = p;
  while (n--) *v++ = 0;
}
}  // namespace

void WifiMgr::begin(SdStore* store) {
  store_ = store;
  // Never store anything in the internal NVS (the user's rule): only RAM, the files are on SD.
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);  // we control reconnecting ourselves
  WiFi.onEvent(onWifiEvent);
  load();
  applySettings();
  importWifiFile();
  setEnabled(store_ && store_->getInt("wifi_enabled", 0) != 0, false);
}

void WifiMgr::applySettings() {
  if (!store_) return;
  ntp_on_ = store_->getInt("wifi_ntp", 1) != 0;
  const char* s = store_->get("ntp_server");
  copyStr(ntp_server_, sizeof(ntp_server_), s && *s ? s : "pool.ntp.org");
  if (state_ == State::Connected && ntp_on_ && !ntp_started_) startNtp();
}

void WifiMgr::setEnabled(bool on, bool persist) {
  if (persist && store_) {
    store_->setInt("wifi_enabled", on ? 1 : 0);
    store_->save();
  }
  if (on == enabled_ && (on ? state_ != State::Off : state_ == State::Off)) return;
  enabled_ = on;
  if (on) {
    // Keep the Arduino default hostname, as SquachWatch does.
    if (!wifiEnsureDriver("WiFi turned on", true)) {
      state_ = State::Failed;
      snprintf(err_, sizeof(err_), "Wi-Fi couldn't start: low memory");
      DLOG.println("[WIFI] couldn't start: low memory");
      ++version_;
      return;
    }
    applyRadioDefaults();
    state_ = State::Idle;
    // First auto attempt in 3 s (right after WIFI_STA a scan fails with -2).
    auto_left_ = kAutoTries;
    try_last_ = true;
    next_auto_ms_ = millis() + 3000;
    DLOG.println("[WIFI] turned on");
  } else {
    if (ntp_started_) {
      sntp_stop();
      ntp_started_ = false;
    }
    WiFi.scanDelete();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    state_ = State::Off;
    scanning_ = false;
    scan_pending_ = false;
    scan_user_ = false;
    n_nets_ = 0;
    cur_ssid_[0] = 0;
    preferWifiRadio(false);
      if (minimal_test_) { minimal_test_ = false; DLOG.println("[WIFI] minimal test finished"); }
    ladder_wait_ = false;
    holdRadio(false);
    DLOG.println("[WIFI] turned off");
  }
  ++version_;
}

// --- saved networks (SD) ---------------------------------------------------
void WifiMgr::load() {
  n_known_ = 0;
  FILE* f = sdcrypt::openRead(kFile);  // dekrypteret (se storage/sd_crypt.h)
  if (!f) return;
  char line[160];
  while (n_known_ < kMaxKnown && std::fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!line[0] || line[0] == ';') continue;
    char* pass = std::strchr(line, '\t');
    char* hid = nullptr;
    if (pass) {
      *pass++ = 0;
      hid = std::strchr(pass, '\t');
      if (hid) *hid++ = 0;
    }
    Known& k = known_[n_known_++];
    copyStr(k.ssid, sizeof(k.ssid), line);
    copyStr(k.pass, sizeof(k.pass), pass);
    k.hidden = hid && *hid == '1';
    k.rung = 0;
    if (hid) {
      char* rung = std::strchr(hid, '\t');
      if (rung) k.rung = uint8_t(wifiladder::parseRung(rung + 1));
    }
  }
  sdcrypt::closeRead(f);
  DLOG.printf("[WIFI] %d saved networks\n", n_known_);
}

bool WifiMgr::save() {
  FILE* f = sdcrypt::openWrite();
  if (!f) return false;
  std::fprintf(f, "; DualMesh WiFi networks (SECRET): ssid<TAB>password<TAB>hidden\n");
  for (int i = 0; i < n_known_; ++i)
    std::fprintf(f, "%s\t%s\t%d\t%d\n", known_[i].ssid, known_[i].pass, known_[i].hidden ? 1 : 0, int(known_[i].rung));
  return sdcrypt::commit(f, kFile);
}

int WifiMgr::findKnown(const char* ssid) const {
  for (int i = 0; i < n_known_; ++i)
    if (std::strcmp(known_[i].ssid, ssid) == 0) return i;
  return -1;
}

bool WifiMgr::forget(const char* ssid) {
  const int i = findKnown(ssid);
  if (i < 0) return false;
  for (int k = i; k + 1 < n_known_; ++k) known_[k] = known_[k + 1];
  --n_known_;
  for (int k = 0; k < n_nets_; ++k)
    if (std::strcmp(nets_[k].ssid, ssid) == 0) nets_[k].known = false;
  if (std::strcmp(cur_ssid_, ssid) == 0) disconnect();
  save();
  ++version_;
  DLOG.printf("[WIFI] forgotten: \"%s\"\n", ssid);
  return true;
}

// --- scan / forbind -------------------------------------------------------

// v3.2.1: US regulatory domain (channels 1-11) and Starlink-friendly WPA2/WPA3 settings.
void WifiMgr::applyRadioDefaults() {
  // v3.2.2: no country change. The default country already scans channels 1-13, which
  // covers the US channels 1-11.
  // Accept WPA/WPA2/WPA3 (threshold is a minimum; WPA3 and WPA2/WPA3 mixed are above WPA2).
  // Leave the Arduino default minimum security (WPA2). SquachWatch and upstream DualMesh do not change it.
  // Scan every channel when connecting, so a network on any channel is found.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setAutoReconnect(false);
}

// WPA3-SAE / WPA2-WPA3 mixed (e.g. Starlink): PMF capable but not required, both SAE
// password-element methods, no RSSI threshold, minimum security WPA (so WPA2, WPA3 and
// mixed modes are all accepted), all-channel scan when connecting.
void WifiMgr::applyStaSecurity() {
  wifi_config_t cfg{};
  if (esp_wifi_get_config(WIFI_IF_STA, &cfg) != ESP_OK) return;
  const int rung = ladder_.rung();
  cfg.sta.threshold.rssi = -127;
  cfg.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
  cfg.sta.transition_disable = 0;
  cfg.sta.pmf_cfg.capable = true;
  cfg.sta.pmf_cfg.required = false;
  cfg.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
  if (cfg.sta.password[0]) cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  if (rung == 2) {
    cfg.sta.sae_pwe_h2e = WPA3_SAE_PWE_HUNT_AND_PECK;
  } else if (rung == 3 || rung == 4) {
    // WPA3 requires PMF. A station that is not PMF-capable cannot use SAE,
    // so a WPA2/WPA3 transition AP is joined with WPA2-PSK.
    cfg.sta.pmf_cfg.capable = false;
    cfg.sta.pmf_cfg.required = false;
  }
  uint8_t bssid[6] = {};
  uint8_t channel = 0, auth = 0, phy = 0;
  const bool have = findScanAp(bssid, channel, auth, phy);
  if (rung == 4 && have) {
    cfg.sta.bssid_set = true;
    memcpy(cfg.sta.bssid, bssid, 6);
    cfg.sta.channel = channel;
  }
  const esp_err_t e = esp_wifi_set_config(WIFI_IF_STA, &cfg);
  DLOG.printf("[WIFI] rung %d (%s): pmf %d/%d sae %d set_config %s\n", rung, wifiladder::rungName(rung),
              int(cfg.sta.pmf_cfg.capable), int(cfg.sta.pmf_cfg.required), int(cfg.sta.sae_pwe_h2e),
              esp_err_to_name(e));
}

bool WifiMgr::findScanAp(uint8_t bssid[6], uint8_t& channel, uint8_t& auth, uint8_t& phy) const {
  int best = -1, hidden = -1, hidden_n = 0;
  for (int i = 0; i < n_nets_; ++i) {
    if (!nets_[i].hidden_ap && strcmp(nets_[i].ssid, cur_ssid_) == 0) {
      if (best < 0 || nets_[i].rssi > nets_[best].rssi) best = i;
    }
    if (nets_[i].hidden_ap) { hidden = i; ++hidden_n; }
  }
  if (best < 0 && hidden_n == 1) best = hidden;
  if (best < 0) return false;
  memcpy(bssid, nets_[best].bssid, 6);
  channel = nets_[best].channel;
  auth = nets_[best].auth;
  phy = nets_[best].phy;
  return true;
}

void WifiMgr::rememberRung() {
  const int i = findKnown(cur_ssid_);
  if (i < 0) return;
  const uint8_t r = uint8_t(ladder_.rung());
  if (known_[i].rung == r) return;
  known_[i].rung = r;
  save();
  DLOG.printf("[WIFI] remembered connect method %d (%s) for \"%s\"\n", int(r), wifiladder::rungName(r), cur_ssid_);
}

void WifiMgr::preferWifiRadio(bool on) {
  // Do not disable Wi-Fi modem sleep. ESP-IDF aborts in pm_set_sleep_type when
  // modem sleep is turned off while Bluetooth is enabled.
  // Only fallback rungs change coexistence or protocol.
  if (!on && !radio_pref_active_) return;
  radio_pref_active_ = on;
  const esp_err_t coex = esp_coex_preference_set(on ? ESP_COEX_PREFER_WIFI : ESP_COEX_PREFER_BALANCE);
  if (coex != ESP_OK) DLOG.printf("[WIFI] coexistence preference: %s\n", esp_err_to_name(coex));
  if (on) {
    const esp_err_t proto = esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N);
    if (proto != ESP_OK) DLOG.printf("[WIFI] set protocol: %s\n", esp_err_to_name(proto));
  }
}

void WifiMgr::holdRadio(bool hold) {
  if (hold == radio_held_) return;
  radio_held_ = hold;
  if (hold_fn_) hold_fn_(hold);
}

void WifiMgr::releaseRadio() {
  if (state_ == State::Connecting) return;  // released when the connection finishes
  holdRadio(false);
}

void WifiMgr::setScanError(const char* step, esp_err_t e) {
  snprintf(scan_err_, sizeof(scan_err_), "%s: %s", step, e == ESP_OK ? "failed" : esp_err_to_name(e));
  DLOG.printf("[WIFI] scan error at %s: %s (0x%x)\n", step, e == ESP_OK ? "failed" : esp_err_to_name(e), unsigned(e));
}

// Put the radio in a state where a scan can start: STA started, sniffer off, no connect
// attempt in progress, no other scan running.
bool WifiMgr::prepareRadioForScan() {
  holdRadio(true);  // detector/follower and RF Scan pause their Wi-Fi and BLE scans
  wifi_mode_t m = WiFi.getMode();
  DLOG.printf("[WIFI] scan prep: mode %d, status %d, state %d\n", int(m), int(WiFi.status()), int(state_));
  if (m != WIFI_STA && m != WIFI_AP_STA) {
    const bool ok = wifiEnsureDriver("before Wi-Fi scan", true);
    DLOG.printf("[WIFI] scan prep: WiFi.mode(STA) -> %s, mode now %d\n", ok ? "ok" : "FAILED", int(WiFi.getMode()));
    if (!ok) {
      snprintf(scan_err_, sizeof(scan_err_), "Wi-Fi couldn't start: low memory");
      return false;
    }
    delay(100);
  }
  bool promisc = false;
  esp_err_t pe = esp_wifi_get_promiscuous(&promisc);
  if (pe == ESP_OK && promisc) {
    pe = esp_wifi_set_promiscuous(false);
    DLOG.printf("[WIFI] scan prep: promiscuous was on, turned off: %s\n", esp_err_to_name(pe));
  }
  WiFi.setAutoReconnect(false);
  // A connection attempt in progress makes esp_wifi_scan_start return ESP_ERR_WIFI_STATE.
  if (WiFi.status() != WL_CONNECTED &&
      (state_ == State::Connecting || WiFi.status() == WL_IDLE_STATUS)) {
    DLOG.printf("[WIFI] scan prep: stopping connection attempt (status %d)\n", int(WiFi.status()));
    WiFi.disconnect(false);
    if (state_ == State::Connecting) state_ = State::Idle;
    auto_conn_ = false;
    delay(100);
  }
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) {
    const esp_err_t se = esp_wifi_scan_stop();
    DLOG.printf("[WIFI] scan prep: stopped another running scan: %s\n", esp_err_to_name(se));
    delay(50);
  }
  WiFi.scanDelete();
  return true;
}

// Blocking scan used when the async scan cannot start or fails.
bool WifiMgr::blockingScanFallback() {
  DLOG.println("[WIFI] trying a blocking scan instead");
  if (!prepareRadioForScan()) return false;
  const uint32_t t0 = millis();
  const int n = WiFi.scanNetworks(false, true, false, 300);
  DLOG.printf("[WIFI] blocking scan returned %d after %lu ms\n", n, (unsigned long)(millis() - t0));
  if (n < 0) {
    snprintf(scan_err_, sizeof(scan_err_), "blocking scan failed (%d)", n);
    return false;
  }
  static wifiscan::Ap* tmp = static_cast<wifiscan::Ap*>(heap_caps_calloc(kMaxNets, sizeof(wifiscan::Ap), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!tmp) tmp = static_cast<wifiscan::Ap*>(heap_caps_calloc(kMaxNets, sizeof(wifiscan::Ap), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  if (!tmp) return false;
  int nt = 0;
  for (int i = 0; i < n; ++i) {
    wifiscan::Ap e{};
    const String ss = WiFi.SSID(i);
    snprintf(e.ssid, sizeof(e.ssid), "%s", ss.c_str());
    const uint8_t* bs = WiFi.BSSID(i);
    if (bs) std::memcpy(e.bssid, bs, 6);
    e.rssi = int8_t(WiFi.RSSI(i));
    e.channel = uint8_t(WiFi.channel(i));
    e.secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
    e.auth = uint8_t(WiFi.encryptionType(i));
    nt = wifiscan::insertAp(tmp, nt, kMaxNets, e);
  }
  n_nets_ = 0;
  for (int i = 0; i < nt; ++i) {
    Net& e = nets_[n_nets_++];
    copyStr(e.ssid, sizeof(e.ssid), tmp[i].ssid);
    std::memcpy(e.bssid, tmp[i].bssid, 6);
    e.hidden_ap = tmp[i].hidden;
    e.rssi = tmp[i].rssi;
    e.channel = tmp[i].channel;
    e.secure = tmp[i].secure;
    e.auth = tmp[i].auth;
    e.phy = tmp[i].phy;
    e.known = !e.hidden_ap && findKnown(e.ssid) >= 0;
  }
  WiFi.scanDelete();
  return true;
}

// One attempt to start the user scan. The radio is already held.
bool WifiMgr::tryStartScan() {
  if (!prepareRadioForScan()) return false;
  // Probe with the IDF call first? No: Arduino starts it; on failure ask IDF why.
  const int ret = WiFi.scanNetworks(true, true, false, 300);
  DLOG.printf("[WIFI] async scan start returned %d (mode %d, status %d)\n", ret, int(WiFi.getMode()),
              int(WiFi.status()));
  if (ret != WIFI_SCAN_RUNNING && ret < 0) {
    // Find out why: a second start attempt through IDF reports the esp_err_t.
    wifi_scan_config_t cfg{};
    cfg.show_hidden = true;
    cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    cfg.scan_time.active.min = 100;
    cfg.scan_time.active.max = 300;
    const esp_err_t e = esp_wifi_scan_start(&cfg, false);
    last_start_err_ = e;
    if (e == ESP_OK) {
      // IDF started it even though Arduino reported failure: let it run and collect via events.
      DLOG.println("[WIFI] IDF scan start succeeded after Arduino reported failure");
      scanning_ = true;
      scan_start_ms_ = millis();
      return true;
    }
    esp_wifi_scan_stop();
    setScanError("scan start", e);
    return false;
  }
  scanning_ = true;
  scan_start_ms_ = millis();
  return true;
}

void WifiMgr::startScan() {
  if (!enabled_) return;
  if (scanning_ && !scan_pending_) return;
  scan_user_ = true;
  scan_attempted_ = true;
  last_scan_ = ScanResult::None;
  scan_attempts_ = 0;
  holdRadio(true);
  // A running auto-connect attempt blocks scanning (driver returns an error while connecting).
  if (state_ == State::Connecting && auto_conn_) {
    WiFi.disconnect(false);
    state_ = State::Idle;
    auto_conn_ = false;
  }
  ++scan_attempts_;
  if (state_ != State::Connecting && tryStartScan()) {
    scan_pending_ = false;
  } else if (wifiDriverLowMem()) {
    scan_pending_ = false;
    scan_user_ = false;
    last_scan_ = ScanResult::Failed;
    snprintf(scan_err_, sizeof(scan_err_), "Wi-Fi couldn't start: low memory");
    holdRadio(false);
    DLOG.println("[WIFI] couldn't start: low memory");
  } else {
    scan_pending_ = true;
    scan_retry_ms_ = millis() + wifiscan::kRetryGapMs;
  }
  ++version_;
}

void WifiMgr::finishScan(bool ok) {
  scanning_ = false;
  if (scan_user_) {
    scan_user_ = false;
    last_scan_ = !ok ? ScanResult::Failed : (n_nets_ ? ScanResult::Ok : ScanResult::Empty);
  }
  // Give the radio back unless a connection is in progress.
  if (state_ != State::Connecting && !scan_pending_) holdRadio(false);
  ++version_;
}


static void describePassword(const char* pass, char* out, size_t n, char* classes, size_t cn) {
  int letters = 0, digits = 0, symbols = 0, caps = 0, len = 0;
  size_t ci = 0;
  for (const unsigned char* p = (const unsigned char*)(pass ? pass : ""); *p; ++p) {
    ++len;
    char cls = 's';
    if (*p >= 'A' && *p <= 'Z') { ++letters; ++caps; cls = 'U'; }
    else if (*p >= 'a' && *p <= 'z') { ++letters; cls = 'l'; }
    else if (*p >= '0' && *p <= '9') { ++digits; cls = 'd'; }
    else if (*p < 0x20 || *p >= 0x7f) { ++symbols; cls = '?'; }
    else { ++symbols; cls = 's'; }
    if (ci + 1 < cn) classes[ci++] = cls;
  }
  classes[ci] = 0;
  snprintf(out, n, "Password: %d characters (%d letters, %d digits, %d symbols, %d capitals)",
           len, letters, digits, symbols, caps);
}

void WifiMgr::rememberInput(const char* ssid, const char* pass, bool hidden) {
  if (!ssid || !*ssid) return;
  Known k{};
  copyStr(k.ssid, sizeof(k.ssid), ssid);
  copyStr(k.pass, sizeof(k.pass), pass);
  k.hidden = hidden;
  wipe(last_input_.pass, sizeof(last_input_.pass));
  last_input_ = k;
  wipe(k.pass, sizeof(k.pass));
}

void WifiMgr::connect(const char* ssid, const char* pass, bool hidden, bool remember) {
  if (!ssid || !*ssid) return;
  if (remember) rememberInput(ssid, pass, hidden);
  if (!enabled_) setEnabled(true, true);
  if (!wifiEnsureDriver("before Wi-Fi connect", true)) {
    state_ = State::Failed;
    snprintf(err_, sizeof(err_), "Wi-Fi couldn't start: low memory");
    ++version_;
    return;
  }
  holdRadio(true);  // exclusive radio while connecting
  // The network is saved only when the connection has succeeded (the user's requirement 17 Nov 2026): a wrong
  // password must not be saved, and an earlier saved, correct password is kept.
  pending_save_ = remember;
  if (remember) {
    copyStr(pending_.ssid, sizeof(pending_.ssid), ssid);
    copyStr(pending_.pass, sizeof(pending_.pass), pass);
    pending_.hidden = hidden;
  }
  if (WiFi.status() == WL_CONNECTED) WiFi.disconnect(false);
  copyStr(cur_ssid_, sizeof(cur_ssid_), ssid);
  auto_conn_ = false;
  err_[0] = 0;
  g_reason = 0;
  g_associated = false;
  copyStr(cur_pass_, sizeof(cur_pass_), pass);
  {
    char classes[65];
    describePassword(cur_pass_, pass_summary_, sizeof(pass_summary_), classes, sizeof(classes));
    DLOG.printf("[WIFI] %s; SSID length %u; classes %s\n", pass_summary_, unsigned(strlen(cur_ssid_)), classes);
    DLOG.printf("[WIFI] heap before connect: internal free %u, largest %u\n",
                unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
  }
  hs_retried_ = false;
  ladder_wait_ = false;
  int preferred = 0;
  const int ki = findKnown(ssid);
  if (ki >= 0) preferred = known_[ki].rung;
  ladder_.begin(preferred);
  ladder_try_ = 0;
  startStaConnect();
  state_ = State::Connecting;
  connect_ms_ = millis();
  ++version_;
  DLOG.printf("[WIFI] connecting to \"%s\"%s\n", ssid, hidden ? " (hidden)" : "");
}

void WifiMgr::startStaConnect() {
  WiFi.setAutoReconnect(false);
  esp_wifi_disconnect();
  delay(150);
  ++ladder_try_;
  const int rung = ladder_.rung();
  uint8_t bssid[6] = {};
  uint8_t channel = 0, auth = 0, phy = 0;
  const bool have = findScanAp(bssid, channel, auth, phy);
  if (have) {
    DLOG.printf("[WIFI] try %d/%d rung %d (%s): \"%s\" auth %s (%u) ch %u bssid %02X:%02X:%02X:%02X:%02X:%02X\n",
                ladder_try_, wifiladder::kRungs, rung, wifiladder::rungName(rung), cur_ssid_,
                wifiladder::authName(auth), unsigned(auth), unsigned(channel),
                bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
  } else {
    DLOG.printf("[WIFI] try %d/%d rung %d (%s): \"%s\" not in the last scan\n",
                ladder_try_, wifiladder::kRungs, rung, wifiladder::rungName(rung), cur_ssid_);
  }
  if (WiFi.getMode() != WIFI_STA && WiFi.getMode() != WIFI_AP_STA) WiFi.mode(WIFI_STA);
  if (rung == 0) {
    // Plain path, same as SquachWatch: WiFi.begin(ssid, pass), no PMF/SAE edits.
    // If an earlier fallback changed coexistence, restore the default balance.
    if (radio_pref_active_) preferWifiRadio(false);
    logWifiHeap("before WiFi.begin");
    WiFi.begin(cur_ssid_, cur_pass_[0] ? cur_pass_ : nullptr);
    logWifiHeap("after WiFi.begin");
    return;
  }
  if (!radio_pref_active_) preferWifiRadio(true);
  WiFi.begin(cur_ssid_, cur_pass_[0] ? cur_pass_ : nullptr, 0, nullptr, false);
  applyStaSecurity();
  const esp_err_t e = esp_wifi_connect();
  if (e != ESP_OK) DLOG.printf("[WIFI] esp_wifi_connect: %s\n", esp_err_to_name(e));
}

void WifiMgr::disconnect() {
  if (ntp_started_) {
    sntp_stop();
    ntp_started_ = false;
  }
  WiFi.disconnect(false);
  preferWifiRadio(false);
      if (minimal_test_) { minimal_test_ = false; DLOG.println("[WIFI] minimal test finished"); }
  ladder_wait_ = false;
  if (enabled_) state_ = State::Idle;
  holdRadio(false);
  cur_ssid_[0] = 0;
  auto_left_ = 0;  // the user disconnected: no automatic attempts
  ++version_;
  DLOG.println("[WIFI] disconnected");
}

void WifiMgr::autoFailed(const char* why) {
  next_auto_ms_ = millis() + kAutoGapMs;
  if (auto_left_ > 0)
    DLOG.printf("[WIFI] auto connect: %s (attempt %d of %d, next in 10 s)\n", why,
                kAutoTries - auto_left_, kAutoTries);
  else
    DLOG.printf("[WIFI] auto connect: %s - stopping after %d attempts (use the WiFi screen)\n", why,
                kAutoTries);
}

bool WifiMgr::autoConnect() {
  if (!n_known_) return false;
  // The strongest saved network from the latest scan.
  int best = -1;
  for (int i = 0; i < n_nets_; ++i)
    if (nets_[i].known && (best < 0 || nets_[i].rssi > nets_[best].rssi)) best = i;
  if (best >= 0) {
    const int k = findKnown(nets_[best].ssid);
    connect(known_[k].ssid, known_[k].pass, known_[k].hidden, false);
    auto_conn_ = true;
    return true;
  }
  // Hidden networks are not seen in a scan: try them in turn.
  for (int n = 0; n < n_known_; ++n) {
    const int k = (hidden_try_ + n) % n_known_;
    if (known_[k].hidden) {
      hidden_try_ = k + 1;
      connect(known_[k].ssid, known_[k].pass, true, false);
      auto_conn_ = true;
      return true;
    }
  }
  return false;
}

void WifiMgr::storePending() {
  pending_save_ = false;
  int i = findKnown(pending_.ssid);
  if (i < 0 && n_known_ < kMaxKnown) i = n_known_++;
  if (i < 0) i = kMaxKnown - 1;  // full: replace the last one
  known_[i] = pending_;
  wipe(pending_.pass, sizeof(pending_.pass));
  for (int k = 0; k < n_nets_; ++k)
    if (std::strcmp(nets_[k].ssid, known_[i].ssid) == 0) nets_[k].known = true;
  save();  // rememberLast moves it to the top afterwards (and saves again if needed)
  DLOG.printf("[WIFI] \"%s\" saved (the connection succeeded)\n", known_[i].ssid);
}

void WifiMgr::rememberLast(const char* ssid) {
  const int i = findKnown(ssid);
  if (i <= 0) return;  // already at the top (or not saved)
  const Known k = known_[i];
  for (int j = i; j > 0; --j) known_[j] = known_[j - 1];
  known_[0] = k;
  save();
}

// ESP-IDF's reason codes (wifi_err_reason_t) as text, at most 40 characters.
void WifiMgr::failReason(char* out, size_t n) const {
  wifireason::format(out, n, g_reason, g_associated);
}

void WifiMgr::startNtp() {
  const char* tz = store_ ? store_->get("timezone") : nullptr;
  sntp_set_time_sync_notification_cb(onNtpSync);
  configTzTime(tz && *tz ? tz : "CET-1CEST,M3.5.0,M10.5.0/3", ntp_server_);
  ntp_started_ = true;
  DLOG.dbg("[WIFI] fetching time from %s\n", ntp_server_);
}

void WifiMgr::drainWifiEvents() {
  WifiEvNote note;
  while (popWifiEvent(note)) {
    DLOG.printf("[WIFI] WIFI_EVENT %u %s reason %u, internal free %u, largest %u\n",
                unsigned(note.ev), WiFi.eventName(arduino_event_id_t(note.ev)), unsigned(note.reason),
                unsigned(note.free_heap), unsigned(note.largest));
  }
  uint16_t dropped = 0;
  portENTER_CRITICAL(&g_ev_mux);
  dropped = g_ev_dropped;
  g_ev_dropped = 0;
  portEXIT_CRITICAL(&g_ev_mux);
  if (dropped) DLOG.printf("[WIFI] WIFI_EVENT log dropped %u events\n", unsigned(dropped));
}

void WifiMgr::finishMinimalConnect() {
  drainWifiEvents();
  minimal_ok_ = WiFi.status() == WL_CONNECTED;
  const uint16_t reason = g_min_reason ? g_min_reason : g_reason;
  g_min_recording = false;
  logWifiHeap("minimal test end");
  if (minimal_ok_) {
    state_ = State::Connected;
    snprintf(minimal_result_, sizeof(minimal_result_), "Connected");
    const int ki = findKnown(cur_ssid_);
    minimal_save_ = last_input_.ssid[0] && strcmp(last_input_.ssid, cur_ssid_) == 0 &&
                    (ki < 0 || strcmp(known_[ki].pass, cur_pass_) != 0);
    if (minimal_save_) {
      pending_ = last_input_;
      pending_.rung = 0;
    }
    DLOG.printf("[WIFI] minimal test: Connected, IP %s, after %lu ms\n",
                WiFi.localIP().toString().c_str(), (unsigned long)(millis() - connect_ms_));
  } else {
    state_ = State::Failed;
    snprintf(minimal_result_, sizeof(minimal_result_), "Failed (reason %u)", unsigned(reason));
    failReason(err_, sizeof(err_));
    if (!err_[0]) copyStr(err_, sizeof(err_), minimal_result_);
    DLOG.printf("[WIFI] minimal test: %s, status %d, associated %d, after %lu ms\n",
                minimal_result_, int(WiFi.status()), int(g_associated), (unsigned long)(millis() - connect_ms_));
  }
  WiFi.setAutoReconnect(false);
  if (!minimal_ok_ && WiFi.getMode() != WIFI_OFF) WiFi.disconnect(false);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  g_log_all_events = false;
  minimal_test_ = false;
  minimal_done_ = true;
  holdRadio(false);
  ++version_;
}

void WifiMgr::tick() {
  drainWifiEvents();
  if (minimal_test_) {
    const uint32_t now = millis();
    if (WiFi.status() == WL_CONNECTED || uint32_t(now - connect_ms_) >= kConnectTimeoutMs) {
      finishMinimalConnect();
    } else if (uint32_t(now - minimal_heap_ms_) >= 5000) {
      minimal_heap_ms_ = now;
      logWifiHeap("minimal waiting");
    }
    return;
  }
  if (!enabled_) return;
  // Driver failed for lack of internal RAM: do not retry init from the background.
  // A user Scan calls wifiEnsureDriver(..., true) and may try again.
  if (wifiDriverLowMem() && !scan_pending_ && !scanning_) return;
  const uint32_t now = millis();
  // Pending user scan: retry starting it (radio busy, connecting, or just switched on).
  if (scan_pending_ && int32_t(now - scan_retry_ms_) >= 0) {
    if (state_ == State::Connecting && auto_conn_) {
      WiFi.disconnect(false);
      state_ = State::Idle;
      auto_conn_ = false;
    }
    if (false) {
    } else {
      ++scan_attempts_;
      if (wifiDriverLowMem()) {
        scan_pending_ = false;
        n_nets_ = 0;
        last_scan_ = ScanResult::Failed;
        scan_user_ = false;
        scan_for_auto_ = false;
        snprintf(scan_err_, sizeof(scan_err_), "Wi-Fi couldn't start: low memory");
        if (state_ != State::Connecting) holdRadio(false);
        DLOG.println("[WIFI] couldn't start: low memory");
      } else if (tryStartScan()) {
        scan_pending_ = false;
      } else if (!wifiscan::shouldRetry(scan_attempts_) && scan_user_ && blockingScanFallback()) {
        scan_pending_ = false;
        scan_user_ = false;
        scan_for_auto_ = false;
        scan_err_[0] = 0;
        last_scan_ = n_nets_ ? ScanResult::Ok : ScanResult::Empty;
        if (state_ != State::Connecting) holdRadio(false);
        DLOG.printf("[WIFI] blocking scan found %d networks\n", n_nets_);
      } else if (!wifiscan::shouldRetry(scan_attempts_)) {
        scan_pending_ = false;
        n_nets_ = 0;
        last_scan_ = ScanResult::Failed;
        scan_user_ = false;
        scan_for_auto_ = false;
        if (state_ != State::Connecting) holdRadio(false);
        DLOG.println("[WIFI] scan failed: could not start after retries");
      } else {
        scan_retry_ms_ = now + wifiscan::kRetryGapMs;
      }
    }
    ++version_;
  }
  if (scanning_) {
    const int n = WiFi.scanComplete();
    const wifiscan::Poll p = wifiscan::classifyPoll(n);
    const bool timed_out = scan_user_ && (now - scan_start_ms_) > wifiscan::kScanTimeoutMs;
    if (p == wifiscan::Poll::Running && timed_out) {
      esp_wifi_scan_stop();
      WiFi.scanDelete();
      n_nets_ = 0;
      DLOG.println("[WIFI] scan timed out");
      const bool user = scan_user_;
      finishScan(false);
      if (!user && scan_for_auto_) {
        scan_for_auto_ = false;
        autoFailed("scan timed out");
      }
    } else if (p != wifiscan::Poll::Running) {
      const bool failed = p == wifiscan::Poll::Failed;
      if (failed && scan_user_ && !scan_err_[0]) snprintf(scan_err_, sizeof(scan_err_), "scan did not finish");
      if (failed && scan_user_ && wifiscan::shouldRetry(scan_attempts_)) {
        // Failed user scan: try again instead of showing an empty list.
        scanning_ = false;
        WiFi.scanDelete();
        scan_pending_ = true;
        scan_retry_ms_ = now + wifiscan::kRetryGapMs;
        ++version_;
        DLOG.printf("[WIFI] scan failed (ret %d), retrying (%d of %d)\n", n, scan_attempts_,
                    wifiscan::kMaxAttempts);
      } else {
        if (failed && scan_user_ && blockingScanFallback()) {
          scanning_ = false;
          scan_user_ = false;
          scan_err_[0] = 0;
          last_scan_ = n_nets_ ? ScanResult::Ok : ScanResult::Empty;
          if (state_ != State::Connecting) holdRadio(false);
          ++version_;
          DLOG.printf("[WIFI] blocking scan found %d networks\n", n_nets_);
        } else {
        static wifiscan::Ap* tmp = static_cast<wifiscan::Ap*>(heap_caps_calloc(kMaxNets, sizeof(wifiscan::Ap), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!tmp) tmp = static_cast<wifiscan::Ap*>(heap_caps_calloc(kMaxNets, sizeof(wifiscan::Ap), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        int nt = 0;
        for (int i = 0; tmp && i < n && !failed; ++i) {
          wifiscan::Ap e{};
          const String ss = WiFi.SSID(i);
          snprintf(e.ssid, sizeof(e.ssid), "%s", ss.c_str());
          const uint8_t* bs = WiFi.BSSID(i);
          if (bs) std::memcpy(e.bssid, bs, 6);
          e.rssi = int8_t(WiFi.RSSI(i));
          e.channel = uint8_t(WiFi.channel(i));
          e.secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
          e.auth = uint8_t(WiFi.encryptionType(i));
          nt = wifiscan::insertAp(tmp, nt, kMaxNets, e);
        }
        if (!failed || scan_user_) {
          n_nets_ = 0;
          for (int i = 0; i < nt; ++i) {
            Net& e = nets_[n_nets_++];
            copyStr(e.ssid, sizeof(e.ssid), tmp[i].ssid);
            std::memcpy(e.bssid, tmp[i].bssid, 6);
            e.hidden_ap = tmp[i].hidden;
            e.rssi = tmp[i].rssi;
            e.channel = tmp[i].channel;
            e.secure = tmp[i].secure;
            e.auth = tmp[i].auth;
            e.phy = tmp[i].phy;
            e.known = !e.hidden_ap && findKnown(e.ssid) >= 0;
          }
        }
        WiFi.scanDelete();
        DLOG.printf("[WIFI] scan: %d networks (%s, %lu ms)\n", n_nets_, failed ? "ERROR/timeout" : "ok",
                    (unsigned long)(millis() - scan_start_ms_));
        const bool auto_scan = scan_for_auto_;
        finishScan(!failed);
        if (auto_scan) {
          scan_for_auto_ = false;
          if (failed) autoFailed("scan failed");
          else if ((state_ == State::Idle || state_ == State::Failed) && !autoConnect())
            autoFailed("no saved network nearby");
        }
        }
      }
    }
  }
  const wl_status_t st = WiFi.status();
  if (ladder_wait_ && state_ == State::Connecting && int32_t(millis() - ladder_next_ms_) >= 0) {
    ladder_wait_ = false;
    startStaConnect();
    connect_ms_ = millis();
  }
  if (state_ == State::Connecting) {
    if (st == WL_CONNECTED) {
      state_ = State::Connected;
      auto_left_ = 0;
      try_last_ = false;
      err_[0] = 0;
      if (pending_save_) storePending();
      rememberRung();
      rememberLast(cur_ssid_);
      ++version_;
      DLOG.printf("[WIFI] connected to \"%s\", IP %s, %d dBm\n", cur_ssid_,
                  WiFi.localIP().toString().c_str(), int(WiFi.RSSI()));

      wifi_ap_record_t ap{};
      if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        DLOG.printf("[WIFI] AP auth %s (%u) ch %u bssid %02X:%02X:%02X:%02X:%02X:%02X phy %s%s%s\n",
                    wifiladder::authName(uint8_t(ap.authmode)), unsigned(ap.authmode), unsigned(ap.primary),
                    ap.bssid[0], ap.bssid[1], ap.bssid[2], ap.bssid[3], ap.bssid[4], ap.bssid[5],
                    ap.phy_11b ? "b" : "", ap.phy_11g ? "g" : "", ap.phy_11n ? "n" : "");
      }
      memLog("WiFi connected");
      if (ntp_on_) startNtp();
      preferWifiRadio(false);
      if (minimal_test_) { minimal_test_ = false; DLOG.println("[WIFI] minimal test finished"); }
      if (!scanning_ && !scan_pending_) holdRadio(false);
    } else if (!ladder_wait_ && (int32_t(millis() - connect_ms_) > int32_t(kConnectTimeoutMs) || st == WL_CONNECT_FAILED)) {
      // (fresh clock: connect() may have stamped connect_ms_ after `now` in this call)
      if (!minimal_test_ && (wifiladder::shouldAdvance(g_reason) || g_reason == 0 || g_reason == 205) && ladder_.advance()) {
        DLOG.printf("[WIFI] connect failed (reason %u) on try %d/%d, next rung %d (%s)\n",
                    unsigned(g_reason), ladder_try_, wifiladder::kRungs, ladder_.rung(),
                    wifiladder::rungName(ladder_.rung()));
        g_reason = 0;
        esp_wifi_disconnect();
        ladder_wait_ = true;
        ladder_next_ms_ = millis() + 400;
        ++version_;
        return;
      }
      failReason(err_, sizeof(err_));
      DLOG.printf("[WIFI] could not connect to \"%s\": %s (reason %u, status %d)\n", cur_ssid_, err_,
                  unsigned(g_reason), int(st));
      if (pending_save_) DLOG.printf("[WIFI] \"%s\" is NOT saved (the connection did not succeed)\n", cur_ssid_);
      pending_save_ = false;
      wipe(pending_.pass, sizeof(pending_.pass));
      WiFi.disconnect(false);
      state_ = State::Failed;
      ++version_;
      if (auto_conn_) autoFailed("could not connect");
      preferWifiRadio(false);
      if (minimal_test_) { minimal_test_ = false; DLOG.println("[WIFI] minimal test finished"); }
      if (!scanning_ && !scan_pending_ && !auto_conn_) holdRadio(false);
    }
  } else if (state_ == State::Connected && st != WL_CONNECTED) {
    DLOG.printf("[WIFI] the connection to \"%s\" is lost (reason %u)\n", cur_ssid_, unsigned(g_reason));
    if (ntp_started_) {
      sntp_stop();
      ntp_started_ = false;
    }
    state_ = State::Idle;
    auto_left_ = kAutoTries;  // connection lost: 6 new attempts, the same network first
    try_last_ = true;
    next_auto_ms_ = now + 5000;
    ++version_;
  }
  // Auto connect: scan first, then the strongest saved network is chosen.
  if ((state_ == State::Idle || state_ == State::Failed) && n_known_ && !scanning_ &&
      auto_left_ > 0 && int32_t(millis() - next_auto_ms_) >= 0) {
    --auto_left_;
    // First the last connected network directly (it is at the top of wifi.txt), then scan and
    // the strongest saved network.
    if (try_last_) {
      try_last_ = false;
      DLOG.printf("[WIFI] auto connect: trying the last connected network \"%s\" first\n", known_[0].ssid);
      connect(known_[0].ssid, known_[0].pass, known_[0].hidden, false);
      auto_conn_ = true;
      return;
    }
    scan_for_auto_ = true;
    startScan();
    if (!scanning_) {
      scan_for_auto_ = false;
      autoFailed("scan could not start");
    }
  }
  if (g_ntp_synced) {
    g_ntp_synced = false;
    ntp_ms_ = now ? now : 1;
    const bool used = wallclock::set(uint32_t(time(nullptr)), wallclock::Ntp);
    DLOG.dbg("[WIFI] NTP time received%s\n", used ? "" : " (the GPS time takes precedence)");
    ++version_;
  }
}

const char* WifiMgr::stateText() const {
  switch (state_) {
    case State::Off: return "turned off";
    case State::Idle: return "not connected";
    case State::Connecting: return "connecting";
    case State::Connected: return "connected";
    case State::Failed: return "could not connect";
  }
  return "";
}

int WifiMgr::rssi() const { return state_ == State::Connected ? int(WiFi.RSSI()) : 0; }

void WifiMgr::ipText(char* out, int n) const {
  if (state_ != State::Connected) {
    snprintf(out, n, "-");
    return;
  }
  snprintf(out, n, "%s", WiFi.localIP().toString().c_str());
}



void WifiMgr::importWifiFile() {
  const char* path = "/sd/dualmesh/wifi_import.txt";
  FILE* f = fopen(path, "r");
  if (!f) return;
  char ssid[64] = {};
  char pass[96] = {};
  if (!fgets(ssid, sizeof(ssid), f)) { fclose(f); return; }
  fgets(pass, sizeof(pass), f);
  fclose(f);
  auto trim = [](char* s) {
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
  };
  trim(ssid);
  trim(pass);
  if (!ssid[0]) return;
  int i = findKnown(ssid);
  if (i < 0 && n_known_ < kMaxKnown) i = n_known_++;
  if (i < 0) i = kMaxKnown - 1;
  copyStr(known_[i].ssid, sizeof(known_[i].ssid), ssid);
  copyStr(known_[i].pass, sizeof(known_[i].pass), pass);
  known_[i].hidden = false;
  save();
  if (remove(path) != 0) rename(path, "/sd/dualmesh/wifi_import.txt.done");
  DLOG.printf("[WIFI] imported %s from wifi_import.txt (SSID length %u)\n", ssid, unsigned(strlen(ssid)));
  connect(known_[i].ssid, known_[i].pass, false, false);
}

void WifiMgr::startMinimalTest() {
  char ssid[33] = "";
  char pass[65] = "";
  bool hidden = false;
  bool manual = false;
  if (last_input_.ssid[0]) {
    copyStr(ssid, sizeof(ssid), last_input_.ssid);
    copyStr(pass, sizeof(pass), last_input_.pass);
    hidden = last_input_.hidden;
    manual = true;
  } else if (n_known_) {
    copyStr(ssid, sizeof(ssid), known_[0].ssid);
    copyStr(pass, sizeof(pass), known_[0].pass);
    hidden = known_[0].hidden;
  } else if (cur_ssid_[0]) {
    copyStr(ssid, sizeof(ssid), cur_ssid_);
    copyStr(pass, sizeof(pass), cur_pass_);
  } else {
    copyStr(minimal_result_, sizeof(minimal_result_), "Failed (reason 0)");
    DLOG.println("[WIFI] minimal test: no credentials");
    return;
  }

  minimal_test_ = true;
  minimal_ok_ = false;
  minimal_save_ = false;
  minimal_result_[0] = 0;
  // Cancel any normal connection attempt or scan bookkeeping without writing settings.
  pending_save_ = false;
  wipe(pending_.pass, sizeof(pending_.pass));
  ladder_wait_ = false;
  scanning_ = false;
  scan_pending_ = false;
  scan_user_ = false;
  scan_for_auto_ = false;
  auto_conn_ = false;
  auto_left_ = 0;
  if (ntp_started_) { sntp_stop(); ntp_started_ = false; }
  enabled_ = true;

  copyStr(cur_ssid_, sizeof(cur_ssid_), ssid);
  copyStr(cur_pass_, sizeof(cur_pass_), pass);
  err_[0] = 0;
  state_ = State::Connecting;
  {
    char classes[65];
    describePassword(pass, pass_summary_, sizeof(pass_summary_), classes, sizeof(classes));
    DLOG.printf("[WIFI] minimal test: %s; SSID length %u; classes %s\n", pass_summary_, unsigned(strlen(ssid)), classes);
  }
  logWifiHeap("minimal test start");

  g_log_all_events = true;
  g_min_recording = false;
  WiFi.persistent(false);
  // Do not stop the driver. WiFi.mode(WIFI_OFF) deinitializes it and left scan/connect
  // unable to finish on v3.3.1.
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) {
    esp_wifi_scan_stop();
  }
  WiFi.scanDelete();
  scanning_ = false;
  if (WiFi.getMode() != WIFI_STA && WiFi.getMode() != WIFI_AP_STA) {
    if (!wifiEnsureDriver("minimal test", true)) {
      snprintf(minimal_result_, sizeof(minimal_result_), "Failed (reason 0)");
      copyStr(err_, sizeof(err_), "Wi-Fi couldn't start: low memory");
      state_ = State::Failed;
      g_log_all_events = false;
      minimal_done_ = true;
      DLOG.println("[WIFI] minimal test: Wi-Fi couldn't start");
      return;
    }
  }
  if (WiFi.status() == WL_CONNECTED || WiFi.status() == WL_IDLE_STATUS || state_ == State::Connecting) {
    WiFi.disconnect(false);
    delay(150);
  }

  WiFi.setScanMethod(WIFI_FAST_SCAN);  // Arduino default, used by SquachWatch
  WiFi.setAutoReconnect(true);         // Arduino default
  g_reason = 0;
  g_min_reason = 0;
  g_associated = false;
  g_min_recording = true;

  logWifiHeap("minimal before WiFi.begin");
  const wl_status_t st = WiFi.begin(ssid, pass[0] ? pass : nullptr);
  logWifiHeap("minimal after WiFi.begin");
  DLOG.printf("[WIFI] minimal: begin status %d, mode %d, auto reconnect %d\n",
              int(st), int(WiFi.getMode()), int(WiFi.getAutoReconnect()));
  connect_ms_ = millis();
  minimal_heap_ms_ = connect_ms_;
  minimal_test_ = true;
  minimal_done_ = false;
  state_ = State::Connecting;
  ++version_;
  wipe(pass, sizeof(pass));
}

void WifiMgr::finishMinimalTest() {
  if (!minimal_ok_) return;
  if (minimal_save_) {
    pending_save_ = true;
    storePending();
    minimal_save_ = false;
  }
  rememberLast(cur_ssid_);
  if (ntp_on_) startNtp();
}

}  // namespace dm
