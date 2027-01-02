#include <cassert>
#include <cstdio>
#include "region_prompt.h"
#include "wifi_sleep_policy.h"
using namespace dm;
int main() {
  assert(regionprompt::shouldPrompt(false, "EU_868", "USA", false, 0, 0));
  assert(!regionprompt::shouldPrompt(true, "EU_868", "USA", false, 0, 0));
  assert(!regionprompt::shouldPrompt(false, "US", "USA", true, 400000000, -740000000));
  assert(regionprompt::shouldPrompt(false, "EU_868", "EU/UK (Narrow)", true, 407000000, -740000000));
  assert(!regionprompt::shouldPrompt(false, "EU_868", "EU/UK (Narrow)", true, 557000000, 120000000));
  assert(!regionprompt::shouldPrompt(false, "EU_868", "EU/UK (Narrow)", false, 407000000, -740000000));
  // BLE off, BLE on with no phone, BLE on with a phone: never disable modem sleep.
  assert(!wifisleep::mayDisableModemSleep(false, false));
  assert(!wifisleep::mayDisableModemSleep(true, false));
  assert(!wifisleep::mayDisableModemSleep(true, true));
  std::puts("test_region_prompt: all passed");
  return 0;
}
