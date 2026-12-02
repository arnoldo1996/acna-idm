#include "UI/HelpOverlay.h"

#include <iterator>
#include <utility>
#include <vector>

#include "UI/Theme.h"

namespace acna::idm::ui {
namespace {

using Rows = std::vector<std::pair<juce::String, juce::String>>;

const Rows kTransport = {
    {"SPACE", "Play / stop"},
    {"F1 - F4", "Select pattern A - D"},
    {"CHAIN", "Cycle patterns A - D"},
};

const Rows kEditing = {
    {"DRAG", "Paint steps in the selected lane"},
    {"ALT + DRAG", "Erase steps"},
    {"DOUBLE-CLICK", "Reset a step"},
    {"1 - 4", "Trigger, Velocity, Probability, Ratchet"},
    {"5 - 8", "Note, Gate, Lock, Slice"},
    {"DEL", "Clear the selected step"},
};

const Rows kGenerator = {
    {"G", "Generate a pattern from the current scale"},
    {"M", "Mutate the current pattern"},
    {"C", "Clear the current pattern"},
    {"D", "Duplicate into the next pattern"},
    {"CTRL+C / CTRL+V", "Copy / paste the current pattern"},
};

const Rows kHistory = {
    {"CTRL+Z", "Undo"},
    {"CTRL+SHIFT+Z", "Redo (CTRL+Y also works)"},
    {"64 STEPS", "History depth per session"},
};

const Rows kLabs = {
    {"SAMPLE", "Load, slice and set the root note"},
    {"SONG", "Arrangement, WAV/MIDI export and import"},
    {"PRESET", "Save, load, delete, factory bank"},
    {"MODEL", "Plaits model (PLAITS engine only)"},
};

const Rows kSession = {
    {"HOST", "Full state saved with the session"},
    {".IDM", "Full-state preset in the user folder"},
    {"WAV", "24-bit 48 kHz with a two-second tail"},
};

const char* kNotes[] = {
    "MIDI import maps channel 10 drums to tracks 1-4 by note, and melodic",
    "channels to the bass, stab and texture tracks by average pitch. Notes",
    "land on the 16th grid across patterns A-D.",
    "",
    "Samples are referenced by path, not copied. Keep source audio with the",
    "project when moving between machines.",
};

}  // namespace

HelpOverlayComponent::HelpOverlayComponent() {
  closeButton_.onClick = [this] {
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>()) {
      window->closeButtonPressed();
    }
  };
  addAndMakeVisible(closeButton_);
}

void HelpOverlayComponent::paint(juce::Graphics& g) {
  g.fillAll(Col::bg);
  auto bounds = getLocalBounds().toFloat();
  drawPanel(g, bounds, Col::cyan, 8.0f, true);

  drawLabel(g, {24, 14, getWidth() - 48, 22}, "SHORTCUTS & WORKFLOW",
            Col::text, 14.0f, true);
  drawLabel(g, {24, 36, getWidth() - 48, 14},
            "ACNA IDM  //  EIGHT-TRACK IDM MACHINE", Col::dim, 8.5f, false);

  auto content = getLocalBounds().reduced(24, 0);
  content.removeFromTop(66);
  content.removeFromBottom(42);
  const int gap = 26;
  const int columnWidth = (content.getWidth() - gap) / 2;
  auto left = content.removeFromLeft(columnWidth);
  content.removeFromLeft(gap);
  auto right = content;

  int y = left.getY();
  drawSection(g, {left.getX(), y, columnWidth, 120}, "TRANSPORT", kTransport);
  y += 16 + static_cast<int>(kTransport.size()) * 20 + 18;
  drawSection(g, {left.getX(), y, columnWidth, 120}, "STEP EDITING",
              kEditing);
  y += 16 + static_cast<int>(kEditing.size()) * 20 + 18;
  drawSection(g, {left.getX(), y, columnWidth, 120}, "GENERATOR", kGenerator);

  int ry = right.getY();
  drawSection(g, {right.getX(), ry, columnWidth, 100}, "HISTORY", kHistory);
  ry += 16 + static_cast<int>(kHistory.size()) * 20 + 18;
  drawSection(g, {right.getX(), ry, columnWidth, 120}, "SOUND & SONG",
              kLabs);
  ry += 16 + static_cast<int>(kLabs.size()) * 20 + 18;
  drawSection(g, {right.getX(), ry, columnWidth, 80}, "SESSION", kSession);

  auto notes = getLocalBounds().reduced(24, 0).removeFromBottom(74);
  for (size_t i = 0; i < std::size(kNotes); ++i) {
    drawNote(g, notes.withY(notes.getY() + static_cast<int>(i) * 12),
             kNotes[i]);
  }
}

void HelpOverlayComponent::resized() {
  closeButton_.setBounds(getWidth() - 24 - 92, getHeight() - 38, 92, 24);
}

void HelpOverlayComponent::drawSection(
    juce::Graphics& g, juce::Rectangle<int> area, const juce::String& heading,
    const std::vector<std::pair<juce::String, juce::String>>& rows) {
  drawLabel(g, {area.getX(), area.getY(), area.getWidth(), 14}, heading,
            Col::acid, 9.0f, true);
  int y = area.getY() + 18;
  for (const auto& row : rows) {
    drawLabel(g, {area.getX(), y, 140, 16}, row.first, Col::cyan, 10.0f,
              true);
    drawLabel(g, {area.getX() + 142, y, area.getWidth() - 142, 16}, row.second,
              Col::text, 10.0f, false, juce::Justification::centredLeft);
    y += 20;
  }
}

void HelpOverlayComponent::drawNote(juce::Graphics& g,
                                    juce::Rectangle<int> area,
                                    const juce::String& text) {
  drawLabel(g, area, text, Col::dim, 9.0f, false,
            juce::Justification::centredLeft);
}

HelpOverlayWindow::HelpOverlayWindow(std::function<void()> onClosed)
    : DocumentWindow("ACNA IDM // HELP", Col::panel,
                     DocumentWindow::closeButton),
      onClosed_(std::move(onClosed)) {
  setUsingNativeTitleBar(true);
  setContentOwned(new HelpOverlayComponent(), true);
  setResizable(true, true);
  setResizeLimits(760, 560, 1200, 900);
  centreWithSize(880, 620);
  setAlwaysOnTop(true);
  setVisible(true);
}

void HelpOverlayWindow::closeButtonPressed() {
  if (onClosed_) {
    onClosed_();
  }
}

}  // namespace acna::idm::ui
