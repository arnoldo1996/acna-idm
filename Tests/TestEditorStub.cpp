#include "Plugin/PluginProcessor.h"

// The processor test never opens a window, so the editor is not compiled into
// that target. This satisfies the virtual createEditor() symbol.
juce::AudioProcessorEditor* AcnaIdmAudioProcessor::createEditor() {
  return nullptr;
}
