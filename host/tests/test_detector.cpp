// SPDX-License-Identifier: MIT
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "detector_sig.h"
#include "detector_logic.h"

using namespace dm;

static void testSignatures() {
  // 1. AirTag separated frame (status 0x10) -> matched
  {
    BleAdvInput in{};
    in.company_id = 0x004C;
    const uint8_t mfg[] = {0x12, 0x19, 0x10, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x01};
    in.mfg_data = mfg; in.mfg_len = sizeof(mfg);
    auto r = matchBle(in);
    assert(r.matched && r.cat == CatTracker && r.conf == ConfHigh && r.rotating_mac);
    assert(std::strcmp(r.label, "AirTag") == 0);
  }
  // 2. iPhone / Mac (status 0x00) and AirPods (status 0x30) -> MUST NOT match
  {
    BleAdvInput in{};
    in.company_id = 0x004C;
    const uint8_t iphone[] = {0x12, 0x19, 0x00, 1, 2, 3, 4, 5, 6, 7};
    in.mfg_data = iphone; in.mfg_len = sizeof(iphone);
    assert(!matchBle(in).matched);
    const uint8_t airpods[] = {0x12, 0x02, 0x30, 0x05};
    in.mfg_data = airpods; in.mfg_len = sizeof(airpods);
    assert(!matchBle(in).matched);
  }
  // 3. Samsung SmartTag, Tile, Google Find Hub, Chipolo
  {
    uint16_t u = 0xFD5A;
    BleAdvInput in{}; in.svc_uuids16 = &u; in.n_uuids16 = 1;
    assert(matchBle(in).matched && matchBle(in).cat == CatTracker);
    u = 0xFEED; assert(matchBle(in).matched && matchBle(in).cat == CatTracker);
    u = 0xFE33; assert(matchBle(in).matched && matchBle(in).cat == CatTracker);
    const uint8_t fmdn[] = {0x41, 1, 2, 3, 4, 5, 6, 7};
    BleAdvInput g{}; g.svc_data_uuid16 = 0xFEAA; g.svc_data = fmdn; g.svc_data_len = sizeof(fmdn);
    auto gr = matchBle(g);
    assert(gr.matched && gr.cat == CatTracker && gr.conf == ConfHigh);
  }
  // 4. Body cams: Axon CID, UUID, BWCDEVICE, WatchGuard, Digital Ally
  {
    BleAdvInput in{}; in.company_id = 0x034D;
    assert(matchBle(in).matched && matchBle(in).cat == CatBodyCam);
    uint16_t u = 0xFC81;
    BleAdvInput in2{}; in2.svc_uuids16 = &u; in2.n_uuids16 = 1;
    assert(matchBle(in2).matched && matchBle(in2).cat == CatBodyCam);
    const uint8_t bwc[] = "xxBWCDEVICEyy";
    BleAdvInput in3{}; in3.mfg_data = bwc; in3.mfg_len = sizeof(bwc) - 1;
    assert(matchBle(in3).matched && matchBle(in3).cat == CatBodyCam);
    WifiFrameInput wg{}; wg.mac[0]=0x00; wg.mac[1]=0x1D; wg.mac[2]=0x96;
    assert(matchWifi(wg).matched && matchWifi(wg).cat == CatBodyCam);
    WifiFrameInput da{}; da.mac[0]=0x00; da.mac[1]=0x23; da.mac[2]=0xBD;
    assert(matchWifi(da).matched && matchWifi(da).cat == CatBodyCam);
  }
  // 5. Flock & Raven (and Raven non-match on 0x3101)
  {
    BleAdvInput fs{}; fs.name = "FS-A1B2C3";
    assert(matchBle(fs).matched && matchBle(fs).cat == CatCamera);
    WifiFrameInput fw{}; fw.ssid = "Flock Camera 123";
    assert(matchWifi(fw).matched && matchWifi(fw).cat == CatCamera);
    WifiFrameInput rv{}; rv.mac[0]=0xD4; rv.mac[1]=0x11; rv.mac[2]=0xD6;
    assert(matchWifi(rv).matched && matchWifi(rv).cat == CatCamera);
    uint16_t bad_u = 0x3101;
    BleAdvInput shield{}; shield.svc_uuids16 = &bad_u; shield.n_uuids16 = 1;
    assert(!matchBle(shield).matched);  // NVIDIA Shield false positive avoided
  }
  // 6. Drones (BLE 0xFFFA + WiFi ASD-STAN IE)
  {
    const uint8_t rid[] = {0x0D, 0x00, 0x01, 0x02, 0x03, 0x04};
    BleAdvInput d{}; d.svc_data_uuid16 = 0xFFFA; d.svc_data = rid; d.svc_data_len = sizeof(rid);
    assert(matchBle(d).matched && matchBle(d).cat == CatDrone);
    const uint8_t ie[] = {0xFA, 0x0B, 0xBC, 0x0D, 0x01};
    WifiFrameInput dw{}; dw.vendor_ie = ie; dw.vendor_ie_len = sizeof(ie);
    assert(matchWifi(dw).matched && matchWifi(dw).cat == CatDrone);
  }
  // 7. Smart glasses (Meta, Luxottica, Snap, Vuzix; Quest 0x058E rejected)
  {
    uint16_t u = 0xFEB7;
    BleAdvInput m{}; m.svc_uuids16 = &u; m.n_uuids16 = 1;
    assert(matchBle(m).matched && matchBle(m).cat == CatGlasses);
    BleAdvInput q{}; q.company_id = 0x058E;
    assert(!matchBle(q).matched);
    BleAdvInput s{}; s.company_id = 0x03C2;
    assert(matchBle(s).matched && matchBle(s).cat == CatGlasses);
    BleAdvInput v{}; v.company_id = 0x060C;
    assert(matchBle(v).matched && matchBle(v).cat == CatGlasses);
  }
  std::printf("testSignatures PASS\n");
}

static void testFollowingLogic() {
  DetectorStore store;
  BleAdvInput in{};
  in.company_id = 0x004C;
  const uint8_t mfg[] = {0x12, 0x19, 0x10, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x01};
  in.mfg_data = mfg; in.mfg_len = sizeof(mfg);
  auto m = matchBle(in);
  uint8_t mac1[6] = {1,2,3,4,5,6};
  uint8_t mac2[6] = {6,5,4,3,2,1};  // rotated MAC, same payload key!

  DetGpsSample g0{true, 400000000, -750000000, 4.0f, 0.0f};
  bool newly = false;
  auto* r = store.ingest(m, mac1, -60, 1000, g0, &newly);
  assert(r && !r->following && !newly);

  // 11 minutes later, only 50m away -> NOT following
  DetGpsSample g1{true, 400004500, -750000000, 4.0f, 0.0f};
  r = store.ingest(m, mac2, -55, 1000 + 11u * 60u * 1000u, g1, &newly);
  assert(r && !r->following && !newly);
  assert(store.count() == 1);  // matched same record despite rotated MAC!

  // Move ~400m north (0.0036 deg lat ~ 400m) -> NOW following!
  DetGpsSample g2{true, 400036000, -750000000, 4.0f, 0.0f};
  r = store.ingest(m, mac2, -48, 1000 + 12u * 60u * 1000u, g2, &newly);
  assert(r && r->following && newly);
  assert(r->max_travel_m > 350.0f);
  std::printf("testFollowingLogic PASS (travel=%.1fm)\n", r->max_travel_m);
}

static void testGradientDirection() {
  TrackEstimator est;
  // Target is 60m East, 60m North of origin (bearing = 45 deg).
  // Walk an L-shaped path with 2D spread (north then east) and simulate RSSI = -40 - 0.5 * dist.
  const int32_t lat0 = 400000000, lon0 = -750000000;
  const double cos_lat = std::cos(40.0 * 3.14159265358979323846 / 180.0);
  auto addPt = [&](double xm, double ym, float course_deg, uint32_t t_ms) {
    const double dx = 60.0 - xm, dy = 60.0 - ym;
    const double dist = std::sqrt(dx * dx + dy * dy);
    const int8_t rssi = static_cast<int8_t>(-40.0 - 0.45 * dist);
    DetGpsSample g;
    g.valid = true;
    g.lat_e7 = lat0 + static_cast<int32_t>(ym / 111320.0 * 1e7);
    g.lon_e7 = lon0 + static_cast<int32_t>(xm / (111320.0 * cos_lat) * 1e7);
    g.speed_kmh = 4.5f;
    g.course_deg = course_deg;
    est.addSample(rssi, t_ms, g);
    return g;
  };

  DetGpsSample last_g{};
  for (int i = 0; i < 10; ++i) last_g = addPt(0.0, i * 4.0, 0.0f, i * 2000);
  for (int i = 1; i <= 10; ++i) last_g = addPt(i * 4.0, 36.0, 90.0f, (10 + i) * 2000);

  auto out = est.estimate(last_g);
  assert(out.has_signal);
  assert(out.dir_conf >= TrackConfMed);
  // Target is northeast of centroid -> bearing ~45 deg; current course is 90 deg (East),
  // so relative angle should be around -45 deg (ahead-left).
  assert(out.rel_angle_deg < -10.0f && out.rel_angle_deg > -80.0f);

  // Stationary check: speed 0 -> arrow hidden (TrackConfNone)
  DetGpsSample still = last_g;
  still.speed_kmh = 0.0f;
  assert(est.estimate(still).dir_conf == TrackConfNone);

  // Beep interval scaling
  assert(TrackEstimator::beepIntervalMs(-40.0f) < TrackEstimator::beepIntervalMs(-85.0f));
  std::printf("testGradientDirection PASS (rel=%.1f deg, conf=%d, r2=%.2f)\n",
              out.rel_angle_deg, int(out.dir_conf), out.r2);
}

int main() {
  testSignatures();
  testFollowingLogic();
  testGradientDirection();
  std::printf("ALL DETECTOR TESTS PASSED\n");
  return 0;
}
