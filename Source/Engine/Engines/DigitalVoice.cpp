#include "Engine/Engines/DigitalVoice.h"

#include <algorithm>
#include <cmath>

namespace acna::idm {
namespace {
constexpr float kTwoPi = 6.28318530718f;
}

void DigitalVoice::prepare(double sampleRate, int trackIndex) {
  sampleRate_ = std::max(8000.0, sampleRate);
  track_ = trackIndex;
  env_.prepare(sampleRate_);
  reset();
}

void DigitalVoice::reset() {
  env_.prepare(sampleRate_);
  lp_.reset();
  hp_.reset();
  phase_ = 0.0f;
  shPhase_ = 0.0f;
  shValue_ = 0.0f;
  gateRemaining_ = 0.0f;
}

void DigitalVoice::setParams(const EngineVoiceParams& params) {
  params_ = params;
}

void DigitalVoice::noteOn(float midiNote, float velocity,
                          float gateSeconds) {
  noteHz_ = midiToHz(midiNote);
  velocity_ = 0.12f + 0.88f * clamp01(velocity);
  gateRemaining_ = std::max(0.02f, gateSeconds);
  const float d = clamp01(params_.decay);
  env_.set(0.0015f, 0.03f + d * 0.45f, 0.12f + (1.0f - d) * 0.35f,
           0.05f + d * 0.8f);
  env_.noteOn();
  phase_ = 0.0f;
  shPhase_ = 1.0f;
  lp_.setCutoff(500.0f + clamp01(params_.lpg) * 14000.0f, sampleRate_);
  hp_.setCutoff(25.0f, sampleRate_);
}

void DigitalVoice::allNotesOff() { env_.noteOff(); }

void DigitalVoice::render(float* mono, int numFrames) {
  if (!env_.active()) {
    std::fill(mono, mono + numFrames, 0.0f);
    return;
  }

  const float sr = static_cast<float>(sampleRate_);
  const float shRate = 500.0f + clamp01(params_.timbre) * 18000.0f;
  const float ringRatio = 1.0f + clamp01(params_.harmonics) * 7.0f;
  const float toneMix = 0.12f + clamp01(params_.harmonics) * 0.65f;
  const float bits = 12.0f - clamp01(params_.morph) * 9.0f;
  const float levels = std::pow(2.0f, bits - 1.0f);
  const float drive = 1.0f + clamp01(params_.lpg) * 1.5f;

  for (int i = 0; i < numFrames; ++i) {
    const float env = env_.process();
    if (gateRemaining_ > 0.0f) {
      gateRemaining_ -= 1.0f / sr;
      if (gateRemaining_ <= 0.0f) {
        env_.noteOff();
      }
    }

    shPhase_ += shRate / sr;
    if (shPhase_ >= 1.0f) {
      shPhase_ -= std::floor(shPhase_);
      shValue_ = rng_.nextFloat() * 2.0f - 1.0f;
    }

    phase_ += noteHz_ * ringRatio / sr;
    if (phase_ >= 1.0f) {
      phase_ -= 1.0f;
    }
    const float ring = std::sin(phase_ * kTwoPi);
    float v = shValue_ * (1.0f - toneMix) + ring * toneMix;
    v = hp_.highpass(lp_.lowpass(v));
    v = std::round(v * levels) / levels;
    mono[i] = softClip(v * env * velocity_ * 0.6f, drive);
  }
}

}  // namespace acna::idm
