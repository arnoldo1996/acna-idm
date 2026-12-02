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
#include "UI/SampleEditor.h"
#include "UI/SongEditor.h"
#include "Core/Song.h"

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

int main(int argc, char** argv) {
  juce::ScopedJuceInitialiser_GUI juceInitialiser;

  AcnaIdmAudioProcessor processor;

  if (argc > 1) {
    juce::String error;
    if (processor.loadSampleFile(juce::File(juce::String(argv[1])), error)) {
      processor.autoSliceSample();
    } else {
      std::fprintf(stderr, "Could not load sample: %s\n", error.toRawUTF8());
    }
  }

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

  acna::idm::ui::SampleEditorComponent sample(processor);
  sample.setSize(1180, 800);
  sample.setVisible(true);
  if (!writeSnapshot(sample, "docs/sample-loaded.png")) {
    return 1;
  }

  auto& song = processor.songs();
  song.clear();
  song.setCount(4);
  for (int i = 0; i < 4; ++i) {
    acna::idm::SongSection section;
    section.pattern = i;
    section.repeats = 1;
    song.setSection(i, section);
  }

  acna::idm::ui::SongEditorComponent songEditor(processor);
  songEditor.setSize(1440, 900);
  songEditor.setVisible(true);
  if (!writeSnapshot(songEditor, "docs/song-lab.png")) {
    return 1;
  }
  return 0;
}
