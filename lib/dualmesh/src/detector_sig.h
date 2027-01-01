// SPDX-License-Identifier: MIT
// DualMesh – passive BLE/Wi-Fi signature matcher for trackers, body cams,
// ALPR/gunshot sensors, Remote ID drones, and smart glasses.
// Uses only public protocol identifiers (Bluetooth SIG, IEEE MA-L, ASTM F3411,
// Google FMDN, Apple FindMy). See SIGNATURES.md for provenance and caveats.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

enum DetCategory : uint8_t {
  CatTracker = 0,
  CatBodyCam = 1,
  CatCamera = 2,
  CatDrone = 3,
  CatGlasses = 4,
  CatCount = 5
};

enum DetConfidence : uint8_t {
  ConfLow = 0,
  ConfMed = 1,
  ConfHigh = 2
};

enum DetSource : uint8_t {
  SrcBle = 0,
  SrcWifi = 1
};

struct BleAdvInput {
  uint8_t mac[6] = {};
  int8_t rssi = -100;
  const char* name = nullptr;
  uint16_t company_id = 0;         // 0 = none
  const uint8_t* mfg_data = nullptr; // bytes AFTER 2-byte company ID
  size_t mfg_len = 0;
  const uint16_t* svc_uuids16 = nullptr;
  size_t n_uuids16 = 0;
  uint16_t svc_data_uuid16 = 0;    // 0 = none
  const uint8_t* svc_data = nullptr;
  size_t svc_data_len = 0;
};

struct WifiFrameInput {
  uint8_t mac[6] = {};
  int8_t rssi = -100;
  uint8_t channel = 0;
  const char* ssid = nullptr;
  const uint8_t* vendor_ie = nullptr;  // optional vendor IE payload starting at 3-byte OUI
  size_t vendor_ie_len = 0;
};

struct MatchResult {
  bool matched = false;
  DetCategory cat = CatTracker;
  DetConfidence conf = ConfLow;
  DetSource src = SrcBle;
  char label[32] = "";
  char type_str[32] = "";
  char reason[64] = "";
  uint32_t stable_id_hash = 0;  // payload-key hash when available, else MAC hash
  bool rotating_mac = false;    // true for FindMy / FMDN rotating-MAC trackers
};

const char* categoryName(DetCategory c);
const char* confidenceName(DetConfidence c);
uint32_t hashMac(const uint8_t mac[6]);

// Pure matchers: zero heap allocation, safe on MCU and host.
MatchResult matchBle(const BleAdvInput& in);
MatchResult matchWifi(const WifiFrameInput& in);

}  // namespace dm
