#include "Engine/Engines/CustomVoice.h"

#include <algorithm>
#include <cmath>

#include "Engine/Engines/AnalogDrumVoice.h"
#include "Engine/Engines/DigitalVoice.h"
#include "Engine/Engines/FmVoice.h"
#include "Engine/Engines/GranularVoice.h"
#include "Engine/Engines/PluckVoice.h"
#include "Engine/Engines/SamplerVoice.h"
#include "Engine/Engines/WavetableVoice.h"

namespace acna::idm {

CustomVoice::CustomVoice() {
  engines_[0] = std::make_unique<FmVoice>();
  engines_[1] = std::make_unique<AnalogDrumVoice>();
  engines_[2] = std::make_unique<WavetableVoice>();
  engines_[3] = std::make_unique<GranularVoice>();
  engines_[4] = std::make_unique<PluckVoice>();
  engines_[5] = std::make_unique<DigitalVoice>();
  engines_[6] = std::make_unique<SamplerVoice>();
}

void CustomVoice::prepare(double sampleRate, int track, int maxBlockSize) {
  sampleRate_ = std::max(8000.0, sampleRate);
  track_ = track;
  maxBlock_ = std::max(64, maxBlockSize);
  scratch_.assign(static_cast<size_t>(maxBlock_), 0.0f);
  for (auto& engine : engines_) {
    engine->prepare(sampleRate_, track_);
  }
  reset();
}

void CustomVoice::reset() {
  for (auto& engine : engines_) {
    engine->reset();
  }
  eventCount_ = 0;
}

SynthEngine* CustomVoice::engineForKind(int kind) const {
  switch (kind) {
    case 1: return engines_[0].get();
    case 2: return engines_[1].get();
    case 3: return engines_[2].get();
    case 4: return engines_[3].get();
    case 5: return engines_[4].get();
    case 6: return engines_[5].get();
    case 7: return engines_[6].get();
    default: return nullptr;
  }
}

void CustomVoice::setKind(int engineKind) {
  if (engineKind == kind_) {
    return;
  }
  if (active_ != nullptr) {
    active_->allNotesOff();
  }
  kind_ = engineKind;
  active_ = engineForKind(engineKind);
  if (active_ != nullptr) {
    active_->setSample(sample_);
    active_->setParams(params_);
    active_->reset();
  }
}

void CustomVoice::setParams(const EngineVoiceParams& params) {
  params_ = params;
  for (auto& engine : engines_) {
    engine->setParams(params_);
  }
}

void CustomVoice::setSample(const SampleView& sample) {
  sample_ = sample;
  for (auto& engine : engines_) {
    engine->setSample(sample_);
  }
}

void CustomVoice::setPLocks(float timbre, float morph, float decay) {
  params_.timbre = timbre;
  params_.morph = morph;
  params_.decay = decay;
  if (active_ != nullptr) {
    active_->setParams(params_);
  }
}

void CustomVoice::noteOn(float midiNote, float velocity, float gateSeconds,
                         int sampleOffset) {
  if (active_ == nullptr || eventCount_ >= kMaxEvents) {
    return;
  }
  Event& event = events_[eventCount_++];
  event.offset = std::max(0, sampleOffset);
  event.note = midiNote;
  event.velocity = velocity;
  event.gate = std::max(0.01f, gateSeconds);
}

void CustomVoice::allNotesOff() {
  if (active_ != nullptr) {
    active_->allNotesOff();
  }
  eventCount_ = 0;
}

void CustomVoice::render(float* stereo, int numFrames) {
  if (active_ == nullptr || numFrames <= 0) {
    return;
  }

  // Insertion sort: the event list is tiny and remains allocation free.
  for (int i = 1; i < eventCount_; ++i) {
    const Event key = events_[i];
    int j = i - 1;
    while (j >= 0 && events_[j].offset > key.offset) {
      events_[j + 1] = events_[j];
      --j;
    }
    events_[j + 1] = key;
  }

  int position = 0;
  for (int e = 0; e < eventCount_; ++e) {
    const int offset = std::max(0, std::min(numFrames - 1, events_[e].offset));
    if (offset > position) {
      renderSegment(stereo, position, offset - position);
      position = offset;
    }
    active_->noteOn(events_[e].note, events_[e].velocity, events_[e].gate);
  }
  if (position < numFrames) {
    renderSegment(stereo, position, numFrames - position);
  }
  eventCount_ = 0;
}

void CustomVoice::renderSegment(float* stereo, int frameOffset, int numFrames) {
  if (active_ == nullptr || numFrames <= 0) {
    return;
  }
  if (scratch_.size() < static_cast<size_t>(numFrames)) {
    scratch_.resize(static_cast<size_t>(numFrames), 0.0f);
  }
  float* mono = scratch_.data();
  std::fill(mono, mono + numFrames, 0.0f);
  active_->render(mono, numFrames);

  // Level-match the engines so switching does not jump the mixer.
  float engineGain = 1.0f;
  switch (kind_) {
    case 1: engineGain = 0.65f; break;  // FM
    case 2: engineGain = 0.80f; break;  // analog kit
    case 3: engineGain = 0.85f; break;  // wavetable
    case 4: engineGain = 1.00f; break;  // grains
    case 5: engineGain = 0.85f; break;  // pluck
    case 6: engineGain = 0.80f; break;  // digital
    case 7: engineGain = 1.00f; break;  // sampler
    default: break;
  }
  const float level =
      std::max(0.0f, std::min(1.0f, params_.level)) * engineGain;
  const float pan = std::max(-1.0f, std::min(1.0f, params_.pan));
  const float angle = (pan + 1.0f) * 0.25f * 3.14159265f;
  const float left = std::cos(angle) * level;
  const float right = std::sin(angle) * level;

  for (int i = 0; i < numFrames; ++i) {
    const size_t outIndex = static_cast<size_t>(frameOffset + i) * 2;
    stereo[outIndex] += mono[i] * left;
    stereo[outIndex + 1] += mono[i] * right;
  }
}

bool CustomVoice::active() const {
  return active_ != nullptr && (active_->active() || eventCount_ > 0);
}

}  // namespace acna::idm

