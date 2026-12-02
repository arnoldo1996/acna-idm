#include "UI/SampleEditor.h"

#include <algorithm>
#include <cmath>

#include "Core/Sample.h"
#include "Plugin/PluginProcessor.h"
#include "UI/Theme.h"

namespace acna::idm::ui {

SampleWaveform::SampleWaveform() {
  setOpaque(false);
  setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

int SampleWaveform::sliceAt(float x) const {
  if (!getSample) {
    return -1;
  }
  auto sample = getSample();
  if (sample == nullptr || sample->slices.empty()) {
    return -1;
  }
  const int frames = sample->frames();
  if (frames <= 0) {
    return -1;
  }
  const float width = std::max(1.0f, static_cast<float>(getWidth()));
  const int frame = std::max(
      0, std::min(frames - 1,
                  static_cast<int>((x / width) * static_cast<float>(frames))));
  for (size_t i = 0; i < sample->slices.size(); ++i) {
    if (frame >= sample->slices[i].start && frame < sample->slices[i].end) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

void SampleWaveform::paint(juce::Graphics& g) {
  auto bounds = getLocalBounds().toFloat();
  fillChamfer(g, bounds, Col::panel, 6.0f);
  strokeChamfer(g, bounds, Col::line, 6.0f, 1.0f);

  auto sample = getSample ? getSample() : nullptr;
  if (sample == nullptr || sample->mono.empty()) {
    drawLabel(g, bounds.toNearestInt(), "NO SAMPLE LOADED", Col::dim, 10.0f,
              false, juce::Justification::centred);
    return;
  }

  auto wave = bounds.reduced(8.0f, 10.0f);
  g.setColour(Col::line.withAlpha(0.5f));
  g.drawHorizontalLine(static_cast<int>(wave.getCentreY()),
                       wave.getX(), wave.getRight());

  const int frames = sample->frames();
  const int width = std::max(1, static_cast<int>(wave.getWidth()));
  const float mid = wave.getCentreY();
  const float half = wave.getHeight() * 0.47f;

  if (selectedSlice_ >= 0 &&
      selectedSlice_ < static_cast<int>(sample->slices.size())) {
    const auto& slice = sample->slices[static_cast<size_t>(selectedSlice_)];
    const float x1 = wave.getX() + wave.getWidth() *
                                       (static_cast<float>(slice.start) / frames);
    const float x2 = wave.getX() + wave.getWidth() *
                                       (static_cast<float>(slice.end) / frames);
    g.setColour(Col::cyan.withAlpha(0.10f));
    g.fillRect(juce::Rectangle<float>(x1, wave.getY(), x2 - x1, wave.getHeight()));
  }

  g.setColour(Col::cyan.withAlpha(0.8f));
  for (int x = 0; x < width; ++x) {
    const int start = static_cast<int>((static_cast<int64_t>(x) * frames) / width);
    const int end = std::max(
        start + 1,
        static_cast<int>((static_cast<int64_t>(x + 1) * frames) / width));
    const int step = std::max(1, (end - start) / 16);
    float lo = 0.0f;
    float hi = 0.0f;
    for (int i = start; i < end; i += step) {
      const float v = sample->mono[static_cast<size_t>(i)];
      lo = std::min(lo, v);
      hi = std::max(hi, v);
    }
    const float y1 = mid - hi * half;
    const float y2 = mid - lo * half;
    g.drawVerticalLine(static_cast<int>(wave.getX() + x),
                       std::min(y1, y2), std::max(y1, y2));
  }

  for (size_t i = 0; i < sample->slices.size(); ++i) {
    const auto& slice = sample->slices[i];
    const float x = wave.getX() + wave.getWidth() *
                                     (static_cast<float>(slice.start) / frames);
    g.setColour(Col::acid.withAlpha(i == selectedSlice_ ? 0.95f : 0.35f));
    g.drawVerticalLine(static_cast<int>(x), wave.getY(), wave.getBottom());
    if (i % 4 == 0) {
      g.setColour(Col::dim);
      g.setFont(mono(7.0f));
      g.drawText(juce::String(static_cast<int>(i) + 1),
                 static_cast<int>(x) + 2, static_cast<int>(wave.getY()), 18, 9,
                 juce::Justification::centredLeft, false);
    }
  }
}

void SampleWaveform::mouseDown(const juce::MouseEvent& event) {
  const int slice = sliceAt(static_cast<float>(event.x));
  if (slice >= 0) {
    selectedSlice_ = slice;
    if (onSliceSelected) {
      onSliceSelected(slice);
    }
    repaint();
  }
}

SampleEditorComponent::SampleEditorComponent(AcnaIdmAudioProcessor& processor)
    : processor_(processor) {
  addAndMakeVisible(waveform_);
  waveform_.getSample = [this] { return processor_.samples().current(); };
  waveform_.onSliceSelected = [this](int) { repaint(); };

  loadButton_.onClick = [this] { loadFile(); };
  autoButton_.onClick = [this] {
    processor_.pushUndoState("Auto slice");
    processor_.autoSliceSample();
    refresh();
  };
  evenButton_.onClick = [this] {
    processor_.pushUndoState("Even slices");
    processor_.setEvenSlices(
        std::max(1, static_cast<int>(std::lround(sliceCount_.getValue
                                                     ? sliceCount_.getValue()
                                                     : 8.0f))));
    refresh();
  };
  clearButton_.onClick = [this] {
    processor_.pushUndoState("Clear sample");
    processor_.clearSample();
    refresh();
  };
  addAndMakeVisible(loadButton_);
  addAndMakeVisible(autoButton_);
  addAndMakeVisible(evenButton_);
  addAndMakeVisible(clearButton_);

  sliceCount_.getValue = [this] {
    auto sample = processor_.samples().current();
    return sample ? static_cast<float>(sample->slices.size()) : 0.0f;
  };
  sliceCount_.setValue = [this](float v) {
    processor_.setEvenSlices(std::max(1, static_cast<int>(std::lround(v))));
    refresh();
  };
  sliceCount_.onGestureStart = [this] {
    processor_.pushUndoState("Slice count");
  };
  sliceCount_.format = [](float v) {
    return juce::String(static_cast<int>(std::lround(v)));
  };
  rootNote_.getValue = [this] {
    auto sample = processor_.samples().current();
    return sample ? static_cast<float>(sample->rootNote) : 60.0f;
  };
  rootNote_.setValue = [this](float v) {
    processor_.setSampleRootNote(static_cast<int>(std::lround(v)));
    refresh();
  };
  rootNote_.onGestureStart = [this] {
    processor_.pushUndoState("Sample root note");
  };
  rootNote_.format = [](float v) {
    return noteName(static_cast<int>(std::lround(v)));
  };
  addAndMakeVisible(sliceCount_);
  addAndMakeVisible(rootNote_);

  refresh();
  startTimerHz(10);
}

void SampleEditorComponent::refresh() {
  auto sample = processor_.samples().current();
  if (sample == nullptr) {
    status_ = "NO SAMPLE  //  load a WAV, AIFF, FLAC or OGG file";
  } else {
    const double seconds =
        sample->sampleRate > 0.0 ? sample->frames() / sample->sampleRate : 0.0;
    status_ = juce::String(sample->name) + "  //  " +
              juce::String(sample->sampleRate / 1000.0, 1) + " kHz  //  " +
              juce::String(seconds, 2) + " s  //  " +
              juce::String(sample->slices.size()) + " slices";
  }
  sliceCount_.refresh();
  rootNote_.refresh();
  if (sample != lastSample_) {
    lastSample_ = sample;
    waveform_.repaint();
  }
  repaint();
}

void SampleEditorComponent::loadFile() {
  chooser_ = std::make_unique<juce::FileChooser>(
      "Load a sample into ACNA IDM", juce::File::getSpecialLocation(
                                        juce::File::userMusicDirectory),
      "*.wav;*.aif;*.aiff;*.flac;*.ogg");
  chooser_->launchAsync(
      juce::FileBrowserComponent::openMode |
          juce::FileBrowserComponent::canSelectFiles,
      [this](const juce::FileChooser& chooser) {
        const auto file = chooser.getResult();
        if (!file.existsAsFile()) {
          return;
        }
        juce::String error;
        processor_.pushUndoState("Load sample");
        if (processor_.loadSampleFile(file, error)) {
          status_ = "LOADED  //  " + file.getFileName();
        } else {
          status_ = "ERROR  //  " + error;
        }
        refresh();
      });
}

void SampleEditorComponent::timerCallback() { refresh(); }

void SampleEditorComponent::paint(juce::Graphics& g) {
  g.fillAll(Col::bg);
  auto bounds = getLocalBounds().toFloat();
  drawPanel(g, bounds, Col::cyan, 8.0f, true);
  drawLabel(g, {20, 10, 300, 18}, "SAMPLE LAB", Col::text, 13.0f, true);
  drawLabel(g, {20, 28, getWidth() - 40, 14}, status_, Col::dim, 8.5f, false);
}

void SampleEditorComponent::resized() {
  auto area = getLocalBounds().reduced(16);
  area.removeFromTop(42);
  const int waveformHeight = std::max(120, area.getHeight() - 112);
  waveform_.setBounds(area.removeFromTop(waveformHeight));
  area.removeFromTop(10);
  auto buttons = area.removeFromTop(28);
  loadButton_.setBounds(buttons.removeFromLeft(118).reduced(1));
  buttons.removeFromLeft(6);
  autoButton_.setBounds(buttons.removeFromLeft(102).reduced(1));
  buttons.removeFromLeft(6);
  evenButton_.setBounds(buttons.removeFromLeft(70).reduced(1));
  buttons.removeFromLeft(6);
  clearButton_.setBounds(buttons.removeFromLeft(70).reduced(1));
  area.removeFromTop(8);
  auto sliders = area.removeFromTop(34);
  sliceCount_.setBounds(sliders.removeFromLeft(150));
  sliders.removeFromLeft(12);
  rootNote_.setBounds(sliders.removeFromLeft(170));
}

SampleEditorWindow::SampleEditorWindow(AcnaIdmAudioProcessor& processor,
                                       std::function<void()> onClosed)
    : DocumentWindow("ACNA IDM // SAMPLE LAB", Col::panel,
                     DocumentWindow::closeButton),
      onClosed_(std::move(onClosed)) {
  setUsingNativeTitleBar(true);
  setContentOwned(new SampleEditorComponent(processor), true);
  setResizable(true, true);
  setResizeLimits(640, 380, 1100, 720);
  centreWithSize(780, 500);
  setAlwaysOnTop(true);
  setVisible(true);
}

void SampleEditorWindow::closeButtonPressed() {
  if (onClosed_) {
    onClosed_();
  }
}

}  // namespace acna::idm::ui
