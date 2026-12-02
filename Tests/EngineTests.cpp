#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "Core/IdmTypes.h"
#include "Core/Pattern.h"
#include "Core/Sample.h"
#include "Core/Sequencer.h"
#include "Core/Song.h"
#include "Engine/DspParams.h"
#include "Engine/Engines/CustomVoice.h"
#include "Engine/Engines/SamplerVoice.h"
#include "Engine/GrooveEngine.h"

namespace {

int gFailures = 0;

#define CHECK(condition, message)                                    \
  do {                                                               \
    if (!(condition)) {                                              \
      std::printf("  FAIL: %s (%s:%d)\n", message, __FILE__, __LINE__); \
      ++gFailures;                                                   \
    }                                                                \
  } while (false)

using namespace acna::idm;

void testGeneration() {
  PatternStore store;
  for (int p = 0; p < kPatterns; ++p) {
    CHECK(store.length(p) >= 8, "pattern length is musical");
    int kicks = 0;
    int bass = 0;
    for (int s = 0; s < kSteps; ++s) {
      kicks += store.step(p, 0, s).on.load() ? 1 : 0;
      bass += store.step(p, 4, s).on.load() ? 1 : 0;
    }
    CHECK(kicks >= 2, "generated pattern has a kick spine");
    CHECK(bass >= 1, "generated pattern has a bass note");
  }
}

void testDeterminismAndSerialisation() {
  PatternStore a;
  PatternStore b;
  a.generate(0, 12345, 0.6f, static_cast<int>(Scale::Minor));
  b.generate(0, 12345, 0.6f, static_cast<int>(Scale::Minor));
  const auto av = a.serialise();
  const auto bv = b.serialise();
  CHECK(av == bv, "generation is deterministic for a seed");

  a.mutate(0, 999, 0.7f, static_cast<int>(Scale::Dorian));
  const auto mutated = a.serialise();
  PatternStore c;
  CHECK(c.deserialise(mutated.data(), mutated.size()), "blob deserialises");
  const auto restored = c.serialise();
  CHECK(restored == mutated, "pattern serialisation round-trips");

  const uint8_t bad[3] = {1, 2, 3};
  CHECK(!c.deserialise(bad, sizeof(bad)), "short blob is rejected");
}

struct CapturedHit {
  int64_t sample;
  int track;
  int step;
};

std::vector<CapturedHit> runSequencer(Sequencer& seq, PatternStore& store,
                                      const ClockParams& params, int samples) {
  std::vector<CapturedHit> captured;
  std::vector<Hit> hits(4096);
  int64_t rendered = 0;
  while (rendered < samples) {
    const int block = static_cast<int>(std::min<int64_t>(512, samples - rendered));
    int count = 0;
    seq.process(block, params, store, hits.data(),
                static_cast<int>(hits.size()), count);
    for (int i = 0; i < count; ++i) {
      captured.push_back({rendered + hits[static_cast<size_t>(i)].sample,
                          hits[static_cast<size_t>(i)].track,
                          hits[static_cast<size_t>(i)].step});
    }
    rendered += block;
  }
  return captured;
}

void testSequencerTiming() {
  PatternStore store;
  for (int p = 0; p < kPatterns; ++p) {
    store.clearPattern(p);
    store.setLength(p, 16);
  }
  store.step(0, 0, 0).on.store(true);
  store.step(0, 0, 4).on.store(true);
  store.step(0, 0, 8).on.store(true);
  store.step(0, 0, 12).on.store(true);

  ClockParams params;
  params.bpm = 120.0f;
  params.swing = 0.0f;
  params.playing = true;
  params.pattern = 0;
  Sequencer seq;
  seq.prepare(48000.0);
  auto hits = runSequencer(seq, store, params, 48000);
  CHECK(hits.size() == 2, "one second at 120 BPM triggers two quarter kicks");
  if (hits.size() >= 2) {
    CHECK(hits[0].sample == 0, "first hit is on the downbeat");
    CHECK(hits[1].sample == 24000, "second hit is exactly half a second later");
  }

  // Swing delays the odd sixteenth by half the swing amount.
  for (int p = 0; p < kPatterns; ++p) {
    store.clearPattern(p);
  }
  store.step(0, 0, 0).on.store(true);
  store.step(0, 0, 1).on.store(true);
  params.swing = 0.5f;
  seq.reset();
  auto swung = runSequencer(seq, store, params, 12000);
  CHECK(swung.size() == 2, "two sixteenths produce two hits");
  if (swung.size() >= 2) {
    CHECK(swung[0].sample == 0, "swung downbeat stays on the grid");
    CHECK(swung[1].sample == 7500, "odd step is delayed by half the swing amount");
  }
}

void testProbabilityAndRatchet() {
  PatternStore store;
  for (int p = 0; p < kPatterns; ++p) {
    store.clearPattern(p);
  }
  store.step(0, 0, 0).on.store(true);
  store.step(0, 0, 0).probability.store(0.0f);
  store.step(0, 1, 0).on.store(true);
  store.step(0, 1, 0).probability.store(1.0f);
  store.step(0, 1, 0).ratchet.store(4);

  ClockParams params;
  params.bpm = 120.0f;
  params.playing = true;
  Sequencer seq;
  seq.prepare(48000.0);
  auto hits = runSequencer(seq, store, params, 4800);
  CHECK(!hits.empty(), "probability-one step fires");
  for (const auto& h : hits) {
    CHECK(h.track != 0, "probability-zero step never fires");
  }
  int ratchetHits = 0;
  for (const auto& h : hits) {
    if (h.track == 1) {
      ++ratchetHits;
      CHECK(h.sample % 1500 == 0, "ratchet hits are evenly spaced");
    }
  }
  CHECK(ratchetHits == 4, "a four-ratchet step produces four hits");
}

void testDirectionAndChain() {
  PatternStore store;
  for (int p = 0; p < kPatterns; ++p) {
    store.clearPattern(p);
    store.setLength(p, 8);
  }
  for (int s = 0; s < 8; ++s) {
    store.step(0, 0, s).on.store(true);
  }
  ClockParams params;
  params.bpm = 240.0f;
  params.playing = true;
  params.direction = static_cast<int>(Direction::Forward);
  params.chain = true;
  params.pattern = 0;

  Sequencer seq;
  seq.prepare(48000.0);
  auto hits = runSequencer(seq, store, params, 48000);
  CHECK(!hits.empty(), "chain run produces hits");
  if (!hits.empty()) {
    CHECK(hits[0].step == 0, "chain starts on step zero");
    bool sawLaterStep = false;
    for (const auto& h : hits) {
      sawLaterStep = sawLaterStep || h.step == 7;
    }
    CHECK(sawLaterStep, "sequencer reaches the end of the pattern");
  }
}

void testEngineAudio() {
  GrooveEngine engine;
  engine.prepare(48000.0, 512);
  EngineParams params = defaultEngineParams();
  params.playing = true;
  params.bpm = 132.0f;
  params.pattern = 0;
  params.fx.master = 0.8f;

  constexpr int kTotal = 48000 * 3;
  std::vector<float> buffer(static_cast<size_t>(kTotal) * 2, 0.0f);
  double energy = 0.0;
  float peak = 0.0f;
  int block = 512;
  for (int pos = 0; pos < kTotal; pos += block) {
    const int n = std::min(block, kTotal - pos);
    engine.process(buffer.data() + static_cast<size_t>(pos) * 2, n, 2, params);
    for (int i = 0; i < n; ++i) {
      for (int c = 0; c < 2; ++c) {
        const float v = buffer[static_cast<size_t>(pos + i) * 2 + c];
        CHECK(std::isfinite(v), "rendered sample is finite");
        energy += static_cast<double>(v) * v;
        peak = std::max(peak, std::fabs(v));
      }
    }
  }
  CHECK(energy > 0.01, "engine renders audible energy");
  CHECK(peak <= 1.0f, "master limiter keeps the output inside full scale");
  CHECK(engine.droppedHits() == 0, "no scheduled hits were dropped");
}

void testVoiceSchedulingAcrossBlocks() {
  // A long slow step with four ratchets must survive block boundaries: the
  // engine queues hits whose offsets fall beyond the current block.
  GrooveEngine engine;
  engine.prepare(48000.0, 128);
  for (int p = 0; p < kPatterns; ++p) {
    engine.patterns().clearPattern(p);
    engine.patterns().setLength(p, 16);
  }
  auto& st = engine.patterns().step(0, 0, 0);
  st.on.store(true);
  st.ratchet.store(4);
  st.probability.store(1.0f);

  EngineParams params = defaultEngineParams();
  params.playing = true;
  params.bpm = 40.0f;  // sixteen 16ths of 375 ms
  params.pattern = 0;
  std::vector<float> buffer(128 * 2, 0.0f);
  for (int i = 0; i < 400; ++i) {
    engine.process(buffer.data(), 128, 2, params);
  }
  CHECK(engine.droppedHits() == 0, "cross-block ratchets are queued, not dropped");
}

void testCustomEngines() {
  const int kinds[6] = {1, 2, 3, 4, 5, 6};
  for (int kind : kinds) {
    for (int track = 0; track < 4; ++track) {
      if (kind != 2 && track > 0) {
        continue;  // analog kit is the only engine whose sound depends on the track
      }
      CustomVoice voice;
      voice.prepare(48000.0, track, 512);
      EngineVoiceParams params;
      params.track = track;
      params.rootNote = kind == 2 ? 36 + track * 12 : 48;
      params.level = 0.8f;
      params.harmonics = 0.55f;
      params.timbre = 0.5f;
      params.morph = 0.45f;
      params.decay = 0.4f;
      params.lpg = 0.35f;
      voice.setParams(params);
      voice.setKind(kind);
      voice.noteOn(static_cast<float>(params.rootNote), 0.9f, 0.25f, 0);

      std::vector<float> stereo(512 * 2, 0.0f);
      double energy = 0.0;
      float peak = 0.0f;
      for (int block = 0; block < 24; ++block) {
        std::fill(stereo.begin(), stereo.end(), 0.0f);
        voice.render(stereo.data(), 512);
        for (float v : stereo) {
          CHECK(std::isfinite(v), "custom engine produces finite samples");
          energy += static_cast<double>(v) * v;
          peak = std::max(peak, std::fabs(v));
        }
      }
      CHECK(energy > 0.0001, "custom engine produces audible energy");
      CHECK(peak < 1.5f, "custom engine output stays bounded");
    }
  }
}

void testDefaultEngineMap() {
  const EngineParams defaults = defaultEngineParams();
  CHECK(defaults.track[0].engine == static_cast<int>(EngineKind::AnalogDrums),
        "kick defaults to the analog kit");
  CHECK(defaults.track[4].engine == static_cast<int>(EngineKind::PhaseFm),
        "bass defaults to phase FM");
  CHECK(defaults.track[6].engine == static_cast<int>(EngineKind::Granular),
        "texture defaults to grains");
  CHECK(defaults.track[7].engine == static_cast<int>(EngineKind::Digital),
        "noise defaults to the digital engine");
  for (int i = 0; i < kEngineCount; ++i) {
    CHECK(engineName(i) != nullptr && engineName(i)[0] != '\0',
          "engine has a label");
  }
}

void testEngineSwitchingInMix() {
  GrooveEngine engine;
  engine.prepare(48000.0, 256);
  EngineParams params = defaultEngineParams();
  params.playing = true;
  params.bpm = 140.0f;

  std::vector<float> buffer(256 * 2, 0.0f);
  for (int block = 0; block < 240; ++block) {
    if (block == 60) {
      params.track[4].engine = static_cast<int>(EngineKind::Wavetable);
    }
    if (block == 120) {
      params.track[6].engine = static_cast<int>(EngineKind::Pluck);
    }
    if (block == 180) {
      params.track[7].engine = static_cast<int>(EngineKind::PhaseFm);
    }
    engine.process(buffer.data(), 256, 2, params);
    for (float v : buffer) {
      CHECK(std::isfinite(v), "engine switching keeps the mix finite");
    }
  }
  CHECK(engine.activeVoices() > 0, "engine switching leaves voices active");
  CHECK(engine.droppedHits() == 0, "engine switching does not drop hits");
}

void testSampleStoreAndSlicer() {
  std::vector<float> mono(48000, 0.0f);
  for (int i = 0; i < 8; ++i) {
    const int pos = i * 6000;
    for (int j = 0; j < 256 && pos + j < static_cast<int>(mono.size()); ++j) {
      mono[static_cast<size_t>(pos + j)] =
          std::exp(-static_cast<float>(j) / 60.0f) * 0.8f;
    }
  }
  normaliseSample(mono, 0.9f);
  float peak = 0.0f;
  for (float v : mono) {
    peak = std::max(peak, std::fabs(v));
  }
  CHECK(std::fabs(peak - 0.9f) < 0.01f, "sample normalisation hits the target");

  auto even = makeEvenSlices(48000, 8);
  CHECK(even.size() == 8, "even slicing makes the requested count");
  CHECK(even.front().start == 0 && even.back().end == 48000,
        "even slices cover the sample");

  auto detected = detectSlices(mono, 48000.0, 32);
  CHECK(detected.size() >= 4, "transient detection finds the impulses");

  auto data = std::make_shared<SampleData>();
  data->mono = mono;
  data->sampleRate = 48000.0;
  data->name = "test";
  data->slices = even;

  SampleStore store;
  store.set(data);
  CHECK(store.audioSnapshot() == data.get(), "store publishes a raw snapshot");
  CHECK(store.current() == data, "message-thread snapshot is current");
  store.clear();
  CHECK(store.audioSnapshot() == nullptr, "clearing removes the snapshot");
}

void testSamplerVoice() {
  std::vector<float> mono(48000, 0.0f);
  for (int i = 0; i < 48000; ++i) {
    mono[static_cast<size_t>(i)] =
        std::sin(2.0 * 3.14159265358979 * 220.0 * i / 48000.0) * 0.7f;
  }
  auto data = std::make_shared<SampleData>();
  data->mono = mono;
  data->sampleRate = 48000.0;
  data->rootNote = 60;
  data->slices = makeEvenSlices(48000, 8);

  SampleView view;
  view.data = data->mono.data();
  view.frames = data->frames();
  view.sampleRate = data->sampleRate;
  view.slices = data->slices.data();
  view.sliceCount = static_cast<int>(data->slices.size());
  view.rootNote = data->rootNote;

  SamplerVoice sampler;
  sampler.prepare(48000.0, 6);
  EngineVoiceParams params;
  params.rootNote = 60;
  params.slice = 3;
  params.level = 0.8f;
  sampler.setParams(params);
  sampler.setSample(view);

  float energy = 0.0f;
  std::vector<float> block(512, 0.0f);
  for (int slice = 0; slice < 8; ++slice) {
    params.slice = slice;
    sampler.setParams(params);
    sampler.noteOn(60.0f, 0.9f, 0.3f);
    for (int b = 0; b < 8; ++b) {
      sampler.render(block.data(), 512);
      for (float v : block) {
        CHECK(std::isfinite(v), "sampler output is finite");
        energy += std::fabs(v);
      }
    }
  }
  CHECK(energy > 0.01f, "sampler plays loaded slices");
}

void testPatternSliceRoundtrip() {
  PatternStore store;
  store.clearPattern(0);
  auto& step = store.step(0, 6, 3);
  step.on.store(true);
  step.slice.store(9);
  const auto blob = store.serialise();
  PatternStore restored;
  CHECK(restored.deserialise(blob.data(), blob.size()),
        "v2 pattern blob deserialises");
  CHECK(restored.step(0, 6, 3).slice.load() == 9,
        "slice lane survives pattern serialisation");
}

void testSongStore() {
  SongStore song;
  CHECK(song.count() == 4, "default song has four sections");
  CHECK(!song.enabled(), "song mode is off by default");
  CHECK(song.loop(), "song loop is on by default");
  CHECK(song.section(0).pattern == 0 && song.section(3).pattern == 3,
        "default song runs A-D");
  song.setSection(1, {2, 3});
  CHECK(song.section(1).pattern == 2 && song.section(1).repeats == 3,
        "sections can be edited");
  song.setCount(6);
  CHECK(song.count() == 6, "sections can be added");
  song.removeSection(1);
  CHECK(song.count() == 5 && song.section(1).pattern == 2,
        "removing a section shifts the rest");
  SongStore copy;
  copy.copyFrom(song);
  CHECK(copy.count() == 5 && copy.section(1).pattern == 2,
        "song copy preserves the section list");
}

void testSongSequencer() {
  PatternStore patterns;
  for (int p = 0; p < kPatterns; ++p) {
    patterns.clearPattern(p);
    patterns.setLength(p, 4);
  }
  patterns.step(0, 0, 0).on.store(true);
  patterns.step(0, 0, 0).probability.store(1.0f);
  patterns.step(1, 0, 2).on.store(true);
  patterns.step(1, 0, 2).probability.store(1.0f);

  SongStore song;
  song.setCount(2);
  song.setSection(0, {0, 2});
  song.setSection(1, {1, 1});
  song.setEnabled(true);
  song.setLoop(false);

  Sequencer seq;
  seq.prepare(48000.0);
  seq.setSongStore(&song);

  ClockParams params;
  params.bpm = 120.0f;
  params.playing = true;
  params.pattern = 0;
  std::vector<Hit> hits(1024);
  int64_t rendered = 0;
  int pattern0Hits = 0;
  int pattern1Hits = 0;
  while (rendered < 96000) {
    int count = 0;
    seq.process(512, params, patterns, hits.data(),
                static_cast<int>(hits.size()), count);
    for (int i = 0; i < count; ++i) {
      if (hits[static_cast<size_t>(i)].pattern == 0) ++pattern0Hits;
      if (hits[static_cast<size_t>(i)].pattern == 1) ++pattern1Hits;
    }
    rendered += 512;
  }
  CHECK(pattern0Hits >= 2, "song plays the first section twice");
  CHECK(pattern1Hits >= 1, "song advances to the second section");
  CHECK(seq.activePattern() == 1, "song active pattern follows the section");
}

}  // namespace

void testPatternClipboard() {
  PatternStore store;
  store.clearPattern(0);
  store.clearPattern(2);
  store.setLength(0, 12);
  auto& source = store.step(0, 2, 5);
  source.on.store(true);
  source.note.store(7);
  source.slice.store(3);
  source.probability.store(0.42f);

  const auto blob = store.serialisePattern(0);
  CHECK(!blob.empty(), "a pattern serialises to a clipboard blob");
  CHECK(store.deserialisePattern(blob.data(), blob.size(), 2),
        "a clipboard blob pastes into another pattern");
  CHECK(store.length(2) == 12, "paste restores the pattern length");
  CHECK(store.step(2, 2, 5).on.load() &&
            store.step(2, 2, 5).note.load() == 7 &&
            store.step(2, 2, 5).slice.load() == 3,
        "paste restores steps and slice data");
  CHECK(!store.deserialisePattern(blob.data(), 6, 1),
        "a truncated clipboard blob is rejected");
}

int main() {
  std::printf("ACNA IDM engine tests\n");
  testGeneration();
  testDeterminismAndSerialisation();
  testSequencerTiming();
  testProbabilityAndRatchet();
  testDirectionAndChain();
  testEngineAudio();
  testVoiceSchedulingAcrossBlocks();
  testCustomEngines();
  testDefaultEngineMap();
  testEngineSwitchingInMix();
  testSampleStoreAndSlicer();
  testSamplerVoice();
  testPatternSliceRoundtrip();
  testPatternClipboard();
  testSongStore();
  testSongSequencer();

  if (gFailures == 0) {
    std::printf("All tests passed.\n");
    return 0;
  }
  std::printf("%d test check(s) failed.\n", gFailures);
  return 1;
}
