// SPDX-License-Identifier: MIT
// Modem sleep must stay enabled whenever the Bluetooth controller is running.
// Disabling it aborts in pm_set_sleep_type ("Should enable WiFi modem sleep when
// both WiFi and Bluetooth are enabled").
#pragma once

namespace dm {
namespace wifisleep {

// bleControllerOn: detector or phone BLE has started the controller.
// phoneConnected: a phone is connected over BLE.
// Connect must be allowed in all three cases, so modem sleep is never disabled.
inline bool mayDisableModemSleep(bool bleControllerOn, bool phoneConnected) {
  (void)bleControllerOn;
  (void)phoneConnected;
  return false;
}

}  // namespace wifisleep
}  // namespace dm
