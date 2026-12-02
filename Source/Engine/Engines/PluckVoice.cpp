#include "Engine/Engines/PluckVoice.h"

#include <algorithm>
#include <cmath>

namespace acna::idm {

void PluckVoice::prepare(double sampleRate, int trackIndex) {
  sampleRate_ = std::max(8000.0, sampleRate);
  track_ = trackIndex;
  delay_.assign(kMaxDelay, 0.0f);
  reset();
}

void PluckVoice::reset() {
  std::fill(delay_.begin(), delay_.end(), 0.0f);
  write_ = 0;
  length_ = 100;
  silentSamples_ = 0;
  lpState_ = 0.0f;
  active_ = false;
}

void PluckVoice::setParams(const EngineVoiceParams& params) {
  params_ = params;
}

void PluckVoice::noteOn(float midiNote, float velocity, float gateSeconds) {
  (void)gateSeconds;
  const float hz = std::max(20.0f, midiToHz(midiNote));
  length_ = std::max(8, std::min(kMaxDelay - 2,
                                static_cast<int>(sampleRate_ / hz)));
  velocity_ = 0.15f + 0.85f * clamp01(velocity);
  feedback_ = 0.86f + clamp01(params_.decay) * 0.13f;
  damp_ = 0.14f + clamp01(params_.timbre) * 0.75f;
  silentSamples_ = 0;
  lpState_ = 0.0f;
  active_ = true;

  std::fill(delay_.begin(), delay_.end(), 0.0f);
  rng_.reseed(0x9e3779b9u ^ static_cast<uint32_t>(track_ * 131 + 3));
  const float excite = 0.08f + clamp01(params_.harmonics) * 0.75f;
  float state = 0.0f;
  for (int i = 0; i < length_; ++i) {
    state += excite * (rng_.nextFloat() * 2.0f - 1.0f - state);
    delay_[static_cast<size_t>(i)] = state * 0.8f;
  }
  write_ = length_;
}

void PluckVoice::allNotesOff() {
  active_ = false;
}

void PluckVoice::render(float* mono, int numFrames) {
  if (!active_) {
    std::fill(mono, mono + numFrames, 0.0f);
    return;
  }

  const float drive = 1.0f + clamp01(params_.lpg) * 2.2f;
  for (int i = 0; i < numFrames; ++i) {
    int read = write_ - length_;
    if (read < 0) {
      read += kMaxDelay;
    }
    const float out = delay_[static_cast<size_t>(read)];
    lpState_ += damp_ * (out - lpState_);
    delay_[static_cast<size_t>(write_)] = lpState_ * feedback_;
    write_ = (write_ + 1) % kMaxDelay;

    mono[i] = softClip(out * velocity_ * 0.9f, drive);

    if (std::fabs(out) < 1.0e-5f) {
      if (++silentSamples_ > 2000) {
        active_ = false;
        for (int j = i + 1; j < numFrames; ++j) {
          mono[j] = 0.0f;
        }
        break;
      }
    } else {
      silentSamples_ = 0;
    }
  }
}

}  // namespace acna::idm
