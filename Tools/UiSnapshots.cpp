// Renders documentation screenshots without opening a window. Run from the
// repository root after building:
//
//   build\AcnaIdmSnapshots_artefacts\Release\AcnaIdmSnapshots.exe
//
// The Preset Lab image is written to docs\preset-lab.png.

#include <juce_gui_basics/juce_gui_basics.h>

#include "Plugin/PluginProcessor.h"
#include "UI/HelpOverlay.h"
#include "UI/MainComponent.h"
#include "UI/PresetBrowser.h"

namespace {

bool writeSnapshot(juce::Component& component, const juce::String& fileName) {
  juce::Image snapshot(juce::Image::ARGB, component.getWidth(),
                       component.getHeight(), true);
  {
    juce::Graphics graphics(snapshot);
    graphics.fillAll(acna::idm::ui::Col::bg);
    component.paintEntireComponent(graphics, true);
  }

  auto output =
      juce::File::getCurrentWorkingDirectory().getChildFile(fileName);
  output.deleteFile();
  juce::FileOutputStream stream(output);
  if (!stream.openedOk()) {
    std::fprintf(stderr, "Could not write %s\n",
                 output.getFullPathName().toRawUTF8());
    return false;
  }
  juce::PNGImageFormat png;
  if (!png.writeImageToStream(snapshot, stream)) {
    std::fprintf(stderr, "PNG encoding failed for %s\n",
                 output.getFullPathName().toRawUTF8());
    return false;
  }
  std::printf("Wrote %s (%d x %d)\n", output.getFullPathName().toRawUTF8(),
              snapshot.getWidth(), snapshot.getHeight());
  return true;
}

}  // namespace

int main() {
  juce::ScopedJuceInitialiser_GUI juceInitialiser;

  AcnaIdmAudioProcessor processor;

  acna::idm::ui::PresetBrowserComponent browser(processor);
  browser.setSize(900, 580);
  browser.setVisible(true);
  if (!writeSnapshot(browser, "docs/preset-lab.png")) {
    return 1;
  }

  acna::idm::ui::HelpOverlayComponent help;
  help.setSize(880, 620);
  help.setVisible(true);
  if (!writeSnapshot(help, "docs/help-overlay.png")) {
    return 1;
  }

  acna::idm::ui::MainComponent main(processor);
  main.setSize(1440, 900);
  main.setVisible(true);
  if (!writeSnapshot(main, "docs/ui-engines.png")) {
    return 1;
  }
  return 0;
}
