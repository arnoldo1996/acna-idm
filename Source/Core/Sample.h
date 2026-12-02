#pragma once

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace acna::idm {

struct SampleSlice {
  int start = 0;
  int end = 0;
};

// Immutable snapshot handed to the audio thread. The data pointer and slice
// pointer remain valid for the lifetime of the shared SampleData.
struct SampleView {
  const float* data = nullptr;
  int frames = 0;
  double sampleRate = 48000.0;
  const SampleSlice* slices = nullptr;
  int sliceCount = 0;
  int rootNote = 60;

  bool valid() const { return data != nullptr && frames > 0; }
};

struct SampleData {
  std::string name;
  std::string path;
  std::vector<float> mono;
  double sampleRate = 48000.0;
  int rootNote = 60;
  std::vector<SampleSlice> slices;

  int frames() const { return static_cast<int>(mono.size()); }
};

// Message-thread-owned store with an allocation-free audio snapshot. Old
// snapshots are retired for a generous grace period, so a block that began
// before an import can finish reading safely.
class SampleStore {
 public:
  std::shared_ptr<const SampleData> current() const { return current_; }
  const SampleData* audioSnapshot() const {
    return audio_.load(std::memory_order_acquire);
  }

  void set(std::shared_ptr<const SampleData> data);
  void clear();

 private:
  void prune();

  std::shared_ptr<const SampleData> current_;
  std::atomic<const SampleData*> audio_{nullptr};
  struct Retired {
    std::chrono::steady_clock::time_point at;
    std::shared_ptr<const SampleData> data;
  };
  std::vector<Retired> retired_;
};

std::vector<SampleSlice> makeEvenSlices(int frames, int count);
std::vector<SampleSlice> detectSlices(const std::vector<float>& mono,
                                      double sampleRate, int maxSlices);
void normaliseSample(std::vector<float>& mono, float targetPeak = 0.9f);

}  // namespace acna::idm
