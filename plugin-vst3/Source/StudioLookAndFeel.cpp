#include "StudioLookAndFeel.h"

namespace
{
// High-Precision Blue-Slate Industrial DSP Palette (zero #000000 / #FFFFFF / diffuse glow)
const juce::Colour kCanvas         { 0xff101318 };
const juce::Colour kSurface1       { 0xff161a21 };
const juce::Colour kSurface2       { 0xff1c212a };
const juce::Colour kWell           { 0xff0e1116 };
const juce::Colour kBorder         { 0xff2b3340 };
const juce::Colour kBorderStrong   { 0xff3a4556 };
const juce::Colour kHighlightTop   { 0x18dae8f5 };
const juce::Colour kShadowDense    { 0x850a0c10 };
const juce::Colour kOk             { 0xff6bc9a0 };
const juce::Colour kTextPrimary    { 0xffdce4ee };
const juce::Colour kTextMuted      { 0xff8592a3 };
} // namespace

StudioLookAndFeel::StudioLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, kCanvas);
    setColour(juce::ComboBox::backgroundColourId, kWell);
    setColour(juce::ComboBox::textColourId, kTextPrimary);
    setColour(juce::ComboBox::outlineColourId, kBorder);
    setColour(juce::PopupMenu::backgroundColourId, kSurface1);
    setColour(juce::PopupMenu::textColourId, kTextPrimary);
    setColour(juce::Slider::textBoxBackgroundColourId, kWell);
    setColour(juce::Slider::textBoxOutlineColourId, kBorder);
    setAccentColour(accentColour, accentBrightColour, accentDimColour);
}

void StudioLookAndFeel::setAccentColour(juce::Colour accent, juce::Colour bright, juce::Colour dim)
{
    accentColour = accent;
    accentBrightColour = bright;
    accentDimColour = dim;

    setColour(juce::ComboBox::arrowColourId, accentColour.withAlpha(0.85f));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accentColour.interpolatedWith(kSurface1, 0.78f));
    setColour(juce::PopupMenu::highlightedTextColourId, accentBrightColour);
    setColour(juce::Slider::textBoxTextColourId, accentColour);
    setColour(juce::Slider::textBoxHighlightColourId, accentColour.withAlpha(0.28f));
}

void StudioLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                             const juce::Colour&,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    const float yShift = shouldDrawButtonAsDown ? 1.0f : 0.0f;
    auto raw = button.getLocalBounds().toFloat().reduced(0.5f);
    auto shadowRect = raw.withTrimmedTop(2.0f);
    auto cap = raw.withTrimmedBottom(shouldDrawButtonAsDown ? 0.5f : 1.5f).translated(0.0f, yShift);

    const bool isActiveAccent = button.getToggleState()
        || button.getProperties().getWithDefault("ledActive", false);
    const bool isPrimary = button.getProperties().getWithDefault("hwPrimary", false);
    const bool isOk = button.getProperties().getWithDefault("hwOk", false);
    const bool isPlayIcon = button.getProperties().getWithDefault("hwPlayIcon", false);
    const bool hasTabPip = button.getProperties().contains("tabAccentRgb");
    const juce::Colour tabPipCol = hasTabPip
        ? juce::Colour(static_cast<uint32_t>(static_cast<juce::int64>(button.getProperties()["tabAccentRgb"])))
        : accentColour;
    const bool lit = isActiveAccent || isPrimary || shouldDrawButtonAsDown;

    if (!button.isEnabled())
        g.setOpacity(0.38f);

    // Dense short drop shadow (zero diffuse halo)
    g.setColour(kShadowDense);
    g.fillRoundedRectangle(shadowRect, 2.0f);

    // Flat matte keycap fill tinted subtly by active category accent
    juce::Colour fillCol = juce::Colour(0xff212732);
    if (isOk)
        fillCol = juce::Colour(0xff182c25);
    else if (isPrimary)
        fillCol = kSurface2.interpolatedWith(accentColour, 0.22f);
    else if (isActiveAccent)
        fillCol = kSurface1.interpolatedWith(accentColour, 0.18f);

    if (shouldDrawButtonAsDown)
        fillCol = fillCol.darker(0.18f);
    else if (shouldDrawButtonAsHighlighted)
        fillCol = fillCol.brighter(0.10f);

    g.setColour(fillCol);
    g.fillRoundedRectangle(cap, 2.0f);

    // Directional 1px top highlight
    g.setColour(shouldDrawButtonAsDown ? kHighlightTop.withAlpha(0.06f) : kHighlightTop);
    g.drawHorizontalLine(static_cast<int>(cap.getY() + 1.0f), cap.getX() + 1.5f, cap.getRight() - 1.5f);

    // Crisp hairline border
    juce::Colour borderCol = kBorderStrong;
    if (isOk)
        borderCol = kOk.withAlpha(0.85f);
    else if (lit)
        borderCol = isPrimary ? accentColour.withAlpha(0.88f)
                              : (hasTabPip ? tabPipCol : accentColour).withAlpha(shouldDrawButtonAsDown ? 0.95f : 0.72f);
    else if (shouldDrawButtonAsHighlighted)
        borderCol = hasTabPip ? tabPipCol.withAlpha(0.55f) : juce::Colour(0xff49576b);

    g.setColour(borderCol);
    g.drawRoundedRectangle(cap, 2.0f, 1.0f);

    // Crisp rectangular status slit (each category tab always shows its own gradient pip!)
    if (!isPlayIcon && cap.getWidth() >= 68.0f)
    {
        const float ledW = 7.0f;
        const float ledH = 3.0f;
        const float ledX = cap.getX() + 7.0f;
        const float ledY = cap.getCentreY() - ledH * 0.5f;
        const juce::Colour ledCol = isOk ? kOk : (hasTabPip ? tabPipCol : accentColour);

        if (lit)
        {
            g.setColour(ledCol);
            g.fillRect(ledX, ledY, ledW, ledH);
        }
        else if (hasTabPip)
        {
            g.setColour(tabPipCol.withAlpha(0.62f));
            g.fillRect(ledX, ledY, ledW, ledH);
            g.setColour(tabPipCol.withAlpha(0.82f));
            g.drawRect(ledX, ledY, ledW, ledH, 0.7f);
        }
        else
        {
            g.setColour(juce::Colour(0xff151921));
            g.fillRect(ledX, ledY, ledW, ledH);
            g.setColour(kBorderStrong);
            g.drawRect(ledX, ledY, ledW, ledH, 0.8f);
        }
    }
}

void StudioLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                       bool, bool shouldDrawButtonAsDown)
{
    const float yShift = shouldDrawButtonAsDown ? 1.0f : 0.0f;
    const bool isActiveAccent = button.getToggleState()
        || button.getProperties().getWithDefault("ledActive", false);
    const bool isPrimary = button.getProperties().getWithDefault("hwPrimary", false);
    const bool isOk = button.getProperties().getWithDefault("hwOk", false);
    const bool isPlayIcon = button.getProperties().getWithDefault("hwPlayIcon", false);

    if (isPlayIcon)
    {
        auto area = button.getLocalBounds().toFloat().withTrimmedBottom(1.5f).translated(0.0f, yShift);
        const float cx = area.getCentreX() + 1.0f;
        const float cy = area.getCentreY();
        const float r = 6.0f;

        juce::Path tri;
        tri.addTriangle(cx - r * 0.72f, cy - r,
                        cx - r * 0.72f, cy + r,
                        cx + r * 0.95f, cy);

        const bool lit = isActiveAccent || shouldDrawButtonAsDown;
        g.setColour(lit ? accentBrightColour : (button.isEnabled() ? kTextPrimary : kTextMuted));
        g.fillPath(tri);
        return;
    }

    const auto font = getTextButtonFont(button, button.getHeight());
    g.setFont(font);

    juce::Colour textCol = button.findColour(button.getToggleState()
                                                 ? juce::TextButton::textColourOnId
                                                 : juce::TextButton::textColourOffId);
    if (isOk)
        textCol = juce::Colour(0xff9eddc1);
    else if (isPrimary || isActiveAccent || shouldDrawButtonAsDown)
        textCol = accentBrightColour;

    if (!button.isEnabled())
        textCol = textCol.withAlpha(0.45f);

    g.setColour(textCol);

    auto area = button.getLocalBounds().toFloat().withTrimmedBottom(1.5f).translated(0.0f, yShift);
    if (area.getWidth() >= 68.0f)
        area = area.withTrimmedLeft(18.0f).withTrimmedRight(6.0f);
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
    g.setColour(kWell);
    g.fillRoundedRectangle(bounds, 2.0f);

    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(bounds, 2.0f, 1.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(width) - 12.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(cx - 3.6f, cy - 1.8f, cx + 3.6f, cy - 1.8f, cx, cy + 2.8f);
    g.setColour(accentColour.withAlpha(0.85f));
    g.fillPath(arrow);
}

void StudioLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float, float,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const bool isDragging = slider.isMouseButtonDown();

    if (style == juce::Slider::LinearVertical)
    {
        const float slotW = 5.0f;
        const float slotX = static_cast<float>(x) + static_cast<float>(width) * 0.42f - slotW * 0.5f;
        const float slotTop = static_cast<float>(y) + 8.0f;
        const float slotBot = static_cast<float>(y + height) - 8.0f;
        const float slotH = juce::jmax(20.0f, slotBot - slotTop);

        const float tickX = slotX + slotW + 5.0f;
        constexpr int kNumTicks = 13;
        for (int i = 0; i < kNumTicks; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(kNumTicks - 1);
            const float ty = slotTop + t * slotH;
            const bool major = (i == 0 || i == 6 || i == 12);
            const bool mid = (i == 3 || i == 9);
            const float tw = major ? 8.0f : (mid ? 6.0f : 4.0f);
            g.setColour(major ? kTextPrimary.withAlpha(0.44f) : kTextMuted.withAlpha(0.28f));
            g.fillRect(tickX, ty - 0.5f, tw, 1.0f);
        }

        g.setColour(kWell);
        g.fillRect(slotX, slotTop, slotW, slotH);
        g.setColour(kBorder);
        g.drawRect(slotX, slotTop, slotW, slotH, 1.0f);

        const float clampedPos = juce::jlimit(slotTop, slotBot, sliderPos);
        const float fillH = slotBot - clampedPos;
        if (fillH > 1.0f)
        {
            g.setColour(accentDimColour);
            g.fillRect(slotX + 1.0f, clampedPos, slotW - 2.0f, fillH);
        }

        const float capW = 24.0f;
        const float capH = 22.0f;
        const float capX = slotX + slotW * 0.5f - capW * 0.5f;
        const float capY = juce::jlimit(slotTop - 3.0f, slotBot - capH + 3.0f, clampedPos - capH * 0.5f);
        const juce::Rectangle<float> cap(capX, capY, capW, capH);

        g.setColour(kShadowDense);
        g.fillRect(cap.translated(0.0f, 2.0f));

        g.setColour(juce::Colour(0xff252c38));
        g.fillRoundedRectangle(cap, 2.0f);

        g.setColour(kHighlightTop);
        g.drawHorizontalLine(static_cast<int>(capY + 1.0f), capX + 1.5f, cap.getRight() - 1.5f);

        const float midCapY = cap.getCentreY();
        g.setColour(isDragging ? accentBrightColour : accentColour);
        g.fillRect(capX + 1.0f, midCapY - 1.0f, capW - 2.0f, 2.0f);

        g.setColour(isDragging ? accentColour : juce::Colour(0xff49576b));
        g.drawRoundedRectangle(cap, 2.0f, 1.0f);
        return;
    }

    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
        return;
    }

    const float fx = static_cast<float>(x);
    const float fw = static_cast<float>(width);
    const float trackH = 4.0f;
    const float trackY = static_cast<float>(y) + static_cast<float>(height) * 0.58f - trackH * 0.5f;

    const int hTicks = juce::jmax(8, static_cast<int>(fw / 8.0f));
    for (int i = 0; i <= hTicks; ++i)
    {
        const float tx = fx + (fw * static_cast<float>(i)) / static_cast<float>(hTicks);
        const bool major = (i % 4 == 0);
        g.setColour(major ? kTextPrimary.withAlpha(0.38f) : kTextMuted.withAlpha(0.24f));
        g.drawVerticalLine(static_cast<int>(tx), trackY - (major ? 6.0f : 4.0f), trackY - 2.0f);
    }

    g.setColour(kWell);
    g.fillRect(fx, trackY, fw, trackH);
    g.setColour(kBorder);
    g.drawRect(fx, trackY, fw, trackH, 1.0f);

    const float fillW = juce::jlimit(0.0f, fw, sliderPos - fx);
    g.setColour(accentDimColour);
    g.fillRect(fx + 1.0f, trackY + 1.0f, juce::jmax(0.0f, fillW - 1.0f), trackH - 2.0f);

    const float capW = 12.0f;
    const float capH = 18.0f;
    const float capX = juce::jlimit(fx, fx + fw - capW, sliderPos - capW * 0.5f);
    const float capY = trackY + trackH * 0.5f - capH * 0.5f;
    const juce::Rectangle<float> cap(capX, capY, capW, capH);

    g.setColour(kShadowDense);
    g.fillRect(cap.translated(0.0f, 2.0f));

    g.setColour(juce::Colour(0xff2c3544));
    g.fillRoundedRectangle(cap, 2.0f);

    const float midCapX = cap.getCentreX();
    g.setColour(isDragging ? accentBrightColour : accentColour);
    g.fillRect(midCapX - 1.0f, capY + 2.0f, 2.0f, capH - 4.0f);

    g.setColour(isDragging ? accentColour : juce::Colour(0xff4a586c));
    g.drawRoundedRectangle(cap, 2.0f, 1.0f);
}

juce::Font StudioLookAndFeel::getTextButtonFont(juce::TextButton&, int)
{
    return juce::Font(juce::FontOptions(11.0f).withStyle("Bold"));
}

juce::Font StudioLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return juce::Font(juce::FontOptions(11.5f));
}
