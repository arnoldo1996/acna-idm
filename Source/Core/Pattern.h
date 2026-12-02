#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "Core/IdmTypes.h"

namespace acna::idm {

// One step of one track. Every field is atomic because the UI edits the grid
// while the audio thread reads it. The fields are deliberately small and
// independent: a step edit can never tear the step as a whole in a way that
// matters musically.
struct Step {
  std::atomic<bool> on{false};
  std::atomic<float> velocity{0.8f};    // 0..1
  std::atomic<float> probability{1.0f}; // 0..1
  std::atomic<int> ratchet{1};          // 1..4
  std::atomic<int> note{0};             // semitones from the track root
  std::atomic<float> gate{1.0f};        // multiplier of the track gate
  std::atomic<float> lock{-1.0f};       // timbre p-lock, -1 = track default
  std::atomic<int> slice{0};            // slice index for sample engines

  void reset();
};

struct Pattern {
  Step steps[kTracks][kSteps];
  std::atomic<int> length{16};

  void clear();
  Pattern& operator=(const Pattern&) = delete;
  Pattern(const Pattern&) = delete;
  Pattern() = default;
};

// Four live patterns. Generation is deterministic for a given seed so that a
// performance can be reproduced from the seed alone.
class PatternStore {
 public:
  PatternStore();

  Pattern& pattern(int index);
  const Pattern& pattern(int index) const;
  Step& step(int pattern, int track, int index);
  const Step& step(int pattern, int track, int index) const;

  int length(int pattern) const;
  void setLength(int pattern, int length);

  void clearPattern(int pattern);
  void copyPattern(int from, int to);
  void copyFrom(const PatternStore& other);

  // Fills a pattern with a complete eight-track IDM sketch.
  void generate(int pattern, uint32_t seed, float density, int scale);

  // Nudges an existing pattern: toggles, notes, probabilities, ratchets and
  // accents. `amount` 0..1 controls how many edits are applied.
  void mutate(int pattern, uint32_t seed, float amount, int scale);

  // Convenience used at construction and by the "INIT" button.
  void initDemo();

  std::vector<uint8_t> serialise() const;
  bool deserialise(const void* data, std::size_t size);

  // Single-pattern clipboard helpers.
  std::vector<uint8_t> serialisePattern(int pattern) const;
  bool deserialisePattern(const void* data, std::size_t size, int pattern);

 private:
  Pattern patterns_[kPatterns];
};

}  // namespace acna::idm


