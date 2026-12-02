#include "Engine/MasterFx.h"

#include <algorithm>
#include <cmath>

namespace acna::idm {
namespace {
constexpr float kPi = 3.14159265358979f;
float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
}  // namespace

void MasterFx::prepare(double sampleRate) {
  sampleRate_ = std::max(8000.0, std::min(192000.0, sampleRate));
  const int delaySize = static_cast<int>(sampleRate_ * 2.1) + 4;
  delayL_.assign(static_cast<size_t>(delaySize), 0.0f);
  delayR_.assign(static_cast<size_t>(delaySize), 0.0f);
  delayWrite_ = 0;
  smoothedDelayMs_ = 260.0f;
  delaySamples_ = smoothedDelayMs_ * 0.001 * sampleRate_;
  wetL_.assign(8192, 0.0f);
  wetR_.assign(8192, 0.0f);
  buildReverb(sampleRate_);
  reset();
}

void MasterFx::reset() {
  std::fill(delayL_.begin(), delayL_.end(), 0.0f);
  std::fill(delayR_.begin(), delayR_.end(), 0.0f);
  delayWrite_ = 0;
  for (int i = 0; i < kCombs; ++i) {
    std::fill(combL_[i].buffer.begin(), combL_[i].buffer.end(), 0.0f);
    std::fill(combR_[i].buffer.begin(), combR_[i].buffer.end(), 0.0f);
    combL_[i].store = combR_[i].store = 0.0f;
    combL_[i].index = combR_[i].index = 0;
  }
  for (int i = 0; i < kAllpasses; ++i) {
    std::fill(allpassL_[i].buffer.begin(), allpassL_[i].buffer.end(), 0.0f);
    std::fill(allpassR_[i].buffer.begin(), allpassR_[i].buffer.end(), 0.0f);
    allpassL_[i].index = allpassR_[i].index = 0;
  }
  masterGain_ = 0.8f;
  crushHoldL_ = crushHoldR_ = 0.0f;
  crushCounter_ = 0;
  reverbFeedback_ = 0.84f;
}

void MasterFx::buildReverb(double sampleRate) {
  const double scale = sampleRate / 44100.0;
  for (int i = 0; i < kCombs; ++i) {
    const int leftSize = std::max(8, static_cast<int>(kCombTuning[i] * scale));
    const int rightSize =
        std::max(8, static_cast<int>((kCombTuning[i] + kStereoSpread) * scale));
    combL_[i].buffer.assign(static_cast<size_t>(leftSize), 0.0f);
    combR_[i].buffer.assign(static_cast<size_t>(rightSize), 0.0f);
    combL_[i].index = combR_[i].index = 0;
    combL_[i].store = combR_[i].store = 0.0f;
  }
  for (int i = 0; i < kAllpasses; ++i) {
    const int leftSize = std::max(4, static_cast<int>(kAllpassTuning[i] * scale));
    const int rightSize =
        std::max(4, static_cast<int>((kAllpassTuning[i] + kStereoSpread) * scale));
    allpassL_[i].buffer.assign(static_cast<size_t>(leftSize), 0.0f);
    allpassR_[i].buffer.assign(static_cast<size_t>(rightSize), 0.0f);
    allpassL_[i].index = allpassR_[i].index = 0;
  }
}

void MasterFx::process(float* out, const float* delaySend, const float* reverbSend,
                       int numFrames, int numChannels,
                       const MasterFxParams& params) {
  if (numFrames <= 0 || out == nullptr) {
    return;
  }
  if (wetL_.size() < static_cast<size_t>(numFrames)) {
    wetL_.resize(static_cast<size_t>(numFrames), 0.0f);
    wetR_.resize(static_cast<size_t>(numFrames), 0.0f);
  }
  std::fill(wetL_.begin(), wetL_.begin() + numFrames, 0.0f);
  std::fill(wetR_.begin(), wetR_.begin() + numFrames, 0.0f);

  const float delayMix = clampf(params.delayMix, 0.0f, 1.0f);
  const float reverbMix = clampf(params.reverbMix, 0.0f, 1.0f);
  const float drive = clampf(params.drive, 0.0f, 1.0f);
  const float crush = clampf(params.crush, 0.0f, 1.0f);

  if (delayMix > 1.0e-4f && delaySend != nullptr) {
    processDelay(delaySend, wetL_.data(), wetR_.data(), numFrames, params,
                 delayMix);
  }
  if (reverbMix > 1.0e-4f && reverbSend != nullptr) {
    processReverb(reverbSend, wetL_.data(), wetR_.data(), numFrames,
                  params.reverbSize, reverbMix);
  }

  const float drivePre = 1.0f + drive * 11.0f;
  const float driveNorm = 1.0f / std::tanh(drivePre * 0.85f);
  const float bitLevels = std::pow(2.0f, 15.0f - crush * 11.0f);
  const int holdRate = 1 + static_cast<int>(crush * 27.0f);
  const float targetMaster = clampf(params.master, 0.0f, 1.2f);

  for (int i = 0; i < numFrames; ++i) {
    float left = out[static_cast<size_t>(i) * numChannels];
    float right = numChannels > 1 ? out[static_cast<size_t>(i) * numChannels + 1]
                                  : left;

    left += wetL_[static_cast<size_t>(i)];
    right += wetR_[static_cast<size_t>(i)];

    if (drive > 1.0e-4f) {
      left = std::tanh(left * drivePre) * driveNorm;
      right = std::tanh(right * drivePre) * driveNorm;
    }

    if (crush > 1.0e-4f) {
      if (++crushCounter_ >= holdRate) {
        crushCounter_ = 0;
        crushHoldL_ = std::round(left * bitLevels) / bitLevels;
        crushHoldR_ = std::round(right * bitLevels) / bitLevels;
      }
      left = crushHoldL_;
      right = crushHoldR_;
    }

    masterGain_ += (targetMaster - masterGain_) * 0.0015f;
    left = std::tanh(left * masterGain_ * 1.12f) * 0.94f;
    right = std::tanh(right * masterGain_ * 1.12f) * 0.94f;

    out[static_cast<size_t>(i) * numChannels] = left;
    if (numChannels > 1) {
      out[static_cast<size_t>(i) * numChannels + 1] = right;
    }
  }
}

void MasterFx::processDelay(const float* input, float* wetLeft, float* wetRight,
                            int numFrames, const MasterFxParams& params,
                            float mix) {
  const float targetMs = clampf(params.delayMs, 20.0f, 2000.0f);
  const float targetFeedback = clampf(params.feedback, 0.0f, 0.94f);
  const int bufferSize = static_cast<int>(delayL_.size());
  if (bufferSize < 64) {
    return;
  }

  for (int i = 0; i < numFrames; ++i) {
    smoothedDelayMs_ += (targetMs - smoothedDelayMs_) * 0.0008f;
    smoothedFeedback_ += (targetFeedback - smoothedFeedback_) * 0.002f;
    delaySamples_ = static_cast<double>(smoothedDelayMs_) * 0.001 * sampleRate_;
    delaySamples_ = std::max(8.0, std::min(static_cast<double>(bufferSize - 8),
                                           delaySamples_));

    double readPos = static_cast<double>(delayWrite_) - delaySamples_;
    while (readPos < 0.0) {
      readPos += bufferSize;
    }
    while (readPos >= bufferSize) {
      readPos -= bufferSize;
    }
    const int i0 = static_cast<int>(readPos);
    const int i1 = (i0 + 1) % bufferSize;
    const float frac = static_cast<float>(readPos - i0);
    const float leftOut = delayL_[static_cast<size_t>(i0)] * (1.0f - frac) +
                          delayL_[static_cast<size_t>(i1)] * frac;
    const float rightOut = delayR_[static_cast<size_t>(i0)] * (1.0f - frac) +
                           delayR_[static_cast<size_t>(i1)] * frac;

    const float in = input[i] * 0.6f;
    // Cross-feed the taps for a wide ping-pong repeat.
    delayL_[static_cast<size_t>(delayWrite_)] =
        in + rightOut * smoothedFeedback_;
    delayR_[static_cast<size_t>(delayWrite_)] =
        in + leftOut * smoothedFeedback_;
    delayWrite_ = (delayWrite_ + 1) % bufferSize;

    wetLeft[i] += leftOut * mix;
    wetRight[i] += rightOut * mix;
  }
}

void MasterFx::processReverb(const float* input, float* wetLeft, float* wetRight,
                             int numFrames, float roomSize, float mix) {
  roomSize = clampf(roomSize, 0.0f, 1.0f);
  const float targetFeedback = 0.66f + roomSize * 0.30f;
  const float damp = 0.22f + (1.0f - roomSize) * 0.25f;

  for (int i = 0; i < numFrames; ++i) {
    reverbFeedback_ += (targetFeedback - reverbFeedback_) * 0.002f;
    const float mono = input[i] * 0.012f;

    float left = 0.0f;
    for (int c = 0; c < kCombs; ++c) {
      auto& comb = combL_[c];
      const int size = static_cast<int>(comb.buffer.size());
      const float out = comb.buffer[static_cast<size_t>(comb.index)];
      comb.store = out * (1.0f - damp) + comb.store * damp;
      comb.buffer[static_cast<size_t>(comb.index)] =
          mono + comb.store * reverbFeedback_;
      comb.index = (comb.index + 1) % size;
      left += out;
    }
    for (int a = 0; a < kAllpasses; ++a) {
      auto& ap = allpassL_[a];
      const int size = static_cast<int>(ap.buffer.size());
      const float bufout = ap.buffer[static_cast<size_t>(ap.index)];
      ap.buffer[static_cast<size_t>(ap.index)] = left + bufout * 0.5f;
      ap.index = (ap.index + 1) % size;
      left = bufout - left;
    }

    float right = 0.0f;
    for (int c = 0; c < kCombs; ++c) {
      auto& comb = combR_[c];
      const int size = static_cast<int>(comb.buffer.size());
      const float out = comb.buffer[static_cast<size_t>(comb.index)];
      comb.store = out * (1.0f - damp) + comb.store * damp;
      comb.buffer[static_cast<size_t>(comb.index)] =
          mono + comb.store * reverbFeedback_;
      comb.index = (comb.index + 1) % size;
      right += out;
    }
    for (int a = 0; a < kAllpasses; ++a) {
      auto& ap = allpassR_[a];
      const int size = static_cast<int>(ap.buffer.size());
      const float bufout = ap.buffer[static_cast<size_t>(ap.index)];
      ap.buffer[static_cast<size_t>(ap.index)] = right + bufout * 0.5f;
      ap.index = (ap.index + 1) % size;
      right = bufout - right;
    }

    wetLeft[i] += left * 0.55f * mix;
    wetRight[i] += right * 0.55f * mix;
  }
}

}  // namespace acna::idm
