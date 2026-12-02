#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Core/Sample.h"
#include "UI/Widgets.h"

class AcnaIdmAudioProcessor;

namespace acna::idm::ui {

class SampleWaveform : public juce::Component {
 public:
  SampleWaveform();

  void paint(juce::Graphics&) override;
  void mouseDown(const juce::MouseEvent&) override;

  std::function<std::shared_ptr<const SampleData>()> getSample;
  std::function<void(int)> onSliceSelected;

  void setSelectedSlice(int index) {
    selectedSlice_ = index;
    repaint();
  }

 private:
  int sliceAt(float x) const;

  int selectedSlice_ = -1;
};

class SampleEditorComponent : public juce::Component, private juce::Timer {
 public:
  explicit SampleEditorComponent(AcnaIdmAudioProcessor& processor);
  ~SampleEditorComponent() override = default;

  void paint(juce::Graphics&) override;
  void resized() override;

 private:
  void timerCallback() override;
  void refresh();
  void loadFile();

  AcnaIdmAudioProcessor& processor_;
  SampleWaveform waveform_;
  FlatButton loadButton_{"LOAD SAMPLE", Col::acid};
  FlatButton autoButton_{"AUTO SLICE", Col::cyan};
  FlatButton evenButton_{"EVEN", Col::violet};
  FlatButton clearButton_{"CLEAR", Col::red};
  MiniSlider sliceCount_{"SLICE COUNT", 1.0f, 32.0f, Col::cyan, true};
  MiniSlider rootNote_{"ROOT NOTE", 12.0f, 96.0f, Col::amber, true};
  juce::String status_;
  std::unique_ptr<juce::FileChooser> chooser_;
  std::shared_ptr<const SampleData> lastSample_;
};

class SampleEditorWindow : public juce::DocumentWindow {
 public:
  SampleEditorWindow(AcnaIdmAudioProcessor& processor,
                     std::function<void()> onClosed);
  ~SampleEditorWindow() override = default;

  void closeButtonPressed() override;

 private:
  std::function<void()> onClosed_;
};

}  // namespace acna::idm::ui
