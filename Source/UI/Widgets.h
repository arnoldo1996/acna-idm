#pragma once

#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "UI/Theme.h"

namespace acna::idm::ui {

class ParamKnob : public juce::Component {
 public:
  ParamKnob(juce::AudioProcessorValueTreeState& state,
            const juce::String& parameterId, const juce::String& caption,
            juce::Colour accent, bool compact = false);

  void paint(juce::Graphics&) override;
  void resized() override;

  juce::Slider& getSlider() { return slider_; }
  void setAccent(juce::Colour colour);

 private:
  juce::String caption_;
  juce::Colour accent_;
  bool compact_ = false;
  juce::Slider slider_;
  juce::AudioProcessorValueTreeState::SliderAttachment attachment_;
};

class FlatButton : public juce::Button {
 public:
  FlatButton(const juce::String& text, juce::Colour accent,
             bool toggles = false);

  void paintButton(juce::Graphics&, bool shouldDrawButtonAsHighlighted,
                   bool shouldDrawButtonAsDown) override;

  void setAccent(juce::Colour colour) {
    accent_ = colour;
    repaint();
  }
  juce::Colour accent() const { return accent_; }

 private:
  juce::Colour accent_;
};

class LevelMeter : public juce::Component, private juce::Timer {
 public:
  LevelMeter(std::function<float()> source, juce::Colour accent,
             bool vertical = true);

  void paint(juce::Graphics&) override;
  void setVertical(bool vertical) {
    vertical_ = vertical;
    repaint();
  }

 private:
  void timerCallback() override;

  std::function<float()> source_;
  juce::Colour accent_;
  bool vertical_ = true;
  float level_ = 0.0f;
};

// A compact, custom-drawn horizontal value strip used for step properties
// (which live outside the AudioProcessorValueTreeState).
class MiniSlider : public juce::Component {
 public:
  MiniSlider(const juce::String& caption, float minValue, float maxValue,
             juce::Colour accent, bool integer = false);

  void paint(juce::Graphics&) override;
  void mouseDown(const juce::MouseEvent&) override;
  void mouseDrag(const juce::MouseEvent&) override;
  void mouseDoubleClick(const juce::MouseEvent&) override;

  void refresh();

  std::function<float()> getValue;
  std::function<void(float)> setValue;
  std::function<void()> onReset;
  std::function<void()> onGestureStart;
  std::function<juce::String(float)> format;
  float defaultValue = 0.0f;

 private:
  float valueForX(float x) const;
  void apply(float value);

  juce::String caption_;
  float min_ = 0.0f;
  float max_ = 1.0f;
  bool integer_ = false;
  juce::Colour accent_;
  float displayed_ = 0.0f;
};

}  // namespace acna::idm::ui
