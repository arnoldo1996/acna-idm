#pragma once

#include <cstdint>

namespace acna::idm {

// Small, fast, deterministic xorshift generator. One instance lives on the
// audio thread (sequencer decisions) and separate instances drive pattern
// generation on the message thread, so no sharing is required.
class Rng {
 public:
  explicit Rng(uint32_t seed = 0x9e3779b9u) { reseed(seed); }

  void reseed(uint32_t seed) {
    state_ = seed == 0 ? 0x9e3779b9u : seed;
    for (int i = 0; i < 4; ++i) {
      next();
    }
  }

  uint32_t next() {
    uint32_t x = state_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state_ = x;
    return x;
  }

  float nextFloat() {
    return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f);
  }

  float range(float lo, float hi) { return lo + (hi - lo) * nextFloat(); }

  int rangeInt(int lo, int hi) {
    if (hi <= lo) {
      return lo;
    }
    return lo + static_cast<int>(next() % static_cast<uint32_t>(hi - lo + 1));
  }

  bool chance(float probability) {
    return probability > 0.0f && nextFloat() < probability;
  }

 private:
  uint32_t state_ = 0x9e3779b9u;
};

}  // namespace acna::idm
