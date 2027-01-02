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
  // Default Medium: >=3 places (>=150m apart), >=500m span, >=10 min, within 60 min, moving, valid GPS.
  DetectorStore store;
  FollowerConfig cfg;  // Medium defaults
  BleAdvInput in{};
  in.company_id = 0x004C;
  const uint8_t mfg[] = {0x12, 0x19, 0x10, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x01};
  in.mfg_data = mfg; in.mfg_len = sizeof(mfg);
  auto m = matchBle(in);
  uint8_t mac1[6] = {1,2,3,4,5,6};
  uint8_t mac2[6] = {6,5,4,3,2,1};  // rotated MAC, same payload key!

  const uint32_t min_ms = 60u * 1000u;
  // Place 1 at t=0
  DetGpsSample g0{true, 400000000, -750000000, 4.0f, 0.0f, 1000};
  bool newly = false;
  auto* r = store.ingest(m, mac1, -60, 1000, g0, &newly, &cfg, true);
  assert(r && r->place_count == 1 && !r->following && !newly);

  // Only 50m away -> does NOT add a second place
  DetGpsSample g_near{true, 400004500, -750000000, 4.0f, 0.0f, 1300};
  r = store.ingest(m, mac2, -55, 1000 + 5u * min_ms, g_near, &newly, &cfg, true);
  assert(r && r->place_count == 1 && !r->following && !newly);
  assert(store.count() == 1);  // matched same record despite rotated MAC!

  // Place 2: ~300m north at t=6 min -> 2 places (still < 3)
  DetGpsSample g1{true, 400027000, -750000000, 4.0f, 0.0f, 1360};
  r = store.ingest(m, mac2, -52, 1000 + 6u * min_ms, g1, &newly, &cfg, true);
  assert(r && r->place_count == 2 && !r->following && !newly);

  // Return to Place 1 at t=11 min -> must NOT add a 3rd place!
  r = store.ingest(m, mac2, -54, 1000 + 11u * min_ms, g0, &newly, &cfg, true);
  assert(r && r->place_count == 2 && !r->following && !newly);

  // Place 3: ~600m north at t=12 min -> 3 places, ~600m span, 12 min -> ALERT!
  DetGpsSample g2{true, 400054000, -750000000, 4.0f, 0.0f, 1720};
  r = store.ingest(m, mac2, -48, 1000 + 12u * min_ms, g2, &newly, &cfg, true);
  assert(r && r->place_count == 3 && r->following && r->alert_pending && newly);
  assert(r->max_travel_m >= 500.0f);

  // Dismiss snoozes for 30 min
  store.dismissAlert(r->id_hash, 1000 + 12u * min_ms);
  assert(!r->alert_pending);
  r = store.ingest(m, mac2, -47, 1000 + 20u * min_ms, g2, &newly, &cfg, true);
  assert(!newly && !r->alert_pending);  // still snoozed
  // After 30 min snooze expires -> alerts again
  r = store.ingest(m, mac2, -47, 1000 + 43u * min_ms, g2, &newly, &cfg, true);
  assert(newly && r->alert_pending);
  std::printf("testFollowingLogic PASS (places=%d, span=%.1fm)\n", r->place_count, r->max_travel_m);
}

static void testGatesAndWindow() {
  const uint32_t min_ms = 60u * 1000u;
  FollowerConfig cfg;  // Medium: 3 places, 500m, 10 min, 60 min window
  uint16_t tile_u = 0xFEED;
  BleAdvInput in{}; in.svc_uuids16 = &tile_u; in.n_uuids16 = 1;
  uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0x01, 0x02, 0x03};
  auto m = matchBle(in);

  // 1. No-fix gate: invalid GPS must NEVER add places or alert
  {
    DetectorStore st;
    bool newly = false;
    DetGpsSample nofix{false, 0, 0, 0.0f, 0.0f, 0};
    auto* r = st.ingest(m, mac, -55, 1000, nofix, &newly, &cfg, true);
    assert(r && r->place_count == 0 && !newly);
    r = st.ingest(m, mac, -50, 1000 + 15u * min_ms, nofix, &newly, &cfg, true);
    assert(r && r->place_count == 0 && !newly && !r->following);
  }

  // 2. Moving gate: stationary (moving=false) must NOT alert even with 3 places & 600m & 12 min
  {
    DetectorStore st;
    bool newly = false;
    DetGpsSample g0{true, 400000000, -750000000, 0.0f, 0.0f, 0};
    DetGpsSample g1{true, 400027000, -750000000, 0.0f, 0.0f, 0};
    DetGpsSample g2{true, 400054000, -750000000, 0.0f, 0.0f, 0};
    st.ingest(m, mac, -60, 1000, g0, &newly, &cfg, false);
    st.ingest(m, mac, -58, 1000 + 6u * min_ms, g1, &newly, &cfg, false);
    auto* r = st.ingest(m, mac, -55, 1000 + 12u * min_ms, g2, &newly, &cfg, false);
    assert(r && r->place_count == 3 && !newly && !r->following);
    // Once moving=true on next sighting -> alerts
    r = st.ingest(m, mac, -54, 1000 + 13u * min_ms, g2, &newly, &cfg, true);
    assert(r && newly && r->following);
  }

  // 3. Rolling time window: place 1 expires after 60 min so only 2 places remain -> no alert
  {
    DetectorStore st;
    bool newly = false;
    DetGpsSample g0{true, 400000000, -750000000, 5.0f, 0.0f, 0};
    DetGpsSample g1{true, 400027000, -750000000, 5.0f, 0.0f, 0};
    DetGpsSample g2{true, 400054000, -750000000, 5.0f, 0.0f, 0};
    st.ingest(m, mac, -60, 1000, g0, &newly, &cfg, true);
    st.ingest(m, mac, -58, 1000 + 55u * min_ms, g1, &newly, &cfg, true);
    // At t=65 min, g0 (t=0) has expired out of the 60-min window!
    auto* r = st.ingest(m, mac, -55, 1000 + 65u * min_ms, g2, &newly, &cfg, true);
    assert(r && r->place_count == 2 && !newly && !r->following);
  }

  // 4. MovingDetector: speed > 1.5 mph for 10 s, displacement > 150 m, stationary after 60 s < 1 mph
  {
    MovingDetector md;
    DetGpsSample still{true, 400000000, -750000000, 0.5f, 0.0f, 0};
    assert(!md.update(still, 1000));
    DetGpsSample fast{true, 400000100, -750000000, 3.5f, 0.0f, 0};
    assert(!md.update(fast, 5000));    // only 0s fast
    assert(!md.update(fast, 12000));   // 7s fast (<10s)
    assert(md.update(fast, 16000));    // 11s fast -> moving!
    // Slow down -> stays moving until 60s below 1 mph
    assert(md.update(still, 20000));
    assert(md.update(still, 75000));
    assert(!md.update(still, 81000));  // 61s slow -> stationary!
    // Displacement > 150m within 5 min -> moving immediately
    DetGpsSample far{true, 400018000, -750000000, 0.5f, 0.0f, 0};  // ~200m north
    assert(md.update(far, 120000));
    // No GPS fix -> not moving
    DetGpsSample nofix{false, 0, 0, 0.0f, 0.0f, 0};
    assert(!md.update(nofix, 125000));
  }
  std::printf("testGatesAndWindow PASS\n");
}

static void testIgnoreAndLearn() {
  IgnoreList ig;
  uint8_t mac1[6] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
  assert(ig.add(0x1234ABCDu, mac1, "My SmartTag", "Bluetooth tracker", true));
  assert(ig.isIgnored(0x1234ABCDu, mac1));

  // Round-trip serialize / parse
  char buf[512];
  size_t n = ig.serialize(buf, sizeof(buf));
  assert(n > 0);
  IgnoreList ig2;
  ig2.parse(buf);
  assert(ig2.count() == 1);
  assert(ig2.isIgnored(0x1234ABCDu, mac1));
  assert(std::strcmp(ig2.at(0).name, "My SmartTag") == 0);

  // Ignored device must NEVER alert
  DetectorStore st;
  FollowerConfig cfg;
  cfg.applySensitivity(FollowerSensHigh);  // 2 places, 300m, 5 min
  MatchResult m{};
  m.matched = true; m.cat = CatTracker; m.conf = ConfHigh; m.src = SrcBle;
  m.stable_id_hash = 0x1234ABCDu; m.rotating_mac = true;
  std::snprintf(m.label, sizeof(m.label), "My SmartTag");
  DetGpsSample g0{true, 400000000, -750000000, 5.0f, 0.0f, 0};
  DetGpsSample g1{true, 400040000, -750000000, 5.0f, 0.0f, 0};
  bool newly = false;
  st.ingest(m, mac1, -55, 1000, g0, &newly, &cfg, true, &ig2);
  auto* r = st.ingest(m, mac1, -55, 1000 + 6u * 60u * 1000u, g1, &newly, &cfg, true, &ig2);
  assert(r && r->ignored && !newly && !r->following);

  // LearnSession: observes nearby devices, cancels if moving, commits selected
  LearnSession ls;
  DetGpsSample home{true, 400000000, -750000000, 0.0f, 0.0f, 0};
  ls.start(1000, 120000, home);
  MatchResult m2 = m; m2.stable_id_hash = 0xDEAD0001u;
  std::snprintf(m2.label, sizeof(m2.label), "Car Wi-Fi");
  uint8_t mac2[6] = {0xAA, 0x11, 0x22, 0x33, 0x44, 0x55};
  ls.observe(m2, mac2, -50, ig2);
  assert(ls.count() == 1);
  ls.tick(122000, home, false);
  assert(ls.state() == LearnSession::Review);
  assert(ls.commitSelected(ig2) == 1);
  assert(ig2.count() == 2 && ig2.isIgnored(0xDEAD0001u, mac2));

  // Cancel if moved
  ls.start(200000, 120000, home);
  ls.tick(210000, home, true);
  assert(ls.state() == LearnSession::CancelledMoved);
  std::printf("testIgnoreAndLearn PASS\n");
}

static void testMacRotationGrouping() {
  // Short FindMy frames (0x12/0x02) have rotating MACs and no unique payload key.
  BleAdvInput a{};
  a.company_id = 0x004C;
  const uint8_t sframe[] = {0x12, 0x02, 0x10, 0x05};
  a.mfg_data = sframe; a.mfg_len = sizeof(sframe);
  uint8_t macA[6] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06};
  uint8_t macB[6] = {0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};
  uint8_t macC[6] = {0x21, 0x22, 0x23, 0x24, 0x25, 0x26};
  std::memcpy(a.mac, macA, 6); auto mA = matchBle(a);
  std::memcpy(a.mac, macB, 6); auto mB = matchBle(a);
  std::memcpy(a.mac, macC, 6); auto mC = matchBle(a);
  assert(mA.stable_id_hash != mB.stable_id_hash);  // no blind collision!

  DetGpsSample g{true, 400000000, -750000000, 4.0f, 0.0f, 0};

  // Single candidate disappeared 30s ago with similar RSSI -> linked (low_conf_link=true)
  {
    DetectorStore st;
    st.ingest(mA, macA, -60, 10000, g);
    auto* r = st.ingest(mB, macB, -58, 40000, g);
    assert(st.count() == 1 && r && r->low_conf_link);
  }

  // Two ambiguous candidates disappeared 30s ago -> MUST NOT merge!
  {
    DetectorStore st;
    st.ingest(mA, macA, -60, 10000, g);
    st.ingest(mB, macB, -59, 12000, g);  // both seen within 2s -> two separate records
    assert(st.count() == 2);
    st.ingest(mC, macC, -60, 45000, g);  // 2 candidates match -> keep separate!
    assert(st.count() == 3);
  }
  std::printf("testMacRotationGrouping PASS\n");
}

static void testGradientDirection() {
  TrackEstimator est;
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
  assert(out.rel_angle_deg < -10.0f && out.rel_angle_deg > -80.0f);

  DetGpsSample still = last_g;
  still.speed_kmh = 0.0f;
  assert(est.estimate(still).dir_conf == TrackConfNone);

  assert(TrackEstimator::beepIntervalMs(-40.0f) < TrackEstimator::beepIntervalMs(-85.0f));
  std::printf("testGradientDirection PASS (rel=%.1f deg, conf=%d, r2=%.2f)\n",
              out.rel_angle_deg, int(out.dir_conf), out.r2);
}

int main() {
  testSignatures();
  testFollowingLogic();
  testGatesAndWindow();
  testIgnoreAndLearn();
  testMacRotationGrouping();
  testGradientDirection();
  std::printf("ALL DETECTOR TESTS PASSED\n");
  return 0;
}
