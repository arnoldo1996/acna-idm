#pragma once

#include <array>
#include <memory>
#include <vector>

#include "Engine/Engines/SynthEngine.h"

namespace acna::idm {

// Mixer-facing wrapper around the non-Plaits engines. It owns one instance of
// every engine, switches between them without allocating, schedules note-on
// offsets inside a block and applies track level/pan.
class CustomVoice {
 public:
  CustomVoice();

  void prepare(double sampleRate, int track, int maxBlockSize);
  void reset();

  void setKind(int engineKind);
  int kind() const { return kind_; }

  void setParams(const EngineVoiceParams& params);
  void setSample(const SampleView& sample);
  void setPLocks(float timbre, float morph, float decay);
  void noteOn(float midiNote, float velocity, float gateSeconds,
              int sampleOffset = 0);
  void allNotesOff();

  // Adds the voice into an interleaved stereo track buffer.
  void render(float* stereo, int numFrames);
  bool active() const;

 private:
  struct Event {
    int offset = 0;
    float note = 60.0f;
    float velocity = 1.0f;
    float gate = 0.2f;
  };

  static constexpr int kNumEngines = 7;
  static constexpr int kMaxEvents = 16;

  void renderSegment(float* stereo, int frameOffset, int numFrames);
  SynthEngine* engineForKind(int kind) const;

  std::array<std::unique_ptr<SynthEngine>, kNumEngines> engines_;
  SynthEngine* active_ = nullptr;
  int kind_ = -1;
  EngineVoiceParams params_{};
  SampleView sample_{};
  Event events_[kMaxEvents];
  int eventCount_ = 0;
  std::vector<float> scratch_;
  double sampleRate_ = 48000.0;
  int track_ = 0;
  int maxBlock_ = 512;
};

}  // namespace acna::idm

