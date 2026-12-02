#include "Plugin/PluginEditor.h"

#include "Plugin/PluginProcessor.h"
#include "UI/Theme.h"

AcnaIdmAudioProcessorEditor::AcnaIdmAudioProcessorEditor(
    AcnaIdmAudioProcessor& processor)
    : AudioProcessorEditor(&processor), main_(processor) {
  addAndMakeVisible(main_);
  setResizable(true, true);
  setResizeLimits(1280, 780, 2200, 1400);
  setSize(1440, 900);
  setOpaque(true);
}

void AcnaIdmAudioProcessorEditor::paint(juce::Graphics& g) {
  g.fillAll(acna::idm::ui::Col::bg);
}

void AcnaIdmAudioProcessorEditor::resized() {
  main_.setBounds(getLocalBounds());
}

void AcnaIdmAudioProcessorEditor::visibilityChanged() {
  if (isVisible()) {
    main_.grabKeyboardFocus();
  }
}

juce::AudioProcessorEditor* AcnaIdmAudioProcessor::createEditor() {
  return new AcnaIdmAudioProcessorEditor(*this);
}
