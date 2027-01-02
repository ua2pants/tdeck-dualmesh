// SPDX-License-Identifier: MIT
#include "net/us_map_dl.h"

#include <sys/stat.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "net/dl.h"

namespace dm {

void UsMapDl::openStates() {
  sd_free_ = dl::sdFree();
  dirty_ = true;
  if (n_states_ > 0 && phase_ == Phase::Idle) return;
  if (dl::busy()) {
    snprintf(msg_, sizeof(msg_), "Another download is running");
    return;
  }
  char url[192];
  snprintf(url, sizeof(url), "%smaps/us-states.txt", dl::kRaw);
  msg_[0] = 0;
  if (dl::startText(url)) {
    phase_ = Phase::LoadingStates;
  } else {
    char m[80] = "";
    dl::poll(m, sizeof(m));
    snprintf(msg_, sizeof(msg_), "%s", m[0] ? m : "Connect Wi-Fi to load states");
    phase_ = Phase::Idle;
  }
}

void UsMapDl::openState(int idx) {
  if (idx < 0 || idx >= n_states_) return;
  cur_state_ = idx;
  n_packs_ = 0;
  cur_pack_ = -1;
  queue_all_ = false;
  sd_free_ = dl::sdFree();
  dirty_ = true;
  if (dl::busy()) {
    snprintf(msg_, sizeof(msg_), "Another download is running");
    return;
  }
  char url[192];
  snprintf(url, sizeof(url), "%smaps/%s", dl::kRaw, states_[idx].path);
  msg_[0] = 0;
  if (dl::startText(url)) {
    phase_ = Phase::LoadingPacks;
  } else {
    char m[80] = "";
    dl::poll(m, sizeof(m));
    snprintf(msg_, sizeof(msg_), "%s", m[0] ? m : "Connect Wi-Fi to load packs");
    phase_ = Phase::Idle;
  }
}

void UsMapDl::checkPackSd(UsPackEntry& p) const {
  char path[128];
  snprintf(path, sizeof(path), "/sd/dualmesh/maps/%s", p.file);
  struct stat st;
  if (stat(path, &st) == 0) {
    if (p.bytes == 0 || uint64_t(st.st_size) == p.bytes) {
      p.state = 2;
      p.pct = 100;
      return;
    }
    p.state = 1;
    p.pct = p.bytes ? uint8_t(uint64_t(st.st_size) * 100 / p.bytes) : 0;
    return;
  }
  char part[136];
  snprintf(part, sizeof(part), "%s.part", path);
  if (stat(part, &st) == 0) {
    p.state = 1;
    p.pct = p.bytes ? uint8_t(uint64_t(st.st_size) * 100 / p.bytes) : 0;
  } else {
    p.state = 0;
    p.pct = 0;
  }
}

void UsMapDl::refreshSdStatus() {
  sd_free_ = dl::sdFree();
  for (int i = 0; i < n_packs_; ++i) checkPackSd(packs_[i]);
  dirty_ = true;
}

uint64_t UsMapDl::totalBytes() const {
  uint64_t sum = 0;
  for (int i = 0; i < n_packs_; ++i) sum += packs_[i].bytes;
  return sum;
}

uint64_t UsMapDl::remainingBytes() const {
  uint64_t sum = 0;
  for (int i = 0; i < n_packs_; ++i) {
    if (packs_[i].state != 2) sum += packs_[i].bytes;
  }
  return sum;
}

void UsMapDl::downloadPack(int pack_idx) {
  if (pack_idx < 0 || pack_idx >= n_packs_) return;
  if (dl::busy()) {
    snprintf(msg_, sizeof(msg_), "Download already in progress");
    dirty_ = true;
    return;
  }
  UsPackEntry& p = packs_[pack_idx];
  if (p.state == 2) {
    snprintf(msg_, sizeof(msg_), "Already installed on SD");
    dirty_ = true;
    return;
  }
  char path[128];
  snprintf(path, sizeof(path), "/sd/dualmesh/maps/%s", p.file);
  if (dl::startFile(p.url, path, true, p.bytes)) {
    phase_ = Phase::Downloading;
    cur_pack_ = pack_idx;
    msg_[0] = 0;
  } else {
    char m[80] = "";
    dl::poll(m, sizeof(m));
    snprintf(msg_, sizeof(msg_), "%s", m[0] ? m : "Could not start download");
    queue_all_ = false;
  }
  dirty_ = true;
}

void UsMapDl::downloadAll() {
  queue_all_ = true;
  startNextQueued();
}

void UsMapDl::startNextQueued() {
  refreshSdStatus();
  for (int i = 0; i < n_packs_; ++i) {
    if (packs_[i].state != 2) {
      downloadPack(i);
      return;
    }
  }
  queue_all_ = false;
  snprintf(msg_, sizeof(msg_), "All packs for this state installed");
  dirty_ = true;
}

void UsMapDl::cancel() {
  queue_all_ = false;
  if (phase_ != Phase::Idle && dl::busy()) {
    dl::cancel();
    snprintf(msg_, sizeof(msg_), "Download cancelled (partial saved)");
  }
  phase_ = Phase::Idle;
  cur_pack_ = -1;
  refreshSdStatus();
}

void UsMapDl::progress(uint64_t& done, uint64_t& total, uint32_t& bps) const {
  if (phase_ == Phase::Downloading) {
    dl::progress(done, total, bps);
  } else {
    done = total = 0;
    bps = 0;
  }
}

void UsMapDl::parseStates(const char* t) {
  n_states_ = 0;
  if (!t) return;
  while (*t && n_states_ < kMaxStates) {
    const char* eol = std::strchr(t, '\n');
    const size_t len = eol ? size_t(eol - t) : std::strlen(t);
    char line[160];
    snprintf(line, sizeof(line), "%.*s", int(len < sizeof(line) - 1 ? len : sizeof(line) - 1), t);
    t += len + (eol ? 1 : 0);
    if (char* cr = std::strchr(line, '\r')) *cr = 0;
    if (line[0] != '>') continue;
    char path[48] = "";
    int pos = 0;
    if (sscanf(line, "> %47s %n", path, &pos) < 1) continue;
    if (path[0] == '/' || std::strstr(path, "..") || std::strstr(path, "://")) continue;
    UsStateEntry& e = states_[n_states_];
    e = UsStateEntry{};
    snprintf(e.path, sizeof(e.path), "%s", path);
    const char* rest = pos ? line + pos : path;
    const char* lp = std::strrchr(rest, '(');
    if (lp && lp > rest) {
      size_t nlen = size_t(lp - rest);
      while (nlen > 0 && rest[nlen - 1] == ' ') --nlen;
      snprintf(e.name, sizeof(e.name), "%.*s", int(nlen < sizeof(e.name) - 1 ? nlen : sizeof(e.name) - 1), rest);
      const char* rp = std::strchr(lp + 1, ')');
      size_t mlen = rp ? size_t(rp - (lp + 1)) : std::strlen(lp + 1);
      snprintf(e.meta, sizeof(e.meta), "%.*s", int(mlen < sizeof(e.meta) - 1 ? mlen : sizeof(e.meta) - 1), lp + 1);
    } else {
      snprintf(e.name, sizeof(e.name), "%s", rest);
    }
    ++n_states_;
  }
}

void UsMapDl::parsePacks(const char* t) {
  n_packs_ = 0;
  if (!t) return;
  while (*t && n_packs_ < kMaxPacks) {
    const char* eol = std::strchr(t, '\n');
    const size_t len = eol ? size_t(eol - t) : std::strlen(t);
    char line[320];
    snprintf(line, sizeof(line), "%.*s", int(len < sizeof(line) - 1 ? len : sizeof(line) - 1), t);
    t += len + (eol ? 1 : 0);
    if (char* cr = std::strchr(line, '\r')) *cr = 0;
    if (!line[0] || line[0] == '#' || line[0] == '>') continue;
    UsPackEntry& p = packs_[n_packs_];
    p = UsPackEntry{};
    unsigned long long b = 0;
    int pos = 0;
    if (sscanf(line, "%47s %llu %7s %191s %n", p.file, &b, p.zoom, p.url, &pos) < 4) continue;
    if (std::strchr(p.file, '/') || std::strstr(p.file, "..")) continue;
    p.bytes = b;
    snprintf(p.name, sizeof(p.name), "%s", pos ? line + pos : p.file);
    checkPackSd(p);
    ++n_packs_;
  }
  sd_free_ = dl::sdFree();
}

void UsMapDl::tick() {
  if (phase_ == Phase::Idle) return;
  if (phase_ == Phase::Downloading) dirty_ = true;  // keep progress bar fresh
  char m[80] = "";
  const dl::State s = dl::poll(m, sizeof(m));
  if (s != dl::State::Done && s != dl::State::Failed) return;

  const Phase was = phase_;
  phase_ = Phase::Idle;
  dirty_ = true;

  if (was == Phase::LoadingStates) {
    if (s == dl::State::Done) {
      parseStates(dl::text());
      msg_[0] = 0;
    } else {
      snprintf(msg_, sizeof(msg_), "Catalog error: %.50s", m);
    }
    return;
  }
  if (was == Phase::LoadingPacks) {
    if (s == dl::State::Done) {
      parsePacks(dl::text());
      msg_[0] = 0;
    } else {
      snprintf(msg_, sizeof(msg_), "Pack list error: %.50s", m);
    }
    return;
  }
  // Downloading finished
  const int finished = cur_pack_;
  cur_pack_ = -1;
  refreshSdStatus();
  if (s == dl::State::Done) {
    if (finished >= 0 && finished < n_packs_) {
      snprintf(msg_, sizeof(msg_), "Installed %.30s", packs_[finished].file);
    }
    if (on_changed_) on_changed_();
    if (queue_all_) startNextQueued();
  } else {
    queue_all_ = false;
    snprintf(msg_, sizeof(msg_), "%.64s", m[0] ? m : "Download failed");
  }
}

}  // namespace dm
