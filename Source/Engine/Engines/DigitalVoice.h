#pragma once

#include "Core/Rng.h"
#include "Engine/Engines/SynthEngine.h"

namespace acna::idm {

// Digital noise / glitch voice: sample-and-hold noise, ring modulation,
// bit-depth reduction and a resonant-ish one-pole colour stage. It is the
// "broken digital" end of the IDM palette.
class DigitalVoice final : public SynthEngine {
 public:
  void prepare(double sampleRate, int trackIndex) override;
  void reset() override;
  void setParams(const EngineVoiceParams& params) override;
  void noteOn(float midiNote, float velocity, float gateSeconds) override;
  void allNotesOff() override;
  void render(float* mono, int numFrames) override;
  bool active() const override { return env_.active(); }

 private:
  EngineVoiceParams params_{};
  Adsr env_;
  OnePole lp_;
  OnePole hp_;
  Rng rng_{0x6a09e667u};
  double sampleRate_ = 48000.0;
  int track_ = 0;
  float noteHz_ = 60.0f;
  float velocity_ = 1.0f;
  float phase_ = 0.0f;
  float shPhase_ = 0.0f;
  float shValue_ = 0.0f;
  float gateRemaining_ = 0.0f;
};

}  // namespace acna::idm
