// SPDX-License-Identifier: MIT
// v3.3.0: follower alerts and the detector are removed from the build.
// These stubs satisfy leftover UI references. The detector manager and
// follower screens are not compiled, and the entry points are removed.
#include "net/detector_mgr.h"
#include "ui/follower_screens.h"
#include "detector_sig.h"

namespace dm {

void DetectorMgr::begin(Gps*, SdStore*, VoidFn, VoidFn) {}
void DetectorMgr::setBackgroundEnabled(bool) {}
void DetectorMgr::setFollowerConfig(const FollowerConfig&) {}
uint32_t DetectorMgr::takeNewAlertId() { return 0; }
void DetectorMgr::dismissAlert(uint32_t) {}
bool DetectorMgr::ignoreDevice(uint32_t) { return false; }
bool DetectorMgr::removeIgnored(int) { return false; }
void DetectorMgr::startLearn(uint32_t) {}
void DetectorMgr::finishLearnScan() {}
void DetectorMgr::cancelLearn() {}
int DetectorMgr::commitLearnSelected() { return 0; }
void DetectorMgr::setRadioHold(bool) {}
void DetectorMgr::setForeground(bool) {}
void DetectorMgr::startTrack(uint32_t) {}
void DetectorMgr::stopTrack() {}
bool DetectorMgr::markSpot() { return false; }
void DetectorMgr::tick() {}
TrackEstimate DetectorMgr::trackEstimate() const { return TrackEstimate{}; }
DetGpsSample DetectorMgr::currentGps() const { return DetGpsSample{}; }

const DetRecord* DetectorStore::firstPendingAlert() const { return nullptr; }
DetRecord* DetectorStore::findById(uint32_t) { return nullptr; }
const DetRecord* DetectorStore::findById(uint32_t) const { return nullptr; }
bool IgnoreList::isIgnored(uint32_t, const uint8_t*) const { return false; }
uint32_t LearnSession::remainingMs(uint32_t) const { return 0; }
int LearnSession::selectedCount() const { return 0; }
int8_t TrackEstimator::sparkAt(int) const { return 0; }
void fmtShortId(uint32_t, char* out, size_t n) { if (n) out[0] = 0; }
const char* categoryName(DetCategory) { return ""; }
const char* confidenceName(DetConfidence) { return ""; }

#define STUB_SCREEN(C) \
  void C::build(lv_obj_t*) {} \
  void C::setVisible(bool) {} \
  void C::update(const C##State&) {}

void FollowerAlertScreen::build(lv_obj_t*) {}
void FollowerAlertScreen::setVisible(bool) {}
void FollowerAlertScreen::update(const FollowerAlertState&) {}
int FollowerAlertScreen::hitTest(int, int) const { return -1; }
void FollowerDetailScreen::build(lv_obj_t*) {}
void FollowerDetailScreen::setVisible(bool) {}
void FollowerDetailScreen::update(const FollowerDetailState&) {}
int FollowerDetailScreen::hitTest(int, int) const { return -1; }
void FollowerConfirmScreen::build(lv_obj_t*) {}
void FollowerConfirmScreen::setVisible(bool) {}
void FollowerConfirmScreen::update(const FollowerConfirmState&) {}
int FollowerConfirmScreen::hitTest(int, int) const { return -1; }
void FollowerSentScreen::build(lv_obj_t*) {}
void FollowerSentScreen::setVisible(bool) {}
void FollowerSentScreen::update(const FollowerSentState&) {}
int FollowerSentScreen::hitTest(int, int) const { return -1; }
void MyDevicesScreen::build(lv_obj_t*) {}
void MyDevicesScreen::setVisible(bool) {}
void MyDevicesScreen::update(const MyDevicesState&) {}
int MyDevicesScreen::hitTest(int, int, uint8_t) const { return -1; }
void FollowerSettingsScreen::build(lv_obj_t*) {}
void FollowerSettingsScreen::setVisible(bool) {}
void FollowerSettingsScreen::update(const FollowerSettingsState&) {}
int FollowerSettingsScreen::hitTest(int, int, int) const { return -1; }

}  // namespace dm
