#pragma once

#include <vector>

#include "Core/Rng.h"
#include "Engine/Engines/SynthEngine.h"

namespace acna::idm {

// Karplus-Strong plucked string. The delay line is excited with filtered
// noise, then damped and fed back. Decay sets ring time, timbre brightness,
// harmonics the pick noise and lpg adds drive.
class PluckVoice final : public SynthEngine {
 public:
  void prepare(double sampleRate, int trackIndex) override;
  void reset() override;
  void setParams(const EngineVoiceParams& params) override;
  void noteOn(float midiNote, float velocity, float gateSeconds) override;
  void allNotesOff() override;
  void render(float* mono, int numFrames) override;
  bool active() const override { return active_; }

 private:
  static constexpr int kMaxDelay = 16384;

  EngineVoiceParams params_{};
  Rng rng_{0x1d3a5d7u};
  double sampleRate_ = 48000.0;
  int track_ = 0;
  std::vector<float> delay_;
  int write_ = 0;
  int length_ = 100;
  int silentSamples_ = 0;
  float feedback_ = 0.95f;
  float damp_ = 0.5f;
  float lpState_ = 0.0f;
  float velocity_ = 1.0f;
  bool active_ = false;
};

}  // namespace acna::idm
