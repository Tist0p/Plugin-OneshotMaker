#pragma once

#include "StudioTheme.h"
#include <juce_gui_basics/juce_gui_basics.h>

class StudioLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StudioLookAndFeel();

    void setTheme(StudioThemeId id);
    StudioThemeId getTheme() const noexcept { return themeId; }
    const StudioPalette& getPalette() const noexcept { return palette; }

    void setAccentColour(juce::Colour accent, juce::Colour bright, juce::Colour dim);
    juce::Colour getAccentColour() const noexcept { return accentColour; }
    juce::Colour getAccentBrightColour() const noexcept { return accentBrightColour; }
    juce::Colour getAccentDimColour() const noexcept { return accentDimColour; }

    // 100% custom styled JUCE widgets (zero default LookAndFeel_V4 visuals)
    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    void drawTickBox(juce::Graphics& g, juce::Component& component,
                     float x, float y, float w, float h,
                     bool ticked, bool isEnabled,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void drawPopupMenuHeader(juce::Graphics& g, const juce::Rectangle<int>& area,
                             const juce::String& title);
    void drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& area,
                                    const juce::String& sectionName) override;
    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                           bool isSeparator, bool isActive, bool isHighlighted,
                           bool isTicked, bool hasSubMenu,
                           const juce::String& text, const juce::String& shortcutKeyText,
                           const juce::Drawable* icon, const juce::Colour* textColour) override;
    void getIdealPopupMenuItemSize(const juce::String& text, bool isSeparator,
                                   int standardMenuItemHeight,
                                   int& idealWidth, int& idealHeight) override;

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override;

    juce::Label* createSliderTextBox(juce::Slider& slider) override;
    void drawLabel(juce::Graphics& g, juce::Label& label) override;

    void drawScrollbar(juce::Graphics& g, juce::ScrollBar& scrollbar,
                       int x, int y, int width, int height,
                       bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                       bool isMouseOver, bool isMouseDown) override;
    void drawScrollbarButton(juce::Graphics& g, juce::ScrollBar& scrollbar,
                             int width, int height, int buttonDirection,
                             bool isScrollbarVertical, bool isMouseOverButton,
                             bool isButtonDown) override;
    int getDefaultScrollbarWidth() override;

    void fillTextEditorBackground(juce::Graphics& g, int width, int height,
                                  juce::TextEditor& textEditor) override;
    void drawTextEditorOutline(juce::Graphics& g, int width, int height,
                               juce::TextEditor& textEditor) override;

    void drawCornerResizer(juce::Graphics& g, int w, int h,
                           bool isMouseOver, bool isMouseDragging) override;
    void drawResizableFrame(juce::Graphics& g, int w, int h,
                            const juce::BorderSize<int>& border) override;
    void drawFocusRect(juce::Graphics& g, const juce::Rectangle<int>& bounds);

    void drawGroupComponentOutline(juce::Graphics& g, int width, int height,
                                   const juce::String& text,
                                   const juce::Justification& position,
                                   juce::GroupComponent& group) override;
    void drawProgressBar(juce::Graphics& g, juce::ProgressBar& bar,
                         int width, int height, double progress,
                         const juce::String& textToShow) override;
    void drawAlertBox(juce::Graphics& g, juce::AlertWindow& alert,
                      const juce::Rectangle<int>& textArea,
                      juce::TextLayout& textLayout) override;
    void drawCallOutBoxBackground(juce::CallOutBox& box, juce::Graphics& g,
                                  const juce::Path& path, juce::Image& cachedImage) override;

    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText,
                                          juce::Point<int> screenPos,
                                          juce::Rectangle<int> parentArea) override;
    void drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) override;

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont(juce::Label&) override;
    juce::Font getAlertWindowFont() override;

private:
    void applyPaletteColours();

    StudioThemeId themeId = StudioThemeId::DarkMatte;
    StudioPalette palette = StudioTheme::getPalette(StudioThemeId::DarkMatte);
    juce::Colour accentColour       { 0xff4fa8eb };
    juce::Colour accentBrightColour { 0xffb3ddff };
    juce::Colour accentDimColour    { 0xff295f8a };
};
