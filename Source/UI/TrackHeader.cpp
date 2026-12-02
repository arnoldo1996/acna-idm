#include "UI/TrackHeader.h"

#include <algorithm>
#include <cmath>

#include "Core/IdmTypes.h"
#include "Core/Types.h"
#include "Plugin/PluginProcessor.h"
#include "UI/Theme.h"

namespace acna::idm::ui {
namespace {
juce::String trackId(int track, const char* suffix) {
  return "t" + juce::String(track) + "_" + suffix;
}
}  // namespace

TrackHeader::TrackHeader(AcnaIdmAudioProcessor& processor, int track,
                         std::function<void(int)> onSelected)
    : processor_(processor),
      track_(track),
      levelAttachment_(processor.state(), trackId(track, "level"), level_),
      mute_("M", Col::magenta, true),
      solo_("S", Col::amber, true),
      muteAttachment_(processor.state(), trackId(track, "mute"), mute_),
      soloAttachment_(processor.state(), trackId(track, "solo"), solo_),
      meter_([this] { return processor_.trackPeak(track_); },
             trackColour(track), true),
      onSelected_(std::move(onSelected)),
      engineParam_(processor.state().getRawParameterValue(trackId(track, "engine"))),
      modelParam_(processor.state().getRawParameterValue(trackId(track, "model"))) {
  level_.setSliderStyle(juce::Slider::LinearHorizontal);
  level_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  level_.setColour(juce::Slider::trackColourId, trackColour(track));
  level_.setMouseDragSensitivity(90);
  level_.onDragStart = [this] {
    processor_.pushUndoState("Track level");
  };
  addAndMakeVisible(level_);

  mute_.setTooltip("Mute this track");
  solo_.setTooltip("Solo this track");
  addAndMakeVisible(mute_);
  addAndMakeVisible(solo_);
  addAndMakeVisible(meter_);
  setInterceptsMouseClicks(true, true);
}

void TrackHeader::resized() {
  auto area = getLocalBounds().reduced(6, 4);
  meter_.setBounds(area.removeFromRight(5).reduced(0, 4));
  auto buttons = area.removeFromRight(44).removeFromTop(18);
  mute_.setBounds(buttons.removeFromLeft(20).reduced(0, 1));
  buttons.removeFromLeft(2);
  solo_.setBounds(buttons.removeFromLeft(20).reduced(0, 1));
  area.removeFromRight(3);
  level_.setBounds(area.removeFromBottom(9).withTrimmedLeft(22));
}

void TrackHeader::setSelected(bool selected) {
  if (selected_ != selected) {
    selected_ = selected;
    repaint();
  }
}

void TrackHeader::paint(juce::Graphics& g) {
  auto bounds = getLocalBounds().toFloat().reduced(0.5f);
  const auto accent = trackColour(track_);

  g.setColour(selected_ ? Col::panel3 : (hovered_ ? Col::panel2.brighter(0.01f)
                                                  : Col::panel2.withAlpha(0.72f)));
  juce::Path p;
  chamferPath(p, bounds, 6.0f);
  g.fillPath(p);

  if (selected_) {
    g.setColour(accent.withAlpha(0.9f));
    g.fillRect(bounds.getX() + 1.0f, bounds.getY() + 7.0f, 2.5f,
               bounds.getHeight() - 14.0f);
  } else {
    g.setColour(accent.withAlpha(0.25f));
    g.fillRect(bounds.getX() + 1.0f, bounds.getY() + 10.0f, 1.5f,
               bounds.getHeight() - 20.0f);
  }

  strokeChamfer(g, bounds,
                selected_ ? accent.withAlpha(0.55f) : Col::line.withAlpha(0.8f),
                6.0f, 1.0f);

  const int engine = std::max(
      0, std::min(kEngineCount - 1,
                  static_cast<int>(std::lround(
                      engineParam_ ? engineParam_->load() : 0.0f))));
  const int model = std::max(
      0, std::min(acna::kModelCount - 1,
                  static_cast<int>(std::lround(
                      modelParam_ ? modelParam_->load() : 0.0f))));
  const juce::String modelText =
      engine == 0 ? acna::modelInfo(model).name : engineName(engine);

  drawLabel(g, {10, 2, 24, 14}, juce::String(track_ + 1).paddedLeft('0', 2),
            accent.withAlpha(0.85f), 8.5f, true, juce::Justification::centredLeft);
  drawLabel(g, {28, 1, getWidth() - 84, 18}, trackName(track_),
            selected_ ? Col::white : Col::text, 12.0f, true,
            juce::Justification::centredLeft);
  drawLabel(g, {28, 17, getWidth() - 84, 14}, modelText, Col::dim, 8.0f, false,
            juce::Justification::centredLeft);
}

void TrackHeader::mouseDown(const juce::MouseEvent&) {
  if (onSelected_) {
    onSelected_(track_);
  }
}

void TrackHeader::mouseDoubleClick(const juce::MouseEvent&) {
  processor_.previewNote(track_, 0, 0.8f);
}

void TrackHeader::mouseEnter(const juce::MouseEvent&) {
  hovered_ = true;
  repaint();
}

void TrackHeader::mouseExit(const juce::MouseEvent&) {
  hovered_ = false;
  repaint();
}

}  // namespace acna::idm::ui
