#include "Core/Sequencer.h"

#include <algorithm>
#include <cmath>

#include "Core/IdmTypes.h"

namespace acna::idm {

Sequencer::Sequencer() { rng_.reseed(seed_); }

void Sequencer::prepare(double sampleRate) {
  sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
  reset();
}

void Sequencer::reset() {
  step_ = 0;
  stepsInCycle_ = 0;
  chainPattern_ = 0;
  lastRequestedPattern_ = -1;
  pingPongUp_ = true;
  wasPlaying_ = false;
  nextStepOffset_ = 0.0;
  songSection_ = 0;
  songRepeat_ = 0;
  songDone_ = false;
  lastSongActive_ = false;
  playing_.store(false, std::memory_order_relaxed);
  playhead_.store(-1, std::memory_order_relaxed);
  activePattern_.store(0, std::memory_order_relaxed);
  activeSection_.store(-1, std::memory_order_relaxed);
  rng_.reseed(seed_);
}

void Sequencer::syncPattern(const ClockParams& params) {
  const int requested = std::max(0, std::min(kPatterns - 1, params.pattern));
  if (params.chain) {
    if (chainPattern_ < 0) {
      chainPattern_ = requested;
    }
  } else {
    chainPattern_ = requested;
  }
  activePattern_.store(params.chain ? chainPattern_ : requested,
                       std::memory_order_relaxed);
}

void Sequencer::process(int numFrames, const ClockParams& params,
                        PatternStore& patterns, Hit* hits, int maxHits,
                        int& hitCount) {
  hitCount = 0;
  if (numFrames <= 0) {
    return;
  }

  const bool songActive =
      song_ != nullptr && song_->enabled() && song_->count() > 0;
  const bool playing = params.playing;

  if (playing != wasPlaying_) {
    if (playing) {
      // Every start begins at bar one, beat one, with a fresh probability seed
      // so that repeating a performance explores slightly different rolls.
      step_ = 0;
      stepsInCycle_ = 0;
      chainPattern_ = std::max(0, std::min(kPatterns - 1, params.pattern));
      lastRequestedPattern_ = chainPattern_;
      pingPongUp_ = true;
      nextStepOffset_ = 0.0;
      songSection_ = 0;
      songRepeat_ = 0;
      songDone_ = false;
      lastSongActive_ = songActive;
      if (songActive) {
        const auto first = song_->section(0);
        chainPattern_ = std::max(0, std::min(kPatterns - 1, first.pattern));
        activePattern_.store(chainPattern_, std::memory_order_relaxed);
        activeSection_.store(0, std::memory_order_relaxed);
      } else {
        activeSection_.store(-1, std::memory_order_relaxed);
      }
      rng_.reseed(seed_ + static_cast<uint32_t>(step_) + 0x9e3779b9u);
      playhead_.store(0, std::memory_order_relaxed);
      playing_.store(true, std::memory_order_relaxed);
      wasPlaying_ = true;
    } else {
      playing_.store(false, std::memory_order_relaxed);
      playhead_.store(-1, std::memory_order_relaxed);
      nextStepOffset_ = 0.0;
      wasPlaying_ = false;
      return;
    }
  }

  if (!playing) {
    return;
  }

  if (songActive != lastSongActive_) {
    lastSongActive_ = songActive;
    step_ = 0;
    stepsInCycle_ = 0;
    nextStepOffset_ = 0.0;
    songSection_ = 0;
    songRepeat_ = 0;
    songDone_ = false;
    if (songActive) {
      const auto first = song_->section(0);
      chainPattern_ = std::max(0, std::min(kPatterns - 1, first.pattern));
      activePattern_.store(chainPattern_, std::memory_order_relaxed);
      activeSection_.store(0, std::memory_order_relaxed);
    } else {
      activeSection_.store(-1, std::memory_order_relaxed);
    }
  }

  if (songActive && songDone_) {
    playhead_.store(-1, std::memory_order_relaxed);
    return;
  }

  const int requested = std::max(0, std::min(kPatterns - 1, params.pattern));
  if (!songActive && requested != lastRequestedPattern_) {
    lastRequestedPattern_ = requested;
    chainPattern_ = requested;
    activePattern_.store(requested, std::memory_order_relaxed);
    step_ = 0;
    stepsInCycle_ = 0;
  }
  if (!songActive && params.chain && chainPattern_ < 0) {
    chainPattern_ = requested;
  }

  const float bpm = std::max(20.0f, std::min(320.0f, params.bpm));
  const double stepSeconds = 60.0 / (static_cast<double>(bpm) * 4.0);
  const double swing =
      std::max(0.0, std::min(0.75, static_cast<double>(params.swing)));

  int guard = 0;
  while (nextStepOffset_ < static_cast<double>(numFrames) && guard++ < 512) {
    int patternIndex = 0;
    int length = 16;
    int repeats = 1;
    if (songActive) {
      const int sections = std::max(1, song_->count());
      songSection_ = std::max(0, std::min(sections - 1, songSection_));
      const auto section = song_->section(songSection_);
      patternIndex = std::max(0, std::min(kPatterns - 1, section.pattern));
      repeats = std::max(1, std::min(16, section.repeats));
      length = patterns.length(patternIndex);
      chainPattern_ = patternIndex;
      activePattern_.store(patternIndex, std::memory_order_relaxed);
      activeSection_.store(songSection_, std::memory_order_relaxed);
    } else {
      patternIndex = params.chain ? chainPattern_ : requested;
      patternIndex = std::max(0, std::min(kPatterns - 1, patternIndex));
      length = patterns.length(patternIndex);
    }
    if (step_ < 0 || step_ >= length) {
      step_ = 0;
    }

    playhead_.store(step_, std::memory_order_relaxed);
    const double baseOffset = std::max(0.0, nextStepOffset_);
    triggerStep(step_, patternIndex, params, patterns, numFrames, hits, maxHits,
                hitCount, baseOffset, stepSeconds);

    // Duration of the step that just played. Even steps absorb the delay of
    // the swung odd step, odd steps give it back.
    const double swingFactor =
        (step_ % 2 == 0) ? (1.0 + swing * 0.5) : (1.0 - swing * 0.5);
    nextStepOffset_ += stepSeconds * swingFactor * sampleRate_;

    bool wrapped = false;
    advance(length, params, patterns, step_, wrapped);
    ++stepsInCycle_;
    if (wrapped || stepsInCycle_ >= length) {
      stepsInCycle_ = 0;
      if (songActive) {
        ++songRepeat_;
        if (songRepeat_ >= repeats) {
          songRepeat_ = 0;
          ++songSection_;
          if (songSection_ >= song_->count()) {
            if (song_->loop()) {
              songSection_ = 0;
            } else {
              songDone_ = true;
              playhead_.store(-1, std::memory_order_relaxed);
            }
          }
        }
        step_ = 0;
        pingPongUp_ = true;
        if (songDone_) {
          nextStepOffset_ = static_cast<double>(numFrames);
          break;
        }
        const auto nextSection = song_->section(songSection_);
        chainPattern_ =
            std::max(0, std::min(kPatterns - 1, nextSection.pattern));
        activePattern_.store(chainPattern_, std::memory_order_relaxed);
        activeSection_.store(songSection_, std::memory_order_relaxed);
      } else if (params.chain) {
        chainPattern_ = (chainPattern_ + 1) % kPatterns;
        step_ = 0;
        pingPongUp_ = true;
        activePattern_.store(chainPattern_, std::memory_order_relaxed);
      } else {
        activePattern_.store(requested, std::memory_order_relaxed);
      }
    }
  }

  nextStepOffset_ -= static_cast<double>(numFrames);
  if (nextStepOffset_ < 0.0) {
    nextStepOffset_ = 0.0;
  }
}

void Sequencer::triggerStep(int step, int patternIndex,
                            const ClockParams& params, PatternStore& patterns,
                            int numFrames, Hit* hits, int maxHits,
                            int& hitCount, double offsetSamples,
                            double stepSeconds) {
  patternIndex = std::max(0, std::min(kPatterns - 1, patternIndex));
  const auto& pattern = patterns.pattern(patternIndex);

  const double jitterScale =
      static_cast<double>(std::max(0.0f, std::min(1.0f, params.humanize))) *
      stepSeconds * 0.08 * sampleRate_;

  for (int track = 0; track < kTracks; ++track) {
    const auto& st = pattern.steps[track][step];
    if (!st.on.load(std::memory_order_relaxed)) {
      continue;
    }
    const float probability = st.probability.load(std::memory_order_relaxed);
    if (probability <= 0.0f || rng_.nextFloat() > probability) {
      continue;
    }

    int ratchet = st.ratchet.load(std::memory_order_relaxed);
    ratchet = std::max(1, std::min(4, ratchet));
    const float velocity = st.velocity.load(std::memory_order_relaxed);
    const double ratchetSpacing = stepSeconds * sampleRate_ / ratchet;

    for (int r = 0; r < ratchet; ++r) {
      if (hitCount >= maxHits) {
        droppedHits_.fetch_add(1, std::memory_order_relaxed);
        break;
      }
      double sample = offsetSamples + ratchetSpacing * r;
      if (jitterScale > 0.0) {
        sample += rng_.range(-1.0f, 1.0f) * jitterScale;
      }
      Hit& h = hits[hitCount++];
      h.track = track;
      h.pattern = patternIndex;
      h.step = step;
      h.sample = static_cast<int64_t>(std::llround(std::max(0.0, sample)));
      h.velocity = std::max(0.05f, std::min(1.0f, velocity)) *
                   (r > 0 ? 0.92f : 1.0f);
      h.stepSeconds = static_cast<float>(stepSeconds);
    }
  }
}

void Sequencer::advance(int length, const ClockParams& params,
                        PatternStore& /*patterns*/, int& step, bool& wrapped) {
  wrapped = false;
  length = std::max(1, length);
  switch (static_cast<Direction>(params.direction)) {
    case Direction::Forward:
      ++step;
      if (step >= length) {
        step = 0;
        wrapped = true;
      }
      break;
    case Direction::Reverse:
      --step;
      if (step < 0) {
        step = length - 1;
        wrapped = true;
      }
      break;
    case Direction::PingPong:
      if (length <= 1) {
        step = 0;
      } else if (pingPongUp_) {
        ++step;
        if (step >= length) {
          step = std::max(0, length - 2);
          pingPongUp_ = false;
        }
      } else {
        --step;
        if (step < 0) {
          step = std::min(length - 1, 1);
          pingPongUp_ = true;
        }
      }
      break;
    case Direction::Random:
      step = rng_.rangeInt(0, length - 1);
      break;
  }
}

}  // namespace acna::idm
