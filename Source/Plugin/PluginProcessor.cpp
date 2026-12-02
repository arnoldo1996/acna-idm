#include "Plugin/PluginProcessor.h"

#include <algorithm>
#include <array>
#include <map>
#include <cmath>

#include "Core/IdmTypes.h"
#include "Plugin/PluginEditor.h"

using namespace acna::idm;

namespace {
juce::String trackParamId(int track, const char* suffix) {
  return "t" + juce::String(track) + "_" + suffix;
}

juce::StringArray modelNames() {
  juce::StringArray names;
  for (int i = 0; i < acna::kModelCount; ++i) {
    names.add(acna::modelInfo(i).name);
  }
  return names;
}

juce::StringArray scaleNames() {
  juce::StringArray names;
  for (int i = 0; i < 5; ++i) {
    names.add(scaleName(i));
  }
  return names;
}

juce::StringArray engineNames() {
  juce::StringArray names;
  for (int i = 0; i < kEngineCount; ++i) {
    names.add(engineName(i));
  }
  return names;
}
}  // namespace

AcnaIdmAudioProcessor::AcnaIdmAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output",
                                                   juce::AudioChannelSet::stereo(),
                                                   true)),
      parameters_(*this, nullptr, "ACNA_IDM", createLayout()) {
  cacheParameters();
  formatManager_.registerBasicFormats();
  seedCounter_.store(static_cast<uint32_t>(juce::Time::currentTimeMillis()) | 1u,
                     std::memory_order_relaxed);
  keyboardState_.reset();
  getStateInformation(undoBaseline_);
}

juce::AudioProcessorValueTreeState::ParameterLayout
AcnaIdmAudioProcessor::createLayout() {
  juce::AudioProcessorValueTreeState::ParameterLayout layout;

  auto addFloat = [&layout](const juce::String& id, const juce::String& name,
                            float min, float max, float step, float def,
                            const juce::String& suffix = {}) {
    juce::NormalisableRange<float> range(min, max, step);
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{id, 1}, name, range, def,
        juce::AudioParameterFloatAttributes().withLabel(suffix)));
  };

  auto addChoice = [&layout](const juce::String& id, const juce::String& name,
                             const juce::StringArray& choices, int def) {
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{id, 1}, name, choices, def));
  };

  auto addBool = [&layout](const juce::String& id, const juce::String& name,
                           bool def) {
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{id, 1}, name, def));
  };

  // ---- transport and clock ------------------------------------------------
  addFloat("bpm", "Tempo", 40.0f, 240.0f, 0.1f, 132.0f, "BPM");
  addFloat("swing", "Swing", 0.0f, 0.75f, 0.001f, 0.14f);
  addFloat("humanize", "Humanize", 0.0f, 1.0f, 0.001f, 0.12f);
  addChoice("direction", "Direction",
            juce::StringArray{"FORWARD", "REVERSE", "PING PONG", "RANDOM"}, 0);
  addBool("chain", "Chain Patterns", false);
  addChoice("pattern", "Pattern", juce::StringArray{"A", "B", "C", "D"}, 0);

  // ---- generator ----------------------------------------------------------
  addFloat("gen_density", "Density", 0.0f, 1.0f, 0.001f, 0.58f);
  addChoice("gen_scale", "Scale", scaleNames(), 0);
  addFloat("gen_amount", "Mutation", 0.0f, 1.0f, 0.001f, 0.35f);

  // ---- master FX ----------------------------------------------------------
  addFloat("fx_drive", "Drive", 0.0f, 1.0f, 0.001f, 0.18f);
  addFloat("fx_crush", "Crush", 0.0f, 1.0f, 0.001f, 0.14f);
  addFloat("fx_delay_ms", "Delay Time", 20.0f, 1200.0f, 1.0f, 250.0f, "ms");
  addFloat("fx_feedback", "Feedback", 0.0f, 0.94f, 0.001f, 0.36f);
  addFloat("fx_delay_mix", "Delay Mix", 0.0f, 1.0f, 0.001f, 0.16f);
  addFloat("fx_reverb_size", "Room", 0.0f, 1.0f, 0.001f, 0.62f);
  addFloat("fx_reverb_mix", "Reverb Mix", 0.0f, 1.0f, 0.001f, 0.18f);
  addFloat("fx_master", "Master", 0.0f, 1.2f, 0.001f, 0.68f);

  // ---- tracks -------------------------------------------------------------
  const auto models = modelNames();
  const auto engines = engineNames();
  for (int t = 0; t < kTracks; ++t) {
    const auto& d = trackDefault(t);
    const juce::String prefix = "T" + juce::String(t + 1) + " ";
    addChoice(trackParamId(t, "engine"), prefix + "Engine", engines, d.engine);
    addChoice(trackParamId(t, "model"), prefix + "Model", models, d.model);
    addFloat(trackParamId(t, "level"), prefix + "Level", 0.0f, 1.0f, 0.001f,
             d.level);
    addFloat(trackParamId(t, "pan"), prefix + "Pan", -1.0f, 1.0f, 0.001f, d.pan);
    addFloat(trackParamId(t, "send"), prefix + "Send", 0.0f, 1.0f, 0.001f,
             d.send);
    addFloat(trackParamId(t, "tune"), prefix + "Tune", -24.0f, 24.0f, 0.1f,
             d.tune, "st");
    addFloat(trackParamId(t, "root"), prefix + "Root", 12.0f, 96.0f, 1.0f,
             static_cast<float>(d.rootNote));
    addFloat(trackParamId(t, "harmonics"), prefix + "Harmonics", 0.0f, 1.0f,
             0.001f, d.harmonics);
    addFloat(trackParamId(t, "timbre"), prefix + "Timbre", 0.0f, 1.0f, 0.001f,
             d.timbre);
    addFloat(trackParamId(t, "morph"), prefix + "Morph", 0.0f, 1.0f, 0.001f,
             d.morph);
    addFloat(trackParamId(t, "decay"), prefix + "Decay", 0.0f, 1.0f, 0.001f,
             d.decay);
    addFloat(trackParamId(t, "lpg"), prefix + "Colour", 0.0f, 1.0f, 0.001f,
             d.lpg);
    addFloat(trackParamId(t, "gate"), prefix + "Gate", 0.05f, 3.0f, 0.001f,
             d.gate);
    addBool(trackParamId(t, "mute"), prefix + "Mute", false);
    addBool(trackParamId(t, "solo"), prefix + "Solo", false);
  }

  return layout;
}

void AcnaIdmAudioProcessor::cacheParameters() {
  auto raw = [this](const juce::String& id) {
    auto* p = parameters_.getRawParameterValue(id);
    jassert(p != nullptr);
    return p;
  };

  ptrs_.bpm = raw("bpm");
  ptrs_.swing = raw("swing");
  ptrs_.humanize = raw("humanize");
  ptrs_.direction = raw("direction");
  ptrs_.chain = raw("chain");
  ptrs_.pattern = raw("pattern");
  ptrs_.fxDrive = raw("fx_drive");
  ptrs_.fxCrush = raw("fx_crush");
  ptrs_.fxDelayMs = raw("fx_delay_ms");
  ptrs_.fxFeedback = raw("fx_feedback");
  ptrs_.fxDelayMix = raw("fx_delay_mix");
  ptrs_.fxReverbSize = raw("fx_reverb_size");
  ptrs_.fxReverbMix = raw("fx_reverb_mix");
  ptrs_.fxMaster = raw("fx_master");

  for (int t = 0; t < kTracks; ++t) {
    auto& p = ptrs_.track[t];
    p.engine = raw(trackParamId(t, "engine"));
    p.model = raw(trackParamId(t, "model"));
    p.level = raw(trackParamId(t, "level"));
    p.pan = raw(trackParamId(t, "pan"));
    p.send = raw(trackParamId(t, "send"));
    p.tune = raw(trackParamId(t, "tune"));
    p.root = raw(trackParamId(t, "root"));
    p.harmonics = raw(trackParamId(t, "harmonics"));
    p.timbre = raw(trackParamId(t, "timbre"));
    p.morph = raw(trackParamId(t, "morph"));
    p.decay = raw(trackParamId(t, "decay"));
    p.lpg = raw(trackParamId(t, "lpg"));
    p.gate = raw(trackParamId(t, "gate"));
    p.mute = raw(trackParamId(t, "mute"));
    p.solo = raw(trackParamId(t, "solo"));
  }
}

EngineParams AcnaIdmAudioProcessor::readParameters() const {
  EngineParams p;
  p.bpm = ptrs_.bpm->load();
  p.swing = ptrs_.swing->load();
  p.humanize = ptrs_.humanize->load();
  p.playing = transportPlaying_.load(std::memory_order_relaxed) ||
              hostPlaying_.load(std::memory_order_relaxed);
  p.direction = static_cast<int>(std::lround(ptrs_.direction->load()));
  p.chain = ptrs_.chain->load() > 0.5f;
  p.pattern = std::max(0, std::min(kPatterns - 1,
                                   static_cast<int>(std::lround(ptrs_.pattern->load()))));

  for (int t = 0; t < kTracks; ++t) {
    const auto& r = ptrs_.track[t];
    auto& tp = p.track[t];
    tp.engine = std::max(0, std::min(kEngineCount - 1,
                                     static_cast<int>(std::lround(r.engine->load()))));
    tp.model = std::max(0, std::min(acna::kModelCount - 1,
                                    static_cast<int>(std::lround(r.model->load()))));
    tp.level = r.level->load();
    tp.pan = r.pan->load();
    tp.send = r.send->load();
    tp.tune = r.tune->load();
    tp.rootNote = static_cast<int>(std::lround(r.root->load()));
    tp.harmonics = r.harmonics->load();
    tp.timbre = r.timbre->load();
    tp.morph = r.morph->load();
    tp.decay = r.decay->load();
    tp.lpg = r.lpg->load();
    tp.gate = r.gate->load();
    tp.mute = r.mute->load() > 0.5f;
    tp.solo = r.solo->load() > 0.5f;
  }

  p.fx.drive = ptrs_.fxDrive->load();
  p.fx.crush = ptrs_.fxCrush->load();
  p.fx.delayMs = ptrs_.fxDelayMs->load();
  p.fx.feedback = ptrs_.fxFeedback->load();
  p.fx.delayMix = ptrs_.fxDelayMix->load();
  p.fx.reverbSize = ptrs_.fxReverbSize->load();
  p.fx.reverbMix = ptrs_.fxReverbMix->load();
  p.fx.master = ptrs_.fxMaster->load();

  if (hostPlaying_.load(std::memory_order_relaxed)) {
    const double hostBpm = hostBpm_.load(std::memory_order_relaxed);
    if (hostBpm >= 20.0 && hostBpm <= 400.0) {
      p.bpm = static_cast<float>(hostBpm);
    }
  }
  return p;
}

bool AcnaIdmAudioProcessor::loadSampleFile(const juce::File& file,
                                           juce::String& error) {
  if (!file.existsAsFile()) {
    error = "File not found";
    return false;
  }
  std::unique_ptr<juce::AudioFormatReader> reader(
      formatManager_.createReaderFor(file));
  if (reader == nullptr) {
    error = "Unsupported audio format";
    return false;
  }
  const int64_t maxFrames = 48000LL * 60 * 6;  // six minutes
  const int64_t frames = std::min(reader->lengthInSamples, maxFrames);
  if (frames <= 0) {
    error = "Empty sample";
    return false;
  }

  juce::AudioBuffer<float> buffer(
      std::max(1, static_cast<int>(reader->numChannels)),
      static_cast<int>(frames));
  if (!reader->read(&buffer, 0, static_cast<int>(frames), 0, true, true)) {
    error = "Could not read sample";
    return false;
  }

  std::vector<float> mono(static_cast<size_t>(frames), 0.0f);
  for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
    const float* src = buffer.getReadPointer(ch);
    for (int i = 0; i < static_cast<int>(frames); ++i) {
      mono[static_cast<size_t>(i)] += src[i];
    }
  }
  const float channelScale = 1.0f / static_cast<float>(buffer.getNumChannels());
  for (float& v : mono) {
    v *= channelScale;
  }
  normaliseSample(mono, 0.92f);

  auto data = std::make_shared<SampleData>();
  data->name = file.getFileNameWithoutExtension().toStdString();
  data->path = file.getFullPathName().toStdString();
  data->sampleRate = reader->sampleRate;
  data->rootNote = 60;
  data->mono = std::move(mono);
  data->slices = detectSlices(data->mono, data->sampleRate, 32);
  if (data->slices.empty()) {
    data->slices = makeEvenSlices(data->frames(), 8);
  }
  engine_.samples().set(std::move(data));
  return true;
}

void AcnaIdmAudioProcessor::clearSample() { engine_.samples().clear(); }

void AcnaIdmAudioProcessor::autoSliceSample() {
  auto current = engine_.samples().current();
  if (current == nullptr) {
    return;
  }
  auto data = std::make_shared<SampleData>(*current);
  data->slices = detectSlices(data->mono, data->sampleRate, 32);
  if (data->slices.empty()) {
    data->slices = makeEvenSlices(data->frames(), 8);
  }
  engine_.samples().set(std::move(data));
}

void AcnaIdmAudioProcessor::setEvenSlices(int count) {
  auto current = engine_.samples().current();
  if (current == nullptr) {
    return;
  }
  auto data = std::make_shared<SampleData>(*current);
  data->slices = makeEvenSlices(data->frames(), count);
  engine_.samples().set(std::move(data));
}

void AcnaIdmAudioProcessor::setSampleRootNote(int note) {
  auto current = engine_.samples().current();
  if (current == nullptr) {
    return;
  }
  auto data = std::make_shared<SampleData>(*current);
  data->rootNote = std::max(0, std::min(127, note));
  engine_.samples().set(std::move(data));
}

int AcnaIdmAudioProcessor::songLengthSteps() const {
  const int count = engine_.songs().count();
  int total = 0;
  for (int i = 0; i < count; ++i) {
    const auto section = engine_.songs().section(i);
    total += engine_.patterns().length(section.pattern) *
             std::max(1, section.repeats);
  }
  return total;
}

double AcnaIdmAudioProcessor::songLengthSeconds() const {
  const float bpm = std::max(20.0f, std::min(320.0f, ptrs_.bpm->load()));
  return songLengthSteps() * (60.0 / (static_cast<double>(bpm) * 4.0));
}

bool AcnaIdmAudioProcessor::exportSongWav(const juce::File& file,
                                          juce::String& error) {
  const int totalSteps = songLengthSteps();
  if (totalSteps <= 0) {
    error = "The song has no sections";
    return false;
  }

  GrooveEngine offline;
  offline.prepare(48000.0, 512);
  offline.patterns().copyFrom(engine_.patterns());
  offline.songs().copyFrom(engine_.songs());
  offline.songs().setEnabled(true);
  offline.songs().setLoop(false);
  offline.samples().set(engine_.samples().current());

  EngineParams params = readParameters();
  params.playing = true;
  params.chain = false;
  params.pattern = 0;
  params.bpm = std::max(20.0f, std::min(320.0f, ptrs_.bpm->load()));

  const double stepSeconds = 60.0 / (static_cast<double>(params.bpm) * 4.0);
  const int songFrames =
      static_cast<int>(std::ceil(totalSteps * stepSeconds * 48000.0));
  const int tailFrames = 48000 * 2;
  const int frames = songFrames + tailFrames;
  std::vector<float> interleaved(static_cast<size_t>(frames) * 2, 0.0f);

  constexpr int kBlock = 512;
  for (int pos = 0; pos < frames; pos += kBlock) {
    const int n = std::min(kBlock, frames - pos);
    offline.process(interleaved.data() + static_cast<size_t>(pos) * 2, n, 2,
                    params);
  }

  float peak = 0.0f;
  for (float v : interleaved) {
    peak = std::max(peak, std::fabs(v));
  }
  if (peak > 0.95f) {
    const float gain = 0.95f / peak;
    for (float& v : interleaved) {
      v *= gain;
    }
  }

  file.deleteFile();
  std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
  if (stream == nullptr) {
    error = "Could not create the output file";
    return false;
  }
  juce::WavAudioFormat wav;
  std::unique_ptr<juce::AudioFormatWriter> writer(
      wav.createWriterFor(stream.get(), 48000.0, 2, 24, {}, 0));
  if (writer == nullptr) {
    error = "Could not create the WAV writer";
    return false;
  }
  stream.release();
  juce::AudioBuffer<float> buffer(2, frames);
  for (int i = 0; i < frames; ++i) {
    buffer.setSample(0, i, interleaved[static_cast<size_t>(i) * 2]);
    buffer.setSample(1, i, interleaved[static_cast<size_t>(i) * 2 + 1]);
  }
  if (!writer->writeFromAudioSampleBuffer(buffer, 0, frames)) {
    error = "Could not write the WAV data";
    return false;
  }
  return true;
}

bool AcnaIdmAudioProcessor::exportSongMidi(const juce::File& file,
                                           juce::String& error) {
  const int totalSteps = songLengthSteps();
  if (totalSteps <= 0) {
    error = "The song has no sections";
    return false;
  }

  const float bpm = std::max(20.0f, std::min(320.0f, ptrs_.bpm->load()));
  const int ticksPerStep = 120;
  const int ticksPerQuarter = 480;

  struct TimedEvent {
    int tick = 0;
    juce::MidiMessage message;
  };
  std::vector<TimedEvent> events;
  int timeline = 0;

  for (int s = 0; s < engine_.songs().count(); ++s) {
    const auto section = engine_.songs().section(s);
    const int pattern = std::max(0, std::min(kPatterns - 1, section.pattern));
    const int length = engine_.patterns().length(pattern);
    for (int repeat = 0; repeat < std::max(1, section.repeats); ++repeat) {
      for (int step = 0; step < length; ++step) {
        for (int track = 0; track < kTracks; ++track) {
          const auto& st = engine_.patterns().step(pattern, track, step);
          if (!st.on.load(std::memory_order_relaxed)) {
            continue;
          }
          const int channel = track < 4 ? 10
                                        : track == 4 ? 2
                                        : track == 5 ? 3
                                        : track == 6 ? 4 : 5;
          const int note = std::max(
              0, std::min(127, static_cast<int>(std::lround(
                                    ptrs_.track[track].root->load())) +
                                    static_cast<int>(std::lround(
                                        ptrs_.track[track].tune->load())) +
                                    st.note.load(std::memory_order_relaxed)));
          const int velocity = std::max(
              1, std::min(127, static_cast<int>(std::lround(
                                    st.velocity.load() * 126.0f)) + 1));
          const int ratchets =
              std::max(1, std::min(4, st.ratchet.load()));
          const double stepGate = std::max(
              0.15f, std::min(4.0f, st.gate.load()));
          const double trackGate = std::max(
              0.05f, std::min(3.0f, ptrs_.track[track].gate->load()));
          const int gateTicks = std::max(
              12, std::min(ticksPerStep,
                           static_cast<int>(ticksPerStep * stepGate *
                                            trackGate)));
          const int spacing = ticksPerStep / ratchets;
          for (int r = 0; r < ratchets; ++r) {
            const int tick = timeline + step * ticksPerStep + r * spacing;
            const int duration = std::max(10, gateTicks / ratchets);
            events.push_back({tick, juce::MidiMessage::noteOn(
                                        channel, note, (juce::uint8)velocity)});
            events.push_back({tick + duration,
                              juce::MidiMessage::noteOff(channel, note)});
          }
        }
      }
      timeline += length * ticksPerStep;
    }
  }

  std::sort(events.begin(), events.end(),
            [](const TimedEvent& a, const TimedEvent& b) {
              return a.tick < b.tick;
            });

  juce::MidiMessageSequence sequence;
  sequence.addEvent(juce::MidiMessage::tempoMetaEvent(
      static_cast<int>(60000000.0 / bpm)), 0.0);
  sequence.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4), 0.0);
  for (const auto& event : events) {
    sequence.addEvent(event.message, event.tick);
  }
  sequence.updateMatchedPairs();

  juce::MidiFile midi;
  midi.setTicksPerQuarterNote(ticksPerQuarter);
  midi.addTrack(sequence);
  file.deleteFile();
  std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
  if (stream == nullptr) {
    error = "Could not create the MIDI file";
    return false;
  }
  if (!midi.writeTo(*stream)) {
    error = "Could not write the MIDI data";
    return false;
  }
  return true;
}

bool AcnaIdmAudioProcessor::importMidiFile(const juce::File& file,
                                           juce::String& error) {
  juce::FileInputStream stream(file);
  if (!stream.openedOk()) {
    error = "Could not open the MIDI file";
    return false;
  }
  juce::MidiFile midi;
  if (!midi.readFrom(stream)) {
    error = "Could not parse the MIDI file";
    return false;
  }
  const short timeFormat = midi.getTimeFormat();
  if (timeFormat <= 0) {
    error = "SMPTE-timed MIDI files are not supported";
    return false;
  }
  const int ticksPerQuarter = timeFormat;
  const int ticksPerStep = std::max(1, ticksPerQuarter / 4);

  struct ImportedNote {
    int channel = 1;
    int note = 60;
    int start = 0;
    int end = 0;
    int velocity = 100;
  };
  std::vector<ImportedNote> notes;
  double tempoSecondsPerQuarter = 0.0;

  for (int trackIndex = 0; trackIndex < midi.getNumTracks(); ++trackIndex) {
    const auto* track = midi.getTrack(trackIndex);
    if (track == nullptr) {
      continue;
    }
    std::map<std::pair<int, int>, std::pair<int, int>> active;
    for (int eventIndex = 0; eventIndex < track->getNumEvents(); ++eventIndex) {
      const auto* holder = track->getEventPointer(eventIndex);
      const auto message = holder->message;
      if (message.isTempoMetaEvent() &&
          tempoSecondsPerQuarter <= 0.0) {
        tempoSecondsPerQuarter = message.getTempoSecondsPerQuarterNote();
      }
      if (!message.isNoteOnOrOff()) {
        continue;
      }
      const auto key =
          std::make_pair(message.getChannel(), message.getNoteNumber());
      const int tick = juce::roundToInt(message.getTimeStamp());
      const bool noteOn = message.isNoteOn();
      if (noteOn) {
        active[key] = {tick, message.getVelocity()};
      } else {
        const auto found = active.find(key);
        if (found != active.end()) {
          const int start = found->second.first;
          const int velocity = found->second.second;
          notes.push_back({key.first, key.second, start,
                           std::max(start + ticksPerStep, tick), velocity});
          active.erase(found);
        }
      }
    }
    // Close notes that never received a note-off.
    for (const auto& entry : active) {
      notes.push_back({entry.first.first, entry.first.second,
                       entry.second.first,
                       entry.second.first + ticksPerStep, entry.second.second});
    }
  }

  if (notes.empty()) {
    error = "The MIDI file contains no notes";
    return false;
  }

  int lastTick = 0;
  for (const auto& note : notes) {
    lastTick = std::max(lastTick, note.end);
  }
  const int totalSteps = std::max(
      16, std::min(64, (lastTick + ticksPerStep - 1) / ticksPerStep));

  // Melodic channels are ordered by average pitch: the lowest becomes the bass
  // track, the highest the top line.
  std::map<int, std::pair<double, int>> melodic;
  for (const auto& note : notes) {
    if (note.channel == 10) {
      continue;
    }
    auto& entry = melodic[note.channel];
    entry.first += note.note;
    ++entry.second;
  }
  std::vector<std::pair<double, int>> melodicOrder;
  for (const auto& entry : melodic) {
    melodicOrder.push_back(
        {entry.second.first / std::max(1, entry.second.second), entry.first});
  }
  std::sort(melodicOrder.begin(), melodicOrder.end());

  auto trackForNote = [&melodicOrder](const ImportedNote& note) {
    if (note.channel != 10) {
      for (size_t i = 0; i < melodicOrder.size(); ++i) {
        if (melodicOrder[i].second == note.channel) {
          return 4 + static_cast<int>(i % 4);
        }
      }
      return 4;
    }
    if (note.note == 35 || note.note <= 36) {
      return 0;
    }
    if (note.note >= 37 && note.note <= 40) {
      return 1;
    }
    if (note.note >= 42 && note.note <= 59) {
      return 2;
    }
    return 3;
  };

  auto& patterns = engine_.patterns();
  for (int p = 0; p < kPatterns; ++p) {
    patterns.clearPattern(p);
    patterns.setLength(p, 16);
  }

  int imported = 0;
  for (const auto& note : notes) {
    const int globalStep =
        std::max(0, std::min(totalSteps - 1, juce::roundToInt(
                                                static_cast<double>(note.start) /
                                                ticksPerStep)));
    constexpr int kImportPatternLength = 16;  // four bars across A-D
    const int pattern =
        std::min(kPatterns - 1, globalStep / kImportPatternLength);
    const int step = globalStep % kImportPatternLength;
    const int track = trackForNote(note);
    auto& target = patterns.step(pattern, track, step);
    const float velocity = std::max(
        0.05f, std::min(1.0f, static_cast<float>(note.velocity) / 127.0f));
    if (target.on.load(std::memory_order_relaxed) &&
        target.velocity.load(std::memory_order_relaxed) > velocity) {
      continue;  // Keep the strongest note already at this step.
    }
    const double lengthSteps =
        static_cast<double>(note.end - note.start) /
        static_cast<double>(ticksPerStep);
    const float gate =
        static_cast<float>(std::max(0.2, std::min(3.0, lengthSteps)));
    target.on.store(true);
    target.velocity.store(velocity);
    target.probability.store(1.0f);
    target.ratchet.store(1);
    target.gate.store(gate);
    target.note.store(std::max(
        -24, std::min(24, note.note - trackRootNote(track))));
    target.lock.store(-1.0f);
    target.slice.store(0);
    ++imported;
  }

  auto& song = engine_.songs();
  const int usedPatterns = std::max(
      1, std::min(kPatterns, (totalSteps + 15) / 16));
  song.setCount(4);
  song.setLoop(true);
  song.setEnabled(false);
  for (int section = 0; section < 4; ++section) {
    song.setSection(section,
                    {std::min(section, usedPatterns - 1), 1});
  }
  setPatternIndex(0);

  if (tempoSecondsPerQuarter > 0.0) {
    const double bpm = 60.0 / tempoSecondsPerQuarter;
    if (auto* parameter = parameters_.getParameter("bpm")) {
      parameter->setValueNotifyingHost(parameter->convertTo0to1(
          static_cast<float>(std::max(20.0, std::min(320.0, bpm)))));
    }
  }

  bumpEditRevision();
  juce::ignoreUnused(imported);
  return true;
}

void AcnaIdmAudioProcessor::pushUndoState(const juce::String& label) {
  UndoSnapshot snapshot;
  snapshot.label = label;
  getStateInformation(snapshot.data);
  if (snapshot.data.getSize() == 0) {
    return;
  }
  if (!undoStack_.empty() &&
      undoStack_.back().data == snapshot.data) {
    // Nothing changed since the previous checkpoint, so there is nothing to
    // undo to. Keep a descriptive label if the checkpoint has none yet.
    if (undoStack_.back().label.isEmpty() ||
        undoStack_.back().label == "Edit") {
      undoStack_.back().label = label;
    }
    undoBaseline_ = snapshot.data;
    undoPendingSince_ = 0;
    return;
  }
  undoStack_.push_back(std::move(snapshot));
  if (static_cast<int>(undoStack_.size()) > kMaxUndoSteps) {
    undoStack_.erase(undoStack_.begin());
  }
  redoStack_.clear();
  undoBaseline_ = undoStack_.back().data;
  undoPendingSince_ = 0;
}

void AcnaIdmAudioProcessor::pollUndoCheckpoint() {
  if (juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown()) {
    undoPendingSince_ = 0;
    return;
  }
  juce::MemoryBlock current;
  getStateInformation(current);
  if (current == undoBaseline_) {
    undoPendingSince_ = 0;
    return;
  }
  const auto now = juce::Time::getMillisecondCounter();
  if (undoPendingSince_ == 0) {
    undoPendingSince_ = now;
    return;
  }
  if (now - undoPendingSince_ < 500) {
    return;
  }
  pushUndoState("Edit");
  undoBaseline_ = std::move(current);
  undoPendingSince_ = 0;
}

bool AcnaIdmAudioProcessor::undo() {
  if (undoStack_.empty()) {
    return false;
  }
  UndoSnapshot entry = std::move(undoStack_.back());
  undoStack_.pop_back();

  UndoSnapshot current;
  current.label = entry.label;
  getStateInformation(current.data);
  redoStack_.push_back(std::move(current));

  const bool wasPlaying = transportPlaying();
  setStateInformation(entry.data.getData(),
                      static_cast<int>(entry.data.getSize()));
  if (wasPlaying) {
    setTransportPlaying(true);
  }
  getStateInformation(undoBaseline_);
  undoPendingSince_ = 0;
  return true;
}

bool AcnaIdmAudioProcessor::redo() {
  if (redoStack_.empty()) {
    return false;
  }
  UndoSnapshot entry = std::move(redoStack_.back());
  redoStack_.pop_back();

  UndoSnapshot current;
  current.label = entry.label;
  getStateInformation(current.data);
  undoStack_.push_back(std::move(current));

  const bool wasPlaying = transportPlaying();
  setStateInformation(entry.data.getData(),
                      static_cast<int>(entry.data.getSize()));
  if (wasPlaying) {
    setTransportPlaying(true);
  }
  getStateInformation(undoBaseline_);
  undoPendingSince_ = 0;
  return true;
}

juce::String AcnaIdmAudioProcessor::undoLabel() const {
  return undoStack_.empty() ? juce::String() : undoStack_.back().label;
}

juce::String AcnaIdmAudioProcessor::redoLabel() const {
  return redoStack_.empty() ? juce::String() : redoStack_.back().label;
}

void AcnaIdmAudioProcessor::clearUndoHistory() {
  undoStack_.clear();
  redoStack_.clear();
  getStateInformation(undoBaseline_);
  undoPendingSince_ = 0;
}

bool AcnaIdmAudioProcessor::savePreset(const juce::String& name,
                                       juce::String& error) {
  juce::MemoryBlock data;
  getStateInformation(data);
  if (!presets_.save(name, data, error)) {
    return false;
  }
  currentPreset_ = name;
  return true;
}

bool AcnaIdmAudioProcessor::loadPreset(const juce::String& name,
                                       juce::String& error) {
  for (const auto& info : presets_.scan()) {
    if (info.name == name) {
      juce::MemoryBlock data;
      if (!presets_.load(info, data, error)) {
        return false;
      }
      pushUndoState("Load preset " + name);
      setStateInformation(data.getData(), static_cast<int>(data.getSize()));
      currentPreset_ = name;
      return true;
    }
  }
  error = "Preset not found";
  return false;
}

bool AcnaIdmAudioProcessor::deletePreset(const juce::String& name,
                                         juce::String& error) {
  for (const auto& info : presets_.scan()) {
    if (info.name == name) {
      if (presets_.remove(info, error)) {
        if (currentPreset_ == name) {
          currentPreset_.clear();
        }
        return true;
      }
      return false;
    }
  }
  error = "Preset not found";
  return false;
}

void AcnaIdmAudioProcessor::createFactoryPresets() {
  struct FactoryDef {
    const char* name;
    float bpm;
    float swing;
    float humanize;
    int scale;
    float density;
    float drive;
    float crush;
    float delayMix;
    uint32_t seed;
    std::array<int, kTracks> engines;
    int patterns;
    bool songMode;
  };
  const FactoryDef defs[] = {
      {"Grain Runner", 132.0f, 0.14f, 0.18f, 0, 0.58f, 0.18f, 0.14f, 0.16f,
       0x1d3a5d7u, {2, 2, 2, 2, 1, 3, 4, 6}, 4, true},
      {"Broken Step", 148.0f, 0.28f, 0.32f, 2, 0.78f, 0.32f, 0.26f, 0.20f,
       0x51ed270bu, {2, 2, 2, 2, 1, 3, 4, 6}, 4, true},
      {"Cold Circuit", 120.0f, 0.05f, 0.06f, 1, 0.46f, 0.12f, 0.10f, 0.28f,
       0x2b7e1516u, {2, 2, 2, 2, 1, 3, 4, 6}, 4, false},
      {"Night Transit", 96.0f, 0.20f, 0.22f, 4, 0.38f, 0.22f, 0.08f, 0.34f,
       0x7f4a7c15u, {2, 2, 2, 2, 1, 5, 4, 6}, 4, true},
      {"Acid Rain", 152.0f, 0.22f, 0.24f, 1, 0.72f, 0.34f, 0.22f, 0.22f,
       0x13579bdfu, {2, 2, 2, 2, 1, 3, 4, 6}, 4, true},
      {"Static Bloom", 108.0f, 0.10f, 0.14f, 4, 0.40f, 0.10f, 0.30f, 0.30f,
       0x2468ace0u, {2, 2, 6, 2, 1, 5, 4, 6}, 3, false},
      {"Neon Grid", 164.0f, 0.06f, 0.08f, 2, 0.66f, 0.24f, 0.18f, 0.18f,
       0x0f1e2d3cu, {2, 2, 6, 2, 1, 3, 4, 6}, 4, true},
      {"Low Orbit", 84.0f, 0.26f, 0.30f, 0, 0.34f, 0.20f, 0.08f, 0.38f,
       0x5a5a5a5au, {2, 2, 2, 2, 1, 5, 4, 6}, 4, true},
  };

  auto existing = presets_.scan();
  auto exists = [&existing](const juce::String& name) {
    for (const auto& preset : existing) {
      if (preset.name == name) {
        return true;
      }
    }
    return false;
  };

  bool anyMissing = false;
  for (const auto& def : defs) {
    anyMissing = anyMissing || !exists(def.name);
  }
  if (!anyMissing) {
    return;
  }

  juce::MemoryBlock original;
  getStateInformation(original);
  const auto originalPreset = currentPreset_;

  auto setParam = [this](const char* id, float value) {
    if (auto* parameter = parameters_.getParameter(id)) {
      parameter->setValueNotifyingHost(
          parameter->convertTo0to1(value));
    }
  };

  for (const auto& def : defs) {
    if (exists(def.name)) {
      continue;
    }
    setParam("bpm", def.bpm);
    setParam("swing", def.swing);
    setParam("humanize", def.humanize);
    setParam("gen_scale", static_cast<float>(def.scale));
    setParam("gen_density", def.density);
    setParam("fx_drive", def.drive);
    setParam("fx_crush", def.crush);
    setParam("fx_delay_mix", def.delayMix);

    for (int track = 0; track < kTracks; ++track) {
      setParam(trackParamId(track, "engine").toRawUTF8(),
               static_cast<float>(def.engines[static_cast<size_t>(track)]));
    }

    // Each factory preset is a short piece: four evolving patterns plus an
    // A-A-B-C arrangement so SONG MODE plays something musical immediately.
    for (int p = 0; p < 4; ++p) {
      const float density =
          std::max(0.12f, std::min(0.95f, def.density - 0.06f * p));
      engine_.patterns().generate(
          p, def.seed + static_cast<uint32_t>(p) * 0x9e3779b9u, density,
          def.scale);
    }

    auto& song = engine_.songs();
    song.setCount(4);
    song.setLoop(true);
    song.setEnabled(def.songMode);
    for (int section = 0; section < 4; ++section) {
      const int pattern =
          std::min(section, std::max(0, def.patterns - 1));
      song.setSection(section, {pattern, section == 0 ? 2 : 1});
    }

    setPatternIndex(0);

    juce::MemoryBlock data;
    getStateInformation(data);
    juce::String error;
    presets_.save(def.name, data, error);
  }

  setStateInformation(original.getData(), static_cast<int>(original.getSize()));
  currentPreset_ = originalPreset;
}

void AcnaIdmAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
  engine_.prepare(sampleRate, samplesPerBlock);
  setLatencySamples(0);
}

void AcnaIdmAudioProcessor::releaseResources() {}

bool AcnaIdmAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
  if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::disabled()) {
    return false;
  }
  const auto out = layouts.getMainOutputChannelSet();
  return out == juce::AudioChannelSet::mono() ||
         out == juce::AudioChannelSet::stereo();
}

int AcnaIdmAudioProcessor::midiNoteToTrack(int note) const {
  switch (note) {
    case 36: return 0;  // C1 kick
    case 38: return 1;  // D1 snare
    case 42: return 2;  // F#1 hat
    case 39: return 3;  // D#1 perc
    case 43: return 4;  // G1 bass
    case 45: return 5;  // A1 stab
    case 47: return 6;  // B1 texture
    case 49: return 7;  // C#2 noise
    default: return selectedTrack();
  }
}

void AcnaIdmAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                         juce::MidiBuffer& midiMessages) {
  juce::ScopedNoDenormals noDenormals;
  buffer.clear();

  bool hostPlaying = false;
  if (auto* playHead = getPlayHead()) {
    if (auto position = playHead->getPosition()) {
      hostPlaying = position->getIsPlaying();
      if (position->getBpm().hasValue()) {
        hostBpm_.store(*position->getBpm(), std::memory_order_relaxed);
      }
    }
  }
  hostPlaying_.store(hostPlaying, std::memory_order_relaxed);

  for (const auto metadata : midiMessages) {
    const auto message = metadata.getMessage();
    if (message.isNoteOn()) {
      const int track = midiNoteToTrack(message.getNoteNumber());
      const int root = static_cast<int>(
          std::lround(ptrs_.track[track].root->load(std::memory_order_relaxed)));
      engine_.triggerPreview(track, message.getNoteNumber() - root,
                             message.getFloatVelocity());
      keyboardState_.noteOn(1, message.getNoteNumber(),
                            message.getFloatVelocity());
    } else if (message.isNoteOff()) {
      keyboardState_.noteOff(1, message.getNoteNumber(),
                             message.getFloatVelocity());
    } else if (message.isAllNotesOff() || message.isAllSoundOff()) {
      keyboardState_.allNotesOff(1);
    }
  }

  const EngineParams params = readParameters();
  engine_.process(buffer.getWritePointer(0), buffer.getNumSamples(),
                  buffer.getNumChannels(), params);
}

void AcnaIdmAudioProcessor::setTransportPlaying(bool playing) {
  transportPlaying_.store(playing, std::memory_order_relaxed);
  if (!playing) {
    engine_.panic();
  }
}

void AcnaIdmAudioProcessor::toggleTransport() {
  setTransportPlaying(!transportPlaying());
}

int AcnaIdmAudioProcessor::currentPattern() const {
  return std::max(0, std::min(kPatterns - 1,
                              static_cast<int>(std::lround(ptrs_.pattern->load()))));
}

int AcnaIdmAudioProcessor::displayedPattern() const {
  if (engine_.songs().enabled()) {
    return std::max(0, std::min(kPatterns - 1,
                                engine_.sequencer().activePattern()));
  }
  if (ptrs_.chain->load() > 0.5f) {
    return std::max(0, std::min(kPatterns - 1,
                                engine_.sequencer().activePattern()));
  }
  return currentPattern();
}

void AcnaIdmAudioProcessor::setPatternIndex(int index) {
  index = std::max(0, std::min(kPatterns - 1, index));
  if (auto* parameter = parameters_.getParameter("pattern")) {
    parameter->setValueNotifyingHost(parameter->convertTo0to1(
        static_cast<float>(index)));
  }
}

int AcnaIdmAudioProcessor::patternLength() const {
  return engine_.patterns().length(currentPattern());
}

void AcnaIdmAudioProcessor::setPatternLength(int length) {
  engine_.patterns().setLength(currentPattern(),
                               std::max(1, std::min(kSteps, length)));
}

int AcnaIdmAudioProcessor::trackRootNote(int track) const {
  track = std::max(0, std::min(kTracks - 1, track));
  return static_cast<int>(
      std::lround(ptrs_.track[track].root->load(std::memory_order_relaxed)));
}

int AcnaIdmAudioProcessor::trackEngine(int track) const {
  track = std::max(0, std::min(kTracks - 1, track));
  return static_cast<int>(
      std::lround(ptrs_.track[track].engine->load(std::memory_order_relaxed)));
}

void AcnaIdmAudioProcessor::generateCurrent(float density, int scale) {
  engine_.patterns().generate(currentPattern(), nextSeed(),
                              std::max(0.0f, std::min(1.0f, density)), scale);
  bumpEditRevision();
}

void AcnaIdmAudioProcessor::mutateCurrent(float amount, int scale) {
  engine_.patterns().mutate(currentPattern(), nextSeed(),
                            std::max(0.0f, std::min(1.0f, amount)), scale);
  bumpEditRevision();
}

void AcnaIdmAudioProcessor::clearCurrent() {
  engine_.patterns().clearPattern(currentPattern());
  bumpEditRevision();
}

void AcnaIdmAudioProcessor::copyCurrentTo(int destination) {
  destination = std::max(0, std::min(kPatterns - 1, destination));
  if (destination != currentPattern()) {
    engine_.patterns().copyPattern(currentPattern(), destination);
    bumpEditRevision();
  }
}

void AcnaIdmAudioProcessor::previewNote(int track, int semitoneOffset,
                                        float velocity) {
  engine_.triggerPreview(track, static_cast<float>(semitoneOffset), velocity);
}

void AcnaIdmAudioProcessor::panic() {
  transportPlaying_.store(false, std::memory_order_relaxed);
  engine_.panic();
}

void AcnaIdmAudioProcessor::setSelectedTrack(int track) {
  selectedTrack_.store(std::max(0, std::min(kTracks - 1, track)),
                       std::memory_order_relaxed);
}

void AcnaIdmAudioProcessor::setSelectedStep(int step) {
  selectedStep_.store(std::max(0, std::min(kSteps - 1, step)),
                      std::memory_order_relaxed);
}

void AcnaIdmAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
  auto state = parameters_.copyState();
  const auto blob = engine_.patterns().serialise();
  state.setProperty("idmPatterns",
                    juce::Base64::toBase64(blob.data(), blob.size()), nullptr);
  state.setProperty("transport", false, nullptr);
  if (auto sample = engine_.samples().current()) {
    state.setProperty("idmSamplePath", juce::String(sample->path), nullptr);
    state.setProperty("idmSampleRoot", sample->rootNote, nullptr);
    juce::String slices;
    for (const auto& slice : sample->slices) {
      slices << slice.start << "," << slice.end << ";";
    }
    state.setProperty("idmSampleSlices", slices, nullptr);
  }

  {
    const auto& song = engine_.songs();
    state.setProperty("idmSongCount", song.count(), nullptr);
    state.setProperty("idmSongEnabled", song.enabled(), nullptr);
    state.setProperty("idmSongLoop", song.loop(), nullptr);
    juce::String data;
    for (int i = 0; i < song.count(); ++i) {
      const auto section = song.section(i);
      data << section.pattern << "," << section.repeats << ";";
    }
    state.setProperty("idmSongData", data, nullptr);
  }

  if (auto xml = state.createXml()) {
    copyXmlToBinary(*xml, destData);
  }
}

void AcnaIdmAudioProcessor::setStateInformation(const void* data,
                                                int sizeInBytes) {
  auto xml = getXmlFromBinary(data, sizeInBytes);
  if (xml == nullptr || !xml->hasTagName(parameters_.state.getType())) {
    return;
  }
  auto tree = juce::ValueTree::fromXml(*xml);
  if (!tree.isValid()) {
    return;
  }

  parameters_.replaceState(tree);
  const auto blobText = tree.getProperty("idmPatterns").toString();
  if (blobText.isNotEmpty()) {
    juce::MemoryOutputStream decoded;
    if (juce::Base64::convertFromBase64(decoded, blobText) &&
        decoded.getDataSize() > 0) {
      engine_.patterns().deserialise(decoded.getData(), decoded.getDataSize());
    }
  }

  const auto samplePath = tree.getProperty("idmSamplePath").toString();
  const auto existingSample = engine_.samples().current();
  const bool keepSample =
      existingSample != nullptr && samplePath.isNotEmpty() &&
      juce::String(existingSample->path) == samplePath;
  if (!keepSample) {
    engine_.samples().clear();
    if (samplePath.isNotEmpty()) {
      const juce::File file(samplePath);
      if (file.existsAsFile()) {
        juce::String error;
        loadSampleFile(file, error);
      }
    }
  }
  if (engine_.samples().current() != nullptr) {
    const auto slicesText = tree.getProperty("idmSampleSlices").toString();
    if (slicesText.isNotEmpty()) {
      auto current = engine_.samples().current();
      if (current != nullptr) {
        auto data = std::make_shared<SampleData>(*current);
        data->slices.clear();
        juce::StringArray tokens;
        tokens.addTokens(slicesText, ";", "");
        for (const auto& token : tokens) {
          const int start = token.upToFirstOccurrenceOf(
                                    ",", false, false).getIntValue();
          const int end = token.fromFirstOccurrenceOf(
                                  ",", false, false).getIntValue();
          if (end > start) {
            data->slices.push_back({start, end});
          }
        }
        if (!data->slices.empty()) {
          engine_.samples().set(std::move(data));
        }
      }
    }
    setSampleRootNote(static_cast<int>(
        tree.getProperty("idmSampleRoot", 60)));
  }

  if (tree.hasProperty("idmSongCount")) {
    auto& song = engine_.songs();
    song.setCount(static_cast<int>(tree.getProperty("idmSongCount", 4)));
    song.setEnabled(static_cast<bool>(tree.getProperty("idmSongEnabled", false)));
    song.setLoop(static_cast<bool>(tree.getProperty("idmSongLoop", true)));
    const auto songData = tree.getProperty("idmSongData").toString();
    if (songData.isNotEmpty()) {
      juce::StringArray tokens;
      tokens.addTokens(songData, ";", "");
      int index = 0;
      for (const auto& token : tokens) {
        if (index >= kMaxSongSections) {
          break;
        }
        const int pattern = token.upToFirstOccurrenceOf(
                                    ",", false, false).getIntValue();
        const int repeats = token.fromFirstOccurrenceOf(
                                    ",", false, false).getIntValue();
        song.setSection(index++, {pattern, repeats});
      }
    }
  }

  transportPlaying_.store(false, std::memory_order_relaxed);
  engine_.panic();
  bumpEditRevision();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new AcnaIdmAudioProcessor();
}


