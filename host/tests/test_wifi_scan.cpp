// Host tests for the Wi-Fi network scan logic (v3.2.1).
#include <cassert>
#include <cstdio>
#include <cstring>

#include "wifi_scan_logic.h"

using namespace dm::wifiscan;

static Ap mk(const char* ssid, int rssi, uint8_t last, bool secure = true) {
  Ap a{};
  std::snprintf(a.ssid, sizeof(a.ssid), "%s", ssid);
  a.bssid[0] = 0x02; a.bssid[5] = last;
  a.rssi = int8_t(rssi);
  a.channel = 6;
  a.secure = secure;
  return a;
}

int main() {
  // Start classification: RUNNING from our own start = started; RUNNING because another
  // scan was already running = busy (the v3.2 bug: this was treated as "our scan started").
  assert(classifyStart(false, kRunning) == StartResult::Started);
  assert(classifyStart(true, kRunning) == StartResult::Busy);
  assert(classifyStart(false, kFailed) == StartResult::Failed);
  assert(classifyStart(true, kFailed) == StartResult::Busy);

  // Poll classification: -2 is a failure, not "0 networks".
  assert(classifyPoll(kRunning) == Poll::Running);
  assert(classifyPoll(kFailed) == Poll::Failed);
  assert(classifyPoll(0) == Poll::Done);
  assert(classifyPoll(7) == Poll::Done);

  // Sorting strongest first, duplicates merged keeping the strongest.
  Ap list[8];
  int n = 0;
  n = insertAp(list, n, 8, mk("Home", -70, 1));
  n = insertAp(list, n, 8, mk("Cafe", -50, 2));
  n = insertAp(list, n, 8, mk("Home", -40, 3));  // stronger duplicate of Home
  n = insertAp(list, n, 8, mk("Home", -80, 4));  // weaker duplicate ignored
  n = insertAp(list, n, 8, mk("Weak", -90, 5));
  assert(n == 3);
  assert(std::strcmp(list[0].ssid, "Home") == 0 && list[0].rssi == -40);
  assert(std::strcmp(list[1].ssid, "Cafe") == 0);
  assert(std::strcmp(list[2].ssid, "Weak") == 0);

  // Hidden / empty SSIDs are kept, one per BSSID, and labelled sensibly.
  assert(ssidIsHidden(""));
  assert(ssidIsHidden(nullptr));
  assert(ssidIsHidden("   "));
  assert(!ssidIsHidden("Home"));
  n = insertAp(list, n, 8, mk("", -45, 9));
  n = insertAp(list, n, 8, mk("", -60, 10));
  n = insertAp(list, n, 8, mk("", -55, 10));  // same BSSID, stronger replaces
  assert(n == 5);
  int hidden = 0;
  for (int i = 0; i < n; ++i) hidden += list[i].hidden ? 1 : 0;
  assert(hidden == 2);
  for (int i = 1; i < n; ++i) assert(list[i - 1].rssi >= list[i].rssi);
  char lab[40];
  Ap h = mk("", -45, 9);
  h.hidden = true;
  apLabel(h, lab, sizeof(lab));
  assert(std::strncmp(lab, "(hidden) ", 9) == 0);
  apLabel(list[0], lab, sizeof(lab));
  assert(std::strcmp(lab, "Home") == 0);

  // Full list: weaker new entries dropped, stronger ones replace the weakest.
  Ap small[3];
  int m = 0;
  m = insertAp(small, m, 3, mk("A", -30, 1));
  m = insertAp(small, m, 3, mk("B", -50, 2));
  m = insertAp(small, m, 3, mk("C", -70, 3));
  m = insertAp(small, m, 3, mk("D", -80, 4));
  assert(m == 3 && std::strcmp(small[2].ssid, "C") == 0);
  m = insertAp(small, m, 3, mk("E", -40, 5));
  assert(m == 3);
  assert(std::strcmp(small[0].ssid, "A") == 0 && std::strcmp(small[1].ssid, "E") == 0 &&
         std::strcmp(small[2].ssid, "B") == 0);

  // Retry policy.
  assert(shouldRetry(1) && shouldRetry(2) && !shouldRetry(3) && !shouldRetry(4));
  assert(kScanTimeoutMs > 10000);  // longer than the Arduino async timeout (500 ms x 20)

  std::printf("test_wifi_scan: all passed\n");
  return 0;
}
