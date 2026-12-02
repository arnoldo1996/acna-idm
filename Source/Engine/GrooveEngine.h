#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "Core/Pattern.h"
#include "Core/Sequencer.h"
#include "DSP/VoiceInstance.h"
#include "Core/Sample.h"
#include "Core/Song.h"
#include "Engine/DspParams.h"
#include "Engine/Engines/CustomVoice.h"
#include "Engine/MasterFx.h"

namespace acna::idm {

// The complete instrument. Eight Plaits voices, one per track, driven by the
// step sequencer and summed through the master FX. No JUCE dependency: the
// same object is used by the plug-in, the tests and the offline renderer.
class GrooveEngine {
 public:
  GrooveEngine();

  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  void process(float* interleaved, int numFrames, int numChannels,
               const EngineParams& params);

  // Stops all sound immediately and rewinds the internal clock. Pattern data
  // is left untouched.
  void panic();

  // Message-thread preview of a track (used by the on-screen keyboard and the
  // step inspector audition button).
  void triggerPreview(int track, float noteOffset = 0.0f, float velocity = 0.8f);

  PatternStore& patterns() { return patterns_; }
  const PatternStore& patterns() const { return patterns_; }
  Sequencer& sequencer() { return sequencer_; }
  SampleStore& samples() { return samples_; }
  SongStore& songs() { return songs_; }
  const SongStore& songs() const { return songs_; }
  const SampleStore& samples() const { return samples_; }
  const Sequencer& sequencer() const { return sequencer_; }

  float trackPeak(int track) const;
  float masterPeak() const {
    return masterPeak_.load(std::memory_order_relaxed);
  }
  int activeVoices() const {
    return activeVoices_.load(std::memory_order_relaxed);
  }
  uint32_t droppedHits() const {
    return droppedHits_.load(std::memory_order_relaxed);
  }

  double sampleRate() const { return sampleRate_; }

 private:
  struct PendingHit {
    int64_t at = 0;
    Hit hit;
  };

  void processChunk(float* interleaved, int numFrames, int numChannels,
                    const EngineParams& params);
  void scheduleHits(int numFrames, const EngineParams& params);
  void updateTrackConfig(int track, const TrackParams& tp);
  EngineVoiceParams makeEngineParams(int track, const TrackParams& tp) const;
  void triggerHit(const Hit& hit, int offset, const EngineParams& params);
  void clearPending();
  void renderVoices(float* interleaved, int numFrames, int numChannels,
                    const EngineParams& params);

  static constexpr int kMaxPending = 1024;

  VoiceInstance voices_[kTracks];
  CustomVoice custom_[kTracks];
  PatternStore patterns_;
  SampleStore samples_;
  SongStore songs_;
  Sequencer sequencer_;
  MasterFx fx_;

  std::vector<float> trackBuffers_[kTracks];
  std::vector<float> delaySend_;
  std::vector<float> reverbSend_;
  Hit hitScratch_[kMaxPending];

  PendingHit pending_[kMaxPending];
  int pendingCount_ = 0;
  int64_t sampleClock_ = 0;
  bool wasPlaying_ = false;

  EngineParams lastParams_{};
  TrackParams cachedTracks_[kTracks];
  bool configValid_[kTracks] = {};
  float trackGain_[kTracks] = {};

  double sampleRate_ = 48000.0;
  int maxBlock_ = 512;

  std::atomic<float> trackPeak_[kTracks];
  std::atomic<float> masterPeak_{0.0f};
  std::atomic<int> activeVoices_{0};
  std::atomic<uint32_t> droppedHits_{0};
};

}  // namespace acna::idm


