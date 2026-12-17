#include "StudioLookAndFeel.h"

StudioLookAndFeel::StudioLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff121417));
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff111419));
    setColour(juce::ComboBox::textColourId, juce::Colour(0xffe6e9ef));
    setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.10f));
    setColour(juce::ComboBox::arrowColourId, juce::Colour(0xff9aa3b2));
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff181b20));
    setColour(juce::PopupMenu::textColourId, juce::Colour(0xffe6e9ef));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xffff8c24));
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xff111419));
    setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffff8c24));
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff111419));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::white.withAlpha(0.08f));
}

void StudioLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                             const juce::Colour& backgroundColour,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    auto fill = backgroundColour;
    if (shouldDrawButtonAsDown)
        fill = fill.darker(0.15f);
    else if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter(0.10f);

    if (!button.isEnabled())
        fill = fill.withAlpha(0.42f);

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, 6.0f);

    g.setColour(juce::Colours::white.withAlpha(button.getToggleState() ? 0.28f : 0.10f));
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
}

void StudioLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool,
                                     int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f,
                                         static_cast<float>(height) - 1.0f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(width) - 14.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.fillPath(arrow);
}

void StudioLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float, float,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
        return;
    }

    const float trackY = static_cast<float>(y) + static_cast<float>(height) * 0.5f - 3.0f;
    const float fx = static_cast<float>(x);
    const float fw = static_cast<float>(width);

    g.setColour(juce::Colour(0xff0d0f12));
    g.fillRoundedRectangle(fx, trackY, fw, 6.0f, 3.0f);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.drawRoundedRectangle(fx, trackY, fw, 6.0f, 3.0f, 1.0f);

    const float fillW = juce::jlimit(0.0f, fw, sliderPos - fx);
    g.setColour(juce::Colour(0xffff8c24).withAlpha(0.45f));
    g.fillRoundedRectangle(fx, trackY, fillW, 6.0f, 3.0f);

    const float thumbW = 12.0f;
    const float thumbH = 14.0f;
    const float thumbX = juce::jlimit(fx, fx + fw - thumbW, sliderPos - thumbW * 0.5f);
    const float thumbY = static_cast<float>(y) + static_cast<float>(height - thumbH) * 0.5f;

    g.setColour(juce::Colour(0xffff8c24));
    g.fillRoundedRectangle(thumbX, thumbY, thumbW, thumbH, 3.0f);
    g.setColour(juce::Colour(0xffffb36b));
    g.drawRoundedRectangle(thumbX, thumbY, thumbW, thumbH, 3.0f, 1.0f);
}

juce::Font StudioLookAndFeel::getTextButtonFont(juce::TextButton&, int)
{
    return juce::Font(juce::FontOptions(12.5f).withStyle("Bold"));
}

juce::Font StudioLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return juce::Font(juce::FontOptions(12.0f));
}
