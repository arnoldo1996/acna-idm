#include "UI/Widgets.h"

#include <cmath>

namespace acna::idm::ui {

ParamKnob::ParamKnob(juce::AudioProcessorValueTreeState& state,
                     const juce::String& parameterId,
                     const juce::String& caption, juce::Colour accent,
                     bool compact)
    : caption_(caption),
      accent_(accent),
      compact_(compact),
      attachment_(state, parameterId, slider_) {
  slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
  slider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  slider_.setColour(juce::Slider::rotarySliderFillColourId, accent_);
  slider_.setColour(juce::Slider::rotarySliderOutlineColourId, Col::line);
  slider_.onValueChange = [this] { repaint(); };
  addAndMakeVisible(slider_);
}

void ParamKnob::setAccent(juce::Colour colour) {
  accent_ = colour;
  slider_.setColour(juce::Slider::rotarySliderFillColourId, accent_);
  repaint();
}

void ParamKnob::resized() {
  const int captionHeight = compact_ ? 10 : 12;
  const int valueHeight = compact_ ? 10 : 12;
  const int available = getHeight() - captionHeight - valueHeight;
  const int diameter = std::max(18, std::min(getWidth(), available));
  slider_.setBounds((getWidth() - diameter) / 2, captionHeight, diameter,
                    available);
}

void ParamKnob::paint(juce::Graphics& g) {
  const int captionHeight = compact_ ? 10 : 12;
  const int valueHeight = compact_ ? 10 : 12;
  drawLabel(g, {0, 0, getWidth(), captionHeight}, caption_.toUpperCase(),
            Col::dim, compact_ ? 8.0f : 9.0f, false,
            juce::Justification::centred);
  g.setColour(accent_.withAlpha(0.92f));
  g.setFont(mono(compact_ ? 9.0f : 10.0f, true));
  const auto text = slider_.getTextFromValue(slider_.getValue());
  g.drawText(text, 0, getHeight() - valueHeight, getWidth(), valueHeight,
             juce::Justification::centred, false);
}

FlatButton::FlatButton(const juce::String& text, juce::Colour accent,
                       bool toggles)
    : juce::Button(text), accent_(accent) {
  setClickingTogglesState(toggles);
  setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void FlatButton::paintButton(juce::Graphics& g, bool hover, bool down) {
  auto bounds = getLocalBounds().toFloat().reduced(1.0f);
  const bool active = getToggleState();
  juce::Colour fill = active ? accent_ : Col::panel2;
  if (!active && down) {
    fill = Col::panel3.brighter(0.12f);
  } else if (!active && hover) {
    fill = Col::panel3;
  } else if (active && (down || hover)) {
    fill = accent_.brighter(0.12f);
  }

  fillChamfer(g, bounds, fill, 5.0f);
  strokeChamfer(g, bounds,
                active ? accent_.brighter(0.25f) : Col::lineBright.withAlpha(0.7f),
                5.0f, 1.0f);

  g.setColour(active ? Col::bg : (isEnabled() ? accent_ : Col::dim));
  g.setFont(mono(10.0f, true));
  g.drawText(getButtonText(), getLocalBounds().reduced(3, 0),
             juce::Justification::centred, false);
}

LevelMeter::LevelMeter(std::function<float()> source, juce::Colour accent,
                       bool vertical)
    : source_(std::move(source)), accent_(accent), vertical_(vertical) {
  setInterceptsMouseClicks(false, false);
  startTimerHz(30);
}

void LevelMeter::timerCallback() {
  const float target =
      source_ ? std::max(0.0f, std::min(1.2f, source_())) : 0.0f;
  const float next = target > level_ ? target : level_ * 0.86f + target * 0.14f;
  if (std::fabs(next - level_) > 0.002f) {
    level_ = next;
    repaint();
  }
}

void LevelMeter::paint(juce::Graphics& g) {
  auto bounds = getLocalBounds().toFloat();
  g.setColour(Col::panel.brighter(0.02f));
  g.fillRoundedRectangle(bounds, 2.0f);

  const int segments = vertical_ ? std::max(4, getHeight() / 6)
                                 : std::max(4, getWidth() / 6);
  const float gap = 2.0f;
  const float segLength =
      (vertical_ ? bounds.getHeight() : bounds.getWidth()) / segments;
  for (int i = 0; i < segments; ++i) {
    const float position =
        vertical_ ? bounds.getBottom() - (i + 1) * segLength
                  : bounds.getX() + i * segLength;
    const float threshold = static_cast<float>(i + 1) / segments;
    const bool lit = level_ >= threshold - 0.001f;
    juce::Colour colour = accent_;
    if (threshold > 0.82f) {
      colour = Col::magenta;
    } else if (threshold > 0.65f) {
      colour = Col::amber;
    }
    g.setColour(lit ? colour : colour.withAlpha(0.10f));
    if (vertical_) {
      g.fillRect(bounds.getX(), position + gap * 0.5f, bounds.getWidth(),
                 std::max(1.0f, segLength - gap));
    } else {
      g.fillRect(position + gap * 0.5f, bounds.getY(),
                 std::max(1.0f, segLength - gap), bounds.getHeight());
    }
  }
}

MiniSlider::MiniSlider(const juce::String& caption, float minValue,
                       float maxValue, juce::Colour accent, bool integer)
    : caption_(caption),
      min_(minValue),
      max_(maxValue),
      integer_(integer),
      accent_(accent),
      displayed_(minValue) {
  setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void MiniSlider::refresh() {
  if (getValue) {
    const float v = getValue();
    if (std::fabs(v - displayed_) > 0.0005f) {
      displayed_ = v;
      repaint();
    }
  }
}

float MiniSlider::valueForX(float x) const {
  const float left = 3.0f;
  const float width = std::max(1.0f, static_cast<float>(getWidth()) - 6.0f);
  const float norm = std::max(0.0f, std::min(1.0f, (x - left) / width));
  float value = min_ + (max_ - min_) * norm;
  if (integer_) {
    value = std::round(value);
  }
  return std::max(min_, std::min(max_, value));
}

void MiniSlider::apply(float value) {
  if (integer_) {
    value = std::round(value);
  }
  value = std::max(min_, std::min(max_, value));
  displayed_ = value;
  if (setValue) {
    setValue(value);
  }
  repaint();
}

void MiniSlider::mouseDown(const juce::MouseEvent& event) {
  if (onGestureStart) {
    onGestureStart();
  }
  apply(valueForX(static_cast<float>(event.x)));
}

void MiniSlider::mouseDrag(const juce::MouseEvent& event) {
  apply(valueForX(static_cast<float>(event.x)));
}

void MiniSlider::mouseDoubleClick(const juce::MouseEvent&) {
  if (onGestureStart) {
    onGestureStart();
  }
  if (onReset) {
    onReset();
  } else {
    apply(defaultValue);
  }
}

void MiniSlider::paint(juce::Graphics& g) {
  auto bounds = getLocalBounds();
  drawLabel(g, bounds.removeFromTop(12), caption_, Col::dim, 8.5f, false,
            juce::Justification::centredLeft);

  juce::String valueText;
  if (format) {
    valueText = format(displayed_);
  } else if (integer_) {
    valueText = juce::String(juce::roundToInt(displayed_));
  } else {
    valueText = juce::String(displayed_, 2);
  }
  drawLabel(g, bounds.removeFromTop(12), valueText, accent_, 9.0f, true,
            juce::Justification::centredRight);

  auto bar = getLocalBounds().removeFromBottom(9).reduced(2, 2).toFloat();
  g.setColour(Col::panel.brighter(0.04f));
  g.fillRoundedRectangle(bar, 2.0f);
  const float norm = max_ > min_
                         ? std::max(0.0f, std::min(1.0f,
                               (displayed_ - min_) / (max_ - min_)))
                         : 0.0f;
  g.setColour(accent_.withAlpha(0.85f));
  g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * norm), 2.0f);
  g.setColour(Col::lineBright.withAlpha(0.7f));
  g.drawRoundedRectangle(bar, 2.0f, 1.0f);
}

}  // namespace acna::idm::ui
