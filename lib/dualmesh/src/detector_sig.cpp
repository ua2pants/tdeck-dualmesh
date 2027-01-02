// SPDX-License-Identifier: MIT
#include "detector_sig.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace dm {

namespace {

uint32_t fnv1a(const uint8_t* data, size_t n, uint32_t seed = 2166136261u) {
  uint32_t h = seed;
  for (size_t i = 0; i < n; ++i) {
    h ^= data[i];
    h *= 16777619u;
  }
  return h;
}

bool ouiEq(const uint8_t mac[6], uint8_t a, uint8_t b, uint8_t c) {
  return mac[0] == a && mac[1] == b && mac[2] == c;
}

bool hasUuid16(const BleAdvInput& in, uint16_t u) {
  if (in.svc_data_uuid16 == u) return true;
  if (!in.svc_uuids16) return false;
  for (size_t i = 0; i < in.n_uuids16; ++i) {
    if (in.svc_uuids16[i] == u) return true;
  }
  return false;
}

bool startsWithCI(const char* s, const char* prefix) {
  if (!s || !prefix) return false;
  while (*prefix) {
    if (!*s) return false;
    if (std::tolower(static_cast<unsigned char>(*s)) !=
        std::tolower(static_cast<unsigned char>(*prefix))) {
      return false;
    }
    ++s;
    ++prefix;
  }
  return true;
}

bool equalsCI(const char* a, const char* b) {
  if (!a || !b) return false;
  while (*a && *b) {
    if (std::tolower(static_cast<unsigned char>(*a)) !=
        std::tolower(static_cast<unsigned char>(*b))) {
      return false;
    }
    ++a;
    ++b;
  }
  return *a == 0 && *b == 0;
}

bool containsAsciiCI(const uint8_t* buf, size_t len, const char* needle) {
  if (!buf || !needle || !*needle) return false;
  const size_t nlen = std::strlen(needle);
  if (len < nlen) return false;
  for (size_t i = 0; i + nlen <= len; ++i) {
    bool ok = true;
    for (size_t j = 0; j < nlen; ++j) {
      if (std::tolower(static_cast<unsigned char>(buf[i + j])) !=
          std::tolower(static_cast<unsigned char>(needle[j]))) {
        ok = false;
        break;
      }
    }
    if (ok) return true;
  }
  return false;
}

bool containsCI(const char* s, const char* needle) {
  if (!s || !needle) return false;
  return containsAsciiCI(reinterpret_cast<const uint8_t*>(s), std::strlen(s), needle);
}

// "FS-" followed by >= 4 hex characters (Flock Safety BLE device names)
bool isFlockFsHexName(const char* s) {
  if (!s || std::strncmp(s, "FS-", 3) != 0) return false;
  int hex_count = 0;
  for (const char* p = s + 3; *p; ++p) {
    if (!std::isxdigit(static_cast<unsigned char>(*p))) return false;
    ++hex_count;
  }
  return hex_count >= 4;
}

MatchResult makeHit(DetCategory cat, DetConfidence conf, DetSource src,
                    const char* label, const char* type_str, const char* reason,
                    uint32_t stable_hash, bool rotating = false) {
  MatchResult r;
  r.matched = true;
  r.cat = cat;
  r.conf = conf;
  r.src = src;
  std::snprintf(r.label, sizeof(r.label), "%s", label);
  std::snprintf(r.type_str, sizeof(r.type_str), "%s", type_str);
  std::snprintf(r.reason, sizeof(r.reason), "%s", reason);
  r.stable_id_hash = stable_hash;
  r.rotating_mac = rotating;
  return r;
}

}  // namespace

const char* categoryName(DetCategory c) {
  switch (c) {
    case CatTracker: return "Trackers";
    case CatBodyCam: return "Body cams";
    case CatCamera:  return "Cameras";
    case CatDrone:   return "Drones";
    case CatGlasses: return "Glasses";
    default:         return "Other";
  }
}

const char* confidenceName(DetConfidence c) {
  switch (c) {
    case ConfHigh: return "High";
    case ConfMed:  return "Med";
    default:       return "Low";
  }
}

uint32_t hashMac(const uint8_t mac[6]) {
  return fnv1a(mac, 6);
}

MatchResult matchBle(const BleAdvInput& in) {
  const uint32_t mac_hash = hashMac(in.mac);

  // 1. Drones: ASTM F3411 Remote ID over BLE (0xFFFA service data or service UUID)
  if (in.svc_data_uuid16 == 0xFFFA || hasUuid16(in, 0xFFFA)) {
    uint32_t id_h = mac_hash;
    if (in.svc_data && in.svc_data_len >= 6) {
      id_h = fnv1a(in.svc_data, in.svc_data_len > 12 ? 12 : in.svc_data_len, 0xD401E001u);
    }
    return makeHit(CatDrone, in.svc_data_uuid16 == 0xFFFA ? ConfHigh : ConfMed, SrcBle,
                   "Remote ID drone", "Drone - Remote ID",
                   "ASTM F3411 BLE UUID 0xFFFA", id_h, false);
  }

  // 2. Trackers: Apple AirTag / FindMy (company ID 0x004C)
  // Cross-checked against SquachWatch-CYD DETECTIONS.md:
  //   4C 00 12 19 <status> <key...>  (separated from owner)
  //   4C 00 12 02 <status> <hint>    (near owner)
  //   4C 00 07 19 xx 00 55           (unconfigured / reset AirTag)
  // Status bits (status & 0x30):
  //   0x00 = iPhone/iPad/Mac (IGNORE)
  //   0x10 = AirTag (REPORT)
  //   0x20 = Find My tag / newer AirTag (REPORT)
  //   0x30 = AirPods (IGNORE)
  if (in.company_id == 0x004C && in.mfg_data && in.mfg_len >= 4) {
    const uint8_t type = in.mfg_data[0];
    const uint8_t plen = in.mfg_data[1];
    if (type == 0x12 && (plen == 0x19 || plen == 0x02)) {
      const uint8_t status = in.mfg_data[2];
      const uint8_t dev_bits = status & 0x30;
      if (dev_bits == 0x10 || dev_bits == 0x20) {
        // Stable ID hash: use FindMy key bytes when full frame (0x19) is present
        // Full separated frame (0x19) carries part of the public key -> stable hash.
        // Short frame (0x02) has no unique key -> keep mac_hash (do not merge all short frames).
        uint32_t id_h = mac_hash;
        if (plen == 0x19 && in.mfg_len >= 10) {
          id_h = fnv1a(in.mfg_data + 3, 6, 0xA17A9001u);
        }
        const bool is_airtag = (dev_bits == 0x10);
        char why[64];
        std::snprintf(why, sizeof(why), "Apple FindMy 0x12/%02X (status=0x%02X)", plen, status);
        return makeHit(CatTracker, ConfHigh, SrcBle,
                       is_airtag ? "AirTag" : "Find My tag",
                       "Bluetooth tracker", why, id_h, true);
      }
      // Explicitly reject iPhone/iPad/Mac (0x00) and AirPods (0x30)
      return MatchResult{};
    }
    if (type == 0x07 && plen == 0x19 && in.mfg_len >= 5 &&
        in.mfg_data[3] == 0x00 && in.mfg_data[4] == 0x55) {
      return makeHit(CatTracker, ConfHigh, SrcBle,
                     "AirTag (unpaired)", "Bluetooth tracker",
                     "Apple AirTag unconfigured 0x07/19", mac_hash, true);
    }
  }

  // 3. Trackers: Samsung SmartTag (0xFD5A), Tile (0xFEED/0xFEEC), Google Find Hub (0xFEAA), Chipolo (0xFE33)
  if (hasUuid16(in, 0xFD5A)) {
    uint32_t id_h = (in.svc_data && in.svc_data_len >= 6)
                        ? fnv1a(in.svc_data, 6, 0x5A170001u)
                        : mac_hash;
    return makeHit(CatTracker, ConfHigh, SrcBle,
                   "Samsung SmartTag", "Bluetooth tracker",
                   "Samsung SmartTag UUID 0xFD5A", id_h, true);
  }
  if (hasUuid16(in, 0xFEED) || hasUuid16(in, 0xFEEC)) {
    return makeHit(CatTracker, ConfHigh, SrcBle,
                   "Tile tracker", "Bluetooth tracker",
                   hasUuid16(in, 0xFEED) ? "Tile UUID 0xFEED" : "Tile UUID 0xFEEC",
                   mac_hash, false);
  }
  if (hasUuid16(in, 0xFE33) || (in.name && startsWithCI(in.name, "Chipolo"))) {
    return makeHit(CatTracker, ConfHigh, SrcBle,
                   "Chipolo tracker", "Bluetooth tracker",
                   hasUuid16(in, 0xFE33) ? "Chipolo UUID 0xFE33" : "Chipolo BLE name",
                   mac_hash, false);
  }
  if (hasUuid16(in, 0xFEAA)) {
    // Distinguish Google Find My Device Network frames (0x40 near owner, 0x41 away from owner)
    // from generic Eddystone retail beacons that share 0xFEAA.
    if (in.svc_data_uuid16 == 0xFEAA && in.svc_data && in.svc_data_len >= 1) {
      const uint8_t ftype = in.svc_data[0];
      if (ftype == 0x40 || ftype == 0x41) {
        uint32_t id_h = (in.svc_data_len >= 8) ? fnv1a(in.svc_data + 1, 7, 0xF1D40001u) : mac_hash;
        return makeHit(CatTracker, ConfHigh, SrcBle,
                       "Google Find Hub", "Bluetooth tracker",
                       ftype == 0x41 ? "Google FMDN 0xFEAA (away 0x41)" : "Google FMDN 0xFEAA (0x40)",
                       id_h, true);
      }
    }
    return makeHit(CatTracker, ConfMed, SrcBle,
                   "Google Find Hub", "BLE beacon / tracker",
                   "UUID 0xFEAA (shared w/ Eddystone)", mac_hash, true);
  }

  // 4. Body cameras: Axon (company ID 0x034D, UUIDs 0xFC81/0xFE6B/0xFE6C, BWCDEVICE, BodyWorn, OUIs)
  //    WatchGuard (00:1D:96), Digital Ally (00:23:BD)
  if (in.company_id == 0x034D) {
    return makeHit(CatBodyCam, ConfHigh, SrcBle,
                   "Axon body cam", "Body camera - BLE",
                   "Axon BLE company ID 0x034D", mac_hash, false);
  }
  if (hasUuid16(in, 0xFC81) || hasUuid16(in, 0xFE6B) || hasUuid16(in, 0xFE6C)) {
    const uint16_t u = hasUuid16(in, 0xFC81) ? 0xFC81 : (hasUuid16(in, 0xFE6B) ? 0xFE6B : 0xFE6C);
    char why[64];
    std::snprintf(why, sizeof(why), "Axon BLE UUID 0x%04X", u);
    return makeHit(CatBodyCam, ConfHigh, SrcBle,
                   "Axon body cam", "Body camera - BLE", why, mac_hash, false);
  }
  if ((in.mfg_data && containsAsciiCI(in.mfg_data, in.mfg_len, "BWCDEVICE")) ||
      (in.name && containsCI(in.name, "BWCDEVICE"))) {
    return makeHit(CatBodyCam, ConfHigh, SrcBle,
                   "Axon body cam", "Body camera - BLE",
                   "Payload/name BWCDEVICE", mac_hash, false);
  }
  if (in.name && containsCI(in.name, "BodyWorn")) {
    return makeHit(CatBodyCam, ConfMed, SrcBle,
                   "BodyWorn cam", "Body camera - BLE",
                   "BLE name BodyWorn", mac_hash, false);
  }
  if (ouiEq(in.mac, 0x00, 0x1D, 0x96)) {
    return makeHit(CatBodyCam, ConfMed, SrcBle,
                   "WatchGuard cam", "Body camera - BLE",
                   "WatchGuard OUI 00:1D:96", mac_hash, false);
  }
  if (ouiEq(in.mac, 0x00, 0x23, 0xBD)) {
    return makeHit(CatBodyCam, ConfMed, SrcBle,
                   "Digital Ally cam", "Body camera - BLE",
                   "Digital Ally OUI 00:23:BD", mac_hash, false);
  }
  if (ouiEq(in.mac, 0x00, 0x25, 0xDF)) {
    return makeHit(CatBodyCam, ConfHigh, SrcBle,
                   "Axon body cam", "Body camera - BLE",
                   "Axon/Taser OUI 00:25:DF", mac_hash, false);
  }

  // 5. Cameras / Sensors: Flock Safety & Raven (ShotSpotter)
  if (in.name && (isFlockFsHexName(in.name) ||
                  equalsCI(in.name, "Flock") ||
                  startsWithCI(in.name, "Flock_Setup") ||
                  startsWithCI(in.name, "FS Ext Battery") ||
                  equalsCI(in.name, "Penguin") ||
                  equalsCI(in.name, "Pigvision"))) {
    return makeHit(CatCamera, ConfHigh, SrcBle,
                   "Flock camera", "Plate reader - BLE",
                   isFlockFsHexName(in.name) ? "Flock BLE name FS-<hex>" : "Flock BLE device name",
                   mac_hash, false);
  }
  if (in.company_id == 0x09C8) {
    return makeHit(CatCamera, ConfLow, SrcBle,
                   "Flock camera", "Plate reader - BLE",
                   "BLE CID 0x09C8 (XUNTONG)", mac_hash, false);
  }
  if (ouiEq(in.mac, 0xB4, 0x1E, 0x52)) {
    return makeHit(CatCamera, ConfHigh, SrcBle,
                   "Flock camera", "Plate reader - BLE",
                   "Flock Safety OUI B4:1E:52", mac_hash, false);
  }
  // Raven gunshot sensor: exact 5 UUIDs (NOT range 0x3100..0x3500) or ShotSpotter OUI D4:11:D6
  if (ouiEq(in.mac, 0xD4, 0x11, 0xD6)) {
    return makeHit(CatCamera, ConfHigh, SrcBle,
                   "Raven sensor", "Gunshot sensor - BLE",
                   "ShotSpotter OUI D4:11:D6", mac_hash, false);
  }
  static constexpr uint16_t kRavenUuids[5] = {0x3100, 0x3200, 0x3300, 0x3400, 0x3500};
  for (uint16_t u : kRavenUuids) {
    if (hasUuid16(in, u)) {
      char why[64];
      std::snprintf(why, sizeof(why), "Raven BLE service UUID 0x%04X", u);
      return makeHit(CatCamera, ConfMed, SrcBle,
                     "Raven sensor", "Gunshot sensor - BLE", why, mac_hash, false);
    }
  }

  // 6. Smart glasses: Meta (0xFEB7/0xFEB8/0xFD5F, CID 0x01AB - NOT 0x058E Quest),
  //    Luxottica (OUI 98:59:49, CID 0x0D53), Snap (0xFE45, CID 0x03C2), Vuzix (CID 0x060C, OUI 98:DA:92)
  if (hasUuid16(in, 0xFEB7) || hasUuid16(in, 0xFEB8) || hasUuid16(in, 0xFD5F)) {
    const uint16_t u = hasUuid16(in, 0xFD5F) ? 0xFD5F : (hasUuid16(in, 0xFEB7) ? 0xFEB7 : 0xFEB8);
    char why[64];
    std::snprintf(why, sizeof(why), "Meta glasses UUID 0x%04X", u);
    return makeHit(CatGlasses, ConfHigh, SrcBle,
                   "Meta glasses", "Smart glasses - BLE", why, mac_hash, false);
  }
  if (in.company_id == 0x01AB) {
    return makeHit(CatGlasses, ConfMed, SrcBle,
                   "Meta glasses", "Smart glasses - BLE",
                   "Meta BLE company ID 0x01AB", mac_hash, false);
  }
  if (in.company_id == 0x0D53 || ouiEq(in.mac, 0x98, 0x59, 0x49)) {
    return makeHit(CatGlasses, ConfMed, SrcBle,
                   "Luxottica glasses", "Smart glasses - BLE",
                   in.company_id == 0x0D53 ? "Luxottica CID 0x0D53" : "Luxottica OUI 98:59:49",
                   mac_hash, false);
  }
  if (hasUuid16(in, 0xFE45) || in.company_id == 0x03C2) {
    return makeHit(CatGlasses, ConfMed, SrcBle,
                   "Snap Spectacles", "Smart glasses - BLE",
                   hasUuid16(in, 0xFE45) ? "Snap UUID 0xFE45" : "Snap CID 0x03C2",
                   mac_hash, false);
  }
  if (in.company_id == 0x060C || ouiEq(in.mac, 0x98, 0xDA, 0x92)) {
    return makeHit(CatGlasses, ConfMed, SrcBle,
                   "Vuzix glasses", "Smart glasses - BLE",
                   in.company_id == 0x060C ? "Vuzix CID 0x060C" : "Vuzix OUI 98:DA:92",
                   mac_hash, false);
  }

  return MatchResult{};
}

MatchResult matchWifi(const WifiFrameInput& in) {
  const uint32_t mac_hash = hashMac(in.mac);

  // 1. Drones: ASTM F3411 Wi-Fi beacon vendor IE (ASD-STAN OUI FA:0B:BC type 0x0D) or Parrot 90:3A:E6
  if (in.vendor_ie && in.vendor_ie_len >= 4) {
    if (in.vendor_ie[0] == 0xFA && in.vendor_ie[1] == 0x0B && in.vendor_ie[2] == 0xBC &&
        in.vendor_ie[3] == 0x0D) {
      return makeHit(CatDrone, ConfHigh, SrcWifi,
                     "Remote ID drone", "Drone - WiFi Remote ID",
                     "ASTM F3411 WiFi IE FA:0B:BC/0x0D", mac_hash, false);
    }
    if (in.vendor_ie[0] == 0x90 && in.vendor_ie[1] == 0x3A && in.vendor_ie[2] == 0xE6) {
      return makeHit(CatDrone, ConfMed, SrcWifi,
                     "Parrot drone", "Drone - WiFi Remote ID",
                     "Parrot Remote ID IE 90:3A:E6", mac_hash, false);
    }
  }
  if (in.ssid && startsWithCI(in.ssid, "RID-")) {
    return makeHit(CatDrone, ConfMed, SrcWifi,
                   "Remote ID drone", "Drone - WiFi",
                   "WiFi SSID prefix RID-", mac_hash, false);
  }

  // 2. Flock cameras & Raven gunshot sensors
  if (in.ssid && (startsWithCI(in.ssid, "Flock Camera") ||
                  startsWithCI(in.ssid, "flock-") ||
                  equalsCI(in.ssid, "Flock"))) {
    return makeHit(CatCamera, ConfHigh, SrcWifi,
                   "Flock camera", "Plate reader - WiFi",
                   "Flock WiFi SSID match", mac_hash, false);
  }
  if (ouiEq(in.mac, 0xB4, 0x1E, 0x52)) {
    return makeHit(CatCamera, ConfHigh, SrcWifi,
                   "Flock camera", "Plate reader - WiFi",
                   "Flock Safety OUI B4:1E:52", mac_hash, false);
  }
  if (ouiEq(in.mac, 0xD4, 0x11, 0xD6)) {
    return makeHit(CatCamera, ConfHigh, SrcWifi,
                   "Raven sensor", "Gunshot sensor - WiFi",
                   "ShotSpotter OUI D4:11:D6", mac_hash, false);
  }

  // 3. Body cameras over Wi-Fi: Axon AB2-/AB3-/AB4- pairing SSIDs, OUIs, WatchGuard, Digital Ally
  if (in.ssid && (startsWithCI(in.ssid, "AB2-") ||
                  startsWithCI(in.ssid, "AB3-") ||
                  startsWithCI(in.ssid, "AB4-") ||
                  containsCI(in.ssid, "BodyWorn"))) {
    return makeHit(CatBodyCam, ConfHigh, SrcWifi,
                   "Axon body cam", "Body camera - WiFi",
                   "Body cam WiFi SSID prefix", mac_hash, false);
  }
  if (ouiEq(in.mac, 0x00, 0x25, 0xDF)) {
    return makeHit(CatBodyCam, ConfHigh, SrcWifi,
                   "Axon body cam", "Body camera - WiFi",
                   "Axon/Taser OUI 00:25:DF", mac_hash, false);
  }
  if (ouiEq(in.mac, 0xE4, 0x05, 0x40)) {
    return makeHit(CatBodyCam, ConfMed, SrcWifi,
                   "Axon body cam", "Body camera - WiFi",
                   "Axon OUI E4:05:40", mac_hash, false);
  }
  if (ouiEq(in.mac, 0x00, 0x1D, 0x96)) {
    return makeHit(CatBodyCam, ConfMed, SrcWifi,
                   "WatchGuard cam", "Body camera - WiFi",
                   "WatchGuard OUI 00:1D:96", mac_hash, false);
  }
  if (ouiEq(in.mac, 0x00, 0x23, 0xBD)) {
    return makeHit(CatBodyCam, ConfMed, SrcWifi,
                   "Digital Ally cam", "Body camera - WiFi",
                   "Digital Ally OUI 00:23:BD", mac_hash, false);
  }

  // 4. Smart glasses OUIs on Wi-Fi
  if (ouiEq(in.mac, 0x98, 0x59, 0x49)) {
    return makeHit(CatGlasses, ConfMed, SrcWifi,
                   "Luxottica glasses", "Smart glasses - WiFi",
                   "Luxottica OUI 98:59:49", mac_hash, false);
  }
  if (ouiEq(in.mac, 0x98, 0xDA, 0x92)) {
    return makeHit(CatGlasses, ConfLow, SrcWifi,
                   "Vuzix glasses", "Smart glasses - WiFi",
                   "Vuzix OUI 98:DA:92", mac_hash, false);
  }

  return MatchResult{};
}

}  // namespace dm
