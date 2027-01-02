// SPDX-License-Identifier: MIT
// T.A.S.K. Deck – US by State PMTiles catalog & pack downloader.
// Fetches maps/us-states.txt and maps/us/<state>.txt from dl::kRaw, then downloads
// selected packs to /sd/dualmesh/maps/<file> via dm::dl::startFile (with resume & progress).
#pragma once
#include <cstdint>

namespace dm {

struct UsStateEntry {
  char path[48] = "";   // e.g. "us/new-york.txt"
  char name[36] = "";   // e.g. "New York"
  char meta[24] = "";   // e.g. "6p, 7.0 GB"
};

struct UsPackEntry {
  char file[48] = "";   // e.g. "United-States-19.pmtiles"
  char name[48] = "";   // e.g. "United States 19 (40.4N-44.0N ...)"
  char zoom[8] = "";    // e.g. "0-15"
  char url[192] = "";   // https://github.com/geekgarage/dualmesh/releases/download/kort-3/...
  uint64_t bytes = 0;
  uint8_t state = 0;    // 0 = available, 1 = partial (.part), 2 = installed
  uint8_t pct = 0;      // partial %
};

class UsMapDl {
 public:
  static constexpr int kMaxStates = 64;
  static constexpr int kMaxPacks = 16;

  using ChangedFn = void (*)();

  void begin(ChangedFn on_changed) { on_changed_ = on_changed; }
  void tick();

  // Fetch maps/us-states.txt (if not already loaded or on retry).
  void openStates();
  // Fetch maps/us/<slug>.txt for state index idx.
  void openState(int idx);
  // Start downloading one pack (resume=true).
  void downloadPack(int pack_idx);
  // Download all not-yet-installed packs for the current state sequentially.
  void downloadAll();
  // Cancel active download & clear queue.
  void cancel();
  // Refresh on-SD status and free space.
  void refreshSdStatus();

  bool statesLoading() const { return phase_ == Phase::LoadingStates; }
  bool packsLoading() const { return phase_ == Phase::LoadingPacks; }
  bool downloading() const { return phase_ == Phase::Downloading; }
  int stateCount() const { return n_states_; }
  const UsStateEntry& stateAt(int i) const { return states_[i]; }
  int selectedState() const { return cur_state_; }
  const char* currentStateName() const {
    return (cur_state_ >= 0 && cur_state_ < n_states_) ? states_[cur_state_].name : "";
  }
  int packCount() const { return n_packs_; }
  const UsPackEntry& packAt(int i) const { return packs_[i]; }
  int activePack() const { return cur_pack_; }
  uint64_t totalBytes() const;
  uint64_t remainingBytes() const;
  uint64_t sdFreeBytes() const { return sd_free_; }
  bool lowSpace() const {
    const uint64_t rem = remainingBytes();
    return rem > 0 && (sd_free_ == 0 || rem + (64ULL << 20) > sd_free_);
  }
  const char* statusMsg() const { return msg_; }
  void progress(uint64_t& done, uint64_t& total, uint32_t& bps) const;
  bool takeDirty() { bool d = dirty_; dirty_ = false; return d; }

 private:
  enum class Phase : uint8_t { Idle, LoadingStates, LoadingPacks, Downloading };

  void parseStates(const char* txt);
  void parsePacks(const char* txt);
  void startNextQueued();
  void checkPackSd(UsPackEntry& p) const;

  ChangedFn on_changed_ = nullptr;
  Phase phase_ = Phase::Idle;
  UsStateEntry states_[kMaxStates] = {};
  int n_states_ = 0;
  int cur_state_ = -1;
  UsPackEntry packs_[kMaxPacks] = {};
  int n_packs_ = 0;
  int cur_pack_ = -1;
  bool queue_all_ = false;
  uint64_t sd_free_ = 0;
  char msg_[80] = "";
  bool dirty_ = false;
};

}  // namespace dm
