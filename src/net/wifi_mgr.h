// SPDX-License-Identifier: MIT
// DualMesh – WiFi (station): status, scanning, saved networks, hidden networks and
// time from NTP.
//
// Saved networks are on SD in /sd/dualmesh/wifi.txt (secret: "ssid<TAB>password<TAB>hidden"
// per line, the last connected at the top), not in the internal NVS (WiFi.persistent(false)).
// If WiFi is on (at boot, when WiFi is turned on, or when the connection is lost), the
// last connected network is tried directly first, then the strongest saved network
// nearby (hidden ones are tried directly): at most 6 attempts with 10 s in between, then it stops
// (the user's requirement 15 and 17 Nov 2026). If an attempt fails, the reason is in
// lastError() (wrong password, network not found, no IP ...). Scan/connect on the WiFi screen
// always works.
// Time: when connected, the time is fetched with SNTP (configTzTime) and set in the
// shared clock (wallclock, source NTP).
//
// Note: a WiFi beacon only has the router's uptime (TSF in µs), not a time of day,
// so the time cannot be read from networks we are not connected to.
// Runs in the loop() task.
#pragma once
#include <esp_err.h>
#include <cstddef>
#include <cstdint>
#include "wifi_ladder.h"

namespace dm {

class SdStore;

class WifiMgr {
 public:
  enum class State : uint8_t { Off, Idle, Connecting, Connected, Failed };
  struct Net {
    char ssid[33];
    int8_t rssi;
    uint8_t channel;
    bool secure;
    bool known;
    bool hidden_ap = false;    // AP does not broadcast its name (ssid is empty)
    uint8_t bssid[6] = {};
    uint8_t auth = 0;
    uint8_t phy = 0;
  };
  enum class ScanResult : uint8_t { None, Ok, Empty, Failed };
  struct Known {
    char ssid[33];
    char pass[65];
    bool hidden;
    uint8_t rung = 0;  // connect ladder rung that last succeeded
  };

  void begin(SdStore* store);
  void tick();
  // Turn on/off; persist = save in settings.ini (wifi_enabled).
  void setEnabled(bool on, bool persist);
  bool enabled() const { return enabled_; }
  void applySettings();  // wifi_ntp / ntp_server / timezone from settings.ini

  void startScan();
  bool scanning() const { return scanning_ || scan_pending_; }
  // Outcome of the latest user scan (for the WiFi screen messages).
  ScanResult lastScanResult() const { return last_scan_; }
  bool scanAttempted() const { return scan_attempted_; }
  // Why the latest user scan failed, e.g. "ESP_ERR_WIFI_STATE" (empty if none).
  const char* scanError() const { return scan_err_; }
  // The WiFi screen calls this when it closes: the detector / RF Scan get the radio back.
  void releaseRadio();
  // Called with true when a user scan or connect needs exclusive use of the 2.4 GHz radio,
  // and false when it is released (main wires this to the detector and RF Scan).
  using RadioHoldFn = void (*)(bool hold);
  void setRadioHoldFn(RadioHoldFn fn) { hold_fn_ = fn; }
  bool radioHeld() const { return radio_held_; }
  int netCount() const { return n_nets_; }
  const Net& net(int i) const { return nets_[i]; }
  uint32_t version() const { return version_; }  // changes on a new scan/status

  // Connect (and remember the network if remember - but only when the connection has succeeded).
  // hidden = the network does not broadcast its SSID.
  void connect(const char* ssid, const char* pass, bool hidden, bool remember);
  const char* passSummary() const { return pass_summary_; }
  void importWifiFile();
  void rememberInput(const char* ssid, const char* pass, bool hidden = false);
  bool hasMinimalCredentials() const { return last_input_.ssid[0] || n_known_ || cur_ssid_[0]; }
  void startMinimalTest();
  void finishMinimalTest();  // save a successful test after SD writes resume
  bool minimalTest() const { return minimal_test_; }
  bool takeMinimalDone() { const bool d = minimal_done_; minimal_done_ = false; return d; }
  bool minimalSucceeded() const { return minimal_ok_; }
  const char* minimalResult() const { return minimal_result_; }
  void disconnect();
  bool forget(const char* ssid);
  int knownCount() const { return n_known_; }
  const Known& known(int i) const { return known_[i]; }
  int findKnown(const char* ssid) const;

  State state() const { return state_; }
  const char* stateText() const;
  const char* ssid() const { return cur_ssid_; }
  int rssi() const;
  void ipText(char* out, int n) const;
  uint32_t lastNtpMs() const { return ntp_ms_; }  // millis() at the latest NTP sync (0 = never)
  // Why the latest attempt failed (at most 40 characters; empty = no error).
  const char* lastError() const { return err_; }
  int connectTry() const { return ladder_try_; }
  int connectTries() const { return wifiladder::kRungs; }

 private:
  void rememberLast(const char* ssid);  // move the connected network to the top of wifi.txt
  void failReason(char* out, size_t n) const;
  char err_[80] = "";
  void storePending();
  Known pending_ = {};        // network that is saved when the connection succeeds
  bool pending_save_ = false;
  bool try_last_ = false;  // next auto attempt: the last connected network directly
  void load();
  bool save();
  bool autoConnect();  // false = no saved network to try
  void startNtp();
  void applyRadioDefaults();
  void applyStaSecurity();
  void startStaConnect();
  char cur_pass_[65] = "";
  char pass_summary_[96] = "";
  bool minimal_test_ = false;
  bool minimal_done_ = false;
  uint32_t minimal_heap_ms_ = 0;
  void drainWifiEvents();
  void finishMinimalConnect();
  Known last_input_ = {};     // latest manual entry or scan selection, RAM only
  bool minimal_ok_ = false, minimal_save_ = false;
  char minimal_result_[64] = "";
  bool radio_pref_active_ = false;
  
  bool hs_retried_ = false;
  wifiladder::Ladder ladder_;
  int ladder_try_ = 0;
  bool ladder_wait_ = false;
  uint32_t ladder_next_ms_ = 0;
  void rememberRung();
  void preferWifiRadio(bool on);
  bool findScanAp(uint8_t bssid[6], uint8_t& channel, uint8_t& auth, uint8_t& phy) const;
  void holdRadio(bool hold);
  bool tryStartScan();  // one attempt; false = could not start (retry later)
  bool prepareRadioForScan();
  void setScanError(const char* step, esp_err_t e);
  bool blockingScanFallback();
  char scan_err_[64] = "";
  esp_err_t last_start_err_ = ESP_OK;
  void finishScan(bool ok);
  RadioHoldFn hold_fn_ = nullptr;
  bool radio_held_ = false;
  bool scan_pending_ = false;   // user asked for a scan, waiting to start / retrying
  bool scan_user_ = false;      // the running scan was asked for by the user
  int scan_attempts_ = 0;
  uint32_t scan_retry_ms_ = 0;
  ScanResult last_scan_ = ScanResult::None;
  bool scan_attempted_ = false;

  SdStore* store_ = nullptr;
  bool enabled_ = false, ntp_on_ = true, ntp_started_ = false;
  char ntp_server_[48] = "pool.ntp.org";
  State state_ = State::Off;
  bool scanning_ = false, scan_for_auto_ = false;
  static constexpr int kMaxNets = 24, kMaxKnown = 8;
  Net nets_[kMaxNets] = {};
  int n_nets_ = 0;
  Known known_[kMaxKnown] = {};
  int n_known_ = 0;
  char cur_ssid_[33] = "";
  uint32_t scan_start_ms_ = 0;
  uint32_t connect_ms_ = 0, next_auto_ms_ = 0, ntp_ms_ = 0, version_ = 1;
  static constexpr int kAutoTries = 6;
  static constexpr uint32_t kAutoGapMs = 10000;
  int auto_left_ = 0;  // automatic attempts left
  bool auto_conn_ = false;  // the running connection is an auto attempt
  void autoFailed(const char* why);
  int hidden_try_ = 0;  // next hidden network to try on auto connect
};

}  // namespace dm
