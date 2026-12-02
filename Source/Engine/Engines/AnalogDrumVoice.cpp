#include "Engine/Engines/AnalogDrumVoice.h"

#include <algorithm>
#include <cmath>

namespace acna::idm {
namespace {
constexpr float kTwoPi = 6.28318530718f;

float sine(float phase) { return std::sin(phase * kTwoPi); }
}  // namespace

void AnalogDrumVoice::prepare(double sampleRate, int trackIndex) {
  sampleRate_ = std::max(8000.0, sampleRate);
  track_ = trackIndex;
  kind_ = ((trackIndex % 4) + 4) % 4;
  amp_.prepare(sampleRate_);
  tone_.prepare(sampleRate_);
  noise_.prepare(sampleRate_);
  click_.prepare(sampleRate_);
  pitch_.prepare(sampleRate_);
  reset();
}

void AnalogDrumVoice::reset() {
  for (float& p : phase_) {
    p = 0.0f;
  }
  hp_.reset();
  lp_.reset();
  active_ = false;
  amp_.prepare(sampleRate_);
  tone_.prepare(sampleRate_);
  noise_.prepare(sampleRate_);
  click_.prepare(sampleRate_);
  pitch_.prepare(sampleRate_);
}

void AnalogDrumVoice::setParams(const EngineVoiceParams& params) {
  params_ = params;
}

void AnalogDrumVoice::noteOn(float midiNote, float velocity,
                             float gateSeconds) {
  freq_ = midiToHz(midiNote);
  velocity_ = 0.12f + 0.88f * clamp01(velocity);
  gateSeconds_ = std::max(0.01f, gateSeconds);
  const float d = clamp01(params_.decay);
  const float t = clamp01(params_.timbre);
  const float m = clamp01(params_.morph);
  const float h = clamp01(params_.harmonics);

  for (float& p : phase_) {
    p = 0.0f;
  }
  rng_.reseed(0x9e3779b9u ^ static_cast<uint32_t>(track_ * 7919 + 17));

  switch (kind_) {
    case 0:  // kick
      amp_.trigger(0.18f + d * 0.65f);
      pitch_.trigger(0.018f + h * 0.035f);
      click_.trigger(0.004f + m * 0.008f);
      hp_.setCutoff(30.0f, sampleRate_);
      break;
    case 1:  // snare
      amp_.trigger(0.10f + d * 0.35f);
      tone_.trigger(0.06f + d * 0.12f);
      noise_.trigger(0.09f + d * 0.28f);
      click_.trigger(0.003f);
      hp_.setCutoff(150.0f, sampleRate_);
      lp_.setCutoff(1200.0f + t * 7000.0f, sampleRate_);
      break;
    case 2:  // hat
      amp_.trigger(std::max(0.025f, std::min(0.45f, gateSeconds_ * 0.9f)));
      tone_.trigger(0.02f + d * 0.1f);
      noise_.trigger(0.015f + d * 0.1f);
      hp_.setCutoff(4500.0f + t * 5000.0f, sampleRate_);
      break;
    default:  // percussion
      amp_.trigger(0.12f + d * 0.45f);
      tone_.trigger(0.08f + d * 0.35f);
      click_.trigger(0.004f);
      hp_.setCutoff(180.0f + t * 900.0f, sampleRate_);
      break;
  }
  active_ = true;
}

void AnalogDrumVoice::allNotesOff() {
  amp_.trigger(0.015f);
  tone_.trigger(0.015f);
  noise_.trigger(0.015f);
  click_.trigger(0.01f);
}

void AnalogDrumVoice::render(float* mono, int numFrames) {
  if (!active_) {
    std::fill(mono, mono + numFrames, 0.0f);
    return;
  }

  const float sr = static_cast<float>(sampleRate_);
  const float t = clamp01(params_.timbre);
  const float m = clamp01(params_.morph);
  const float h = clamp01(params_.harmonics);
  const float drive = 1.0f + clamp01(params_.lpg) * 2.0f;

  for (int i = 0; i < numFrames; ++i) {
    const float amp = amp_.process();
    const float noise = rng_.nextFloat() * 2.0f - 1.0f;
    float out = 0.0f;

    switch (kind_) {
      case 0: {  // kick
        const float p = pitch_.process();
        const float f = freq_ * (1.0f + (1.5f + h * 2.5f) * p);
        phase_[0] += f / sr;
        if (phase_[0] >= 1.0f) phase_[0] -= 1.0f;
        const float body = sine(phase_[0]);
        const float click = hp_.highpass(noise) * click_.process() *
                            (0.15f + m * 0.75f);
        out = body * amp * 1.35f + click;
        break;
      }
      case 1: {  // snare
        phase_[0] += freq_ * 1.84f / sr;
        phase_[1] += freq_ * 3.11f / sr;
        if (phase_[0] >= 1.0f) phase_[0] -= 1.0f;
        if (phase_[1] >= 1.0f) phase_[1] -= 1.0f;
        const float body =
            (sine(phase_[0]) * 0.45f + sine(phase_[1]) * 0.55f) *
            tone_.process();
        const float n = hp_.highpass(lp_.lowpass(noise));
        out = body * 0.62f + n * noise_.process() * (0.45f + m * 1.1f);
        break;
      }
      case 2: {  // hat
        const float base = freq_ * (4.0f + h * 6.0f);
        const float ratios[6] = {1.0f, 1.47f, 1.93f, 2.41f, 2.89f, 3.37f};
        float metal = 0.0f;
        for (int k = 0; k < 6; ++k) {
          phase_[k] += base * ratios[k] / sr;
          if (phase_[k] >= 1.0f) phase_[k] -= 1.0f;
          metal += phase_[k] < 0.5f ? 1.0f : -1.0f;
        }
        metal /= 6.0f;
        const float n = noise_.process() * noise * (0.15f + m * 0.7f);
        out = (hp_.highpass(metal) + n) * amp * 0.55f;
        break;
      }
      default: {  // percussion
        phase_[0] += freq_ / sr;
        phase_[1] += freq_ * 2.76f / sr;
        phase_[2] += freq_ * 5.41f / sr;
        for (int k = 0; k < 3; ++k) {
          if (phase_[k] >= 1.0f) phase_[k] -= 1.0f;
        }
        const float body =
            (sine(phase_[0]) * 0.5f + sine(phase_[1]) * 0.3f +
             sine(phase_[2]) * 0.2f) *
            tone_.process();
        const float click = hp_.highpass(noise) * click_.process() *
                            (0.1f + m * 0.5f);
        out = body + click;
        break;
      }
    }

    const float kindGain = kind_ == 0 ? 0.62f
                           : kind_ == 1 ? 0.90f
                           : kind_ == 2 ? 1.28f
                                        : 0.85f;
    mono[i] = softClip(out * amp * velocity_ * 0.8f * kindGain, drive);
  }

  active_ = amp_.active() || tone_.active() || noise_.active() ||
            click_.active();
}

}  // namespace acna::idm
