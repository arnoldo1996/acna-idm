#include "UI/Theme.h"

#include <cmath>

namespace acna::idm::ui {
namespace {
const juce::Colour kTrackColours[8] = {
    Col::magenta, Col::amber, Col::cyan,   Col::acid,
    Col::blue,    Col::violet, Col::cyan, Col::amber};
}

juce::Colour trackColour(int track) {
  return kTrackColours[std::max(0, std::min(7, track))];
}

juce::Font mono(float size, bool bold) {
  return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),
                                      size,
                                      bold ? juce::Font::bold
                                           : juce::Font::plain));
}

juce::String noteName(int midiNote) {
  static const char* names[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                  "F#", "G",  "G#", "A",  "A#", "B"};
  const int octave = midiNote / 12 - 1;
  return juce::String(names[((midiNote % 12) + 12) % 12]) + juce::String(octave);
}

juce::String percent(float value) {
  return juce::String(juce::roundToInt(value * 100.0f)) + "%";
}

juce::String signedValue(float value, int decimals) {
  const juce::String s = juce::String(value, decimals);
  return value > 0.0f ? "+" + s : s;
}

void chamferPath(juce::Path& path, juce::Rectangle<float> bounds, float cut) {
  cut = std::min(cut, std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f);
  const float x = bounds.getX();
  const float y = bounds.getY();
  const float r = bounds.getRight();
  const float b = bounds.getBottom();
  path.startNewSubPath(x + cut, y);
  path.lineTo(r - cut, y);
  path.lineTo(r, y + cut);
  path.lineTo(r, b - cut);
  path.lineTo(r - cut, b);
  path.lineTo(x + cut, b);
  path.lineTo(x, b - cut);
  path.lineTo(x, y + cut);
  path.closeSubPath();
}

void fillChamfer(juce::Graphics& g, juce::Rectangle<float> bounds,
                 juce::Colour colour, float cut) {
  juce::Path p;
  chamferPath(p, bounds, cut);
  g.setColour(colour);
  g.fillPath(p);
}

void strokeChamfer(juce::Graphics& g, juce::Rectangle<float> bounds,
                   juce::Colour colour, float cut, float thickness) {
  juce::Path p;
  chamferPath(p, bounds.reduced(thickness * 0.5f), cut);
  g.setColour(colour);
  g.strokePath(p, juce::PathStrokeType(thickness));
}

void drawPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
               juce::Colour accent, float cut, bool filled, float accentWidth) {
  if (filled) {
    juce::ColourGradient grad(Col::panel2.brighter(0.015f), bounds.getTopLeft(),
                              Col::panel, bounds.getBottomLeft(), false);
    juce::Path p;
    chamferPath(p, bounds, cut);
    g.setGradientFill(grad);
    g.fillPath(p);
    // A subtle diagonal sheen keeps the flat panels from looking like boxes.
    g.setColour(juce::Colours::white.withAlpha(0.012f));
    juce::Path sheen;
    chamferPath(sheen, bounds.reduced(1.0f).withHeight(bounds.getHeight() * 0.42f),
                cut);
    g.fillPath(sheen);
  }
  strokeChamfer(g, bounds, Col::line, cut, 1.0f);
  if (!accent.isTransparent() && accentWidth > 0.0f) {
    g.setColour(accent.withAlpha(0.9f));
    g.fillRect(juce::Rectangle<float>(bounds.getX() + 1.0f, bounds.getY() + cut + 2.0f,
                                      accentWidth,
                                      bounds.getHeight() - cut * 2.0f - 4.0f));
  }
}

void drawLabel(juce::Graphics& g, juce::Rectangle<int> bounds,
               const juce::String& text, juce::Colour colour, float size,
               bool bold, juce::Justification justification) {
  g.setColour(colour);
  g.setFont(mono(size, bold));
  g.drawText(text, bounds, justification, false);
}

IdmLookAndFeel::IdmLookAndFeel() {
  setColour(juce::ComboBox::backgroundColourId, Col::panel2);
  setColour(juce::ComboBox::textColourId, Col::text);
  setColour(juce::ComboBox::outlineColourId, Col::line);
  setColour(juce::ComboBox::arrowColourId, Col::acid);
  setColour(juce::PopupMenu::backgroundColourId, Col::panel);
  setColour(juce::PopupMenu::textColourId, Col::text);
  setColour(juce::PopupMenu::highlightedBackgroundColourId, Col::acid);
  setColour(juce::PopupMenu::highlightedTextColourId, Col::bg);
  setColour(juce::TextButton::buttonColourId, Col::panel2);
  setColour(juce::TextButton::textColourOffId, Col::text);
  setColour(juce::TextButton::textColourOnId, Col::bg);
  setColour(juce::Label::textColourId, Col::text);
  setColour(juce::Slider::rotarySliderFillColourId, Col::acid);
  setColour(juce::Slider::rotarySliderOutlineColourId, Col::line);
  setColour(juce::Slider::thumbColourId, Col::acid);
  setColour(juce::Slider::trackColourId, Col::acid);
  setColour(juce::TooltipWindow::backgroundColourId, Col::panel2);
  setColour(juce::TooltipWindow::textColourId, Col::text);
  setColour(juce::TooltipWindow::outlineColourId, Col::line);
}

void IdmLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width,
                                      int height, float sliderPos,
                                      float rotaryStartAngle,
                                      float rotaryEndAngle, juce::Slider& slider) {
  const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.0f);
  const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
  const float cx = bounds.getCentreX();
  const float cy = bounds.getCentreY();
  const float outer = radius;
  const float ring = radius * 0.70f;
  const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
  const float angle = rotaryStartAngle +
                      sliderPos * (rotaryEndAngle - rotaryStartAngle);

  g.setColour(Col::panel.brighter(0.03f));
  g.fillEllipse(cx - outer, cy - outer, outer * 2.0f, outer * 2.0f);
  g.setColour(Col::line);
  g.drawEllipse(cx - outer, cy - outer, outer * 2.0f, outer * 2.0f, 1.0f);

  // Tick ring.
  for (int i = 0; i <= 10; ++i) {
    const float a =
        rotaryStartAngle + (rotaryEndAngle - rotaryStartAngle) * (i / 10.0f);
    const float inner = outer - 2.5f;
    const float outerTick = outer - (i % 5 == 0 ? 5.0f : 3.5f);
    g.setColour((i % 5 == 0 ? Col::dim : Col::lineBright).withAlpha(0.8f));
    g.drawLine(cx + std::sin(a) * inner, cy - std::cos(a) * inner,
               cx + std::sin(a) * outerTick, cy - std::cos(a) * outerTick, 1.0f);
  }

  juce::Path track;
  track.addCentredArc(cx, cy, ring, ring, 0.0f, rotaryStartAngle,
                      rotaryEndAngle, true);
  g.setColour(Col::lineBright);
  g.strokePath(track, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));

  if (sliderPos > 0.0001f) {
    juce::Path value;
    value.addCentredArc(cx, cy, ring, ring, 0.0f, rotaryStartAngle, angle, true);
    g.setColour(accent.withAlpha(0.95f));
    g.strokePath(value, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
  }

  const float pointerLength = ring * 0.62f;
  const float px = cx + std::sin(angle) * pointerLength;
  const float py = cy - std::cos(angle) * pointerLength;
  g.setColour(Col::text.withAlpha(0.92f));
  g.drawLine(cx, cy, px, py, 1.6f);
  g.setColour(accent);
  g.fillEllipse(px - 2.0f, py - 2.0f, 4.0f, 4.0f);

  g.setColour(Col::bg);
  g.fillEllipse(cx - 3.2f, cy - 3.2f, 6.4f, 6.4f);
  g.setColour(Col::lineBright);
  g.drawEllipse(cx - 3.2f, cy - 3.2f, 6.4f, 6.4f, 1.0f);
}

void IdmLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width,
                                      int height, float sliderPos,
                                      float /*minSliderPos*/,
                                      float /*maxSliderPos*/,
                                      juce::Slider::SliderStyle style,
                                      juce::Slider& slider) {
  const auto accent = slider.findColour(juce::Slider::trackColourId);
  if (style == juce::Slider::LinearVertical) {
    const float cx = x + width * 0.5f;
    const float top = static_cast<float>(y) + 3.0f;
    const float bottom = static_cast<float>(y + height) - 3.0f;
    g.setColour(Col::panel.brighter(0.04f));
    g.fillRoundedRectangle(cx - 2.0f, top, 4.0f, bottom - top, 2.0f);
    g.setColour(accent.withAlpha(0.85f));
    g.fillRoundedRectangle(cx - 2.0f, sliderPos, 4.0f, bottom - sliderPos, 2.0f);
    g.setColour(Col::text);
    g.fillRoundedRectangle(cx - 5.0f, sliderPos - 2.5f, 10.0f, 5.0f, 2.0f);
  } else {
    const float cy = y + height * 0.5f;
    const float left = static_cast<float>(x) + 3.0f;
    const float right = static_cast<float>(x + width) - 3.0f;
    g.setColour(Col::panel.brighter(0.04f));
    g.fillRoundedRectangle(left, cy - 2.0f, right - left, 4.0f, 2.0f);
    g.setColour(accent.withAlpha(0.85f));
    g.fillRoundedRectangle(left, cy - 2.0f, sliderPos - left, 4.0f, 2.0f);
    g.setColour(Col::text);
    g.fillRoundedRectangle(sliderPos - 2.5f, cy - 6.0f, 5.0f, 12.0f, 2.0f);
  }
}

void IdmLookAndFeel::drawButtonBackground(
    juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
  auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
  auto base = backgroundColour;
  if (shouldDrawButtonAsDown) {
    base = base.brighter(0.22f);
  } else if (shouldDrawButtonAsHighlighted) {
    base = base.brighter(0.1f);
  }
  fillChamfer(g, bounds, base, 5.0f);
  strokeChamfer(g, bounds, Col::lineBright.withAlpha(0.75f), 5.0f, 1.0f);
}

void IdmLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height,
                                  bool /*isButtonDown*/, int buttonX, int buttonY,
                                  int buttonW, int buttonH, juce::ComboBox& box) {
  auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width),
                                       static_cast<float>(height))
                    .reduced(1.0f);
  fillChamfer(g, bounds, Col::panel2, 5.0f);
  strokeChamfer(g, bounds, box.hasKeyboardFocus(true) ? Col::acid : Col::line,
                5.0f, 1.0f);

  juce::Path arrow;
  const float cx = static_cast<float>(buttonX) + buttonW * 0.5f;
  const float cy = static_cast<float>(buttonY) + buttonH * 0.5f;
  arrow.startNewSubPath(cx - 3.5f, cy - 1.5f);
  arrow.lineTo(cx, cy + 2.5f);
  arrow.lineTo(cx + 3.5f, cy - 1.5f);
  g.setColour(box.isEnabled() ? Col::acid : Col::dim);
  g.strokePath(arrow, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));
}

juce::Font IdmLookAndFeel::getComboBoxFont(juce::ComboBox&) {
  return mono(11.0f);
}

juce::Font IdmLookAndFeel::getTextButtonFont(juce::TextButton&, int) {
  return mono(11.0f, true);
}

void IdmLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width,
                                             int height) {
  g.fillAll(Col::panel);
  g.setColour(Col::lineBright);
  g.drawRect(0, 0, width, height, 1);
  g.setColour(Col::acid.withAlpha(0.55f));
  g.fillRect(0, 0, 2, height);
}

void IdmLookAndFeel::drawPopupMenuItem(
    juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator,
    bool isActive, bool isHighlighted, bool isTicked, bool /*hasSubMenu*/,
    const juce::String& text, const juce::String& shortcutKeyText,
    const juce::Drawable* /*icon*/, const juce::Colour* /*textColour*/) {
  if (isSeparator) {
    g.setColour(Col::line);
    g.fillRect(area.reduced(8, 0).withHeight(1).withY(area.getCentreY()));
    return;
  }
  if (isHighlighted) {
    g.setColour(Col::acid);
    g.fillRect(area.reduced(2, 1));
  }
  g.setColour(isHighlighted ? Col::bg : (isActive ? Col::text : Col::dim));
  g.setFont(mono(11.0f));
  g.drawText(text, area.reduced(10, 0), juce::Justification::centredLeft, true);
  if (shortcutKeyText.isNotEmpty()) {
    g.setColour(isHighlighted ? Col::bg.withAlpha(0.7f) : Col::dim);
    g.drawText(shortcutKeyText, area.reduced(8, 0),
               juce::Justification::centredRight, true);
  }
  if (isTicked) {
    g.setColour(isHighlighted ? Col::bg : Col::acid);
    g.fillEllipse(static_cast<float>(area.getRight() - 14),
                  static_cast<float>(area.getCentreY() - 2), 4.0f, 4.0f);
  }
}

void IdmLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text,
                                 int width, int height) {
  auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width),
                                       static_cast<float>(height))
                    .reduced(1.0f);
  fillChamfer(g, bounds, Col::panel2, 5.0f);
  strokeChamfer(g, bounds, Col::lineBright, 5.0f, 1.0f);
  g.setColour(Col::text);
  g.setFont(mono(11.0f));
  g.drawText(text, 8, 0, width - 16, height, juce::Justification::centredLeft,
             true);
}

}  // namespace acna::idm::ui
