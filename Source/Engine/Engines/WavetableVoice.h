#pragma once

#include <vector>

#include "Engine/Engines/SynthEngine.h"

namespace acna::idm {

// Additive wavetable voice with phase distortion, three detuned unison voices
// and a soft drive stage. The eight frames move from clean analog shapes to
// formant and metallic spectra.
class WavetableVoice final : public SynthEngine {
 public:
  void prepare(double sampleRate, int trackIndex) override;
  void reset() override;
  void setParams(const EngineVoiceParams& params) override;
  void noteOn(float midiNote, float velocity, float gateSeconds) override;
  void allNotesOff() override;
  void render(float* mono, int numFrames) override;
  bool active() const override { return env_.active(); }

 private:
  void buildTables();
  float sampleTable(int frame, float phase) const;

  static constexpr int kFrames = 8;
  static constexpr int kSize = 2048;

  EngineVoiceParams params_{};
  Adsr env_;
  OnePole tone_;
  double sampleRate_ = 48000.0;
  int track_ = 0;
  float noteHz_ = 60.0f;
  float velocity_ = 1.0f;
  float phase_[3] = {};
  float gateRemaining_ = 0.0f;
  std::vector<float> table_;
};

}  // namespace acna::idm
