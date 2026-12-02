#include "Core/Song.h"

#include <algorithm>

namespace acna::idm {

SongStore::SongStore() { clear(); }

void SongStore::clear() {
  count_.store(4, std::memory_order_relaxed);
  enabled_.store(false, std::memory_order_relaxed);
  loop_.store(true, std::memory_order_relaxed);
  for (int i = 0; i < kMaxSongSections; ++i) {
    pattern_[i].store(i < 4 ? i : 0, std::memory_order_relaxed);
    repeats_[i].store(1, std::memory_order_relaxed);
  }
}

void SongStore::setCount(int count) {
  count = std::max(0, std::min(kMaxSongSections, count));
  for (int i = count; i < kMaxSongSections; ++i) {
    pattern_[i].store(0, std::memory_order_relaxed);
    repeats_[i].store(1, std::memory_order_relaxed);
  }
  count_.store(count, std::memory_order_relaxed);
}

SongSection SongStore::section(int index) const {
  index = std::max(0, std::min(kMaxSongSections - 1, index));
  return {pattern_[index].load(std::memory_order_relaxed),
          repeats_[index].load(std::memory_order_relaxed)};
}

void SongStore::setSection(int index, SongSection section) {
  if (index < 0 || index >= kMaxSongSections) {
    return;
  }
  pattern_[index].store(std::max(0, std::min(3, section.pattern)),
                        std::memory_order_relaxed);
  repeats_[index].store(std::max(1, std::min(16, section.repeats)),
                        std::memory_order_relaxed);
}

void SongStore::removeSection(int index) {
  const int n = count();
  if (index < 0 || index >= n || n <= 1) {
    return;
  }
  for (int i = index; i + 1 < n; ++i) {
    pattern_[i].store(pattern_[i + 1].load(std::memory_order_relaxed),
                      std::memory_order_relaxed);
    repeats_[i].store(repeats_[i + 1].load(std::memory_order_relaxed),
                      std::memory_order_relaxed);
  }
  count_.store(n - 1, std::memory_order_relaxed);
}

void SongStore::copyFrom(const SongStore& other) {
  count_.store(other.count(), std::memory_order_relaxed);
  enabled_.store(other.enabled(), std::memory_order_relaxed);
  loop_.store(other.loop(), std::memory_order_relaxed);
  for (int i = 0; i < kMaxSongSections; ++i) {
    const auto s = other.section(i);
    pattern_[i].store(s.pattern, std::memory_order_relaxed);
    repeats_[i].store(s.repeats, std::memory_order_relaxed);
  }
}

}  // namespace acna::idm
