// Headless integration tests for the audio processor: undo/redo bookkeeping
// and the pattern clipboard, including the state round-trip through the host
// state blob.

#include <cmath>
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>

#include "Core/Pattern.h"
#include "Plugin/PluginProcessor.h"

namespace {

int failures = 0;

void check(bool ok, const char* message) {
  if (!ok) {
    ++failures;
    std::printf("  FAIL: %s\n", message);
  }
}

float bpm(AcnaIdmAudioProcessor& processor) {
  return processor.state().getRawParameterValue("bpm")->load();
}

void setParameter(AcnaIdmAudioProcessor& processor, const char* id,
                  float value) {
  if (auto* parameter = processor.state().getParameter(id)) {
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
  }
}

void testUndoRedo() {
  AcnaIdmAudioProcessor processor;
  processor.prepareToPlay(48000.0, 512);
  setParameter(processor, "bpm", 110.0f);
  processor.clearUndoHistory();
  check(!processor.canUndo(), "history starts empty");
  check(!processor.undo(), "undo on an empty history reports failure");

  processor.pushUndoState("Tempo");
  check(processor.canUndo(), "pushUndoState creates an undo step");
  setParameter(processor, "bpm", 150.0f);
  check(std::fabs(bpm(processor) - 150.0f) < 0.2f, "tempo edit applied");

  check(processor.undo(), "undo runs");
  check(std::fabs(bpm(processor) - 110.0f) < 0.2f, "undo restores the tempo");
  check(processor.canRedo(), "undo fills the redo stack");

  check(processor.redo(), "redo runs");
  check(std::fabs(bpm(processor) - 150.0f) < 0.2f, "redo reapplies the tempo");
  check(!processor.canRedo(), "redo stack drains");
}

void testDuplicateCheckpoints() {
  AcnaIdmAudioProcessor processor;
  processor.clearUndoHistory();
  processor.pushUndoState("First");
  processor.pushUndoState("Second");
  check(processor.undo(), "duplicate checkpoints still undo once");
  check(!processor.canUndo(), "identical checkpoints collapse into one step");
}

void testPatternUndo() {
  AcnaIdmAudioProcessor processor;
  processor.prepareToPlay(48000.0, 512);
  processor.clearUndoHistory();
  processor.setPatternIndex(0);
  processor.engine().patterns().clearPattern(0);

  processor.pushUndoState("Step");
  auto& step = processor.engine().patterns().step(0, 0, 0);
  step.on.store(true);
  step.note.store(7);
  check(processor.engine().patterns().step(0, 0, 0).on.load(),
        "step edit applied");

  check(processor.undo(), "undo step edit");
  check(!processor.engine().patterns().step(0, 0, 0).on.load(),
        "undo clears the step");
  check(processor.redo(), "redo step edit");
  check(processor.engine().patterns().step(0, 0, 0).on.load() &&
            processor.engine().patterns().step(0, 0, 0).note.load() == 7,
        "redo restores the step");
}

void testPatternPaste() {
  AcnaIdmAudioProcessor processor;
  processor.prepareToPlay(48000.0, 512);
  processor.clearUndoHistory();
  processor.engine().patterns().clearPattern(0);
  processor.engine().patterns().clearPattern(1);
  processor.setPatternIndex(0);
  auto& step = processor.engine().patterns().step(0, 3, 2);
  step.on.store(true);
  step.note.store(5);

  const auto blob =
      processor.engine().patterns().serialisePattern(processor.currentPattern());
  processor.pushUndoState("Paste pattern");
  check(processor.engine().patterns().deserialisePattern(
            blob.data(), blob.size(), 1),
        "paste accepts the clipboard blob");
  check(processor.engine().patterns().step(1, 3, 2).on.load() &&
            processor.engine().patterns().step(1, 3, 2).note.load() == 5,
        "paste carries the steps into the target pattern");

  check(processor.undo(), "undo paste");
  check(!processor.engine().patterns().step(1, 3, 2).on.load(),
        "undo paste restores the previous pattern");
}

void testMidiImport() {
  juce::MidiFile midi;
  midi.setTicksPerQuarterNote(480);
  juce::MidiMessageSequence sequence;
  sequence.addEvent(juce::MidiMessage::tempoMetaEvent(500000), 0.0);
  // Channel 10 drums: kick on step 1, snare on step 5.
  sequence.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8)100), 0.0);
  sequence.addEvent(juce::MidiMessage::noteOff(10, 36), 240.0);
  sequence.addEvent(juce::MidiMessage::noteOn(10, 38, (juce::uint8)90), 480.0);
  sequence.addEvent(juce::MidiMessage::noteOff(10, 38), 600.0);
  // Melodic channel 2: one long bass note at step 1.
  sequence.addEvent(juce::MidiMessage::noteOn(2, 40, (juce::uint8)80), 0.0);
  sequence.addEvent(juce::MidiMessage::noteOff(2, 40), 960.0);
  // Second bar: the kick should land in pattern B.
  sequence.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8)100), 1920.0);
  sequence.addEvent(juce::MidiMessage::noteOff(10, 36), 2040.0);
  midi.addTrack(sequence);

  auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                  .getChildFile("acna-idm-import-test.mid");
  file.deleteFile();
  {
    juce::FileOutputStream output(file);
    check(output.openedOk(), "temporary MIDI file opens for writing");
    check(midi.writeTo(output), "test MIDI file writes");
    output.flush();
  }

  AcnaIdmAudioProcessor processor;
  processor.prepareToPlay(48000.0, 512);
  juce::String error;
  check(processor.importMidiFile(file, error), "MIDI file imports");
  check(processor.engine().patterns().step(0, 0, 0).on.load(),
        "kick lands on the first drum track");
  check(processor.engine().patterns().step(0, 1, 4).on.load(),
        "snare lands on the second drum track");
  check(processor.engine().patterns().step(1, 0, 0).on.load(),
        "the second bar lands in pattern B");
  check(processor.engine().patterns().step(0, 4, 0).on.load(),
        "melodic note lands on the bass track");
  check(processor.engine().patterns().step(0, 4, 0).note.load() == 4,
        "imported note is stored relative to the track root");
  check(std::fabs(processor.state().getRawParameterValue("bpm")->load() -
                  120.0f) < 0.2f,
        "import follows the MIDI tempo");
  file.deleteFile();
}

void testPresetRoundTrip() {
  AcnaIdmAudioProcessor processor;
  processor.prepareToPlay(48000.0, 512);
  setParameter(processor, "bpm", 99.0f);
  processor.setPatternIndex(2);
  processor.engine().patterns().clearPattern(2);
  processor.engine().patterns().step(2, 5, 4).on.store(true);

  juce::MemoryBlock state;
  processor.getStateInformation(state);

  setParameter(processor, "bpm", 160.0f);
  processor.engine().patterns().clearPattern(2);

  processor.setStateInformation(state.getData(),
                                static_cast<int>(state.getSize()));
  check(std::fabs(bpm(processor) - 99.0f) < 0.2f,
        "state round-trip restores tempo");
  check(processor.engine().patterns().step(2, 5, 4).on.load(),
        "state round-trip restores pattern steps");
}

}  // namespace

int main(int argc, char** argv) {
  juce::ScopedJuceInitialiser_GUI juceInitialiser;
  if (argc > 1 && juce::String(argv[1]) == "--write-factory") {
    AcnaIdmAudioProcessor processor;
    processor.createFactoryPresets();
    const auto presets = processor.presets().scan();
    std::printf("Factory presets present: %d\n",
                static_cast<int>(presets.size()));
    for (const auto& preset : presets) {
      std::printf("  %s\n", preset.name.toRawUTF8());
    }
    return 0;
  }
  std::printf("ACNA IDM processor tests\n");
  testUndoRedo();
  testDuplicateCheckpoints();
  testPatternUndo();
  testPatternPaste();
  testMidiImport();
  testPresetRoundTrip();

  if (failures == 0) {
    std::printf("All processor tests passed.\n");
    return 0;
  }
  std::printf("%d processor test check(s) failed.\n", failures);
  return 1;
}
