#pragma once

#include <array>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Core/Song.h"
#include "UI/Widgets.h"

class AcnaIdmAudioProcessor;

namespace acna::idm::ui {

class SongSectionCard : public juce::Component {
 public:
  SongSectionCard(AcnaIdmAudioProcessor& processor, int index,
                  std::function<void()> onChanged);

  void paint(juce::Graphics&) override;
  void resized() override;
  void refresh();

 private:
  AcnaIdmAudioProcessor& processor_;
  int index_ = 0;
  std::function<void()> onChanged_;
  FlatButton patternButton_{"A", Col::acid};
  FlatButton repeatMinus_{"-", Col::dim};
  FlatButton repeatPlus_{"+", Col::dim};
  int repeats_ = 1;
};

class SongEditorComponent : public juce::Component, private juce::Timer {
 public:
  explicit SongEditorComponent(AcnaIdmAudioProcessor& processor);
  ~SongEditorComponent() override = default;

  void paint(juce::Graphics&) override;
  void resized() override;

 private:
  void timerCallback() override;
  void refresh();
  void exportWav();
  void exportMidi();
  void importMidi();

  AcnaIdmAudioProcessor& processor_;
  FlatButton modeButton_{"SONG MODE", Col::acid};
  FlatButton loopButton_{"LOOP", Col::cyan};
  FlatButton addButton_{"+ SECTION", Col::cyan};
  FlatButton removeButton_{"- SECTION", Col::red};
  FlatButton clearButton_{"CLEAR", Col::dim};
  FlatButton exportWavButton_{"EXPORT WAV", Col::acid};
  FlatButton exportMidiButton_{"EXPORT MIDI", Col::violet};
  FlatButton importMidiButton_{"IMPORT MIDI", Col::cyan};
  std::array<std::unique_ptr<SongSectionCard>, kMaxSongSections> cards_;
  juce::String status_;
  juce::String exportStatus_;
  std::unique_ptr<juce::FileChooser> chooser_;
};

class SongEditorWindow : public juce::DocumentWindow {
 public:
  SongEditorWindow(AcnaIdmAudioProcessor& processor,
                   std::function<void()> onClosed);
  ~SongEditorWindow() override = default;

  void closeButtonPressed() override;

 private:
  std::function<void()> onClosed_;
};

}  // namespace acna::idm::ui
