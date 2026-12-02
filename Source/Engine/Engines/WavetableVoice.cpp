#include "Engine/Engines/WavetableVoice.h"

#include <algorithm>
#include <cmath>

#include "Core/Rng.h"

namespace acna::idm {
namespace {
constexpr float kTwoPi = 6.28318530718f;
}

void WavetableVoice::prepare(double sampleRate, int trackIndex) {
  sampleRate_ = std::max(8000.0, sampleRate);
  track_ = trackIndex;
  env_.prepare(sampleRate_);
  tone_.reset();
  buildTables();
  reset();
}

void WavetableVoice::reset() {
  env_.prepare(sampleRate_);
  for (float& p : phase_) {
    p = 0.0f;
  }
  gateRemaining_ = 0.0f;
  tone_.reset();
}

void WavetableVoice::setParams(const EngineVoiceParams& params) {
  params_ = params;
}

void WavetableVoice::buildTables() {
  table_.assign(static_cast<size_t>(kFrames) * kSize, 0.0f);
  Rng rng(0x6d2b79f5u);
  float noiseState = 0.0f;

  for (int frame = 0; frame < kFrames; ++frame) {
    float* table = &table_[static_cast<size_t>(frame) * kSize];
    for (int i = 0; i < kSize; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(kSize);
      const float x = kTwoPi * t;
      float v = 0.0f;
      switch (frame) {
        case 0:
          v = std::sin(x);
          break;
        case 1:
          v = 2.0f / 3.14159265f * std::asin(std::sin(x));
          break;
        case 2:
          for (int h = 1; h <= 24; ++h) {
            v += std::sin(x * h) / static_cast<float>(h);
          }
          v *= 0.55f;
          break;
        case 3:
          for (int h = 1; h <= 31; h += 2) {
            v += std::sin(x * h) / static_cast<float>(h);
          }
          v *= 0.8f;
          break;
        case 4:
          for (int h = 1; h <= 16; ++h) {
            v += std::sin(x * h) / std::pow(static_cast<float>(h), 1.35f);
          }
          v *= 0.7f;
          break;
        case 5: {
          const int peaks[3] = {3, 7, 12};
          for (int p = 0; p < 3; ++p) {
            const float width = 2.0f + p * 2.0f;
            v += std::sin(x * peaks[p]) / (1.0f + p) *
                 std::exp(-std::pow((t - 0.2f - p * 0.22f) * width, 2.0f));
          }
          v += std::sin(x) * 0.35f;
          break;
        }
        case 6:
          for (int h = 1; h <= 12; ++h) {
            const float ratio = 1.0f + h * 0.4142f;
            v += std::sin(x * ratio) / static_cast<float>(h);
          }
          v *= 0.55f;
          break;
        default:
          noiseState += 0.35f * (rng.nextFloat() * 2.0f - 1.0f - noiseState);
          v = noiseState;
          break;
      }
      table[i] = v;
    }
    // Remove DC and normalise.
    float mean = 0.0f;
    for (int i = 0; i < kSize; ++i) {
      mean += table[i];
    }
    mean /= static_cast<float>(kSize);
    float peak = 1.0e-6f;
    for (int i = 0; i < kSize; ++i) {
      table[i] -= mean;
      peak = std::max(peak, std::fabs(table[i]));
    }
    const float scale = 0.95f / peak;
    for (int i = 0; i < kSize; ++i) {
      table[i] *= scale;
    }
  }
}

float WavetableVoice::sampleTable(int frame, float phase) const {
  phase -= std::floor(phase);
  const float x = phase * static_cast<float>(kSize);
  const int i0 = static_cast<int>(x) % kSize;
  const int i1 = (i0 + 1) % kSize;
  const float f = x - std::floor(x);
  const float* table = &table_[static_cast<size_t>(frame) * kSize];
  return table[i0] * (1.0f - f) + table[i1] * f;
}

void WavetableVoice::noteOn(float midiNote, float velocity,
                            float gateSeconds) {
  noteHz_ = midiToHz(midiNote);
  velocity_ = 0.15f + 0.85f * clamp01(velocity);
  gateRemaining_ = std::max(0.02f, gateSeconds);
  const float d = clamp01(params_.decay);
  env_.set(0.004f, 0.08f + d * 0.9f, 0.18f + (1.0f - d) * 0.55f,
           0.08f + d * 1.5f);
  env_.noteOn();
  for (float& p : phase_) {
    p = 0.0f;
  }
  tone_.setCutoff(900.0f + clamp01(params_.lpg) * 15000.0f, sampleRate_);
}

void WavetableVoice::allNotesOff() { env_.noteOff(); }

void WavetableVoice::render(float* mono, int numFrames) {
  if (!env_.active()) {
    std::fill(mono, mono + numFrames, 0.0f);
    return;
  }

  const float sr = static_cast<float>(sampleRate_);
  const float base = noteHz_ / sr;
  const float detune = 0.002f + clamp01(params_.harmonics) * 0.018f;
  const float position = clamp01(params_.morph) * (kFrames - 1);
  const int frameA = std::max(0, std::min(kFrames - 1,
                                          static_cast<int>(position)));
  const int frameB = std::min(kFrames - 1, frameA + 1);
  const float blend = position - static_cast<float>(frameA);
  const float drive = 1.0f + clamp01(params_.lpg) * 3.5f;
  const float warp = clamp01(params_.timbre) * 0.42f;
  const float ratios[3] = {1.0f, 1.0f + detune, 1.0f - detune};

  for (int i = 0; i < numFrames; ++i) {
    const float env = env_.process();
    if (gateRemaining_ > 0.0f) {
      gateRemaining_ -= 1.0f / sr;
      if (gateRemaining_ <= 0.0f) {
        env_.noteOff();
      }
    }

    float sum = 0.0f;
    for (int u = 0; u < 3; ++u) {
      phase_[u] += base * ratios[u];
      if (phase_[u] >= 1.0f) {
        phase_[u] -= 1.0f;
      }
      float warped = phase_[u];
      if (warp > 0.0f) {
        warped += warp * std::sin(kTwoPi * phase_[u]);
      }
      const float a = sampleTable(frameA, warped);
      const float b = sampleTable(frameB, warped);
      sum += a * (1.0f - blend) + b * blend;
    }
    sum *= 0.3333f;

    const float filtered = tone_.lowpass(sum);
    const float out = softClip(filtered * env * velocity_ * 0.8f, drive);
    mono[i] = out;
  }
}

}  // namespace acna::idm
