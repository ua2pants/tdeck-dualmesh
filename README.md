# T.A.S.K. Deck

<p align="center">
  <img src="docs/assets/task-logo.png" alt="T.A.S.K. Deck Logo" width="160">
</p>

**T.A.S.K. Deck** is a custom MIT-licensed firmware for the **LilyGo T-Deck Plus** running **Meshtastic** and **MeshCore** concurrently on one SX1262 LoRa radio, with a big-touch-target UI, **Crossmesh** combined inbox, **915 MHz & Wi-Fi RF Scan**, and **US-by-State Offline Maps**. Follower alerts and the passive detector are not included in v3.3.0.

> **Flash directly in your browser (Android USB-C Chrome or Desktop Chrome/Edge):**
> **https://ua2pants.github.io/task-deck/flash/**

## Screen Previews

| Boot Splash | Home (Crossmesh) | US Maps by State |
|---|---|---|
| ![Splash](docs/flash/previews/preview_splash.png) | ![Home](docs/flash/previews/preview_home.png) | ![Theme picker](docs/flash/previews/preview_theme_picker.png) |

| State Pack Downloader | 915 MHz RF Scan | Wi-Fi |
|---|---|---|
| ![State Packs](docs/flash/previews/preview_us_state_packs.png) | ![RF Scan](docs/flash/previews/preview_rf_scan_915.png) | ![Detector](docs/flash/previews/preview_detector.png) |

## Key Features

- **Crossmesh (Meshtastic + MeshCore)**: Unified inbox, dual-network Share Location, and dual-network SOS (hold trackball button for 5 s; 1 s hold returns Home).
- **US Offline Maps by State**: On a fresh install, open **Map > Download > US by State** to pick any of the 50 states, DC, or US territories and download offline PNG raster PMTiles (`z0–15`) straight to `/dualmesh/maps/` over Wi-Fi with SD space checks, pause/cancel, and resume. State bounding boxes are derived from the public-domain US Census Bureau Cartographic Boundary dataset (`cb_2018_us_state_20m`); map packs are hosted by DualMesh (`geekgarage/dualmesh` `kort-3` release).
- **RF Scan**: 902–928 MHz SX1262 spectrum + scrolling waterfall (pauses mesh cleanly with no TX during scan; SOS interrupts immediately) and 2.4 GHz Wi-Fi channel scanner.
- **Wi-Fi connect (v3.3.1)**: the first join attempt is a plain WiFi.begin(ssid, pass), matching SquachWatch and upstream DualMesh, with the default hostname and no protocol or coexistence changes. Later fallback attempts try WPA3/SAE and WPA2 and show the try number. **Test connect (minimal)**, under Settings > WiFi or on the WiFi networks screen, tests the last entered, selected or saved network, or asks for a network, and shows the result full screen. The scan list shows each network's security.
- **Wi-Fi low-memory fix (v3.2.2)**: Wi-Fi failed to start with esp_wifi_init 257 (out of internal RAM) after the follower tables increased static RAM. Large detector, UI and keyboard tables now live in PSRAM, the serial log reports internal free RAM and the largest free block, and a driver failure shows "Wi-Fi couldn't start: low memory" instead of retrying every few seconds.
- **Wi-Fi scan fix (v3.2.1)**: the Wi-Fi screen's network scan now pauses detector/follower and RF Scan Wi-Fi scanning while it runs, retries and reports failures instead of showing an empty list, lists hidden networks, offers "Enter network name manually", and sets the Wi-Fi country to US (channels 1-11) with WPA2/WPA3-friendly connection settings.
- **Follower Alerts & My Devices (v3.2.0)**: Automatic GPS movement & place-clustered follower detection (default Medium: >=3 places, >=500 m, >=10 min in 60 min; requires GPS fix), short sharp triple-beep alert, non-blocking Home banner, GPS breadcrumb trail, dual-network "I'm being followed" send confirmation (defaults to Public; configurable Public/Team/Contacts in Settings), optional 5-min location resend (off by default, stops after 30 min), and SD-persisted **My Devices** ignore list with 2-min stationary **Learn my devices** + review.
- **Detector & Track**: Passive BLE + Wi-Fi detection of trackers, body cams, Flock/Raven sensors, ASTM F3411 Remote ID drones, and smart glasses (see [SIGNATURES.md](SIGNATURES.md)), with "Following you" alerts (>10 min & >300 m GPS travel), SD CSV logging, and a Track screen with EMA RSSI, Colder–Hotter bar, sparkline, and GPS-walk gradient direction dial.
- **Built-in Wi-Fi OTA Updater**: Checks `github.com/ua2pants/task-deck` releases with SHA-256 verification.

## Themes

**Settings > Screen > Theme** picks one of five dark themes. The choice is saved in `settings.ini` as `theme=` and a fresh install starts on **T.A.S.K.**

| Theme | `theme=` | Look |
|---|---|---|
| T.A.S.K. (default) | `task` | Near-black `#0f1316`, slate surfaces, amber `#e3a33b` accents, thick light-amber `#ffd479` focus outline |
| Neon | `neon` | Near-black with electric blue `#2ea8ff` accents |
| Night Ops | `night` | Pure black with red text and accents for night vision; screen brightness is capped at 5 of 16 |
| OLED Black | `oled` | Pure black backgrounds with grey text |
| Classic | `classic` | The v3.0.0 look |

## Flashing

### Browser Flasher (Android USB-C or Desktop)
Open **[https://ua2pants.github.io/task-deck/flash/](https://ua2pants.github.io/task-deck/flash/)** in **Chrome on Android** (with a USB-C data cable) or desktop **Chrome/Edge**. Hold the trackball button while pressing Reset to enter download mode, then click **Install**. *(iOS is not supported.)*

### Command Line (`esptool`)
```bash
esptool.py --chip esp32s3 --port /dev/ttyACM0 --baud 921600 write_flash -z 0x0 task-deck-tdeck-plus-v3-merged.bin
```

## Building from Source

```bash
pio run -e tdeck_plus
```

Host unit tests:
```bash
g++ -std=c++17 -O2 -Wall -Wextra -Ilib/dualmesh/src -Isrc host/tests/test_detector.cpp lib/dualmesh/src/*.cpp -o /tmp/test_detector && /tmp/test_detector
```

## Credits & License

- **License**: MIT (see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- **Based on [DualMesh](https://github.com/geekgarage/dualmesh) by GeekGarage (MIT)**. T.A.S.K. Deck is an independent fork and is not endorsed by DualMesh.
- **Map Data**: © OpenStreetMap contributors (ODbL) and Natural Earth (public domain). Offline US PMTiles packs are hosted by DualMesh (`kort-3`).
- **Detector Signatures**: Public-source facts documented in [SIGNATURES.md](SIGNATURES.md).


## Wi-Fi import

Write /dualmesh/wifi_import.txt on the SD card (USB disk mode, or the card in a phone or PC). Line 1 is the SSID. Line 2 is the password. Only the line endings are removed; spaces are kept. At boot, or when the Wi-Fi screen opens, the deck saves that network, connects, and deletes the file or renames it to wifi_import.txt.done.
