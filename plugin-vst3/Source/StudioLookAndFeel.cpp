#include "StudioLookAndFeel.h"

namespace
{
const juce::Colour kNeonBlue       { 0xff7ee8ff };
const juce::Colour kNeonBright     { 0xffb8f5ff };
const juce::Colour kNeonDim        { 0xff3f9ab0 };
const juce::Colour kTextPrimary    { 0xffdce2ea };
const juce::Colour kTextMuted      { 0xff7f8a99 };
const juce::Colour kHardwareBorder { 0xff2b323d };
} // namespace

StudioLookAndFeel::StudioLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff090b0e));
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff07090d));
    setColour(juce::ComboBox::textColourId, kTextPrimary);
    setColour(juce::ComboBox::outlineColourId, kHardwareBorder);
    setColour(juce::ComboBox::arrowColourId, kNeonBlue.withAlpha(0.70f));
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff101318));
    setColour(juce::PopupMenu::textColourId, kTextPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff1a2b36));
    setColour(juce::PopupMenu::highlightedTextColourId, kNeonBright);
    setColour(juce::Slider::textBoxTextColourId, kNeonBlue);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff05070a));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff262e39));
    setColour(juce::Slider::textBoxHighlightColourId, kNeonBlue.withAlpha(0.28f));
}

void StudioLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                             const juce::Colour& backgroundColour,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    const float yShift = shouldDrawButtonAsDown ? 1.5f : 0.0f;
    auto raw = button.getLocalBounds().toFloat().reduced(0.5f);
    auto shadowRect = raw.withTrimmedTop(2.0f);
    auto cap = raw.withTrimmedBottom(shouldDrawButtonAsDown ? 0.5f : 2.5f).translated(0.0f, yShift);

    const bool isActiveAccent = button.getToggleState()
        || button.getProperties().getWithDefault("ledActive", false);
    const bool isPrimary = button.getProperties().getWithDefault("hwPrimary", false);
    const bool isOk = button.getProperties().getWithDefault("hwOk", false);
    const bool isPlayIcon = button.getProperties().getWithDefault("hwPlayIcon", false);
    const bool lit = isActiveAccent || isPrimary || shouldDrawButtonAsDown;

    if (!button.isEnabled())
        g.setOpacity(0.40f);

    // Molded dark keycap skirt shadow
    g.setColour(juce::Colour(0xff06080b));
    g.fillRoundedRectangle(shadowRect, 2.0f);

    // Boxy analog ABS keycap gradient
    juce::Colour topCol = juce::Colour(0xff272c34);
    juce::Colour botCol = juce::Colour(0xff13161b);
    if (isOk)
    {
        topCol = juce::Colour(0xff1b3128);
        botCol = juce::Colour(0xff12231c);
    }
    else if (isPrimary)
    {
        topCol = juce::Colour(0xff25343f);
        botCol = juce::Colour(0xff111a21);
    }
    else if (isActiveAccent)
    {
        topCol = juce::Colour(0xff1d262e);
        botCol = juce::Colour(0xff10171d);
    }
    else if (backgroundColour != juce::Colour())
    {
        topCol = backgroundColour.brighter(0.14f);
        botCol = backgroundColour.darker(0.28f);
    }

    if (shouldDrawButtonAsDown)
    {
        topCol = topCol.darker(0.22f);
        botCol = botCol.darker(0.10f);
    }
    else if (shouldDrawButtonAsHighlighted)
    {
        topCol = topCol.brighter(0.10f);
        botCol = botCol.brighter(0.06f);
    }

    juce::ColourGradient capGrad(topCol, cap.getX(), cap.getY(),
                                 botCol, cap.getX(), cap.getBottom(), false);
    g.setGradientFill(capGrad);
    g.fillRoundedRectangle(cap, 2.0f);

    // Crisp analog top bevel lip
    g.setColour(juce::Colours::white.withAlpha(shouldDrawButtonAsDown ? 0.06f : 0.14f));
    g.drawLine(cap.getX() + 2.0f, cap.getY() + 1.0f, cap.getRight() - 2.0f, cap.getY() + 1.0f, 1.0f);

    // Square rim border
    juce::Colour borderCol = juce::Colour(0xff353c48);
    if (isOk)
        borderCol = juce::Colour(0xff6ee7b7).withAlpha(0.55f);
    else if (lit)
        borderCol = kNeonBlue.withAlpha(shouldDrawButtonAsDown ? 0.80f : 0.52f);
    else if (shouldDrawButtonAsHighlighted)
        borderCol = juce::Colour(0xff4c5665);

    g.setColour(borderCol);
    g.drawRoundedRectangle(cap, 2.0f, 1.0f);

    // Rectangular translucent LED slit (not on compact icon-only Play button)
    if (!isPlayIcon && cap.getWidth() >= 68.0f)
    {
        const float ledW = 9.0f;
        const float ledH = 4.0f;
        const float ledX = cap.getX() + 8.0f;
        const float ledY = cap.getCentreY() - ledH * 0.5f;
        const juce::Colour ledCol = isOk ? juce::Colour(0xff6ee7b7) : kNeonBright;

        if (lit)
        {
            g.setColour(ledCol.withAlpha(0.28f));
            g.fillRect(ledX - 2.0f, ledY - 2.0f, ledW + 4.0f, ledH + 4.0f);
            g.setColour(ledCol);
            g.fillRect(ledX, ledY, ledW, ledH);
        }
        else
        {
            g.setColour(juce::Colour(0xff101419));
            g.fillRect(ledX, ledY, ledW, ledH);
            g.setColour(juce::Colour(0xff363f4c));
            g.drawRect(ledX, ledY, ledW, ledH, 0.9f);
        }
    }
}

void StudioLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                       bool, bool shouldDrawButtonAsDown)
{
    const float yShift = shouldDrawButtonAsDown ? 1.5f : 0.0f;
    const bool isActiveAccent = button.getToggleState()
        || button.getProperties().getWithDefault("ledActive", false);
    const bool isPrimary = button.getProperties().getWithDefault("hwPrimary", false);
    const bool isOk = button.getProperties().getWithDefault("hwOk", false);
    const bool isPlayIcon = button.getProperties().getWithDefault("hwPlayIcon", false);

    // Arrow-only Play button
    if (isPlayIcon)
    {
        auto area = button.getLocalBounds().toFloat().withTrimmedBottom(2.0f).translated(0.0f, yShift);
        const float cx = area.getCentreX() + 1.0f;
        const float cy = area.getCentreY();
        const float r = 6.5f;

        juce::Path tri;
        tri.addTriangle(cx - r * 0.72f, cy - r,
                        cx - r * 0.72f, cy + r,
                        cx + r * 0.95f, cy);

        const bool lit = isActiveAccent || shouldDrawButtonAsDown;
        if (lit)
        {
            g.setColour(kNeonBlue.withAlpha(0.32f));
            g.strokePath(tri, juce::PathStrokeType(3.0f));
            g.setColour(kNeonBright);
        }
        else
        {
            g.setColour(button.isEnabled() ? juce::Colour(0xffc9d1dc) : juce::Colour(0xff5b6472));
        }
        g.fillPath(tri);
        return;
    }

    const auto font = getTextButtonFont(button, button.getHeight());
    g.setFont(font);

    juce::Colour textCol = button.findColour(button.getToggleState()
                                                 ? juce::TextButton::textColourOnId
                                                 : juce::TextButton::textColourOffId);
    if (isOk)
        textCol = juce::Colour(0xffb4f5d7);
    else if (isPrimary || isActiveAccent || shouldDrawButtonAsDown)
        textCol = juce::Colour(0xffeafcff);

    if (!button.isEnabled())
        textCol = textCol.withAlpha(0.45f);

    g.setColour(textCol);

    auto area = button.getLocalBounds().toFloat().withTrimmedBottom(2.0f).translated(0.0f, yShift);
    if (area.getWidth() >= 68.0f)
        area = area.withTrimmedLeft(20.0f).withTrimmedRight(6.0f);
    else
        area = area.reduced(4.0f, 0.0f);

    g.drawFittedText(button.getButtonText(), area.toNearestInt(),
                     juce::Justification::centred, 1);
}

void StudioLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool,
                                     int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f,
                                         static_cast<float>(height) - 1.0f);
    juce::ColourGradient wellGrad(juce::Colour(0xff06080b), 0.0f, 0.0f,
                                  juce::Colour(0xff0b0e12), 0.0f, static_cast<float>(height), false);
    g.setGradientFill(wellGrad);
    g.fillRoundedRectangle(bounds, 2.0f);

    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(bounds, 2.0f, 1.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(width) - 12.5f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(cx - 3.8f, cy - 2.0f, cx + 3.8f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.fillPath(arrow);
}

void StudioLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float, float,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const bool isDragging = slider.isMouseButtonDown();

    if (style == juce::Slider::LinearVertical)
    {
        const float slotW = 6.0f;
        const float slotX = static_cast<float>(x) + static_cast<float>(width) * 0.42f - slotW * 0.5f;
        const float slotTop = static_cast<float>(y) + 8.0f;
        const float slotBot = static_cast<float>(y + height) - 8.0f;
        const float slotH = juce::jmax(20.0f, slotBot - slotTop);

        // Calibrated silkscreen graduation ticks on the right
        const float tickX = slotX + slotW + 5.0f;
        constexpr int kNumTicks = 13;
        for (int i = 0; i < kNumTicks; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(kNumTicks - 1);
            const float ty = slotTop + t * slotH;
            const bool major = (i == 0 || i == 6 || i == 12);
            const bool mid = (i == 3 || i == 9);
            const float tw = major ? 9.0f : (mid ? 7.0f : 4.0f);
            g.setColour(major ? kTextPrimary.withAlpha(0.48f) : kTextMuted.withAlpha(0.34f));
            g.fillRect(tickX, ty - (major ? 0.75f : 0.5f), tw, major ? 1.5f : 1.0f);
        }

        // Deep recessed rectangular slot
        g.setColour(juce::Colour(0xff040507));
        g.fillRect(slotX, slotTop, slotW, slotH);
        g.setColour(juce::Colour(0xff2a313c));
        g.drawRect(slotX, slotTop, slotW, slotH, 1.0f);

        // Muted neon fill from bottom to thumb center
        const float clampedPos = juce::jlimit(slotTop, slotBot, sliderPos);
        const float fillH = slotBot - clampedPos;
        if (fillH > 1.0f)
        {
            g.setColour(kNeonDim.withAlpha(0.62f));
            g.fillRect(slotX + 1.0f, clampedPos, slotW - 2.0f, fillH);
        }

        // Boxy machined 3D ridged analog fader cap
        const float capW = 26.0f;
        const float capH = 26.0f;
        const float capX = slotX + slotW * 0.5f - capW * 0.5f;
        const float capY = juce::jlimit(slotTop - 4.0f, slotBot - capH + 4.0f, clampedPos - capH * 0.5f);
        const juce::Rectangle<float> cap(capX, capY, capW, capH);

        g.setColour(juce::Colours::black.withAlpha(0.80f));
        g.fillRect(cap.translated(0.0f, 3.0f));

        juce::ColourGradient capGrad(juce::Colour(0xff353c47), capX, capY,
                                     juce::Colour(0xff2d333d), capX, cap.getBottom(), false);
        capGrad.addColour(0.24, juce::Colour(0xff191d23));
        capGrad.addColour(0.50, juce::Colour(0xff0c0e12));
        capGrad.addColour(0.76, juce::Colour(0xff1c2028));
        g.setGradientFill(capGrad);
        g.fillRoundedRectangle(cap, 1.5f);

        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.drawHorizontalLine(static_cast<int>(capY + 6.0f), capX + 3.0f, cap.getRight() - 3.0f);
        g.drawHorizontalLine(static_cast<int>(cap.getBottom() - 6.0f), capX + 3.0f, cap.getRight() - 3.0f);

        // Pale neon center hairline index
        const float midCapY = cap.getCentreY();
        g.setColour(isDragging ? kNeonBright : kNeonBlue);
        g.fillRect(capX + 1.0f, midCapY - 1.0f, capW - 2.0f, 2.0f);

        g.setColour(isDragging ? kNeonBright : juce::Colour(0xff4c5664));
        g.drawRoundedRectangle(cap, 1.5f, 1.0f);
        return;
    }

    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
        return;
    }

    // Horizontal boxy physical synth fader (Durée & Tempo)
    const float fx = static_cast<float>(x);
    const float fw = static_cast<float>(width);
    const float trackH = 5.0f;
    const float trackY = static_cast<float>(y) + static_cast<float>(height) * 0.58f - trackH * 0.5f;

    const int hTicks = juce::jmax(8, static_cast<int>(fw / 8.0f));
    for (int i = 0; i <= hTicks; ++i)
    {
        const float tx = fx + (fw * static_cast<float>(i)) / static_cast<float>(hTicks);
        const bool major = (i % 4 == 0);
        g.setColour(major ? kTextPrimary.withAlpha(0.42f) : kTextMuted.withAlpha(0.30f));
        g.drawVerticalLine(static_cast<int>(tx), trackY - (major ? 7.0f : 5.0f), trackY - 2.0f);
    }

    g.setColour(juce::Colour(0xff040507));
    g.fillRect(fx, trackY, fw, trackH);
    g.setColour(juce::Colour(0xff2b323d));
    g.drawRect(fx, trackY, fw, trackH, 1.0f);

    const float fillW = juce::jlimit(0.0f, fw, sliderPos - fx);
    g.setColour(kNeonDim.withAlpha(0.65f));
    g.fillRect(fx + 1.0f, trackY + 1.0f, juce::jmax(0.0f, fillW - 1.0f), trackH - 2.0f);

    const float capW = 14.0f;
    const float capH = 18.0f;
    const float capX = juce::jlimit(fx, fx + fw - capW, sliderPos - capW * 0.5f);
    const float capY = trackY + trackH * 0.5f - capH * 0.5f;
    const juce::Rectangle<float> cap(capX, capY, capW, capH);

    g.setColour(juce::Colours::black.withAlpha(0.80f));
    g.fillRect(cap.translated(0.0f, 2.0f));

    juce::ColourGradient capGrad(juce::Colour(0xff363d48), capX, capY,
                                 juce::Colour(0xff2e343e), capX, cap.getBottom(), false);
    capGrad.addColour(0.50, juce::Colour(0xff0c0f13));
    g.setGradientFill(capGrad);
    g.fillRoundedRectangle(cap, 1.5f);

    const float midCapX = cap.getCentreX();
    g.setColour(isDragging ? kNeonBright : kNeonBlue);
    g.fillRect(midCapX - 1.0f, capY + 2.0f, 2.0f, capH - 4.0f);

    g.setColour(isDragging ? kNeonBright : juce::Colour(0xff4c5664));
    g.drawRoundedRectangle(cap, 1.5f, 1.0f);
}

juce::Font StudioLookAndFeel::getTextButtonFont(juce::TextButton&, int)
{
    return juce::Font(juce::FontOptions(11.5f).withStyle("Bold"));
}

juce::Font StudioLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return juce::Font(juce::FontOptions(12.0f));
}
