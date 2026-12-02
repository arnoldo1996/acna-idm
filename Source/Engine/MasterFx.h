#pragma once

#include <vector>

#include "Engine/DspParams.h"

namespace acna::idm {

// Master bus: tempo delay, Freeverb-style room, drive, bit-crush and a soft
// limiter. Plain C++ so the offline renderer and the tests can use the exact
// same signal path as the plug-in.
class MasterFx {
 public:
  MasterFx() = default;

  void prepare(double sampleRate);
  void reset();

  // `out` already holds the dry mix. `delaySend` and `reverbSend` are mono
  // send buses at the same frame count. Wet returns are added into `out`.
  void process(float* out, const float* delaySend, const float* reverbSend,
               int numFrames, int numChannels, const MasterFxParams& params);

 private:
  struct Comb {
    std::vector<float> buffer;
    int index = 0;
    float store = 0.0f;
  };
  struct Allpass {
    std::vector<float> buffer;
    int index = 0;
  };

  void buildReverb(double sampleRate);
  void processReverb(const float* input, float* wetLeft, float* wetRight,
                     int numFrames, float roomSize, float mix);
  void processDelay(const float* input, float* wetLeft, float* wetRight,
                    int numFrames, const MasterFxParams& params, float mix);

  double sampleRate_ = 48000.0;

  std::vector<float> delayL_;
  std::vector<float> delayR_;
  int delayWrite_ = 0;
  double delaySamples_ = 0.0;
  float smoothedDelayMs_ = 260.0f;
  float smoothedFeedback_ = 0.32f;

  static constexpr int kCombs = 8;
  static constexpr int kAllpasses = 4;
  Comb combL_[kCombs];
  Comb combR_[kCombs];
  Allpass allpassL_[kAllpasses];
  Allpass allpassR_[kAllpasses];
  float reverbFeedback_ = 0.84f;

  std::vector<float> wetL_;
  std::vector<float> wetR_;

  float masterGain_ = 0.8f;
  float crushHoldL_ = 0.0f;
  float crushHoldR_ = 0.0f;
  int crushCounter_ = 0;

  // Reverb tunings at 44.1 kHz.
  static constexpr int kCombTuning[kCombs] = {1116, 1188, 1277, 1356,
                                              1422, 1491, 1557, 1617};
  static constexpr int kAllpassTuning[kAllpasses] = {556, 441, 341, 225};
  static constexpr int kStereoSpread = 23;
};

}  // namespace acna::idm
