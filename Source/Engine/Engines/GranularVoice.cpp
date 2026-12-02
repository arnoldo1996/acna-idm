#include "Engine/Engines/GranularVoice.h"

#include <algorithm>
#include <cmath>

namespace acna::idm {
namespace {
constexpr float kTwoPi = 6.28318530718f;
}

void GranularVoice::prepare(double sampleRate, int trackIndex) {
  sampleRate_ = std::max(8000.0, sampleRate);
  track_ = trackIndex;
  env_.prepare(sampleRate_);
  buildSource();
  reset();
}

void GranularVoice::buildSource() {
  const int size = static_cast<int>(sampleRate_ * 2.0);
  source_.assign(static_cast<size_t>(size), 0.0f);
  if (size <= 0) {
    return;
  }

  Rng rng(0x2545f491u ^ static_cast<uint32_t>(track_ * 104729 + 7));
  const float ratios[12] = {1.0f,  1.41f, 1.73f, 2.17f, 2.71f, 3.19f,
                            4.11f, 5.37f, 6.91f, 8.13f, 11.2f, 13.7f};
  float phases[12];
  for (float& p : phases) {
    p = rng.nextFloat();
  }
  float noise = 0.0f;

  for (int i = 0; i < size; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(sampleRate_);
    const float am = 0.65f + 0.35f * std::sin(kTwoPi * (0.11f + track_ * 0.017f) * t);
    float v = 0.0f;
    for (int k = 0; k < 12; ++k) {
      phases[k] += 55.0f * ratios[k] / static_cast<float>(sampleRate_);
      if (phases[k] >= 1.0f) {
        phases[k] -= 1.0f;
      }
      v += std::sin(phases[k] * kTwoPi) /
           std::pow(static_cast<float>(k + 1), 0.72f);
    }
    noise += 0.04f * (rng.nextFloat() * 2.0f - 1.0f - noise);
    v *= 0.16f * am;
    v += noise;
    if (i % 12000 < 40) {
      v += (rng.nextFloat() * 2.0f - 1.0f) * 0.04f;
    }
    source_[static_cast<size_t>(i)] = v;
  }

  float peak = 1.0e-6f;
  for (float v : source_) {
    peak = std::max(peak, std::fabs(v));
  }
  const float scale = 0.9f / peak;
  for (float& v : source_) {
    v *= scale;
  }
}

void GranularVoice::reset() {
  for (Grain& g : grains_) {
    g = {};
  }
  env_.prepare(sampleRate_);
  spawnAccumulator_ = 0.0f;
  gateRemaining_ = 0.0f;
}

void GranularVoice::setParams(const EngineVoiceParams& params) {
  params_ = params;
}

void GranularVoice::setSample(const SampleView& sample) {
  if (sample.data != sample_.data || sample.frames != sample_.frames) {
    for (Grain& g : grains_) {
      g = {};
    }
  }
  sample_ = sample;
}

void GranularVoice::noteOn(float midiNote, float velocity,
                           float gateSeconds) {
  noteHz_ = midiToHz(midiNote);
  velocity_ = 0.12f + 0.88f * clamp01(velocity);
  gateRemaining_ = std::max(0.03f, gateSeconds);
  if (sample_.valid()) {
    int start = 0;
    int end = sample_.frames;
    if (sample_.slices != nullptr && sample_.sliceCount > 0) {
      const int index =
          std::max(0, std::min(sample_.sliceCount - 1, params_.slice));
      start = sample_.slices[index].start;
      end = sample_.slices[index].end;
    }
    const double span = std::max(1, end - start);
    basePosition_ = static_cast<float>(
        start + span * (0.04 + clamp01(params_.morph) * 0.84));
    pitchRatio_ = static_cast<float>(
        (noteHz_ / midiToHz(static_cast<float>(sample_.rootNote))) *
        (sample_.sampleRate / sampleRate_));
  } else {
    pitchRatio_ = std::max(0.08f, noteHz_ / 110.0f);
    basePosition_ = (0.04f + clamp01(params_.morph) * 0.92f) *
                    static_cast<float>(std::max<size_t>(1, source_.size()));
  }
  density_ = 10.0f + clamp01(params_.timbre) * 80.0f;
  grainLength_ = 0.012f + clamp01(params_.harmonics) * 0.13f;
  spray_ = clamp01(params_.lpg) * 0.22f;
  const float d = clamp01(params_.decay);
  env_.set(0.012f, 0.2f + d * 0.4f, 0.6f, 0.25f + d * 1.2f);
  env_.noteOn();
  spawnAccumulator_ = 1.0f;
  for (Grain& g : grains_) {
    g = {};
  }
}

void GranularVoice::allNotesOff() { env_.noteOff(); }

float GranularVoice::readSource(double position) const {
  const int frames = sourceFrames();
  if (frames <= 0) {
    return 0.0f;
  }
  const double size = static_cast<double>(frames);
  while (position < 0.0) {
    position += size;
  }
  while (position >= size) {
    position -= size;
  }
  const int i0 = static_cast<int>(position) % frames;
  const int i1 = (i0 + 1) % frames;
  const float f = static_cast<float>(position - std::floor(position));
  if (sample_.valid()) {
    return sample_.data[i0] * (1.0f - f) + sample_.data[i1] * f;
  }
  return source_[static_cast<size_t>(i0)] * (1.0f - f) +
         source_[static_cast<size_t>(i1)] * f;
}

void GranularVoice::spawnGrain() {
  for (Grain& g : grains_) {
    if (g.active) {
      continue;
    }
    const float size = static_cast<float>(std::max(1, sourceFrames()));
    const float jitter = rng_.range(-spray_, spray_) * size;
    g.position = std::fmod(basePosition_ + jitter, size);
    if (g.position < 0.0f) {
      g.position += size;
    }
    g.rate = pitchRatio_ * rng_.range(0.92f, 1.08f);
    g.age = 0.0f;
    g.length = grainLength_ * rng_.range(0.65f, 1.25f);
    g.amplitude = rng_.range(0.6f, 1.0f);
    g.active = true;
    return;
  }
}

void GranularVoice::render(float* mono, int numFrames) {
  if (!active()) {
    std::fill(mono, mono + numFrames, 0.0f);
    return;
  }
  const float sr = static_cast<float>(sampleRate_);
  const float step = 1.0f / sr;
  density_ = 10.0f + clamp01(params_.timbre) * 80.0f;
  grainLength_ = 0.012f + clamp01(params_.harmonics) * 0.13f;
  spray_ = clamp01(params_.lpg) * 0.22f;

  for (int i = 0; i < numFrames; ++i) {
    const float env = env_.process();
    if (gateRemaining_ > 0.0f) {
      gateRemaining_ -= step;
      if (gateRemaining_ <= 0.0f) {
        env_.noteOff();
      }
    }

    spawnAccumulator_ += density_ * step;
    int spawned = 0;
    while (spawnAccumulator_ >= 1.0f && spawned < 4) {
      spawnAccumulator_ -= 1.0f;
      spawnGrain();
      ++spawned;
    }

    float sum = 0.0f;
    for (Grain& g : grains_) {
      if (!g.active) {
        continue;
      }
      const float window =
          std::sin(3.14159265f * std::min(1.0f, g.age / g.length));
      sum += readSource(g.position) * window * window * g.amplitude;
      g.position += g.rate;
      g.age += step;
      if (g.age >= g.length) {
        g.active = false;
      }
    }

    mono[i] = softClip(sum * env * velocity_ * 0.9f, 1.4f);
  }
}

bool GranularVoice::active() const {
  if (env_.active()) {
    return true;
  }
  for (const Grain& g : grains_) {
    if (g.active) {
      return true;
    }
  }
  return false;
}

}  // namespace acna::idm


