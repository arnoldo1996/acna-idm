#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Core/Sample.h"

namespace acna::idm {

// Parameters shared by every non-Plaits engine. They mirror the per-track
// controls so the UI does not need a separate parameter set for each engine.
struct EngineVoiceParams {
  int track = 0;
  int rootNote = 60;
  int slice = 0;
  float level = 0.8f;
  float pan = 0.0f;
  float harmonics = 0.5f;
  float timbre = 0.5f;
  float morph = 0.5f;
  float decay = 0.5f;
  float lpg = 0.5f;
  float gate = 0.6f;
};

// One monophonic voice per track. Engines own their state, render in place and
// never allocate on the audio thread.
class SynthEngine {
 public:
  virtual ~SynthEngine() = default;

  virtual void prepare(double sampleRate, int trackIndex) = 0;
  virtual void reset() = 0;
  virtual void setParams(const EngineVoiceParams& params) = 0;
  virtual void setSample(const SampleView& sample) {}
  virtual void noteOn(float midiNote, float velocity, float gateSeconds) = 0;
  virtual void allNotesOff() = 0;

  // Overwrites `mono` with the next block. No pan/level is applied here; the
  // custom voice wrapper handles the mixer stage.
  virtual void render(float* mono, int numFrames) = 0;

  virtual bool active() const = 0;
};

inline float clamp01(float v) {
  return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline float midiToHz(float note) {
  return 440.0f * std::pow(2.0f, (note - 69.0f) / 12.0f);
}

inline float softClip(float x, float drive = 1.0f) {
  return std::tanh(x * drive);
}

// Linear-attack / exponential-decay ADSR with a proper gate.
class Adsr {
 public:
  void prepare(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    level_ = 0.0f;
    stage_ = Stage::Idle;
  }

  void set(float attackSeconds, float decaySeconds, float sustain,
           float releaseSeconds) {
    attackStep_ = 1.0f / std::max(0.0005f, attackSeconds) /
                  static_cast<float>(sampleRate_);
    sustain_ = clamp01(sustain);
    decayCoeff_ = std::exp(-1.0f / std::max(0.001f, decaySeconds) /
                           static_cast<float>(sampleRate_));
    releaseCoeff_ = std::exp(-1.0f / std::max(0.002f, releaseSeconds) /
                             static_cast<float>(sampleRate_));
  }

  void noteOn() {
    level_ = 0.0f;
    stage_ = Stage::Attack;
  }

  void noteOff() {
    if (stage_ != Stage::Idle) {
      stage_ = Stage::Release;
    }
  }

  float process() {
    switch (stage_) {
      case Stage::Idle:
        return 0.0f;
      case Stage::Attack:
        level_ += attackStep_;
        if (level_ >= 1.0f) {
          level_ = 1.0f;
          stage_ = Stage::Decay;
        }
        break;
      case Stage::Decay:
        level_ = sustain_ + (level_ - sustain_) * decayCoeff_;
        if (std::fabs(level_ - sustain_) < 1.0e-4f) {
          level_ = sustain_;
          stage_ = Stage::Sustain;
        }
        break;
      case Stage::Sustain:
        level_ = sustain_;
        break;
      case Stage::Release:
        level_ *= releaseCoeff_;
        if (level_ < 1.0e-5f) {
          level_ = 0.0f;
          stage_ = Stage::Idle;
        }
        break;
    }
    return level_;
  }

  bool active() const { return stage_ != Stage::Idle || level_ > 1.0e-5f; }
  bool inGate() const {
    return stage_ == Stage::Attack || stage_ == Stage::Decay ||
           stage_ == Stage::Sustain;
  }

 private:
  enum class Stage { Idle, Attack, Decay, Sustain, Release };
  Stage stage_ = Stage::Idle;
  double sampleRate_ = 48000.0;
  float level_ = 0.0f;
  float attackStep_ = 0.01f;
  float decayCoeff_ = 0.999f;
  float releaseCoeff_ = 0.999f;
  float sustain_ = 0.7f;
};

class ExpEnv {
 public:
  void prepare(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    value_ = 0.0f;
    coeff_ = 0.999f;
  }
  void trigger(float seconds) {
    value_ = 1.0f;
    coeff_ = std::exp(-1.0f / std::max(0.002f, seconds) /
                      static_cast<float>(sampleRate_));
  }
  float process() {
    const float out = value_;
    value_ *= coeff_;
    if (value_ < 1.0e-5f) {
      value_ = 0.0f;
    }
    return out;
  }
  bool active() const { return value_ > 1.0e-5f; }

 private:
  double sampleRate_ = 48000.0;
  float value_ = 0.0f;
  float coeff_ = 0.999f;
};

class OnePole {
 public:
  void reset() { y_ = 0.0f; }
  void setCutoff(float hz, double sampleRate) {
    const float x = std::exp(-2.0f * 3.14159265f * std::max(20.0f, hz) /
                             static_cast<float>(sampleRate));
    a_ = 1.0f - x;
  }
  float lowpass(float x) {
    y_ += a_ * (x - y_);
    return y_;
  }
  float highpass(float x) { return x - lowpass(x); }

 private:
  float y_ = 0.0f;
  float a_ = 0.1f;
};

}  // namespace acna::idm
