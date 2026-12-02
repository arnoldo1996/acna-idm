#pragma once

#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "UI/Widgets.h"

class AcnaIdmAudioProcessor;

namespace acna::idm::ui {

class TrackHeader : public juce::Component {
 public:
  TrackHeader(AcnaIdmAudioProcessor& processor, int track,
              std::function<void(int)> onSelected);

  void paint(juce::Graphics&) override;
  void resized() override;
  void mouseDown(const juce::MouseEvent&) override;
  void mouseDoubleClick(const juce::MouseEvent&) override;
  void mouseEnter(const juce::MouseEvent&) override;
  void mouseExit(const juce::MouseEvent&) override;

  int track() const { return track_; }
  void setSelected(bool selected);

 private:
  AcnaIdmAudioProcessor& processor_;
  int track_ = 0;
  bool selected_ = false;
  bool hovered_ = false;

  juce::Slider level_;
  juce::AudioProcessorValueTreeState::SliderAttachment levelAttachment_;
  FlatButton mute_;
  FlatButton solo_;
  juce::AudioProcessorValueTreeState::ButtonAttachment muteAttachment_;
  juce::AudioProcessorValueTreeState::ButtonAttachment soloAttachment_;
  LevelMeter meter_;
  std::function<void(int)> onSelected_;
  std::atomic<float>* engineParam_ = nullptr;
  std::atomic<float>* modelParam_ = nullptr;
};

}  // namespace acna::idm::ui
