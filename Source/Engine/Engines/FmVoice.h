#pragma once

#include "Engine/Engines/SynthEngine.h"

namespace acna::idm {

// Four-operator phase/FM voice. The algorithm, modulator ratios, FM index and
// feedback are all live controls, which makes it suitable for metallic IDM
// basses, bells and short digital stabs.
class FmVoice final : public SynthEngine {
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
  OnePole tone_;
  double sampleRate_ = 48000.0;
  int track_ = 0;
  float noteHz_ = 60.0f;
  float velocity_ = 1.0f;
  float phase_[4] = {};
  float subPhase_ = 0.0f;
  float ratio_[4] = {1.0f, 1.0f, 1.0f, 1.0f};
  float index_ = 2.0f;
  float feedback_ = 0.0f;
  int algorithm_ = 0;
  float lastMod_ = 0.0f;
  float gateRemaining_ = 0.0f;
};

}  // namespace acna::idm
