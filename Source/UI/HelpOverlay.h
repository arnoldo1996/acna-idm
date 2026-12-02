#pragma once

#include <functional>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "UI/Widgets.h"

namespace acna::idm::ui {

class HelpOverlayComponent : public juce::Component {
 public:
  HelpOverlayComponent();

  void paint(juce::Graphics&) override;
  void resized() override;

 private:
  void drawSection(juce::Graphics&, juce::Rectangle<int> area,
                   const juce::String& heading,
                   const std::vector<std::pair<juce::String, juce::String>>& rows);
  void drawNote(juce::Graphics&, juce::Rectangle<int> area,
                const juce::String& text);

  FlatButton closeButton_{"CLOSE", Col::dim};
};

class HelpOverlayWindow : public juce::DocumentWindow {
 public:
  explicit HelpOverlayWindow(std::function<void()> onClosed);
  ~HelpOverlayWindow() override = default;

  void closeButtonPressed() override;

 private:
  std::function<void()> onClosed_;
};

}  // namespace acna::idm::ui
