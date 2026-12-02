#pragma once

#include <atomic>

namespace acna::idm {

constexpr int kMaxSongSections = 16;

struct SongSection {
  int pattern = 0;
  int repeats = 1;
};

// Live song arrangement. Atomics keep the audio thread free of locks while the
// Song Lab edits the sequence on the message thread.
class SongStore {
 public:
  SongStore();

  int count() const { return count_.load(std::memory_order_relaxed); }
  void setCount(int count);

  SongSection section(int index) const;
  void setSection(int index, SongSection section);
  void removeSection(int index);
  void copyFrom(const SongStore& other);
  void clear();

  bool enabled() const { return enabled_.load(std::memory_order_relaxed); }
  void setEnabled(bool enabled) {
    enabled_.store(enabled, std::memory_order_relaxed);
  }

  bool loop() const { return loop_.load(std::memory_order_relaxed); }
  void setLoop(bool loop) {
    loop_.store(loop, std::memory_order_relaxed);
  }

 private:
  std::atomic<int> count_{4};
  std::atomic<bool> enabled_{false};
  std::atomic<bool> loop_{true};
  std::atomic<int> pattern_[kMaxSongSections];
  std::atomic<int> repeats_[kMaxSongSections];
};

}  // namespace acna::idm
