#include "UI/SongEditor.h"

#include <algorithm>
#include <cmath>

#include "Core/Song.h"
#include "Plugin/PluginProcessor.h"
#include "UI/Theme.h"

namespace acna::idm::ui {

SongSectionCard::SongSectionCard(AcnaIdmAudioProcessor& processor, int index,
                                 std::function<void()> onChanged)
    : processor_(processor), index_(index), onChanged_(std::move(onChanged)) {
  patternButton_.setClickingTogglesState(false);
  patternButton_.onClick = [this] {
    processor_.pushUndoState("Song section");
    auto section = processor_.songs().section(index_);
    section.pattern = (section.pattern + 1) % 4;
    processor_.songs().setSection(index_, section);
    refresh();
    if (onChanged_) {
      onChanged_();
    }
  };
  repeatMinus_.onClick = [this] {
    processor_.pushUndoState("Song repeats");
    auto section = processor_.songs().section(index_);
    section.repeats = std::max(1, section.repeats - 1);
    processor_.songs().setSection(index_, section);
    refresh();
    if (onChanged_) {
      onChanged_();
    }
  };
  repeatPlus_.onClick = [this] {
    processor_.pushUndoState("Song repeats");
    auto section = processor_.songs().section(index_);
    section.repeats = std::min(16, section.repeats + 1);
    processor_.songs().setSection(index_, section);
    refresh();
    if (onChanged_) {
      onChanged_();
    }
  };
  addAndMakeVisible(patternButton_);
  addAndMakeVisible(repeatMinus_);
  addAndMakeVisible(repeatPlus_);
  refresh();
}

void SongSectionCard::refresh() {
  const int count = processor_.songs().count();
  setVisible(index_ < count);
  if (index_ >= count) {
    return;
  }
  const auto section = processor_.songs().section(index_);
  repeats_ = std::max(1, std::min(16, section.repeats));
  patternButton_.setButtonText(
      juce::String::charToString(static_cast<juce::juce_wchar>('A' +
                                                              section.pattern)));
  repaint();
}

void SongSectionCard::paint(juce::Graphics& g) {
  auto bounds = getLocalBounds().toFloat().reduced(1.0f);
  drawPanel(g, bounds, Col::line, 6.0f, true);
  drawLabel(g, {8, 6, 28, 18},
            juce::String(index_ + 1).paddedLeft('0', 2), Col::dim, 9.0f, true);
  drawLabel(g, {70, 6, getWidth() - 140, 28},
            "x" + juce::String(repeats_), Col::text, 11.0f, true,
            juce::Justification::centred);
}

void SongSectionCard::resized() {
  auto area = getLocalBounds().reduced(6, 4);
  area.removeFromLeft(58);
  patternButton_.setBounds(area.removeFromLeft(26).withSizeKeepingCentre(26, 22));
  area.removeFromLeft(4);
  auto right = area.removeFromRight(44);
  repeatPlus_.setBounds(right.removeFromRight(20).withSizeKeepingCentre(20, 22));
  right.removeFromRight(2);
  repeatMinus_.setBounds(right.removeFromRight(20).withSizeKeepingCentre(20, 22));
}

SongEditorComponent::SongEditorComponent(AcnaIdmAudioProcessor& processor)
    : processor_(processor) {
  modeButton_.setClickingTogglesState(false);
  modeButton_.onClick = [this] {
    processor_.pushUndoState("Song mode");
    auto& songs = processor_.songs();
    songs.setEnabled(!songs.enabled());
    refresh();
  };
  loopButton_.setClickingTogglesState(false);
  loopButton_.onClick = [this] {
    processor_.pushUndoState("Song loop");
    auto& songs = processor_.songs();
    songs.setLoop(!songs.loop());
    refresh();
  };
  addButton_.onClick = [this] {
    processor_.pushUndoState("Add song section");
    auto& songs = processor_.songs();
    const int count = songs.count();
    if (count < kMaxSongSections) {
      songs.setCount(count + 1);
      songs.setSection(count, {0, 1});
      refresh();
    }
  };
  removeButton_.onClick = [this] {
    processor_.pushUndoState("Remove song section");
    auto& songs = processor_.songs();
    const int count = songs.count();
    if (count > 1) {
      songs.setCount(count - 1);
      refresh();
    }
  };
  clearButton_.onClick = [this] {
    processor_.pushUndoState("Clear song");
    processor_.songs().clear();
    refresh();
  };
  exportWavButton_.onClick = [this] { exportWav(); };
  exportMidiButton_.onClick = [this] { exportMidi(); };
  importMidiButton_.onClick = [this] { importMidi(); };
  addAndMakeVisible(modeButton_);
  addAndMakeVisible(loopButton_);
  addAndMakeVisible(addButton_);
  addAndMakeVisible(removeButton_);
  addAndMakeVisible(clearButton_);
  addAndMakeVisible(exportWavButton_);
  addAndMakeVisible(exportMidiButton_);
  addAndMakeVisible(importMidiButton_);

  for (int i = 0; i < kMaxSongSections; ++i) {
    cards_[static_cast<size_t>(i)] =
        std::make_unique<SongSectionCard>(processor_, i, [this] { refresh(); });
    addAndMakeVisible(*cards_[static_cast<size_t>(i)]);
  }
  refresh();
  startTimerHz(10);
}

void SongEditorComponent::refresh() {
  auto& songs = processor_.songs();
  modeButton_.setToggleState(songs.enabled(), juce::dontSendNotification);
  loopButton_.setToggleState(songs.loop(), juce::dontSendNotification);
  modeButton_.setAccent(songs.enabled() ? Col::magenta : Col::acid);
  for (auto& card : cards_) {
    card->refresh();
  }
  const int count = songs.count();
  const int steps = processor_.songLengthSteps();
  const double seconds = processor_.songLengthSeconds();
  status_ = juce::String(count) + " SECTIONS  //  " +
            juce::String(steps / 16) + " BARS  //  " +
            juce::String(seconds, 1) + " s  //  " +
            (songs.enabled() ? "SONG PLAYBACK" : "PATTERN PLAYBACK");
  repaint();
}

void SongEditorComponent::timerCallback() { refresh(); }

void SongEditorComponent::exportWav() {
  chooser_ = std::make_unique<juce::FileChooser>(
      "Export song as WAV", juce::File::getSpecialLocation(
                              juce::File::userMusicDirectory),
      "*.wav");
  chooser_->launchAsync(
      juce::FileBrowserComponent::saveMode |
          juce::FileBrowserComponent::canSelectFiles,
      [this](const juce::FileChooser& chooser) {
        auto file = chooser.getResult();
        if (file == juce::File()) {
          return;
        }
        if (!file.hasFileExtension("wav")) {
          file = file.withFileExtension("wav");
        }
        juce::String error;
        if (processor_.exportSongWav(file, error)) {
          exportStatus_ = "WAV EXPORTED  //  " + file.getFileName();
        } else {
          exportStatus_ = "WAV EXPORT FAILED  //  " + error;
        }
        repaint();
      });
}

void SongEditorComponent::importMidi() {
  chooser_ = std::make_unique<juce::FileChooser>(
      "Import a MIDI file into patterns A-D",
      juce::File::getSpecialLocation(juce::File::userMusicDirectory),
      "*.mid;*.midi");
  chooser_->launchAsync(
      juce::FileBrowserComponent::openMode |
          juce::FileBrowserComponent::canSelectFiles,
      [this](const juce::FileChooser& chooser) {
        const auto file = chooser.getResult();
        if (!file.existsAsFile()) {
          return;
        }
        processor_.pushUndoState("Import MIDI");
        juce::String error;
        if (processor_.importMidiFile(file, error)) {
          exportStatus_ = "MIDI IMPORTED  //  " + file.getFileName();
        } else {
          exportStatus_ = "MIDI IMPORT FAILED  //  " + error;
        }
        refresh();
      });
}

void SongEditorComponent::exportMidi() {
  chooser_ = std::make_unique<juce::FileChooser>(
      "Export song as MIDI", juce::File::getSpecialLocation(
                               juce::File::userMusicDirectory),
      "*.mid");
  chooser_->launchAsync(
      juce::FileBrowserComponent::saveMode |
          juce::FileBrowserComponent::canSelectFiles,
      [this](const juce::FileChooser& chooser) {
        auto file = chooser.getResult();
        if (file == juce::File()) {
          return;
        }
        if (!file.hasFileExtension("mid")) {
          file = file.withFileExtension("mid");
        }
        juce::String error;
        if (processor_.exportSongMidi(file, error)) {
          exportStatus_ = "MIDI EXPORTED  //  " + file.getFileName();
        } else {
          exportStatus_ = "MIDI EXPORT FAILED  //  " + error;
        }
        repaint();
      });
}

void SongEditorComponent::paint(juce::Graphics& g) {
  g.fillAll(Col::bg);
  auto bounds = getLocalBounds().toFloat();
  drawPanel(g, bounds, Col::violet, 8.0f, true);
  drawLabel(g, {20, 10, 320, 20}, "SONG LAB", Col::text, 14.0f, true);
  drawLabel(g, {20, 30, getWidth() - 40, 14}, status_, Col::dim, 9.0f, false);
  drawLabel(g, {20, getHeight() - 64, getWidth() - 40, 16}, exportStatus_,
            Col::acid, 8.5f, false);
}

void SongEditorComponent::resized() {
  auto area = getLocalBounds().reduced(16);
  area.removeFromTop(44);
  auto controls = area.removeFromTop(26);
  modeButton_.setBounds(controls.removeFromLeft(108).reduced(1));
  controls.removeFromLeft(6);
  loopButton_.setBounds(controls.removeFromLeft(64).reduced(1));
  controls.removeFromLeft(10);
  addButton_.setBounds(controls.removeFromLeft(96).reduced(1));
  controls.removeFromLeft(5);
  removeButton_.setBounds(controls.removeFromLeft(96).reduced(1));
  controls.removeFromLeft(5);
  clearButton_.setBounds(controls.removeFromLeft(72).reduced(1));
  area.removeFromTop(10);

  const int columns = 4;
  const int rows = 4;
  const int cardW = area.getWidth() / columns;
  const int cardH = 62;
  for (int i = 0; i < kMaxSongSections; ++i) {
    const int col = i % columns;
    const int row = i / columns;
    cards_[static_cast<size_t>(i)]->setBounds(
        area.getX() + col * cardW, area.getY() + row * (cardH + 6),
        cardW - 6, cardH);
  }

  auto bottom = getLocalBounds().reduced(16).removeFromBottom(34);
  exportWavButton_.setBounds(bottom.removeFromLeft(112).reduced(1));
  bottom.removeFromLeft(6);
  exportMidiButton_.setBounds(bottom.removeFromLeft(112).reduced(1));
  bottom.removeFromLeft(6);
  importMidiButton_.setBounds(bottom.removeFromLeft(116).reduced(1));
}

SongEditorWindow::SongEditorWindow(AcnaIdmAudioProcessor& processor,
                                   std::function<void()> onClosed)
    : DocumentWindow("ACNA IDM // SONG LAB", Col::panel,
                     DocumentWindow::closeButton),
      onClosed_(std::move(onClosed)) {
  setUsingNativeTitleBar(true);
  setContentOwned(new SongEditorComponent(processor), true);
  setResizable(true, true);
  setResizeLimits(760, 430, 1300, 800);
  centreWithSize(960, 560);
  setAlwaysOnTop(true);
  setVisible(true);
}

void SongEditorWindow::closeButtonPressed() {
  if (onClosed_) {
    onClosed_();
  }
}

}  // namespace acna::idm::ui
