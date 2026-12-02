#pragma once

#include "Engine/Engines/SynthEngine.h"

namespace acna::idm {

// Slice sampler. A note plays one slice from the loaded sample. The step's
// SLICE lane chooses the slice; morph offsets the start inside it, harmonics
// adds a rate multiplier, timbre filters, decay shortens the envelope and lpg
// adds drive.
class SamplerVoice final : public SynthEngine {
 public:
  void prepare(double sampleRate, int trackIndex) override;
  void reset() override;
  void setParams(const EngineVoiceParams& params) override;
  void setSample(const SampleView& sample) override;
  void noteOn(float midiNote, float velocity, float gateSeconds) override;
  void allNotesOff() override;
  void render(float* mono, int numFrames) override;
  bool active() const override { return playing_ && env_.active(); }

 private:
  float readSample(double position) const;

  EngineVoiceParams params_{};
  SampleView sample_{};
  Adsr env_;
  OnePole tone_;
  double sampleRate_ = 48000.0;
  int track_ = 0;
  float velocity_ = 1.0f;
  float ratio_ = 1.0f;
  double position_ = 0.0;
  double endPosition_ = 0.0;
  float gateRemaining_ = 0.0f;
  bool playing_ = false;
};

}  // namespace acna::idm
