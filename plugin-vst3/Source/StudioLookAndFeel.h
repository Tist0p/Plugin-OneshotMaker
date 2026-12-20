#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class StudioLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StudioLookAndFeel();

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override;

    void setAccentColour(juce::Colour accent, juce::Colour bright, juce::Colour dim);
    juce::Colour getAccentColour() const noexcept { return accentColour; }
    juce::Colour getAccentBrightColour() const noexcept { return accentBrightColour; }
    juce::Colour getAccentDimColour() const noexcept { return accentDimColour; }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;

private:
    juce::Colour accentColour       { 0xff5cb8ff };
    juce::Colour accentBrightColour { 0xffb3ddff };
    juce::Colour accentDimColour    { 0xff2d6c99 };
};

