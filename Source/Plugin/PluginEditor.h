#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "UI/MainComponent.h"

class AcnaIdmAudioProcessorEditor : public juce::AudioProcessorEditor {
 public:
  explicit AcnaIdmAudioProcessorEditor(AcnaIdmAudioProcessor& processor);
  ~AcnaIdmAudioProcessorEditor() override = default;

  void paint(juce::Graphics&) override;
  void resized() override;
  void visibilityChanged() override;

 private:
  acna::idm::ui::MainComponent main_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AcnaIdmAudioProcessorEditor)
};
