#pragma once

#include <atomic>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "Engine/GrooveEngine.h"
#include "Plugin/PresetManager.h"

class AcnaIdmAudioProcessor : public juce::AudioProcessor {
 public:
  AcnaIdmAudioProcessor();
  ~AcnaIdmAudioProcessor() override = default;

  // ---- AudioProcessor ---------------------------------------------------
  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override;
  void processBlock(juce::AudioBuffer<float>& buffer,
                    juce::MidiBuffer& midiMessages) override;
  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }

  const juce::String getName() const override { return "ACNA IDM"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 8.0; }

  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return "Init"; }
  void changeProgramName(int, const juce::String&) override {}

  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  // ---- Host / UI surface ------------------------------------------------
  juce::AudioProcessorValueTreeState& state() { return parameters_; }
  acna::idm::GrooveEngine& engine() { return engine_; }
  const acna::idm::GrooveEngine& engine() const { return engine_; }

  static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

  void setTransportPlaying(bool playing);
  void toggleTransport();
  bool transportPlaying() const {
    return transportPlaying_.load(std::memory_order_relaxed);
  }

  int selectedTrack() const {
    return selectedTrack_.load(std::memory_order_relaxed);
  }
  void setSelectedTrack(int track);

  int selectedStep() const {
    return selectedStep_.load(std::memory_order_relaxed);
  }
  void setSelectedStep(int step);

  int currentPattern() const;
  void setPatternIndex(int index);
  int displayedPattern() const;
  int patternLength() const;
  void setPatternLength(int length);
  int trackRootNote(int track) const;
  int trackEngine(int track) const;

  void generateCurrent(float density, int scale);
  void mutateCurrent(float amount, int scale);
  void clearCurrent();
  void copyCurrentTo(int destination);
  void previewNote(int track, int semitoneOffset, float velocity);
  void panic();

  uint32_t nextSeed() {
    return seedCounter_.fetch_add(1, std::memory_order_relaxed);
  }

  // Monotonic counter bumped whenever pattern data changes, so the editor can
  // repaint after edits that come from other windows (preset load, MIDI
  // import, undo).
  uint32_t editRevision() const {
    return editRevision_.load(std::memory_order_relaxed);
  }
  void bumpEditRevision() {
    editRevision_.fetch_add(1, std::memory_order_relaxed);
  }

  float trackPeak(int track) const { return engine_.trackPeak(track); }
  float masterPeak() const { return engine_.masterPeak(); }
  int activeVoices() const { return engine_.activeVoices(); }

  // ---- samples ------------------------------------------------------------
  acna::idm::SampleStore& samples() { return engine_.samples(); }
  bool loadSampleFile(const juce::File& file, juce::String& error);
  void clearSample();
  void autoSliceSample();
  void setEvenSlices(int count);
  void setSampleRootNote(int note);

  // ---- song / export ------------------------------------------------------
  acna::idm::SongStore& songs() { return engine_.songs(); }
  const acna::idm::SongStore& songs() const { return engine_.songs(); }
  int songLengthSteps() const;
  double songLengthSeconds() const;
  bool exportSongWav(const juce::File& file, juce::String& error);
  bool exportSongMidi(const juce::File& file, juce::String& error);
  bool importMidiFile(const juce::File& file, juce::String& error);

  // ---- presets ------------------------------------------------------------
  acna::idm::PresetManager& presets() { return presets_; }
  bool savePreset(const juce::String& name, juce::String& error);
  bool loadPreset(const juce::String& name, juce::String& error);
  bool deletePreset(const juce::String& name, juce::String& error);
  void createFactoryPresets();
  juce::String currentPreset() const { return currentPreset_; }

  // ---- undo / redo --------------------------------------------------------
  // Full-state snapshots. Callers push the state *before* an edit; a drag or
  // click gesture should push once at its start rather than per change.
  void pushUndoState(const juce::String& label);
  // Safety net for edits that do not push explicitly (combo boxes, sliders,
  // wheel changes). Call from a UI timer; it checkpoints once the state has
  // settled and the mouse is released.
  void pollUndoCheckpoint();
  bool undo();
  bool redo();
  bool canUndo() const { return !undoStack_.empty(); }
  bool canRedo() const { return !redoStack_.empty(); }
  juce::String undoLabel() const;
  juce::String redoLabel() const;
  void clearUndoHistory();

  juce::MidiKeyboardState& keyboardState() { return keyboardState_; }

 private:
  struct TrackPtrs {
    std::atomic<float>* engine = nullptr;
    std::atomic<float>* model = nullptr;
    std::atomic<float>* level = nullptr;
    std::atomic<float>* pan = nullptr;
    std::atomic<float>* send = nullptr;
    std::atomic<float>* tune = nullptr;
    std::atomic<float>* root = nullptr;
    std::atomic<float>* harmonics = nullptr;
    std::atomic<float>* timbre = nullptr;
    std::atomic<float>* morph = nullptr;
    std::atomic<float>* decay = nullptr;
    std::atomic<float>* lpg = nullptr;
    std::atomic<float>* gate = nullptr;
    std::atomic<float>* mute = nullptr;
    std::atomic<float>* solo = nullptr;
  };

  struct ParamPtrs {
    std::atomic<float>* bpm = nullptr;
    std::atomic<float>* swing = nullptr;
    std::atomic<float>* humanize = nullptr;
    std::atomic<float>* direction = nullptr;
    std::atomic<float>* chain = nullptr;
    std::atomic<float>* pattern = nullptr;
    std::atomic<float>* fxDrive = nullptr;
    std::atomic<float>* fxCrush = nullptr;
    std::atomic<float>* fxDelayMs = nullptr;
    std::atomic<float>* fxFeedback = nullptr;
    std::atomic<float>* fxDelayMix = nullptr;
    std::atomic<float>* fxReverbSize = nullptr;
    std::atomic<float>* fxReverbMix = nullptr;
    std::atomic<float>* fxMaster = nullptr;
    TrackPtrs track[acna::idm::kTracks];
  };

  void cacheParameters();
  acna::idm::EngineParams readParameters() const;
  int midiNoteToTrack(int note) const;

  struct UndoSnapshot {
    juce::String label;
    juce::MemoryBlock data;
  };
  static constexpr int kMaxUndoSteps = 64;
  std::vector<UndoSnapshot> undoStack_;
  std::vector<UndoSnapshot> redoStack_;
  juce::MemoryBlock undoBaseline_;
  juce::uint32 undoPendingSince_ = 0;

  juce::AudioProcessorValueTreeState parameters_;
  ParamPtrs ptrs_;
  acna::idm::GrooveEngine engine_;
  juce::MidiKeyboardState keyboardState_;
  juce::AudioFormatManager formatManager_;
  acna::idm::PresetManager presets_;
  juce::String currentPreset_;

  std::atomic<bool> transportPlaying_{false};
  std::atomic<bool> hostPlaying_{false};
  std::atomic<double> hostBpm_{0.0};
  std::atomic<int> selectedTrack_{4};
  std::atomic<int> selectedStep_{0};
  std::atomic<uint32_t> seedCounter_{1};
  std::atomic<uint32_t> editRevision_{0};

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AcnaIdmAudioProcessor)
};

