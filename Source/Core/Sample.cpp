#include "Core/Sample.h"

#include <algorithm>
#include <cmath>

namespace acna::idm {

void SampleStore::set(std::shared_ptr<const SampleData> data) {
  if (current_ != nullptr) {
    retired_.push_back({std::chrono::steady_clock::now(), current_});
  }
  current_ = std::move(data);
  audio_.store(current_.get(), std::memory_order_release);
  prune();
}

void SampleStore::clear() {
  if (current_ != nullptr) {
    retired_.push_back({std::chrono::steady_clock::now(), current_});
  }
  current_.reset();
  audio_.store(nullptr, std::memory_order_release);
  prune();
}

void SampleStore::prune() {
  const auto cutoff =
      std::chrono::steady_clock::now() - std::chrono::seconds(30);
  retired_.erase(std::remove_if(retired_.begin(), retired_.end(),
                                [cutoff](const Retired& item) {
                                  return item.at < cutoff;
                                }),
                 retired_.end());
  // Never let a rapid series of imports grow without bound.
  while (retired_.size() > 8) {
    retired_.erase(retired_.begin());
  }
}

std::vector<SampleSlice> makeEvenSlices(int frames, int count) {
  std::vector<SampleSlice> slices;
  if (frames <= 0) {
    return slices;
  }
  count = std::max(1, std::min(count, 64));
  frames = std::max(1, frames);
  int previous = 0;
  for (int i = 1; i <= count; ++i) {
    const int end = static_cast<int>(
        (static_cast<long long>(frames) * i) / count);
    if (end > previous) {
      slices.push_back({previous, end});
      previous = end;
    }
  }
  return slices;
}

std::vector<SampleSlice> detectSlices(const std::vector<float>& mono,
                                      double sampleRate, int maxSlices) {
  maxSlices = std::max(1, std::min(maxSlices, 64));
  const int frames = static_cast<int>(mono.size());
  if (frames < 256) {
    return makeEvenSlices(frames, 1);
  }

  const int window = std::max(64, std::min(512, frames / 8));
  const int hop = std::max(32, window / 2);
  std::vector<float> energy;
  energy.reserve(static_cast<size_t>(frames / hop) + 1);
  for (int pos = 0; pos + window <= frames; pos += hop) {
    double sum = 0.0;
    for (int i = 0; i < window; ++i) {
      const double v = mono[static_cast<size_t>(pos + i)];
      sum += v * v;
    }
    energy.push_back(static_cast<float>(std::sqrt(sum / window)));
  }
  if (energy.size() < 3) {
    return makeEvenSlices(frames, std::min(8, maxSlices));
  }

  std::vector<float> novelty(energy.size(), 0.0f);
  for (size_t i = 1; i < energy.size(); ++i) {
    novelty[i] = std::max(0.0f, energy[i] - energy[i - 1]);
  }
  for (size_t i = 1; i < novelty.size(); ++i) {
    novelty[i] = std::max(novelty[i], novelty[i - 1] * 0.45f);
  }

  double mean = 0.0;
  for (float v : novelty) {
    mean += v;
  }
  mean /= static_cast<double>(novelty.size());
  double variance = 0.0;
  for (float v : novelty) {
    variance += (v - mean) * (v - mean);
  }
  variance /= static_cast<double>(novelty.size());
  const float threshold = static_cast<float>(mean + std::sqrt(variance) * 1.1);

  const int minGap = static_cast<int>(std::max(1.0, sampleRate * 0.045));
  std::vector<int> onsets;
  onsets.push_back(0);
  int last = 0;
  for (size_t i = 1; i + 1 < novelty.size(); ++i) {
    if (novelty[i] < threshold) {
      continue;
    }
    if (novelty[i] < novelty[i - 1] || novelty[i] < novelty[i + 1]) {
      continue;
    }
    const int pos = static_cast<int>(i) * hop;
    if (pos - last >= minGap) {
      onsets.push_back(pos);
      last = pos;
    }
  }

  if (onsets.size() < 3) {
    return makeEvenSlices(frames, std::min(8, maxSlices));
  }
  if (static_cast<int>(onsets.size()) > maxSlices) {
    onsets.resize(static_cast<size_t>(maxSlices));
  }

  std::vector<SampleSlice> slices;
  for (size_t i = 0; i < onsets.size(); ++i) {
    const int start = onsets[i];
    const int end =
        i + 1 < onsets.size() ? onsets[i + 1] : frames;
    if (end - start >= static_cast<int>(sampleRate * 0.008)) {
      slices.push_back({start, end});
    }
  }
  if (slices.empty()) {
    return makeEvenSlices(frames, std::min(8, maxSlices));
  }
  return slices;
}

void normaliseSample(std::vector<float>& mono, float targetPeak) {
  float peak = 0.0f;
  for (float v : mono) {
    peak = std::max(peak, std::fabs(v));
  }
  if (peak < 1.0e-6f) {
    return;
  }
  const float gain = targetPeak / peak;
  for (float& v : mono) {
    v *= gain;
  }
}

}  // namespace acna::idm
