#pragma once

#include "Core/Rng.h"
#include "Engine/Engines/SynthEngine.h"

namespace acna::idm {

// Analog-style drum voice. The track index chooses the circuit:
// 0 kick, 1 snare, 2 hi-hat, 3 percussion. This is intentionally not a sample
// player: every hit is synthesized, so pitch, decay and timbre are live.
class AnalogDrumVoice final : public SynthEngine {
 public:
  void prepare(double sampleRate, int trackIndex) override;
  void reset() override;
  void setParams(const EngineVoiceParams& params) override;
  void noteOn(float midiNote, float velocity, float gateSeconds) override;
  void allNotesOff() override;
  void render(float* mono, int numFrames) override;
  bool active() const override { return active_; }

 private:
  EngineVoiceParams params_{};
  double sampleRate_ = 48000.0;
  int kind_ = 0;
  int track_ = 0;
  float velocity_ = 1.0f;
  float freq_ = 60.0f;
  float gateSeconds_ = 0.1f;
  bool active_ = false;

  ExpEnv amp_;
  ExpEnv tone_;
  ExpEnv noise_;
  ExpEnv click_;
  ExpEnv pitch_;
  OnePole hp_;
  OnePole lp_;
  Rng rng_{0x51ed270bu};

  float phase_[8] = {};
};

}  // namespace acna::idm
