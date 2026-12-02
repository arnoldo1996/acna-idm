#include "Engine/Engines/FmVoice.h"

#include <algorithm>

namespace acna::idm {
namespace {
constexpr float kTwoPi = 6.28318530718f;

float sine(float phase) {
  return std::sin(phase * kTwoPi);
}
}  // namespace

void FmVoice::prepare(double sampleRate, int trackIndex) {
  sampleRate_ = std::max(8000.0, sampleRate);
  track_ = trackIndex;
  env_.prepare(sampleRate_);
  tone_.reset();
  reset();
}

void FmVoice::reset() {
  env_.prepare(sampleRate_);
  tone_.reset();
  for (float& p : phase_) {
    p = 0.0f;
  }
  lastMod_ = 0.0f;
  subPhase_ = 0.0f;
  gateRemaining_ = 0.0f;
  noteHz_ = 60.0f;
}

void FmVoice::setParams(const EngineVoiceParams& params) {
  params_ = params;
  index_ = 0.1f + clamp01(params.timbre) * clamp01(params.timbre) * 12.0f;
  feedback_ = clamp01(params.lpg) * 0.65f;
}

void FmVoice::noteOn(float midiNote, float velocity, float gateSeconds) {
  noteHz_ = midiToHz(midiNote);
  velocity_ = 0.15f + 0.85f * clamp01(velocity);
  gateRemaining_ = std::max(0.02f, gateSeconds);

  const float d = clamp01(params_.decay);
  env_.set(0.002f, 0.025f + d * 0.65f, 0.15f + (1.0f - d) * 0.55f,
           0.04f + d * 1.0f);
  env_.noteOn();

  ratio_[0] = 1.0f;
  ratio_[1] = 0.5f * std::pow(2.0f, clamp01(params_.harmonics) * 4.0f);
  ratio_[2] = 0.5f * std::pow(2.0f, clamp01(params_.lpg) * 4.5f);
  ratio_[3] = 0.5f * std::pow(2.0f, (0.5f + clamp01(params_.morph) * 1.5f) *
                                                   2.0f);
  algorithm_ = std::min(3, static_cast<int>(clamp01(params_.morph) * 3.999f));
  const float cutoff = noteHz_ < 165.0f
                           ? 180.0f + clamp01(params_.timbre) * 1600.0f
                           : 1200.0f + clamp01(params_.timbre) * 12000.0f;
  tone_.setCutoff(cutoff, sampleRate_);
  for (float& p : phase_) {
    p = 0.0f;
  }
  lastMod_ = 0.0f;
  subPhase_ = 0.0f;
}

void FmVoice::allNotesOff() { env_.noteOff(); }

void FmVoice::render(float* mono, int numFrames) {
  if (!env_.active()) {
    std::fill(mono, mono + numFrames, 0.0f);
    return;
  }

  const float sr = static_cast<float>(sampleRate_);
  const float base = noteHz_ / sr;
  const float drive = 1.0f + clamp01(params_.lpg) * 2.5f;
  const bool sub = noteHz_ < 140.0f;

  for (int i = 0; i < numFrames; ++i) {
    const float env = env_.process();
    if (gateRemaining_ > 0.0f) {
      gateRemaining_ -= 1.0f / sr;
      if (gateRemaining_ <= 0.0f) {
        env_.noteOff();
      }
    }

    const float m4 = sine(phase_[3] + feedback_ * lastMod_);
    const float m3 = sine(phase_[2] + index_ * 0.6f * m4);
    const float m2 = sine(phase_[1] + index_ * m3);
    const float c1 = sine(phase_[0] + index_ * m2);

    float out = c1;
    if (algorithm_ == 1) {
      out = c1 * 0.72f + sine(phase_[2] + index_ * m4) * 0.38f;
    } else if (algorithm_ == 2) {
      out = sine(phase_[0] + index_ * (m2 + m3 + m4) * 0.45f);
    } else if (algorithm_ == 3) {
      out = c1 * 0.7f + std::sin(subPhase_ * kTwoPi) * 0.35f;
    }

    if (sub) {
      out += std::sin(subPhase_ * kTwoPi) * 0.28f;
    }

    out = tone_.lowpass(out);
    out = softClip(out * env * velocity_ * 0.62f, drive);
    mono[i] = out;
    lastMod_ = m4;

    phase_[0] += base * ratio_[0];
    phase_[1] += base * ratio_[1];
    phase_[2] += base * ratio_[2];
    phase_[3] += base * ratio_[3];
    subPhase_ += base * 0.5f;
    if (subPhase_ >= 1.0f) {
      subPhase_ -= std::floor(subPhase_);
    }
    for (float& p : phase_) {
      if (p >= 1.0f) {
        p -= std::floor(p);
      }
    }
  }
}

}  // namespace acna::idm


