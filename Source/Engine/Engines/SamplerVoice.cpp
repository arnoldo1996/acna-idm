#include "Engine/Engines/SamplerVoice.h"

#include <algorithm>
#include <cmath>

namespace acna::idm {

void SamplerVoice::prepare(double sampleRate, int trackIndex) {
  sampleRate_ = std::max(8000.0, sampleRate);
  track_ = trackIndex;
  env_.prepare(sampleRate_);
  tone_.reset();
  reset();
}

void SamplerVoice::reset() {
  env_.prepare(sampleRate_);
  tone_.reset();
  playing_ = false;
  position_ = 0.0;
  endPosition_ = 0.0;
  gateRemaining_ = 0.0f;
}

void SamplerVoice::setParams(const EngineVoiceParams& params) {
  params_ = params;
}

void SamplerVoice::setSample(const SampleView& sample) {
  if (sample.data != sample_.data || sample.frames != sample_.frames) {
    playing_ = false;
  }
  sample_ = sample;
}

float SamplerVoice::readSample(double position) const {
  if (!sample_.valid() || position < 0.0) {
    return 0.0f;
  }
  const int i0 = static_cast<int>(position);
  if (i0 < 0 || i0 >= sample_.frames) {
    return 0.0f;
  }
  const int i1 = std::min(sample_.frames - 1, i0 + 1);
  const float f = static_cast<float>(position - std::floor(position));
  return sample_.data[i0] * (1.0f - f) + sample_.data[i1] * f;
}

void SamplerVoice::noteOn(float midiNote, float velocity, float gateSeconds) {
  if (!sample_.valid()) {
    playing_ = false;
    return;
  }

  int start = 0;
  int end = sample_.frames;
  if (sample_.slices != nullptr && sample_.sliceCount > 0) {
    const int index =
        std::max(0, std::min(sample_.sliceCount - 1, params_.slice));
    start = std::max(0, std::min(sample_.frames - 1,
                                     sample_.slices[index].start));
    end = std::max(start + 1, std::min(sample_.frames,
                                       sample_.slices[index].end));
  }

  const double length = std::max(1.0, static_cast<double>(end - start));
  position_ = static_cast<double>(start) +
              length * clamp01(params_.morph) * 0.9;
  endPosition_ = static_cast<double>(end);
  if (position_ >= endPosition_) {
    position_ = static_cast<double>(start);
  }

  const double rootHz = midiToHz(static_cast<float>(sample_.rootNote));
  const double noteHz = midiToHz(midiNote);
  const double rateTune = std::pow(2.0, (clamp01(params_.harmonics) - 0.5) *
                                            0.6);
  ratio_ = static_cast<float>((noteHz / rootHz) * rateTune *
                              (sample_.sampleRate / sampleRate_));
  ratio_ = std::max(0.02f, std::min(16.0f, ratio_));

  velocity_ = 0.15f + 0.85f * clamp01(velocity);
  gateRemaining_ = std::max(0.01f, gateSeconds);
  const float d = clamp01(params_.decay);
  env_.set(0.0015f, 0.03f + d * 1.5f, 0.0f, 0.04f + d * 0.7f);
  env_.noteOn();
  tone_.setCutoff(700.0f + clamp01(params_.timbre) * 15000.0f, sampleRate_);
  playing_ = true;
}

void SamplerVoice::allNotesOff() {
  env_.noteOff();
  playing_ = false;
}

void SamplerVoice::render(float* mono, int numFrames) {
  if (!sample_.valid() || !playing_) {
    std::fill(mono, mono + numFrames, 0.0f);
    return;
  }

  const float drive = 1.0f + clamp01(params_.lpg) * 2.0f;
  const float sr = static_cast<float>(sampleRate_);
  for (int i = 0; i < numFrames; ++i) {
    if (position_ >= endPosition_) {
      playing_ = false;
      for (int j = i; j < numFrames; ++j) {
        mono[j] = 0.0f;
      }
      break;
    }
    const float env = env_.process();
    if (gateRemaining_ > 0.0f) {
      gateRemaining_ -= 1.0f / sr;
      if (gateRemaining_ <= 0.0f) {
        env_.noteOff();
      }
    }
    const float s = readSample(position_);
    const float filtered = tone_.lowpass(s);
    mono[i] = softClip(filtered * env * velocity_, drive);
    position_ += ratio_;
  }

  if (!env_.active()) {
    playing_ = false;
  }
}

}  // namespace acna::idm
