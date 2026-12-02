#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "UI/Inspector.h"
#include "UI/StepGrid.h"
#include "UI/Theme.h"
#include "UI/TrackHeader.h"
#include "UI/Widgets.h"

class AcnaIdmAudioProcessor;

namespace acna::idm::ui {

class SampleEditorWindow;
class SongEditorWindow;
class PresetBrowserWindow;
class HelpOverlayWindow;

class MainComponent : public juce::Component, private juce::Timer {
 public:
  explicit MainComponent(AcnaIdmAudioProcessor& processor);
  ~MainComponent() override;

  void paint(juce::Graphics&) override;
  void resized() override;
  bool keyPressed(const juce::KeyPress&) override;

 private:
  void timerCallback() override;
  void buildHeader();
  void buildDeck();
  void layoutHeader();
  void layoutDeck();
  void showSampleEditor();
  void showSongEditor();
  void showPresetBrowser();
  void showHelp();
  void setEditMode(StepGrid::EditMode mode);
  void setPattern(int pattern);
  void setScale(int scale);
  int currentScale() const;
  int currentDirection() const;
  void cycleDirection();
  void updateButtonStates();
  void undoEdit();
  void redoEdit();
  void copyPatternToClipboard();
  void pastePatternFromClipboard();
  void updateUndoButtons();

  AcnaIdmAudioProcessor& processor_;
  IdmLookAndFeel lookAndFeel_;

  StepGrid grid_;
  Inspector inspector_;
  std::array<std::unique_ptr<TrackHeader>, kTracks> trackHeaders_;

  FlatButton playButton_{"PLAY", Col::acid};
  FlatButton chainButton_{"CHAIN", Col::cyan, true};
  std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
      chainAttachment_;
  FlatButton panicButton_{"PANIC", Col::red};
  FlatButton songButton_{"SONG", Col::violet};
  FlatButton presetButton_{"PRESET", Col::amber};
  FlatButton helpButton_{"HELP", Col::cyan};
  FlatButton directionButton_{"FWD", Col::violet};
  FlatButton lengthMinus_{"-", Col::dim};
  FlatButton lengthPlus_{"+", Col::dim};
  FlatButton undoButton_{"UNDO", Col::dim};
  FlatButton redoButton_{"REDO", Col::dim};

  std::array<std::unique_ptr<FlatButton>, 4> patternButtons_;
  std::array<std::unique_ptr<FlatButton>, 8> modeButtons_;
  std::array<std::unique_ptr<FlatButton>, 5> scaleButtons_;

  std::unique_ptr<ParamKnob> bpmKnob_;
  std::unique_ptr<ParamKnob> swingKnob_;
  std::unique_ptr<ParamKnob> humanKnob_;
  std::unique_ptr<ParamKnob> densityKnob_;
  std::unique_ptr<ParamKnob> mutateKnob_;
  std::array<std::unique_ptr<ParamKnob>, 8> fxKnobs_;

  FlatButton generateButton_{"GENERATE", Col::acid};
  FlatButton mutateButton_{"MUTATE", Col::amber};
  FlatButton clearButton_{"CLEAR", Col::red};
  FlatButton duplicateButton_{"DUP", Col::cyan};
  FlatButton copyPatternButton_{"COPY", Col::violet};
  FlatButton pastePatternButton_{"PASTE", Col::violet};
  std::vector<uint8_t> patternClipboard_;

  LevelMeter masterMeter_;
  std::unique_ptr<SampleEditorWindow> sampleWindow_;
  std::unique_ptr<SongEditorWindow> songWindow_;
  std::unique_ptr<PresetBrowserWindow> presetWindow_;
  std::unique_ptr<HelpOverlayWindow> helpWindow_;
  juce::TooltipWindow tooltip_{this, 650};

  juce::Rectangle<int> headerRect_;
  juce::Rectangle<int> modeRect_;
  juce::Rectangle<int> bottomRect_;
  juce::Rectangle<int> gridRect_;
  juce::Rectangle<int> trackRect_;
  juce::Rectangle<int> inspectorRect_;
  juce::Rectangle<int> lengthValueRect_;
  juce::Rectangle<int> directionLabelRect_;
  juce::Rectangle<int> patternLabelRect_;
  juce::Rectangle<int> hintRect_;
  juce::Rectangle<int> statusRect_;
  juce::Rectangle<int> outputTextRect_;

  StepGrid::EditMode editMode_ = StepGrid::EditMode::Trigger;
  int lastPattern_ = -1;
  int lastDirection_ = -1;
  int lastScale_ = -1;
  int lastLength_ = -1;
  bool lastPlaying_ = false;
  int lastSelectedTrack_ = -1;
  int statusTicks_ = 0;
  int undoPollTicks_ = 0;
  uint32_t lastEditRevision_ = 0;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

}  // namespace acna::idm::ui




