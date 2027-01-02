# Changelog

What is added, changed and fixed in each DualMesh firmware release. The newest version is at the
top. A release is only built when its version has a section here (`tools/release.py check`).

## [3.3.2] - 2027-01-02

### Fixed
- Wi-Fi scan could stop with "scan did not finish" after Test connect (minimal). That test turned the Wi-Fi driver off and started it again, and it blocked the main loop for up to 20 seconds, so a running scan was not collected.
- The minimal test no longer turns the driver off. It disconnects and calls plain WiFi.begin. The main loop keeps running, so scan results and the connection are checked while the test runs. Only the LoRa radio task and SD log writes are paused.
- Wi-Fi event lines are queued by the event task and printed from the main loop, so they are not lost if the event task cannot print them.

## [3.3.1] - 2027-01-02

### Fixed
- Test connect (minimal) no longer requires a saved network. It uses the most recent manually entered or selected network kept in RAM, otherwise a saved network, and asks for the SSID and password if neither exists. The test is also available as the second row of the WiFi networks screen, including after a failed normal connect.

### Changed
- The minimal test restarts the Wi-Fi driver and uses the same plain connection as SquachWatch: default hostname, no protocol or coexistence changes, no PMF/SAE edits, persistent(false), and default auto reconnect. It waits up to 20 seconds while LoRa, SD writes and LVGL are paused, and logs heap and every Wi-Fi event with its reason.
- The minimal test shows a full-screen result: "Connected" with the IP address, or "Failed (reason N)".
- Rung 0 of the normal connect ladder no longer sets a hostname or changes the Wi-Fi protocol or coexistence. The firmware now keeps the Arduino default hostname instead of task-deck.

## [3.3.0] - 2027-01-02

### Removed
- Follower alerts, the Detector screen, the detector Track screen, My Devices, the background detector, the follower banner, and the Settings entries for follower alerts, My Devices and the background detector are no longer built. Old settings keys are ignored. RF Scan stays. More now has Channels, Share Location, GPS & Compass, Tracks and RF Scan.

### Added
- Before connecting, the Wi-Fi screen shows password length and counts of letters, digits, symbols and capitals. The serial log prints the same counts, the SSID length, and the password as character classes only. The password itself is not printed.
- If /sd/dualmesh/wifi_import.txt exists at boot or when the Wi-Fi screen opens, line 1 is the SSID and line 2 is the password. Only CR/LF are trimmed. The network is saved and joined, then the file is deleted or renamed to wifi_import.txt.done.
- Settings > WiFi has Test connect (minimal). It suspends the LoRa radio task, pauses SD log writes and LVGL refresh, and starts one plain WiFi.begin with no ladder retries. The serial log records internal heap at each connect step and on Wi-Fi events. The password itself is never printed.

## [3.2.5] - 2027-01-02

### Fixed
- **Pressing Connect crashed the T-Deck.** The backtrace decodes to pm_set_sleep_type, called from wifi_set_ps_process. v3.2.4 called WiFi.setSleep(false) when a connection started. ESP-IDF aborts there when Wi-Fi modem sleep is turned off while Bluetooth is enabled. The detector starts the Bluetooth controller even when the phone Bluetooth setting is off. Connect no longer disables modem sleep. Coexistence still prefers Wi-Fi, and BLE advertising is paused only when that BLE stack is started and its advertising object exists.
- The boot log now says T.A.S.K. Deck instead of DualMesh, and the app description uses the same name.

### Added
- One-time prompt "Switch Meshtastic to US?" when Meshtastic is EU_868 and either the MeshCore preset is USA or the GPS fix is in North America. Yes saves US and restarts. No leaves EU_868. The answer is remembered.
- Settings > Radios now has big buttons for Meshtastic region and MeshCore preset. The Meshtastic region list starts with US.
- The map screen has a bottom-right Menu button (78 x 44) and a "Menu" hint. With no map packs, a centered Download maps button opens the download chooser. Settings has a Maps tile that opens the same chooser.
- The existing Meshtastic Region setting is also under Settings, second page, Meshtastic tile, Region.

## [3.2.4] - 2027-01-02

### Fixed
- **Starlink Wi-Fi failed with "Router rejected auth (reason 2)".** The same T-Deck Plus joins that network, including the main dual-band SSID, when SquachWatch is installed. SquachWatch and upstream DualMesh both use Arduino-ESP32 2.0.14 and a plain WiFi.mode(WIFI_STA) + WiFi.begin(ssid, pass). v3.2.1 through v3.2.3 changed the minimum security to WPA and, from v3.2.3, rewrote PMF and SAE settings after WiFi.begin(..., false).
- The first connect attempt is now that plain path: no setMinSecurity, no PMF/SAE edits. If it fails with reason 2 (AUTH_EXPIRE), 15, 204, 202, 205, or a timeout, the firmware tries the next method and shows "Connecting ... (try N/5)". Later methods: PMF capable with SAE both, SAE hunt-and-peck, WPA2-PSK with PMF off, and lock to the scanned BSSID and channel. The method that succeeds is stored as a fourth field in /sd/dualmesh/wifi.txt and tried first next time.
- While connecting, coexistence prefers Wi-Fi (ESP_COEX_PREFER_WIFI), Wi-Fi modem sleep is off, and MeshCore/Meshtastic BLE advertising is paused without dropping an existing phone connection. Detector BLE scans stay paused by the existing radio hold. Those settings are restored after success, failure, disconnect, or turning Wi-Fi off.
- The scan list shows the AP security (WPA2, WPA2/WPA3, WPA3, and so on). The serial log prints auth mode, channel and BSSID for each connect try, and after a successful join also the AP PHY modes (b/g/n).

## [3.2.3] - 2027-01-02

### Fixed
- **WPA3/SAE settings were discarded before connecting.** Arduino-ESP32 2.0.14 WiFi.begin() rebuilds the station config from zero, so the PMF and SAE password-element settings written before begin() were lost. The firmware now calls WiFi.begin(ssid, pass, 0, nullptr, false), reads the config back, sets PMF capable but not required, sae_pwe_h2e = WPA3_SAE_PWE_BOTH and minimum auth WPA2, writes it with esp_wifi_set_config, then calls esp_wifi_connect(). Arduino auto-reconnect stays off; the firmware still reconnects itself.
- **Disconnect reasons were labeled "Wrong password".** Only reason 202 (AUTH_FAIL) is shown as "Wrong password or security mismatch". Reasons 15 and 204 are "Handshake timed out (check password / move closer)" and are retried once automatically. Reason 2 is "Router rejected auth". The error line always ends with "(reason N)".
- **Missing password symbols.** Shift+Sym types the printable ASCII characters that the Sym layer did not have: % & ^ = < > [ ] { } | \ ~ and backtick. The password field still shows the typed text unmasked, and the password screen shows a Shift+Sym hint.

## [3.2.2] - 2027-01-02

### Fixed
- **Wi-Fi scan failed every time** (esp_wifi_init 257, ESP_ERR_NO_MEM): the Wi-Fi driver could not allocate internal RAM, so the scan never started. v3.2.0 added the follower/detector tables, which raised static internal RAM from 63.5% (208,240 bytes, v3.1.0) to 70.7% (231,704 bytes, v3.2.1). The detector object grew by 13,928 bytes and two 4,096-byte ignore-list buffers were added.
- The detector manager, UI, keyboard layouts, US map download state, RF Scan and shared map points, plus the detector ignore-list buffers, the keyboard layout read buffer and the Wi-Fi scan scratch buffers, now live in the 8 MB PSRAM. Static internal RAM is 48.4% (158,552 bytes).
- The serial log prints internal free RAM and the largest free internal block at boot and before the Wi-Fi driver starts.
- If the Wi-Fi driver still cannot start, the Wi-Fi screen says "Wi-Fi couldn't start: low memory". Background detector and RF Scan retries wait 60 s instead of retrying about every 5 s, and a user scan does not retry init in a tight loop.
- v3.2.2 no longer changes the Wi-Fi country. The default already scans channels 1-13, which includes the US channels 1-11.

## [3.2.1] - 2027-01-02

### Fixed
- **Wi-Fi network scan showed no networks**: the Wi-Fi screen, the detector/follower background scan (on by default in v3.2.0 because Follower alerts are enabled by default) and the RF Scan Wi-Fi tab share one async Wi-Fi scan. If another scan was already running, the Wi-Fi screen treated "scan running" as "my scan started", and when the detector collected and deleted that scan's results the Wi-Fi screen saw a failure (-2) and showed an empty list. The detector could also adopt the Wi-Fi screen's own scan and delete its results.
- While the Wi-Fi screen scans or connects, it now has exclusive use of the 2.4 GHz radio: detector/follower Wi-Fi sniffing (promiscuous mode), detector Wi-Fi and BLE scans, and RF Scan Wi-Fi scans are paused, then resumed.
- A scan that cannot start or fails is retried (up to 3 attempts) and has a 15 s timeout; failures now show "Scan failed. Click Scan to retry." instead of an empty list.
- Stopping the detector no longer switches off Wi-Fi that the user turned on.

### Changed
- Results are sorted strongest first; hidden networks are listed as "(hidden) xx:xx:xx" and ask for the network name when selected.
- When nothing is found the screen says "No 2.4 GHz networks found" and notes that 5 GHz-only networks cannot be seen.
- "Connect to hidden network ..." is now "Enter network name manually ..." (keyboard entry of any network name).
- Wi-Fi country set to US (channels 1-11). Connecting accepts WPA/WPA2/WPA3, uses PMF capable but not required, SAE hunt-and-peck and hash-to-element, and scans all channels when connecting (Starlink 2.4 GHz, WPA2/WPA3 mixed or WPA3).

## [3.2.0] - 2027-01-02

### Added
- **Follower alerts (T.A.S.K. Deck)**:
  - Automatic GPS movement detection (>1.5 mph sustained 10 s or >150 m displacement in 5 min) and place-clustered follower scoring (default Medium: >=3 places >=150 m apart, >=500 m span, >=10 min within a rolling 60-min window; no alerts without a valid GPS fix).
  - Non-blocking Home banner + More badge, full "Possible follower" alert popup (opens with Details focused), north-up GPS breadcrumb trail + sighting table + Track button, Send confirmation (defaults to **Public** on both Meshtastic and MeshCore, opens with Cancel focused), and Alert Sent screen with optional 5-min location resend toggle (off by default, auto-stops after 30 min).
  - **My Devices** ignore list persisted on SD (`/sd/dualmesh/detector/my_devices.txt`) with **Learn my devices (2 min)** stationary scan + review step before saving, reachable from Detector and Settings.
  - **Follower alert settings** (Settings > System > Follower alerts): On/Off, Sensitivity (Low/Medium/High), Minimum places/distance, **Send alerts to** (Public / Team / Contacts, saved in `settings.ini`), Time window, Auto-send (off by default), and Alert sound (short sharp rising triple beep).
  - Tighter rotating-MAC grouping for Apple Find My and Samsung SmartTag advertisements (rejects ambiguous multi-candidate merges; short Find My frames no longer collide).

## [0.1.14] - unreleased

### Added
- Family (Settings > Family), over a private channel on both networks:
  - **Follow me**: shares your position every 15-300 s (default 30) for a set time, then turns off.
  - **Child**: sends the position all the time; with a child PIN the Family settings, the GPS, the
    networks and Reset are locked until the PIN is typed under "Unlock (PIN)".
  - **Parent**: watches the children (Meshtastic node ids) and alarms when one is further away than
    the set distance (two reports in a row, GPS accuracy included) or has not been heard for N minutes.
  - **Alarm**: a full-screen alarm over everything with an alarm tone in the speaker (new I2S speaker
    driver; "Alarm volume" 0-10), until Enter, a click or a tap; it sounds again after 2 min while it
    lasts and goes away when all children are back. "Test alarm" plays it.
  - **Family status**: the mode, the children (distance, last heard) and the devices heard on the
    channel; a click makes one a child.
  On Meshtastic the position is a normal Position on the channel (the Meshtastic app shows it too); on
  MeshCore a channel datagram that other apps do not show. The interval is stretched to stay under 10 %
  airtime. Not a replacement for supervision: radio range and GPS indoors can fail.

## [0.1.13] - 2026-12-13

### Fixed
- Touch: dragging a finger now scrolls the Channel and Contact lists, Settings, the subscreens and the
  gear menu (before, only the chat scrolled). The list moves with the finger; a drag never changes a
  setting's value.
- The battery icon in the tab bar changes at once when USB is plugged in or out (before: up to
  20 s later).

## [0.1.12] - 2026-12-12

### Added
- Quick replies: the chat's gear menu starts with three replies (default "OK", "On my way", "Where?"
  in the screen language), sent at once; your own under Settings > Messages > Quick reply 1-3
  (`-` hides one). Text you have typed stays in the input.
- Settings > Status > SOS: start or stop SOS from the menu, with the same confirmation as holding the
  trackball (only Enter confirms).
- A battery icon at the right end of the tab bar with the level in % inside ("USB" on external
  power, red at 15 % or less); a tap opens the status screen.
- Battery in percent (a LiPo curve) on the status screen and in the MQTT status (`batt_pct`, 101 =
  external power); Meshtastic telemetry uses the same curve.
- MeshCore DM without a receipt: a line in the conversation explains why it usually happens (the
  other node does not have you as a contact, or has an old key), and the DM's gear menu has
  "Send advert".
- A build check for pull requests (firmware, size, host tests) on GitHub's servers.

### Changed
- The MC/MT tags in the contact and channel lists are shown in the network's color (MeshCore light
  blue, Meshtastic green, as in Settings).
- The chat's gear stays visible while a short message (e.g. "sent") is shown.

### Fixed
- Meshtastic DMs: a DM that another node was heard relaying, but whose receipt (ACK) never came back,
  now shows "sent to mesh" instead of "FAILED", as the Meshtastic app does.

### Credits
- The ideas for these changes came from @lburrowes's fork
  ([dualmeshui](https://github.com/lburrowes/dualmeshui)) – thank you! (The code is written here.)

## [0.1.11] - 2026-12-07

### Added
- Settings > MeshCore > "Path hash size" (auto/1/2/3): bytes per repeater in the path of what we send
  as flood. auto = the MeshCore preset's value, otherwise 1.

### Fixed
- The path hash size chosen in the MeshCore app (or by its preset) was accepted but ignored: every
  flood was sent with 1-byte hashes. Now the app's choice is saved, used at once for all floods
  (messages, adverts, ACKs, requests), and reported back to the app.

### Supporters
- James Osborn – thank you for the donation and support!

## [0.1.10] - 2026-12-05

### Added
- Alt + letter types a symbol in every language, like AltGr on a PC: Alt+E €, Alt+L £, Alt+Y ¥,
  Alt+C ©, Alt+R ®, Alt+T ™, Alt+D °, Alt+S §, Alt+M µ, Alt+X ×, Alt+P ±; the bar shows the key's
  other symbols (e.g. Alt+E: € ¢ £ ¥). On an older keyboard in character mode (Alt cannot be read)
  the symbols are in the letter's bar instead (e: € ¢ £ ¥).

### Changed
- The special characters on letters now follow the screen language: Danish gives å æ ø, English gives
  none, so no Danish bar pops up in English. The setting "Keyboard layouts" is replaced by "Extra
  characters" (empty by default) for another language's characters, e.g. `de` or `latin`.

### Fixed
- Typed text was run through the screen translation: in Danish a single typed "E" showed as "Ø" (east)
  until the next letter. The input line and typed setting values (names) are now shown as typed.
- A tab with unread messages (e.g. "Channel*") was shown in English even when the screen language is
  Danish; it switched to "Kanal" only after the messages were read.

## [0.1.9] - 2026-11-30

### Changed
- The firmware file now says what it is: its built-in app name is "DualMesh" with the firmware
  version (before, like every Arduino app, "arduino-lib-builder"). Tools such as esptool and
  launchers can use it to recognize a DualMesh update.

### Fixed
- Hardening (found by a Semgrep scan): the MQTT bridge's JSON and log lines built in parts can no
  longer write past their buffer, even with texts and names far longer than real ones; the MQTT
  buffer is also larger. No real message was long enough to hit it.

## [0.1.8] - 2026-11-29

### Added
- Settings > System > "Debug log": a detailed log for troubleshooting (statistics every 10 s, every
  received packet, message texts and positions) and a list of the settings. Private settings (names,
  channel names, servers, passwords, PINs, keys) are never written to the log.

### Changed
- The log is minimal by default: boot information, events, errors and a status line every 10 minutes.
  Message texts and positions are only logged with the debug log on.
- Downloads (map packs, languages, firmware updates, Opencaching) wait while another secure connection
  is being set up, so two at once can no longer run the memory low.
- English is now the firmware's source language: all screen texts, log lines and the serial
  monitor are English, and Danish is a built-in translation (Settings > System > Language).
  Saved settings with Danish values (for example "præcis") are converted automatically.
- Serial monitor confirmation words are now YES, STORAGE and FORMAT.
- The firmware is about 69 KB smaller (unused parts of the graphics library are left out), so it
  fits in the app partition again when installed under a launcher.
- Bug reports use the new "Bug report" issue template; the report page reads logs from both
  this and older firmware.

### Fixed
- The map only used two or three map packs at a time; the rest were silently skipped, so moving
  from one pack's area into the next could show an empty map. The map now knows every pack on
  the SD card (up to 4096) and opens the ones that cover what is on screen (up to four at a
  time), so a whole country in many packs works as one map.

## [0.1.7] - 2026-11-28

### Fixed
- Keyboard typed garbage on some T-Deck Plus units: one key press gave a string of wrong
  characters (for example "b" gave "W SZGCF"), so a WiFi password could not be typed. The
  keyboard firmware on these units does not support the raw mode DualMesh uses; DualMesh now
  detects this on the first key press and switches to character mode by itself. (#1, #3)

### Changed
- The language setting is called "Language" (and "Sprog" in Danish) instead of
  "Sprog / Language"; it follows the chosen language like all other settings.

## [0.1.6] - 2026-11-24

### Fixed
- Under the T-Deck Launcher, *Restart now* after a firmware update was saved on the SD card
  started DualMesh again instead of the Launcher. It now restarts into the Launcher, so the new
  firmware can be installed right away.

## [0.1.5] - 2026-11-24

### Added
- Map packs for the whole world: *Get map packs* now opens a catalog in layers
  (continent > country > packs). New countries appear as they are made, starting with the
  countries closest to Denmark.
- Partially downloaded map packs can be deleted: click a pack marked "% downloaded" in
  *Get map packs* and choose *Resume download* or *Delete from SD card*. *Map packs* on the
  map also lists partial files, so you can delete those that are no longer in the catalog.
- Update notice: when WiFi connects (also right after start-up), DualMesh checks GitHub for a
  newer firmware. If there is one, a pop-up offers *Update now* (opens *Update firmware*) or
  *Later*. If you already have the newest, nothing is shown. Checked once per start and every
  24 hours.

### Changed
- The map catalog is read from `maps/catalog.txt`. Firmware before 0.1.5 keeps using the old
  single list (`maps/index.txt`), which is no longer extended.

## [0.1.4] - 2026-11-23

### Fixed
- Map pack names: a pack could be shown with escape codes instead of letters (for example
  "FÃ¦r..."). The name now comes from the file name, so it matches the catalog.

## [0.1.3] - 2026-11-23

### Fixed
- Boot loop when Bluetooth was turned on with a long node name (more than 17 characters). The
  Bluetooth name is now shortened to fit the advertisement.

### Added
- The release includes `dualmesh-licenses.zip` with the license texts of everything built into
  the firmware.

## [0.1.2] - 2026-11-23

### Added
- Runs under bmorcelli's T-Deck Launcher, which is now detected. *Update firmware* then saves the
  new firmware on the SD card (checked with SHA-256), shows how to install it from the launcher and
  has a *Restart now* button.

### Changed
- The confirmation words follow the language setting (RESET, ERASE ALL, USE EFUSE); the Danish
  words still work.
- *Reset DualMesh* keeps your map packs.
- The *SD as USB drive* screen follows the language setting.

### Fixed
- Values on the right of sub-screens were cut off (for example the satellite line in GPS status).
- Numbers on the *SD as USB drive* screen were shown in Danish.

## [0.1.1] - 2026-11-23

### Fixed
- Downloads from GitHub (firmware updates, keyboard layouts, languages, map packs) failed because
  of the certificate chain and too little internal RAM. 0.1.0 cannot update itself: install 0.1.1
  or newer with the flash page.

## [0.1.0] - 2026-11-23

### Added
- First release: MeshCore and Meshtastic on one SX1262 radio with a time-sharing scheduler,
  channels, direct messages, contacts, maps with GPS, the MeshCore and Meshtastic apps over
  Bluetooth, MQTT bridge, SOS, encrypted storage on the SD card, firmware update over WiFi and
  downloads from GitHub.
