#pragma once

#include <array>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Core/IdmTypes.h"

class AcnaIdmAudioProcessor;

namespace acna::idm::ui {

class Inspector : public juce::Component, private juce::Timer {
 public:
  explicit Inspector(AcnaIdmAudioProcessor& processor);
  ~Inspector() override;

  std::function<void()> onOpenSample;

  void paint(juce::Graphics&) override;
  void resized() override;

 private:
  struct TrackPage;
  struct StepPanel;

  void timerCallback() override;
  void showTrack(int track);

  AcnaIdmAudioProcessor& processor_;
  std::array<std::unique_ptr<TrackPage>, kTracks> pages_;
  std::unique_ptr<StepPanel> stepPanel_;
  int lastTrack_ = -1;
  int lastStep_ = -1;
};

}  // namespace acna::idm::ui

