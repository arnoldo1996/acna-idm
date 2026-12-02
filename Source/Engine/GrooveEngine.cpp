#include "Engine/GrooveEngine.h"

#include <algorithm>
#include <cmath>

namespace acna::idm {
namespace {
float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

bool trackDiffers(const TrackParams& a, const TrackParams& b) {
  return a.engine != b.engine || a.model != b.model ||
         a.rootNote != b.rootNote || a.level != b.level ||
         a.pan != b.pan || a.send != b.send || a.tune != b.tune ||
         a.harmonics != b.harmonics || a.timbre != b.timbre ||
         a.morph != b.morph || a.decay != b.decay || a.lpg != b.lpg ||
         a.gate != b.gate || a.mute != b.mute || a.solo != b.solo;
}
}  // namespace

GrooveEngine::GrooveEngine() {
  for (auto& p : trackPeak_) {
    p.store(0.0f, std::memory_order_relaxed);
  }
  lastParams_ = defaultEngineParams();
}

void GrooveEngine::prepare(double sampleRate, int maxBlockSize) {
  sampleRate_ = std::max(8000.0, std::min(192000.0, sampleRate));
  maxBlock_ = std::max(256, maxBlockSize);
  for (int t = 0; t < kTracks; ++t) {
    voices_[t].prepare(sampleRate_);
    voices_[t].config().id = t;
    custom_[t].prepare(sampleRate_, t, maxBlock_);
    trackBuffers_[t].assign(static_cast<size_t>(maxBlock_) * 2, 0.0f);
    trackPeak_[t].store(0.0f, std::memory_order_relaxed);
  }
  delaySend_.assign(static_cast<size_t>(maxBlock_), 0.0f);
  reverbSend_.assign(static_cast<size_t>(maxBlock_), 0.0f);
  sequencer_.setSongStore(&songs_);
  sequencer_.prepare(sampleRate_);
  fx_.prepare(sampleRate_);
  reset();
}

void GrooveEngine::reset() {
  for (int t = 0; t < kTracks; ++t) {
    voices_[t].reset();
    voices_[t].allNotesOff();
    custom_[t].reset();
    configValid_[t] = false;
    trackGain_[t] = 0.0f;
    trackPeak_[t].store(0.0f, std::memory_order_relaxed);
  }
  sequencer_.reset();
  fx_.reset();
  clearPending();
  sampleClock_ = 0;
  wasPlaying_ = false;
  masterPeak_.store(0.0f, std::memory_order_relaxed);
  activeVoices_.store(0, std::memory_order_relaxed);
  droppedHits_.store(0, std::memory_order_relaxed);

  lastParams_ = defaultEngineParams();
  for (int t = 0; t < kTracks; ++t) {
    updateTrackConfig(t, lastParams_.track[t]);
  }
}

void GrooveEngine::process(float* interleaved, int numFrames, int numChannels,
                           const EngineParams& params) {
  if (interleaved == nullptr || numFrames <= 0 || numChannels <= 0) {
    return;
  }
  int framesRemaining = numFrames;
  float* cursor = interleaved;
  while (framesRemaining > 0) {
    const int block = std::min(framesRemaining, maxBlock_);
    processChunk(cursor, block, numChannels, params);
    cursor += static_cast<size_t>(block) * static_cast<size_t>(numChannels);
    framesRemaining -= block;
  }
}

void GrooveEngine::processChunk(float* interleaved, int numFrames,
                                int numChannels, const EngineParams& params) {
  lastParams_ = params;

  if (params.playing && !wasPlaying_) {
    clearPending();
  } else if (!params.playing && wasPlaying_) {
    clearPending();
    for (auto& v : voices_) {
      v.allNotesOff();
    }
    for (auto& v : custom_) {
      v.allNotesOff();
    }
  }
  wasPlaying_ = params.playing;

  for (int t = 0; t < kTracks; ++t) {
    updateTrackConfig(t, params.track[t]);
  }

  SampleView sampleView;
  if (const auto* sample = samples_.audioSnapshot()) {
    sampleView.data = sample->mono.data();
    sampleView.frames = sample->frames();
    sampleView.sampleRate = sample->sampleRate;
    sampleView.slices = sample->slices.empty() ? nullptr : sample->slices.data();
    sampleView.sliceCount = static_cast<int>(sample->slices.size());
    sampleView.rootNote = sample->rootNote;
  }
  for (auto& voice : custom_) {
    voice.setSample(sampleView);
  }

  std::fill(interleaved, interleaved + static_cast<size_t>(numFrames) *
                                      static_cast<size_t>(numChannels),
            0.0f);
  std::fill(delaySend_.begin(), delaySend_.begin() + numFrames, 0.0f);
  std::fill(reverbSend_.begin(), reverbSend_.begin() + numFrames, 0.0f);

  scheduleHits(numFrames, params);

  // Drain the hits that fall inside this block, keeping the rest queued.
  int keep = 0;
  const int64_t blockEnd = sampleClock_ + numFrames;
  for (int i = 0; i < pendingCount_; ++i) {
    const PendingHit& pending = pending_[i];
    if (pending.at < blockEnd) {
      int offset = static_cast<int>(pending.at - sampleClock_);
      offset = std::max(0, std::min(numFrames - 1, offset));
      triggerHit(pending.hit, offset, params);
    } else {
      if (keep != i) {
        pending_[keep] = pending;
      }
      ++keep;
    }
  }
  pendingCount_ = keep;

  renderVoices(interleaved, numFrames, numChannels, params);
  fx_.process(interleaved, delaySend_.data(), reverbSend_.data(), numFrames,
              numChannels, params.fx);

  float peak = 0.0f;
  for (int i = 0; i < numFrames; ++i) {
    for (int c = 0; c < numChannels; ++c) {
      peak = std::max(peak, std::fabs(interleaved[static_cast<size_t>(i) *
                                                    static_cast<size_t>(numChannels) +
                                                c]));
    }
  }
  masterPeak_.store(peak, std::memory_order_relaxed);
  sampleClock_ += numFrames;
}

void GrooveEngine::scheduleHits(int numFrames, const EngineParams& params) {
  ClockParams clock;
  clock.bpm = params.bpm;
  clock.swing = params.swing;
  clock.playing = params.playing;
  clock.direction = params.direction;
  clock.chain = params.chain;
  clock.pattern = params.pattern;
  clock.humanize = params.humanize;

  int count = 0;
  sequencer_.process(numFrames, clock, patterns_, hitScratch_, kMaxPending, count);
  for (int i = 0; i < count; ++i) {
    if (pendingCount_ >= kMaxPending) {
      droppedHits_.fetch_add(1, std::memory_order_relaxed);
      continue;
    }
    PendingHit& p = pending_[pendingCount_++];
    p.hit = hitScratch_[i];
    p.at = sampleClock_ + std::max<int64_t>(0, hitScratch_[i].sample);
  }

  std::sort(pending_, pending_ + pendingCount_,
            [](const PendingHit& a, const PendingHit& b) { return a.at < b.at; });
}

void GrooveEngine::updateTrackConfig(int track, const TrackParams& tp) {
  if (configValid_[track] && !trackDiffers(cachedTracks_[track], tp)) {
    return;
  }
  if (configValid_[track] && cachedTracks_[track].engine != tp.engine) {
    if (tp.engine == static_cast<int>(EngineKind::Plaits)) {
      custom_[track].allNotesOff();
    } else {
      voices_[track].allNotesOff();
    }
  }
  custom_[track].setKind(tp.engine);
  custom_[track].setParams(makeEngineParams(track, tp));

  VoiceConfig cfg;
  cfg.id = track;
  cfg.enabled = true;
  cfg.model = std::max(0, std::min(kModelCount - 1, tp.model));
  cfg.role = track >= 4 ? VoiceRole::Bass : VoiceRole::Percussion;
  cfg.triggerMode = TriggerMode::Sequenced;
  cfg.gateMode = GateMode::Enveloped;
  cfg.pitch = static_cast<float>(tp.rootNote);
  cfg.harmonics = clampf(tp.harmonics, 0.0f, 1.0f);
  cfg.timbre = clampf(tp.timbre, 0.0f, 1.0f);
  cfg.morph = clampf(tp.morph, 0.0f, 1.0f);
  cfg.decay = clampf(tp.decay, 0.0f, 1.0f);
  cfg.lpgColour = clampf(tp.lpg, 0.0f, 1.0f);
  cfg.level = clampf(tp.level, 0.0f, 1.0f);
  cfg.pan = clampf(tp.pan, -1.0f, 1.0f);
  cfg.outSend = 1.0f;
  cfg.auxSend = 0.0f;
  cfg.effectsSend = 0.0f;
  cfg.modulationEnabled = false;
  voices_[track].setConfig(cfg);
  cachedTracks_[track] = tp;
  configValid_[track] = true;
}

EngineVoiceParams GrooveEngine::makeEngineParams(int track,
                                                 const TrackParams& tp) const {
  EngineVoiceParams ep;
  ep.track = track;
  ep.rootNote = tp.rootNote;
  ep.level = clampf(tp.level, 0.0f, 1.0f);
  ep.pan = clampf(tp.pan, -1.0f, 1.0f);
  ep.harmonics = clampf(tp.harmonics, 0.0f, 1.0f);
  ep.timbre = clampf(tp.timbre, 0.0f, 1.0f);
  ep.morph = clampf(tp.morph, 0.0f, 1.0f);
  ep.decay = clampf(tp.decay, 0.0f, 1.0f);
  ep.lpg = clampf(tp.lpg, 0.0f, 1.0f);
  ep.gate = clampf(tp.gate, 0.05f, 3.0f);
  return ep;
}

void GrooveEngine::triggerHit(const Hit& hit, int offset,
                              const EngineParams& params) {
  const int track = std::max(0, std::min(kTracks - 1, hit.track));
  const auto& tp = params.track[track];
  const auto& st = patterns_.step(hit.pattern, track, hit.step);

  const float lock = st.lock.load(std::memory_order_relaxed);
  const float stepGate = std::max(0.15f, std::min(4.0f,
                                st.gate.load(std::memory_order_relaxed)));
  const float trackGate = std::max(0.05f, std::min(3.0f, tp.gate));
  const float gateSeconds =
      std::max(0.012f, std::min(8.0f, hit.stepSeconds * stepGate * trackGate));
  const float note = static_cast<float>(tp.rootNote) + tp.tune +
                     static_cast<float>(st.note.load(std::memory_order_relaxed));

  if (tp.engine == static_cast<int>(EngineKind::Plaits)) {
    auto& voice = voices_[track];
    voice.dsp().setHarmonics(clampf(tp.harmonics, 0.0f, 1.0f));
    voice.dsp().setTimbre(clampf(lock >= 0.0f ? lock : tp.timbre, 0.0f, 1.0f));
    voice.dsp().setMorph(clampf(tp.morph, 0.0f, 1.0f));
    voice.dsp().setDecay(clampf(tp.decay, 0.0f, 1.0f));
    voice.dsp().setLpgColour(clampf(tp.lpg, 0.0f, 1.0f));
    voice.noteOn(note, hit.velocity, gateSeconds, offset);
  } else {
    EngineVoiceParams ep = makeEngineParams(track, tp);
    ep.slice = st.slice.load(std::memory_order_relaxed);
    ep.timbre = clampf(lock >= 0.0f ? lock : tp.timbre, 0.0f, 1.0f);
    auto& custom = custom_[track];
    custom.setKind(tp.engine);
    custom.setParams(ep);
    custom.setPLocks(ep.timbre, ep.morph, ep.decay);
    custom.noteOn(note, hit.velocity, gateSeconds, offset);
  }
}

void GrooveEngine::renderVoices(float* interleaved, int numFrames,
                                int numChannels, const EngineParams& params) {
  bool anySolo = false;
  for (int t = 0; t < kTracks; ++t) {
    anySolo = anySolo || params.track[t].solo;
  }

  int active = 0;
  for (int t = 0; t < kTracks; ++t) {
    auto& buffer = trackBuffers_[t];
    float* trackOut = buffer.data();
    std::fill(trackOut, trackOut + static_cast<size_t>(numFrames) * 2, 0.0f);
    const bool plaits = params.track[t].engine ==
                        static_cast<int>(EngineKind::Plaits);
    if (plaits) {
      voices_[t].render(trackOut, numFrames, 2, 1.0f, 1.0f);
      if (voices_[t].active()) {
        ++active;
      }
    } else {
      custom_[t].render(trackOut, numFrames);
      if (custom_[t].active()) {
        ++active;
      }
    }

    const auto& tp = params.track[t];
    float peak = 0.0f;
    for (int i = 0; i < numFrames; ++i) {
      peak = std::max(peak, std::fabs(trackOut[static_cast<size_t>(i) * 2]));
      peak = std::max(peak, std::fabs(trackOut[static_cast<size_t>(i) * 2 + 1]));
    }
    trackPeak_[t].store(peak, std::memory_order_relaxed);

    const bool audible = !tp.mute && (!anySolo || tp.solo);
    const float targetGain = audible ? 1.0f : 0.0f;
    const float send = clampf(tp.send, 0.0f, 1.0f);
    float gain = trackGain_[t];

    for (int i = 0; i < numFrames; ++i) {
      gain += (targetGain - gain) * 0.0045f;
      const float left = trackOut[static_cast<size_t>(i) * 2] * gain;
      const float right = trackOut[static_cast<size_t>(i) * 2 + 1] * gain;

      if (numChannels == 1) {
        interleaved[i] += (left + right) * 0.7071f;
      } else {
        interleaved[static_cast<size_t>(i) * numChannels] += left;
        interleaved[static_cast<size_t>(i) * numChannels + 1] += right;
      }

      if (send > 0.0f) {
        const float mono = (left + right) * 0.5f * send;
        delaySend_[static_cast<size_t>(i)] += mono;
        reverbSend_[static_cast<size_t>(i)] += mono;
      }
    }
    trackGain_[t] = gain;
  }
  activeVoices_.store(active, std::memory_order_relaxed);
}

void GrooveEngine::triggerPreview(int track, float noteOffset, float velocity) {
  track = std::max(0, std::min(kTracks - 1, track));
  const auto& tp = lastParams_.track[track];
  const float gate = std::max(0.05f, std::min(2.5f, tp.gate * 0.35f));
  const float note = static_cast<float>(tp.rootNote) + tp.tune + noteOffset;
  if (tp.engine == static_cast<int>(EngineKind::Plaits)) {
    auto& voice = voices_[track];
    voice.dsp().setHarmonics(clampf(tp.harmonics, 0.0f, 1.0f));
    voice.dsp().setTimbre(clampf(tp.timbre, 0.0f, 1.0f));
    voice.dsp().setMorph(clampf(tp.morph, 0.0f, 1.0f));
    voice.dsp().setDecay(clampf(tp.decay, 0.0f, 1.0f));
    voice.noteOn(note, clampf(velocity, 0.1f, 1.0f), gate, 0);
  } else {
    EngineVoiceParams ep = makeEngineParams(track, tp);
    SampleView sampleView;
    if (const auto* sample = samples_.audioSnapshot()) {
      sampleView.data = sample->mono.data();
      sampleView.frames = sample->frames();
      sampleView.sampleRate = sample->sampleRate;
      sampleView.slices =
          sample->slices.empty() ? nullptr : sample->slices.data();
      sampleView.sliceCount = static_cast<int>(sample->slices.size());
      sampleView.rootNote = sample->rootNote;
    }
    custom_[track].setKind(tp.engine);
    custom_[track].setSample(sampleView);
    custom_[track].setParams(ep);
    custom_[track].noteOn(note, clampf(velocity, 0.1f, 1.0f), gate, 0);
  }
}

void GrooveEngine::clearPending() { pendingCount_ = 0; }

void GrooveEngine::panic() {
  clearPending();
  sequencer_.reset();
  wasPlaying_ = false;
  for (auto& v : voices_) {
    v.allNotesOff();
  }
  for (auto& v : custom_) {
    v.allNotesOff();
  }
}

float GrooveEngine::trackPeak(int track) const {
  if (track < 0 || track >= kTracks) {
    return 0.0f;
  }
  return trackPeak_[track].load(std::memory_order_relaxed);
}

}  // namespace acna::idm

