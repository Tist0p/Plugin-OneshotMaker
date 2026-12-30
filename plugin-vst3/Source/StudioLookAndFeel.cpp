#include "StudioLookAndFeel.h"
#include "VectorIcons.h"
#include <cmath>

namespace
{
    void drawNamedIcon(juce::Graphics& g, const juce::String& name,
                       juce::Rectangle<float> r, juce::Colour c)
    {
        if (name == "play")      VectorIcons::drawPlay(g, r, c);
        else if (name == "stop") VectorIcons::drawStop(g, r, c);
        else if (name == "loop") VectorIcons::drawLoop(g, r, c);
        else if (name == "prev") VectorIcons::drawChevronLeft(g, r, c);
        else if (name == "next") VectorIcons::drawChevronRight(g, r, c);
        else if (name == "undo") VectorIcons::drawUndo(g, r, c);
        else if (name == "redo") VectorIcons::drawRedo(g, r, c);
        else if (name == "dice") VectorIcons::drawDice(g, r, c);
        else if (name == "reset") VectorIcons::drawReset(g, r, c);
        else if (name == "export") VectorIcons::drawExport(g, r, c);
        else if (name == "drag") VectorIcons::drawDragGrip(g, r, c);
        else if (name == "sun")  VectorIcons::drawSun(g, r, c);
        else if (name == "moon") VectorIcons::drawMoon(g, r, c);
        else if (name == "gear") VectorIcons::drawGear(g, r, c);
        else if (name == "book") VectorIcons::drawBook(g, r, c);
        else if (name == "batch") VectorIcons::drawBatch(g, r, c);
        else if (name == "reverse") VectorIcons::drawReverse(g, r, c);
        else if (name == "scissors") VectorIcons::drawScissors(g, r, c);
    }
} // namespace

StudioLookAndFeel::StudioLookAndFeel()
{
    applyPaletteColours();
}

void StudioLookAndFeel::setTheme(StudioThemeId id)
{
    themeId = id;
    palette = StudioTheme::getPalette(id);
    applyPaletteColours();
}

void StudioLookAndFeel::setAccentColour(juce::Colour accent, juce::Colour bright, juce::Colour dim)
{
    accentColour = accent;
    accentBrightColour = bright;
    accentDimColour = dim;
    applyPaletteColours();
}

void StudioLookAndFeel::applyPaletteColours()
{
    const bool isLight = (themeId == StudioThemeId::LightLab);
    const juce::Colour activeText = isLight ? palette.textPrimary : accentBrightColour;
    const juce::Colour inputBg = isLight ? palette.wellAlt : palette.well;

    setColour(juce::ResizableWindow::backgroundColourId, palette.canvas);
    setColour(juce::Label::textColourId, palette.textPrimary);
    setColour(juce::TextButton::textColourOffId, palette.textPrimary);
    setColour(juce::TextButton::textColourOnId, activeText);
    setColour(juce::ComboBox::backgroundColourId, inputBg);
    setColour(juce::ComboBox::textColourId, palette.textPrimary);
    setColour(juce::ComboBox::outlineColourId, palette.borderStrong);
    setColour(juce::ComboBox::arrowColourId, accentColour);
    setColour(juce::PopupMenu::backgroundColourId, palette.chassis);
    setColour(juce::PopupMenu::textColourId, palette.textPrimary);
    setColour(juce::PopupMenu::headerTextColourId, palette.textMuted);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accentColour.interpolatedWith(palette.chassis, isLight ? 0.80f : 0.72f));
    setColour(juce::PopupMenu::highlightedTextColourId, activeText);
    setColour(juce::TextEditor::backgroundColourId, inputBg);
    setColour(juce::TextEditor::textColourId, palette.textPrimary);
    setColour(juce::TextEditor::outlineColourId, palette.border);
    setColour(juce::TextEditor::focusedOutlineColourId, accentColour);
    setColour(juce::TextEditor::highlightColourId, accentColour.withAlpha(0.28f));
    setColour(juce::TextEditor::highlightedTextColourId, palette.textPrimary);
    setColour(juce::CaretComponent::caretColourId, accentColour);
    setColour(juce::Slider::textBoxBackgroundColourId, inputBg);
    setColour(juce::Slider::textBoxOutlineColourId, palette.border);
    setColour(juce::Slider::textBoxTextColourId, isLight ? palette.textPrimary : accentColour);
    setColour(juce::Slider::textBoxHighlightColourId, accentColour.withAlpha(0.25f));
    setColour(juce::ScrollBar::backgroundColourId, palette.canvas);
    setColour(juce::ScrollBar::thumbColourId, palette.borderStrong);
    setColour(juce::AlertWindow::backgroundColourId, palette.chassis);
    setColour(juce::AlertWindow::textColourId, palette.textPrimary);
    setColour(juce::AlertWindow::outlineColourId, palette.borderStrong);
    setColour(juce::TooltipWindow::backgroundColourId, palette.chassis);
    setColour(juce::TooltipWindow::textColourId, palette.textPrimary);
    setColour(juce::TooltipWindow::outlineColourId, palette.borderStrong);
}

void StudioLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                             const juce::Colour&,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    const bool isLight = (themeId == StudioThemeId::LightLab);
    const float yShift = shouldDrawButtonAsDown ? 1.0f : 0.0f;
    auto raw = button.getLocalBounds().toFloat().reduced(0.5f);
    auto shadowRect = raw.withTrimmedTop(1.5f);
    auto cap = raw.withTrimmedBottom(shouldDrawButtonAsDown ? 0.5f : 1.0f).translated(0.0f, yShift);

    const bool isActiveAccent = button.getToggleState()
        || button.getProperties().getWithDefault("ledActive", false);
    const bool isPrimary = button.getProperties().getWithDefault("hwPrimary", false);
    const bool isOk = button.getProperties().getWithDefault("hwOk", false);
    const bool isGhost = button.getProperties().getWithDefault("hwGhost", false);
    const bool isPlayIcon = button.getProperties().getWithDefault("hwPlayIcon", false);
    const bool hasTabPip = button.getProperties().contains("tabAccentRgb");
    const juce::Colour tabPipCol = hasTabPip
        ? juce::Colour(static_cast<uint32_t>(static_cast<juce::int64>(button.getProperties()["tabAccentRgb"])))
        : accentColour;
    const bool lit = isActiveAccent || isPrimary || shouldDrawButtonAsDown;

    if (!button.isEnabled())
        g.setOpacity(0.38f);

    if (isGhost && !lit && !shouldDrawButtonAsHighlighted)
        return;

    // Dense short directional drop shadow (no diffuse glow)
    if (!isGhost)
    {
        g.setColour(palette.shadowDense);
        g.fillRoundedRectangle(shadowRect, 2.0f);
    }

    juce::Colour fillCol = palette.plate;
    if (isOk)
        fillCol = isLight ? juce::Colour(0xffcde8db) : juce::Colour(0xff162a22);
    else if (isPrimary)
        fillCol = palette.plate.interpolatedWith(accentColour, isLight ? 0.24f : 0.26f);
    else if (isActiveAccent)
        fillCol = palette.chassis.interpolatedWith(accentColour, isLight ? 0.20f : 0.20f);

    if (shouldDrawButtonAsDown)
        fillCol = fillCol.darker(isLight ? 0.08f : 0.18f);
    else if (shouldDrawButtonAsHighlighted)
        fillCol = isLight ? fillCol.brighter(0.25f) : fillCol.brighter(0.08f);

    g.setColour(fillCol);
    g.fillRoundedRectangle(cap, 2.0f);

    // Directional 1px top highlight bevel
    g.setColour(shouldDrawButtonAsDown ? palette.bevelLight.withMultipliedAlpha(0.25f) : palette.bevelLight);
    g.drawHorizontalLine(static_cast<int>(cap.getY() + 1.0f), cap.getX() + 1.5f, cap.getRight() - 1.5f);

    // Crisp hairline border
    juce::Colour borderCol = palette.borderStrong;
    if (isOk)
        borderCol = palette.ok.withAlpha(0.90f);
    else if (lit)
        borderCol = (hasTabPip && !isPrimary ? tabPipCol : accentColour).withAlpha(shouldDrawButtonAsDown ? 0.95f : 0.80f);
    else if (shouldDrawButtonAsHighlighted)
        borderCol = hasTabPip ? tabPipCol.withAlpha(0.65f) : palette.textMuted;

    g.setColour(borderCol);
    g.drawRoundedRectangle(cap, 2.0f, 1.0f);

    // Hardware slit indicator on category tabs
    if (!isPlayIcon && hasTabPip && cap.getWidth() >= 60.0f)
    {
        const float ledW = 6.0f;
        const float ledH = 3.0f;
        const float ledX = cap.getX() + 6.0f;
        const float ledY = cap.getCentreY() - ledH * 0.5f;
        const juce::Colour ledCol = isOk ? palette.ok : tabPipCol;

        g.setColour(lit ? ledCol : ledCol.withAlpha(isLight ? 0.55f : 0.48f));
        g.fillRect(ledX, ledY, ledW, ledH);
        if (!lit)
        {
            g.setColour(palette.borderStrong.withAlpha(0.6f));
            g.drawRect(ledX, ledY, ledW, ledH, 0.7f);
        }
    }
}

void StudioLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                       bool, bool shouldDrawButtonAsDown)
{
    const bool isLight = (themeId == StudioThemeId::LightLab);
    const float yShift = shouldDrawButtonAsDown ? 1.0f : 0.0f;
    const bool isActiveAccent = button.getToggleState()
        || button.getProperties().getWithDefault("ledActive", false);
    const bool isPrimary = button.getProperties().getWithDefault("hwPrimary", false);
    const bool isOk = button.getProperties().getWithDefault("hwOk", false);
    const bool isPlayIcon = button.getProperties().getWithDefault("hwPlayIcon", false);
    const juce::String iconName = button.getProperties().getWithDefault("hwIcon", "").toString();
    const bool hasTabPip = button.getProperties().contains("tabAccentRgb");
    const bool lit = isActiveAccent || isPrimary || shouldDrawButtonAsDown;

    juce::Colour textCol = palette.textPrimary;
    if (isOk)
        textCol = isLight ? juce::Colour(0xff145c3f) : juce::Colour(0xff8be0b8);
    else if (lit)
        textCol = isLight ? palette.textPrimary : accentBrightColour;
    if (!button.isEnabled())
        textCol = textCol.withAlpha(0.42f);

    auto area = button.getLocalBounds().toFloat().withTrimmedBottom(1.0f).translated(0.0f, yShift);

    if (isPlayIcon)
    {
        VectorIcons::drawPlay(g, area, lit ? (isLight ? accentColour : accentBrightColour) : textCol);
        return;
    }

    if (iconName.isNotEmpty() && button.getButtonText().isEmpty())
    {
        drawNamedIcon(g, iconName, area, textCol);
        return;
    }

    g.setFont(getTextButtonFont(button, button.getHeight()));
    g.setColour(textCol);

    if (iconName.isNotEmpty())
    {
        const auto iconRect = area.removeFromLeft(22.0f).reduced(2.0f, 3.0f);
        drawNamedIcon(g, iconName, iconRect, textCol);
        area = area.withTrimmedRight(4.0f);
        g.drawFittedText(button.getButtonText(), area.toNearestInt(), juce::Justification::centredLeft, 1);
        return;
    }

    if (hasTabPip && area.getWidth() >= 60.0f)
        area = area.withTrimmedLeft(15.0f).withTrimmedRight(4.0f);
    else
        area = area.reduced(4.0f, 0.0f);

    g.drawFittedText(button.getButtonText(), area.toNearestInt(), juce::Justification::centred, 1);
}

void StudioLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool,
                                     int, int, int, int, juce::ComboBox& box)
{
    const bool isLight = (themeId == StudioThemeId::LightLab);
    const auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f,
                                               static_cast<float>(height) - 1.0f);
    g.setColour(isLight ? palette.wellAlt : palette.well);
    g.fillRoundedRectangle(bounds, 2.0f);

    g.setColour(palette.bevelDark.withMultipliedAlpha(isLight ? 0.35f : 0.8f));
    g.drawHorizontalLine(1, 2.0f, static_cast<float>(width) - 2.0f);

    g.setColour(box.hasKeyboardFocus(true) ? accentColour : palette.borderStrong);
    g.drawRoundedRectangle(bounds, 2.0f, 1.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(width) - 11.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(cx - 3.2f, cy - 1.6f, cx + 3.2f, cy - 1.6f, cx, cy + 2.4f);
    g.setColour(accentColour.withAlpha(0.90f));
    g.fillPath(arrow);
}

void StudioLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    const auto bounds = juce::Rectangle<int>(0, 0, width, height);
    g.setColour(palette.chassis);
    g.fillRect(bounds);
    StudioTheme::paintSurfaceGrain(g, bounds, themeId);
    g.setColour(palette.borderStrong);
    g.drawRect(bounds.toFloat().reduced(0.5f), 1.0f);
}

void StudioLookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                                          bool isSeparator, bool isActive, bool isHighlighted,
                                          bool isTicked, bool hasSubMenu,
                                          const juce::String& text, const juce::String& shortcutKeyText,
                                          const juce::Drawable* icon, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        auto r = area.reduced(8, 0).withSizeKeepingCentre(area.getWidth() - 16, 1);
        g.setColour(palette.border);
        g.fillRect(r);
        return;
    }

    auto r = area.reduced(2, 1);
    if (isHighlighted && isActive)
    {
        g.setColour(accentColour.interpolatedWith(palette.chassis, themeId == StudioThemeId::LightLab ? 0.78f : 0.70f));
        g.fillRect(r);
        g.setColour(accentColour);
        g.fillRect(r.getX(), r.getY(), 2, r.getHeight());
    }

    juce::Colour tc = textColour != nullptr ? *textColour : palette.textPrimary;
    if (!isActive)
        tc = palette.textMuted.withAlpha(0.55f);
    else if (isHighlighted || isTicked)
        tc = (themeId == StudioThemeId::LightLab) ? palette.textPrimary : accentBrightColour;

    g.setColour(tc);
    g.setFont(getPopupMenuFont());

    auto textArea = r.reduced(8, 0);
    if (isTicked)
    {
        g.setColour(accentColour);
        g.fillRect(textArea.getX() - 4, textArea.getCentreY() - 2, 4, 4);
        g.setColour(tc);
    }
    if (icon != nullptr)
    {
        icon->drawWithin(g, textArea.removeFromLeft(18).toFloat(), juce::RectanglePlacement::centred, 1.0f);
        textArea.removeFromLeft(4);
    }
    if (hasSubMenu)
    {
        const auto arrow = textArea.removeFromRight(12).toFloat();
        VectorIcons::drawChevronRight(g, arrow, tc);
    }
    if (shortcutKeyText.isNotEmpty())
    {
        g.setFont(StudioTheme::makeMono(10.0f));
        g.setColour(palette.textMuted);
        g.drawText(shortcutKeyText, textArea.removeFromRight(64), juce::Justification::centredRight, false);
        g.setColour(tc);
        g.setFont(getPopupMenuFont());
    }

    g.drawFittedText(text, textArea, juce::Justification::centredLeft, 1);
}

void StudioLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPosProportional, float rotaryStartAngle,
                                         float rotaryEndAngle, juce::Slider& slider)
{
    const bool isLight = (themeId == StudioThemeId::LightLab);
    const bool isDragging = slider.isMouseButtonDown();
    const bool isHover = slider.isMouseOver();
    const bool isLocked = slider.getProperties().getWithDefault("knobLocked", false);

    const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float radius = juce::jmax(12.0f, juce::jmin(static_cast<float>(width), static_cast<float>(height)) * 0.42f);
    const float arcRadius = radius + 4.0f;

    const float clamped = juce::jlimit(0.0f, 1.0f, sliderPosProportional);
    const float angle = rotaryStartAngle + clamped * (rotaryEndAngle - rotaryStartAngle);

    // 1. Background track arc & calibrated radial ticks
    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(palette.borderStrong.withAlpha(isLight ? 0.65f : 0.72f));
    g.strokePath(bgArc, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    // Tiny silkscreen tick marks outside arc
    constexpr int kTicks = 9;
    for (int i = 0; i < kTicks; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(kTicks - 1);
        const float ta = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
        const bool major = (i == 0 || i == 4 || i == 8);
        const float r0 = arcRadius + 2.5f;
        const float r1 = r0 + (major ? 3.5f : 2.0f);
        g.setColour(major ? palette.textMuted.withAlpha(0.75f) : palette.textMuted.withAlpha(0.32f));
        g.drawLine(cx + std::sin(ta) * r0, cy - std::cos(ta) * r0,
                   cx + std::sin(ta) * r1, cy - std::cos(ta) * r1, major ? 1.1f : 0.8f);
    }

    // 2. Active progression arc
    if (clamped > 0.005f)
    {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(isLocked ? palette.warn : (isDragging ? accentBrightColour : accentColour));
        g.strokePath(valArc, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }

    // 3. Short directional hardware drop shadow beneath knob body
    g.setColour(palette.shadowDense);
    g.fillEllipse(cx - radius, cy - radius + 2.2f, radius * 2.0f, radius * 2.0f);

    // 4. Machined knurled outer collar
    constexpr int kKnurls = 20;
    const float collarR = radius;
    g.setColour(isLight ? juce::Colour(0xff2c313a) : juce::Colour(0xff101318));
    g.fillEllipse(cx - collarR, cy - collarR, collarR * 2.0f, collarR * 2.0f);

    for (int i = 0; i < kKnurls; ++i)
    {
        const float ka = angle + static_cast<float>(i) * juce::MathConstants<float>::twoPi / static_cast<float>(kKnurls);
        const float kx0 = cx + std::sin(ka) * (collarR - 2.2f);
        const float ky0 = cy - std::cos(ka) * (collarR - 2.2f);
        const float kx1 = cx + std::sin(ka) * collarR;
        const float ky1 = cy - std::cos(ka) * collarR;
        g.setColour(isLight ? juce::Colour(0x40ffffff) : juce::Colour(0x28dce6f2));
        g.drawLine(kx0, ky0, kx1, ky1, 0.9f);
    }

    // 5. Recessed inner machined cap with subtle top-lit radial gradient
    const float capR = radius * 0.78f;
    const juce::Colour capTop = isLight ? juce::Colour(0xff3e4550) : juce::Colour(0xff2b3340);
    const juce::Colour capBot = isLight ? juce::Colour(0xff22262e) : juce::Colour(0xff171c23);
    juce::ColourGradient grad(capTop, cx - capR * 0.3f, cy - capR * 0.65f,
                              capBot, cx + capR * 0.3f, cy + capR * 0.75f, false);
    g.setGradientFill(grad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    // Thin rim highlight
    g.setColour(isDragging ? accentColour : (isHover ? palette.textMuted : juce::Colour(0x28ffffff)));
    g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 1.0f);

    // 6. Crisp engraved radial pointer line
    const float ptrIn = capR * 0.22f;
    const float ptrOut = capR * 0.94f;
    const juce::Colour ptrCol = isLocked ? palette.warn : (isDragging ? accentBrightColour : accentColour);
    g.setColour(ptrCol);
    g.drawLine(cx + std::sin(angle) * ptrIn, cy - std::cos(angle) * ptrIn,
               cx + std::sin(angle) * ptrOut, cy - std::cos(angle) * ptrOut, 2.1f);

    // Tiny center detent pin
    g.setColour(isLight ? juce::Colour(0x38ffffff) : juce::Colour(0x1fdce6f2));
    g.fillEllipse(cx - 1.5f, cy - 1.5f, 3.0f, 3.0f);
}

void StudioLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float, float,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const bool isDragging = slider.isMouseButtonDown();
    const bool isLight = (themeId == StudioThemeId::LightLab);
    const juce::Colour slotBg = isLight ? juce::Colour(0xffc7ccd3) : palette.well;

    if (style == juce::Slider::LinearVertical)
    {
        const bool isLocked = static_cast<bool>(slider.getProperties().getWithDefault("knobLocked", false));
        const juce::Colour activeCol = isLocked ? palette.warn : (isDragging ? accentBrightColour : accentColour);
        const float slotW = 5.0f;
        const float slotX = static_cast<float>(x) + static_cast<float>(width) * 0.5f - slotW * 0.5f;
        const float slotTop = static_cast<float>(y) + 7.0f;
        const float slotBot = static_cast<float>(y + height) - 7.0f;
        const float slotH = juce::jmax(18.0f, slotBot - slotTop);

        // Calibrated silkscreen tick marks flanking both sides of the fader slot
        constexpr int kTicks = 9;
        for (int i = 0; i < kTicks; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(kTicks - 1);
            const bool major = (i == 0 || i == 4 || i == 8);
            const float ty = slotTop + t * slotH;
            const float tickLen = major ? 7.0f : 4.0f;
            g.setColour(major ? palette.textMuted.withAlpha(0.75f) : palette.textMuted.withAlpha(0.32f));
            g.drawHorizontalLine(static_cast<int>(ty), slotX - 4.0f - tickLen, slotX - 4.0f);
            g.drawHorizontalLine(static_cast<int>(ty), slotX + slotW + 4.0f, slotX + slotW + 4.0f + tickLen);
        }

        // Recessed slot track
        g.setColour(slotBg);
        g.fillRoundedRectangle(slotX, slotTop, slotW, slotH, 1.0f);
        g.setColour(palette.borderStrong);
        g.drawRoundedRectangle(slotX, slotTop, slotW, slotH, 1.0f, 1.0f);

        const float clampedPos = juce::jlimit(slotTop, slotBot, sliderPos);
        g.setColour(activeCol.withAlpha(isDragging ? 0.95f : 0.78f));
        g.fillRect(slotX + 1.0f, clampedPos, slotW - 2.0f, juce::jmax(0.0f, slotBot - clampedPos));

        // Tactile hardware fader cap with engraved horizontal slit
        const juce::Rectangle<float> cap(slotX - 9.5f, clampedPos - 6.0f, slotW + 19.0f, 12.0f);
        g.setColour(palette.shadowDense);
        g.fillRect(cap.translated(0.0f, 1.8f));
        g.setColour(isLight ? juce::Colour(0xff2c313a) : palette.plate);
        g.fillRoundedRectangle(cap, 1.5f);
        g.setColour(activeCol);
        g.fillRect(cap.getX() + 3.0f, cap.getCentreY() - 1.0f, cap.getWidth() - 6.0f, 2.0f);
        g.setColour(isDragging ? activeCol : palette.borderStrong);
        g.drawRoundedRectangle(cap, 1.5f, 1.0f);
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
    const float trackY = static_cast<float>(y) + static_cast<float>(height) * 0.56f - trackH * 0.5f;

    g.setColour(slotBg);
    g.fillRect(fx, trackY, fw, trackH);
    g.setColour(palette.border);
    g.drawRect(fx, trackY, fw, trackH, 1.0f);

    const float fillW = juce::jlimit(0.0f, fw, sliderPos - fx);
    g.setColour(accentColour.withAlpha(0.85f));
    g.fillRect(fx + 1.0f, trackY + 1.0f, juce::jmax(0.0f, fillW - 1.0f), trackH - 2.0f);

    const float capW = 10.0f;
    const float capH = 14.0f;
    const float capX = juce::jlimit(fx, fx + fw - capW, sliderPos - capW * 0.5f);
    const juce::Rectangle<float> cap(capX, trackY + trackH * 0.5f - capH * 0.5f, capW, capH);

    g.setColour(palette.shadowDense);
    g.fillRect(cap.translated(0.0f, 1.5f));
    g.setColour(isLight ? juce::Colour(0xff2c313a) : palette.plate);
    g.fillRoundedRectangle(cap, 1.5f);
    g.setColour(isDragging ? accentBrightColour : accentColour);
    g.fillRect(cap.getCentreX() - 0.8f, cap.getY() + 2.0f, 1.6f, cap.getHeight() - 4.0f);
    g.setColour(isDragging ? accentColour : palette.borderStrong);
    g.drawRoundedRectangle(cap, 1.5f, 1.0f);
}

void StudioLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar&,
                                      int x, int y, int width, int height,
                                      bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                                      bool isMouseOver, bool isMouseDown)
{
    g.setColour(palette.canvas);
    g.fillRect(x, y, width, height);
    if (thumbSize <= 0)
        return;

    juce::Rectangle<int> thumb = isScrollbarVertical
        ? juce::Rectangle<int>(x + 2, thumbStartPosition, juce::jmax(2, width - 4), thumbSize)
        : juce::Rectangle<int>(thumbStartPosition, y + 2, thumbSize, juce::jmax(2, height - 4));

    g.setColour((isMouseOver || isMouseDown) ? accentColour.withAlpha(0.75f) : palette.borderStrong);
    g.fillRect(thumb);
}

void StudioLookAndFeel::fillTextEditorBackground(juce::Graphics& g, int width, int height,
                                                 juce::TextEditor&)
{
    const bool isLight = (themeId == StudioThemeId::LightLab);
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(isLight ? palette.wellAlt : palette.well);
    g.fillRect(r);
    g.setColour(palette.bevelDark.withMultipliedAlpha(isLight ? 0.30f : 0.70f));
    g.drawHorizontalLine(1, 1.0f, r.getRight() - 1.0f);
}

void StudioLookAndFeel::drawTextEditorOutline(juce::Graphics& g, int width, int height,
                                              juce::TextEditor& textEditor)
{
    const auto r = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f,
                                          static_cast<float>(height) - 1.0f);
    const bool focused = textEditor.hasKeyboardFocus(true) && !textEditor.isReadOnly();
    g.setColour(focused ? accentColour : palette.borderStrong);
    g.drawRect(r, 1.0f);
}

juce::Rectangle<int> StudioLookAndFeel::getTooltipBounds(const juce::String& tipText,
                                                         juce::Point<int> screenPos,
                                                         juce::Rectangle<int> parentArea)
{
    const auto font = StudioTheme::makeSans(11.0f);
    const int w = juce::jmin(340, static_cast<int>(std::ceil(juce::GlyphArrangement::getStringWidth(font, tipText))) + 18);
    const int h = 24;
    return juce::Rectangle<int>(screenPos.x + 12, screenPos.y + 18, w, h).constrainedWithin(parentArea);
}

void StudioLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto r = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
    g.setColour(palette.chassis);
    g.fillRect(r);
    g.setColour(accentColour.withAlpha(0.7f));
    g.fillRect(0.0f, 0.0f, 2.0f, static_cast<float>(height));
    g.setColour(palette.borderStrong);
    g.drawRect(r, 1.0f);
    g.setColour(palette.textPrimary);
    g.setFont(StudioTheme::makeSans(11.0f));
    g.drawFittedText(text, 8, 0, width - 12, height, juce::Justification::centredLeft, 1);
}

juce::Font StudioLookAndFeel::getTextButtonFont(juce::TextButton&, int)
{
    return StudioTheme::makeDisplay(11.5f);
}

juce::Font StudioLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return StudioTheme::makeSans(11.5f, false);
}

juce::Font StudioLookAndFeel::getPopupMenuFont()
{
    return StudioTheme::makeSans(11.5f, false);
}

juce::Font StudioLookAndFeel::getLabelFont(juce::Label& l)
{
    return l.getFont().withTypefaceStyle(l.getFont().getTypefaceStyle());
}
