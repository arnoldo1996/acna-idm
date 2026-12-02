#pragma once

#include <atomic>
#include <cstdint>

#include "Core/Pattern.h"
#include "Core/Song.h"
#include "Core/Rng.h"

namespace acna::idm {

struct Hit {
  int track = 0;
  int pattern = 0;
  int step = 0;
  int64_t sample = 0;       // sample offset relative to the current block
  float velocity = 1.0f;
  float stepSeconds = 0.12f;
};

struct ClockParams {
  float bpm = 132.0f;
  float swing = 0.12f;
  bool playing = false;
  int direction = 0;
  bool chain = false;
  int pattern = 0;
  float humanize = 0.0f;
};

// Sixteenth-note clock with swing, ratchets, probability and sample-accurate
// hit scheduling. It is owned by the audio thread; all UI state arrives through
// plain values copied from parameters at block boundaries.
class Sequencer {
 public:
  Sequencer();

  void prepare(double sampleRate);
  void reset();
  void setSongStore(SongStore* song) { song_ = song; }

  // Emits all hits that begin in this block. Hits may carry an offset beyond
  // the end of the block (a ratchet late in a long step); the engine queues
  // those until the block that contains them.
  void process(int numFrames, const ClockParams& params, PatternStore& patterns,
               Hit* hits, int maxHits, int& hitCount);

  bool playing() const { return playing_.load(std::memory_order_relaxed); }
  int playhead() const { return playhead_.load(std::memory_order_relaxed); }
  int activePattern() const { return activePattern_.load(std::memory_order_relaxed); }
  int activeSection() const { return activeSection_.load(std::memory_order_relaxed); }
  uint32_t droppedHits() const { return droppedHits_.load(std::memory_order_relaxed); }

  void setSeed(uint32_t seed) { seed_ = seed == 0 ? 1u : seed; }

 private:
  void triggerStep(int step, int patternIndex, const ClockParams& params,
                   PatternStore& patterns, int numFrames, Hit* hits,
                   int maxHits, int& hitCount, double offsetSamples,
                   double stepSeconds);
  void advance(int length, const ClockParams& params, PatternStore& patterns,
               int& step, bool& wrapped);
  void syncPattern(const ClockParams& params);

  double sampleRate_ = 48000.0;
  int step_ = 0;
  int stepsInCycle_ = 0;
  int chainPattern_ = 0;
  SongStore* song_ = nullptr;
  int songSection_ = 0;
  int songRepeat_ = 0;
  bool songDone_ = false;
  bool lastSongActive_ = false;
  int lastRequestedPattern_ = -1;
  bool pingPongUp_ = true;
  bool wasPlaying_ = false;
  double nextStepOffset_ = 0.0;
  uint32_t seed_ = 0x51ed270bu;
  Rng rng_{0x51ed270bu};

  std::atomic<bool> playing_{false};
  std::atomic<int> playhead_{-1};
  std::atomic<int> activePattern_{0};
  std::atomic<int> activeSection_{-1};
  std::atomic<uint32_t> droppedHits_{0};
};

}  // namespace acna::idm

