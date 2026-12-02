#pragma once

#include <vector>

#include "Core/Rng.h"
#include "Engine/Engines/SynthEngine.h"

namespace acna::idm {

// Built-in granular cloud. The source material is synthesized at prepare time
// (inharmonic partials, noise and slow modulation), so the engine works without
// external samples. Morph sets the read position, timbre the grain density,
// harmonics the grain size and lpg the position/pitch spray.
class GranularVoice final : public SynthEngine {
 public:
  void prepare(double sampleRate, int trackIndex) override;
  void reset() override;
  void setParams(const EngineVoiceParams& params) override;
  void setSample(const SampleView& sample) override;
  void noteOn(float midiNote, float velocity, float gateSeconds) override;
  void allNotesOff() override;
  void render(float* mono, int numFrames) override;
  bool active() const override;

 private:
  void buildSource();
  float readSource(double position) const;
  int sourceFrames() const { return sample_.valid() ? sample_.frames : static_cast<int>(source_.size()); }
  void spawnGrain();

  static constexpr int kGrains = 18;

  struct Grain {
    bool active = false;
    double position = 0.0;
    float rate = 1.0f;
    float age = 0.0f;
    float length = 0.05f;
    float amplitude = 1.0f;
  };

  EngineVoiceParams params_{};
  Adsr env_;
  Rng rng_{0x7f4a7c15u};
  double sampleRate_ = 48000.0;
  int track_ = 0;
  float noteHz_ = 110.0f;
  float velocity_ = 1.0f;
  float gateRemaining_ = 0.0f;
  float basePosition_ = 0.25f;
  float density_ = 24.0f;
  float grainLength_ = 0.06f;
  float spray_ = 0.1f;
  float pitchRatio_ = 1.0f;
  float spawnAccumulator_ = 0.0f;
  std::vector<float> source_;
  SampleView sample_{};
  Grain grains_[kGrains];
};

}  // namespace acna::idm


