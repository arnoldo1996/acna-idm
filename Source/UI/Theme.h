#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AcnaBrandTheme.h"

namespace acna::idm::ui {

namespace Col {
inline  juce::Colour bg{0xff070a09};
inline  juce::Colour panel{0xff0d1412};
inline  juce::Colour panel2{0xff121b18};
inline  juce::Colour panel3{0xff18231f};
inline  juce::Colour line{0xff22312b};
inline  juce::Colour lineBright{0xff33483e};
inline  juce::Colour text{0xffdce9e2};
inline  juce::Colour dim{0xff7b9086};
inline juce::Colour acid{0xffc8ff4d};
inline juce::Colour cyan{0xff4be8d6};
inline juce::Colour magenta{0xffff4f87};
inline juce::Colour amber{0xffffb454};
inline juce::Colour violet{0xffa78bfa};
inline juce::Colour red{0xffff5d5d};
inline juce::Colour blue{0xff6fa8ff};
inline  juce::Colour white{0xfff2fff9};
}  // namespace Col

juce::Colour trackColour(int track);
juce::Font mono(float size, bool bold = false);
juce::String noteName(int midiNote);
juce::String percent(float value);
juce::String signedValue(float value, int decimals = 1);

void chamferPath(juce::Path& path, juce::Rectangle<float> bounds, float cut);
void fillChamfer(juce::Graphics& g, juce::Rectangle<float> bounds,
                 juce::Colour colour, float cut = 6.0f);
void strokeChamfer(juce::Graphics& g, juce::Rectangle<float> bounds,
                   juce::Colour colour, float cut = 6.0f, float thickness = 1.0f);
void drawPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
               juce::Colour accent = Col::line, float cut = 7.0f,
               bool filled = true, float accentWidth = 2.0f);
void drawLabel(juce::Graphics& g, juce::Rectangle<int> bounds,
               const juce::String& text, juce::Colour colour, float size,
               bool bold = false, juce::Justification justification =
                                     juce::Justification::centredLeft);

class IdmLookAndFeel : public juce::LookAndFeel_V4 {
 public:
  IdmLookAndFeel();

  void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height,
                        float sliderPos, float rotaryStartAngle,
                        float rotaryEndAngle, juce::Slider&) override;
  void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height,
                        float sliderPos, float minSliderPos, float maxSliderPos,
                        juce::Slider::SliderStyle, juce::Slider&) override;
  void drawButtonBackground(juce::Graphics&, juce::Button&,
                            const juce::Colour& backgroundColour,
                            bool shouldDrawButtonAsHighlighted,
                            bool shouldDrawButtonAsDown) override;
  void drawComboBox(juce::Graphics&, int width, int height, bool isButtonDown,
                    int buttonX, int buttonY, int buttonW, int buttonH,
                    juce::ComboBox&) override;
  juce::Font getComboBoxFont(juce::ComboBox&) override;
  juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
  void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
  void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>& area,
                         bool isSeparator, bool isActive, bool isHighlighted,
                         bool isTicked, bool hasSubMenu,
                         const juce::String& text,
                         const juce::String& shortcutKeyText,
                         const juce::Drawable* icon,
                         const juce::Colour* textColour) override;
  void drawTooltip(juce::Graphics&, const juce::String& text, int width,
                   int height) override;
};


inline void refreshBrandPalette()
{
    const auto& p = acna::brandtheme::palette();
    Col::bg = p.background;
    Col::panel = p.surface;
    Col::panel2 = p.surfaceAlt;
    Col::panel3 = p.surfaceAlt;
    Col::line = p.border;
    Col::lineBright = p.borderStrong;
    Col::text = p.text;
    Col::dim = p.textMuted;
    Col::white = p.text;
    Col::acid = p.accent;
    Col::cyan = p.secondary;
    Col::magenta = p.secondarySoft;
    Col::amber = p.warning;
    Col::violet = p.secondaryDim;
    Col::red = p.danger;
    Col::blue = p.secondary;
}

inline struct BrandThemeInit
{
    BrandThemeInit()
    {
        acna::brandtheme::initProduct (acna::brandtheme::Product::Idm);
        refreshBrandPalette();
        acna::brandtheme::addListener ([] { refreshBrandPalette(); });
    }
} brandThemeInit;
}  // namespace acna::idm::ui


