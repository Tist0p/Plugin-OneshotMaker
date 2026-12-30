#pragma once

#include "MeterBridgeComponent.h"
#include "PluginProcessor.h"
#include "StudioLookAndFeel.h"
#include "VectorIcons.h"
#include "WaveformComponent.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <memory>

class DragToFlButton : public juce::TextButton
{
public:
    explicit DragToFlButton(std::function<void()> onStartDrag)
        : juce::TextButton("Glisser-Deposer vers FL Studio"),
          startDragCallback(std::move(onStartDrag))
    {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragTriggered = false;
        juce::TextButton::mouseDown(e);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!dragTriggered && e.getDistanceFromDragStart() > 4)
        {
            dragTriggered = true;
            if (startDragCallback)
                startDragCallback();
        }
    }

private:
    std::function<void()> startDragCallback;
    bool dragTriggered = false;
};

// Heavy-duty recessed analog vertical slide switch (Pro / Style — fixed width, zero layout shift!)
class VerticalModeToggleButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit VerticalModeToggleButton(std::function<void(bool)> onToggled,
                                        juce::String topLbl = "PRO",
                                        juce::String botLbl = "STYLE",
                                        juce::String tip = "Basculer entre termes techniques (Pro) et controles contextuels (Style)")
        : toggleCallback(std::move(onToggled)),
          topLabel(std::move(topLbl)),
          bottomLabel(std::move(botLbl))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip(std::move(tip));
    }

    void setStyleMode(bool isStyle)
    {
        if (styleMode != isStyle)
        {
            styleMode = isStyle;
            repaint();
        }
    }

    void setAccentColour(juce::Colour accent, juce::Colour bright)
    {
        accentColour = accent;
        accentBrightColour = bright;
        repaint();
    }

    bool isStyleMode() const noexcept { return styleMode; }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const juce::Colour accent       = accentColour;
        const juce::Colour accentBright = accentBrightColour;

        // Compact height adapts smoothly when placed inside header row2 (44px) or row1+2 (60px)
        const float housingW = 24.0f;
        const float housingH = juce::jlimit(26.0f, 40.0f, bounds.getHeight() - 19.0f);
        const float housingX = (bounds.getWidth() - housingW) * 0.5f;
        const float housingY = 1.0f;
        const juce::Rectangle<float> housing(housingX, housingY, housingW, housingH);

        g.setColour(juce::Colour(0xff0e1116));
        g.fillRoundedRectangle(housing, 2.0f);
        g.setColour(juce::Colour(0xff2b3340));
        g.drawRoundedRectangle(housing.reduced(0.5f), 2.0f, 1.0f);

        // Sliding ridged dark actuator block (top = topLabel, bottom = bottomLabel)
        const float actW = housingW - 4.0f;
        const float actH = juce::jlimit(11.0f, 16.0f, housingH * 0.40f);
        const float actX = housingX + 2.0f;
        const float actY = styleMode ? (housing.getBottom() - actH - 2.0f) : (housingY + 2.0f);
        const juce::Rectangle<float> act(actX, actY, actW, actH);

        g.setColour(juce::Colour(0xff242b36));
        g.fillRoundedRectangle(act, 1.0f);
        g.setColour(juce::Colour(0x14dae8f5));
        g.drawHorizontalLine(static_cast<int>(actY + 1.0f), actX + 1.0f, act.getRight() - 1.0f);

        // Tactile horizontal grip ridges
        g.setColour(juce::Colour(0x1fdaebf5));
        const int ridgeCount = actH >= 14.0f ? 3 : 2;
        for (int r = 0; r < ridgeCount; ++r)
        {
            const float ry = actY + (actH >= 14.0f ? 4.0f : 3.5f) + static_cast<float>(r) * 4.0f;
            g.drawHorizontalLine(static_cast<int>(ry), actX + 3.0f, act.getRight() - 3.0f);
        }

        g.setColour(styleMode ? accent.withAlpha(0.75f) : juce::Colour(0xff3a4556));
        g.drawRoundedRectangle(act, 1.0f, 1.0f);

        // Fixed-width engraved legend tag underneath (NEVER shifts header layout!)
        const juce::Rectangle<float> tag(0.0f, housing.getBottom() + 3.0f, bounds.getWidth(), 14.0f);
        g.setColour(juce::Colour(0xff0e1116));
        g.fillRoundedRectangle(tag, 2.0f);
        g.setColour(juce::Colour(0xff2b3340));
        g.drawRoundedRectangle(tag.reduced(0.5f), 2.0f, 1.0f);

        // Crisp rectangular LED indicator slit (zero diffuse bloom)
        const float ledX = tag.getX() + 4.0f;
        const float ledY = tag.getCentreY() - 2.0f;
        if (styleMode)
        {
            g.setColour(accentBright);
            g.fillRect(ledX, ledY, 5.0f, 4.0f);
        }
        else
        {
            g.setColour(juce::Colour(0xff161a21));
            g.fillRect(ledX, ledY, 5.0f, 4.0f);
            g.setColour(accent.withAlpha(0.45f));
            g.drawRect(ledX, ledY, 5.0f, 4.0f, 0.8f);
        }

        g.setColour(styleMode ? accentBright : juce::Colour(0xffdce4ee));
        g.setFont(juce::Font(juce::FontOptions(8.5f).withStyle("Bold")));
        g.drawText(styleMode ? bottomLabel : topLabel,
                   tag.withTrimmedLeft(10.0f).withTrimmedRight(2.0f),
                   juce::Justification::centred,
                   false);
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        styleMode = !styleMode;
        repaint();
        if (toggleCallback)
            toggleCallback(styleMode);
    }

private:
    std::function<void(bool)> toggleCallback;
    juce::String topLabel;
    juce::String bottomLabel;
    bool styleMode = false;
    juce::Colour accentColour       { 0xff5cb8ff };
    juce::Colour accentBrightColour { 0xffb3ddff };
};

// 4-position rotary selector knob for Tail Shape with HARD mechanical end stops
// Top-arc order (clockwise): Tight (0, -124°) -> Round (1, -38°) -> Boomy (2, +38°) -> Gated (3, +124°)
// Cannot wrap underneath between Tight and Gated!
class TailRotaryKnob : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit TailRotaryKnob(std::function<void(int)> onShapeSelected)
        : selectCallback(std::move(onShapeSelected))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip("Tourner au-dessus entre Tight, Round, Boomy et Gated (butee mecanique en bas)");
    }

    void setShapeIndex(int idx)
    {
        const int clamped = juce::jlimit(0, 3, idx);
        if (shapeIndex != clamped)
        {
            shapeIndex = clamped;
            repaint();
        }
    }

    void setAccentColour(juce::Colour accent, juce::Colour bright)
    {
        accentColour = accent;
        accentBrightColour = bright;
        repaint();
    }

    int getShapeIndex() const noexcept { return shapeIndex; }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const juce::Colour accent       = accentColour;
        const juce::Colour accentBright = accentBrightColour;

        // Recessed square sub-panel plate
        g.setColour(juce::Colour(0xff101318));
        g.fillRoundedRectangle(bounds.reduced(0.5f), 2.0f);
        g.setColour(juce::Colour(0xff2b3340));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 2.0f, 1.0f);
        g.setColour(juce::Colour(0x14dae8f5));
        g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + 2.0f, bounds.getRight() - 2.0f);

        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float knobR = 24.0f;

        // Visible top-arc travel track + hard end-stop ticks (forbidden bottom dead zone)
        juce::Path arcTrack;
        arcTrack.addCentredArc(cx, cy, knobR + 7.5f, knobR + 7.5f, 0.0f, -2.18f, 2.18f, true);
        g.setColour(juce::Colour(0xff3a4556));
        g.strokePath(arcTrack, juce::PathStrokeType(1.5f));

        for (float endAng : { -2.18f, 2.18f })
        {
            const float sx1 = cx + std::sin(endAng) * (knobR + 4.5f);
            const float sy1 = cy - std::cos(endAng) * (knobR + 4.5f);
            const float sx2 = cx + std::sin(endAng) * (knobR + 10.5f);
            const float sy2 = cy - std::cos(endAng) * (knobR + 10.5f);
            g.setColour(accent.withAlpha(0.70f));
            g.drawLine(sx1, sy1, sx2, sy2, 1.5f);
        }

        // 4 clickable boxy analog quadrant label buttons
        struct Slot { int idx; const char* name; juce::Rectangle<float> rect; float angleRad; };
        const std::array<Slot, 4> slots = {{
            { 1, "Round", getQuadRect(bounds, 0), -0.66f },
            { 2, "Boomy", getQuadRect(bounds, 1),  0.66f },
            { 0, "Tight", getQuadRect(bounds, 2), -2.16f },
            { 3, "Gated", getQuadRect(bounds, 3),  2.16f }
        }};

        float activeAngle = -2.16f;
        for (const auto& s : slots)
        {
            const bool active = (shapeIndex == s.idx);
            if (active)
                activeAngle = s.angleRad;

            auto pill = s.rect;
            g.setColour(juce::Colour(0x850a0c10));
            g.fillRoundedRectangle(pill.translated(0.0f, 1.5f), 2.0f);

            const juce::Colour activeBg = juce::Colour(0xff141921).interpolatedWith(accent, 0.20f);
            g.setColour(active ? activeBg : juce::Colour(0xff1c212a));
            g.fillRoundedRectangle(pill, 2.0f);
            g.setColour(juce::Colour(0x14dae8f5));
            g.drawHorizontalLine(static_cast<int>(pill.getY() + 1.0f), pill.getX() + 2.0f, pill.getRight() - 2.0f);

            g.setColour(active ? accent.withAlpha(0.70f) : juce::Colour(0xff2b3340));
            g.drawRoundedRectangle(pill, 2.0f, 1.0f);

            // Crisp rectangular LED slit (zero glow)
            const float ledX = pill.getX() + 6.0f;
            const float ledY = pill.getCentreY() - 2.0f;
            if (active)
            {
                g.setColour(accentBright);
                g.fillRect(ledX, ledY, 7.0f, 4.0f);
            }
            else
            {
                g.setColour(juce::Colour(0xff0e1116));
                g.fillRect(ledX, ledY, 7.0f, 4.0f);
                g.setColour(juce::Colour(0xff3a4556));
                g.drawRect(ledX, ledY, 7.0f, 4.0f, 0.8f);
            }

            g.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
            g.setColour(active ? accentBright : juce::Colour(0xff8592a3));
            g.drawText(s.name, pill.withTrimmedLeft(15.0f).withTrimmedRight(3.0f),
                       juce::Justification::centred, false);
        }

        // Dense short shadow + matte anodized rotary dial body
        g.setColour(juce::Colour(0x990a0c10));
        g.fillEllipse(cx - knobR - 1.5f, cy - knobR + 1.0f, (knobR + 1.5f) * 2.0f, (knobR + 1.5f) * 2.0f);

        juce::ColourGradient knobGrad(juce::Colour(0xff28303c), cx - knobR * 0.35f, cy - knobR * 0.45f,
                                      juce::Colour(0xff101318), cx + knobR * 0.7f, cy + knobR * 0.7f, true);
        g.setGradientFill(knobGrad);
        g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);
        g.setColour(juce::Colour(0xff3a4556));
        g.drawEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

        g.setColour(juce::Colour(0xff161a21));
        g.fillEllipse(cx - 8.0f, cy - 8.0f, 16.0f, 16.0f);
        g.setColour(juce::Colour(0x14dae8f5));
        g.drawEllipse(cx - 8.0f, cy - 8.0f, 16.0f, 16.0f, 1.0f);

        // Sharp pointer notch (zero bloom)
        const float px1 = cx + std::sin(activeAngle) * 7.0f;
        const float py1 = cy - std::cos(activeAngle) * 7.0f;
        const float px2 = cx + std::sin(activeAngle) * (knobR - 3.5f);
        const float py2 = cy - std::cos(activeAngle) * (knobR - 3.5f);

        g.setColour(accentBright);
        g.drawLine(px1, py1, px2, py2, 2.0f);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragStartY = e.y;
        dragStartX = e.x;
        dragStartIndex = shapeIndex;
        draggingKnob = false;

        const auto bounds = getLocalBounds().toFloat();
        const float ptX = static_cast<float>(e.x);
        const float ptY = static_cast<float>(e.y);
        const int quadOrder[4] = { 1, 2, 0, 3 };
        for (int q = 0; q < 4; ++q)
        {
            if (getQuadRect(bounds, q).expanded(4.0f).contains(ptX, ptY))
            {
                selectShape(quadOrder[q]);
                dragStartY = -1;
                return;
            }
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragStartY < 0)
            return;

        if (std::abs(e.y - dragStartY) >= 5 || std::abs(e.x - dragStartX) >= 5)
            draggingKnob = true;
        if (!draggingKnob)
            return;

        const auto bounds = getLocalBounds().toFloat();
        const float dx = static_cast<float>(e.x) - bounds.getCentreX();
        const float dy = static_cast<float>(e.y) - bounds.getCentreY();
        const float dist = std::hypot(dx, dy);

        // Angular tracking along top arc ONLY (hard end stops at Tight=0 and Gated=3)
        if (dist >= 20.0f)
        {
            const float deg = std::atan2(dx, -dy) * (180.0f / juce::MathConstants<float>::pi);
            if (deg <= -82.0f)
                selectShape(0);
            else if (deg < 0.0f)
                selectShape(1);
            else if (deg <= 82.0f)
                selectShape(2);
            else
                selectShape(3);
            return;
        }

        // Clamped vertical drag fallback (no modulo wraparound!)
        const int step = (dragStartY - e.y) / 18;
        selectShape(juce::jlimit(0, 3, dragStartIndex + step));
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (dragStartY >= 0 && !draggingKnob)
        {
            // Click left half -> toward Tight (0), right half -> toward Gated (3) with hard stops!
            const bool clickedRight = static_cast<float>(e.x) >= static_cast<float>(getWidth()) * 0.5f;
            const int next = clickedRight ? juce::jmin(3, shapeIndex + 1) : juce::jmax(0, shapeIndex - 1);
            selectShape(next);
        }
        dragStartY = -1;
        draggingKnob = false;
    }

private:
    static juce::Rectangle<float> getQuadRect(const juce::Rectangle<float>& b, int q)
    {
        const float pillW = 66.0f;
        const float pillH = 22.0f;
        const float padX = 9.0f;
        const float padY = 9.0f;
        switch (q)
        {
            case 0:  return { b.getX() + padX, b.getY() + padY, pillW, pillH };
            case 1:  return { b.getRight() - padX - pillW, b.getY() + padY, pillW, pillH };
            case 2:  return { b.getX() + padX, b.getBottom() - padY - pillH, pillW, pillH };
            default: return { b.getRight() - padX - pillW, b.getBottom() - padY - pillH, pillW, pillH };
        }
    }

    void selectShape(int idx)
    {
        const int clamped = juce::jlimit(0, 3, idx);
        if (shapeIndex != clamped)
        {
            shapeIndex = clamped;
            repaint();
            if (selectCallback)
                selectCallback(clamped);
        }
    }

    std::function<void(int)> selectCallback;
    int shapeIndex = 0;
    int dragStartY = -1;
    int dragStartX = -1;
    int dragStartIndex = 0;
    bool draggingKnob = false;
    juce::Colour accentColour       { 0xff5cb8ff };
    juce::Colour accentBrightColour { 0xffb3ddff };
};

// Tiny analog padlock Lock button placed strictly beside each fader label and Tail knob
class LockPadlockButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LockPadlockButton(std::function<void(bool)> onToggled)
        : toggleCallback(std::move(onToggled))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip("Verrouiller ce parametre (protege lors de Generer / Random / XY)");
    }

    void setLocked(bool shouldBeLocked)
    {
        if (locked != shouldBeLocked)
        {
            locked = shouldBeLocked;
            repaint();
        }
    }

    void setAccentColour(juce::Colour accent, juce::Colour bright)
    {
        accentColour = accent;
        accentBrightColour = bright;
        repaint();
    }

    bool isLocked() const noexcept { return locked; }

    void paint(juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced(0.5f);
        const juce::Colour accent       = accentColour;
        const juce::Colour accentBright = accentBrightColour;
        const juce::Colour lockedBg     = juce::Colour(0xff141921).interpolatedWith(accent, 0.20f);

        g.setColour(locked ? lockedBg : juce::Colour(0xff101318));
        g.fillRoundedRectangle(b, 2.0f);
        g.setColour(locked ? accent.withAlpha(0.75f) : juce::Colour(0xff2b3340));
        g.drawRoundedRectangle(b, 2.0f, 1.0f);

        const float cx = b.getCentreX();
        const float cy = b.getCentreY();
        const juce::Colour strokeCol = locked ? accentBright : juce::Colour(0xff8592a3);

        // Shackle arc (slightly raised/open when unlocked)
        juce::Path shackle;
        const float shY = locked ? (cy - 0.8f) : (cy - 2.0f);
        shackle.addCentredArc(cx, shY, 2.6f, 2.8f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        if (locked)
        {
            shackle.startNewSubPath(cx - 2.6f, shY);
            shackle.lineTo(cx - 2.6f, cy + 0.6f);
            shackle.startNewSubPath(cx + 2.6f, shY);
            shackle.lineTo(cx + 2.6f, cy + 0.6f);
        }
        else
        {
            shackle.startNewSubPath(cx - 2.6f, shY);
            shackle.lineTo(cx - 2.6f, cy + 0.4f);
        }
        g.setColour(strokeCol);
        g.strokePath(shackle, juce::PathStrokeType(1.3f));

        // Lock body
        const juce::Rectangle<float> body(cx - 3.6f, cy + 0.2f, 7.2f, 5.2f);
        g.setColour(locked ? accent : juce::Colour(0xff1c212a));
        g.fillRoundedRectangle(body, 1.0f);
        g.setColour(strokeCol);
        g.drawRoundedRectangle(body, 1.0f, 0.9f);
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        locked = !locked;
        repaint();
        if (toggleCallback)
            toggleCallback(locked);
    }

private:
    std::function<void(bool)> toggleCallback;
    bool locked = false;
    juce::Colour accentColour       { 0xff5cb8ff };
    juce::Colour accentBrightColour { 0xffb3ddff };
};

// 2D Macro XY Pad (Sombre <-> Brillant / Sec <-> Long), default center (0.5, 0.5)
class MacroXyPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    MacroXyPad(std::function<void(float, float, bool)> onChange, std::function<void()> onReset)
        : changeCallback(std::move(onChange)), resetCallback(std::move(onReset))
    {
        setMouseCursor(juce::MouseCursor::CrosshairCursor);
        setTooltip("Macro Pad XY : glisser le point (double-clic pour recentrer)");
    }

    void setPosition(float nx, float ny)
    {
        posX = juce::jlimit(0.0f, 1.0f, nx);
        posY = juce::jlimit(0.0f, 1.0f, ny);
        repaint();
    }

    void setAccentColour(juce::Colour accent, juce::Colour bright)
    {
        accentColour = accent;
        accentBrightColour = bright;
        repaint();
    }

    float getPosX() const noexcept { return posX; }
    float getPosY() const noexcept { return posY; }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const juce::Colour accent       = accentColour;
        const juce::Colour accentBright = accentBrightColour;

        // Recessed matte sub-panel frame
        g.setColour(juce::Colour(0xff101318));
        g.fillRoundedRectangle(bounds.reduced(0.5f), 2.0f);
        g.setColour(juce::Colour(0xff2b3340));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 2.0f, 1.0f);
        g.setColour(juce::Colour(0x14dae8f5));
        g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + 2.0f, bounds.getRight() - 2.0f);

        const auto pad = bounds.reduced(10.0f, 18.0f).withTrimmedBottom(2.0f);

        // Header label inside plate
        g.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
        g.setColour(juce::Colour(0xff8592a3));
        g.drawText("MACRO XY", static_cast<int>(pad.getX()), 3, 90, 12, juce::Justification::centredLeft);
        g.setColour(accent);
        g.drawText(juce::String(juce::roundToInt(posX * 100.0f)) + "% / "
                       + juce::String(juce::roundToInt(posY * 100.0f)) + "%",
                   static_cast<int>(pad.getRight() - 90.0f), 3, 90, 12, juce::Justification::centredRight);

        // Inner oscilloscope well + crosshair grid
        g.setColour(juce::Colour(0xff0e1116));
        g.fillRoundedRectangle(pad, 2.0f);
        g.setColour(juce::Colour(0xff2b3340));
        g.drawRoundedRectangle(pad, 2.0f, 1.0f);

        g.setColour(juce::Colour(0xff222a36));
        for (int i = 1; i <= 3; ++i)
        {
            const float f = static_cast<float>(i) * 0.25f;
            const float gx = pad.getX() + pad.getWidth() * f;
            const float gy = pad.getY() + pad.getHeight() * f;
            g.drawVerticalLine(static_cast<int>(gx), pad.getY() + 1.0f, pad.getBottom() - 1.0f);
            g.drawHorizontalLine(static_cast<int>(gy), pad.getX() + 1.0f, pad.getRight() - 1.0f);
        }

        // Axis edge labels
        g.setFont(juce::Font(juce::FontOptions(8.5f).withStyle("Bold")));
        g.setColour(juce::Colour(0xff8592a3));
        g.drawText("SOMBRE", static_cast<int>(pad.getX() + 4.0f), static_cast<int>(pad.getCentreY() - 6.0f), 54, 12, juce::Justification::centredLeft);
        g.drawText("BRILLANT", static_cast<int>(pad.getRight() - 58.0f), static_cast<int>(pad.getCentreY() - 6.0f), 54, 12, juce::Justification::centredRight);
        g.drawText("LONG", static_cast<int>(pad.getCentreX() - 26.0f), static_cast<int>(pad.getY() + 2.0f), 52, 11, juce::Justification::centred);
        g.drawText("SEC", static_cast<int>(pad.getCentreX() - 26.0f), static_cast<int>(pad.getBottom() - 13.0f), 52, 11, juce::Justification::centred);

        // Current dot position (Y=1 at top = Long, Y=0 at bottom = Sec)
        const float px = pad.getX() + posX * pad.getWidth();
        const float py = pad.getBottom() - posY * pad.getHeight();

        // Crosshair tracking lines
        g.setColour(accent.withAlpha(0.35f));
        g.drawLine(pad.getX() + 1.0f, py, pad.getRight() - 1.0f, py, 1.0f);
        g.drawLine(px, pad.getY() + 1.0f, px, pad.getBottom() - 1.0f, 1.0f);

        // Crisp high-precision reticle dot (zero diffuse bloom)
        g.setColour(juce::Colour(0xff101318));
        g.fillEllipse(px - 6.0f, py - 6.0f, 12.0f, 12.0f);
        g.setColour(accent);
        g.drawEllipse(px - 5.5f, py - 5.5f, 11.0f, 11.0f, 1.5f);
        g.setColour(accentBright);
        g.fillEllipse(px - 2.4f, py - 2.4f, 4.8f, 4.8f);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        updateFromPoint(e.position, true);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        updateFromPoint(e.position, false);
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        posX = 0.5f;
        posY = 0.5f;
        repaint();
        if (resetCallback)
            resetCallback();
    }

private:
    void updateFromPoint(juce::Point<float> pt, bool isStart)
    {
        const auto pad = getLocalBounds().toFloat().reduced(10.0f, 18.0f).withTrimmedBottom(2.0f);
        if (pad.getWidth() <= 1.0f || pad.getHeight() <= 1.0f)
            return;
        posX = juce::jlimit(0.0f, 1.0f, (pt.x - pad.getX()) / pad.getWidth());
        posY = juce::jlimit(0.0f, 1.0f, (pad.getBottom() - pt.y) / pad.getHeight());
        repaint();
        if (changeCallback)
            changeCallback(posX, posY, isStart);
    }

    std::function<void(float, float, bool)> changeCallback;
    std::function<void()> resetCallback;
    float posX = 0.5f;
    float posY = 0.5f;
    juce::Colour accentColour       { 0xff5cb8ff };
    juce::Colour accentBrightColour { 0xffb3ddff };
};

class StarRatingBar : public juce::Component
{
public:
    explicit StarRatingBar(std::function<void(int)> onStarClicked)
        : clickCallback(std::move(onStarClicked))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setRating(int newRating)
    {
        const int clamped = juce::jlimit(0, 5, newRating);
        if (rating != clamped)
        {
            rating = clamped;
            repaint();
        }
    }

    void setAccentColour(juce::Colour accent, juce::Colour bright)
    {
        accentColour = accent;
        accentBrightColour = bright;
        repaint();
    }

    int getRating() const noexcept { return rating; }

    void paint(juce::Graphics& g) override
    {
        const int starCount = 5;
        const float cellW = static_cast<float>(getWidth()) / static_cast<float>(starCount);
        const float h = static_cast<float>(getHeight());
        const int displayRating = (hoverStar > 0) ? hoverStar : rating;

        for (int i = 0; i < starCount; ++i)
        {
            const float cx = (static_cast<float>(i) + 0.5f) * cellW;
            const float cy = h * 0.5f;
            const float outerR = juce::jmin(cellW, h) * 0.40f;
            const float innerR = outerR * 0.44f;

            juce::Path star;
            for (int p = 0; p < 10; ++p)
            {
                const float angle = juce::MathConstants<float>::pi * (-0.5f + static_cast<float>(p) * 0.2f);
                const float r = (p % 2 == 0) ? outerR : innerR;
                const float px = cx + r * std::cos(angle);
                const float py = cy + r * std::sin(angle);
                if (p == 0)
                    star.startNewSubPath(px, py);
                else
                    star.lineTo(px, py);
            }
            star.closeSubPath();

            const bool filled = (i + 1) <= displayRating;
            if (filled)
            {
                g.setColour(accentColour);
                g.fillPath(star);
                g.setColour(accentBrightColour);
                g.strokePath(star, juce::PathStrokeType(0.9f));
            }
            else
            {
                g.setColour(juce::Colour(0xff161a21));
                g.fillPath(star);
                g.setColour(juce::Colour(0xff3a4556));
                g.strokePath(star, juce::PathStrokeType(1.1f));
            }
        }
    }

    void mouseMove(const juce::MouseEvent& e) override { updateHover(e.x); }
    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoverStar != 0)
        {
            hoverStar = 0;
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const int clicked = starIndexAtX(e.x);
        if (clicked >= 1 && clicked <= 5)
        {
            setRating(clicked);
            if (clickCallback)
                clickCallback(clicked);
        }
    }

private:
    int starIndexAtX(int x) const
    {
        if (getWidth() <= 0)
            return 0;
        const int idx = (x * 5) / getWidth() + 1;
        return juce::jlimit(1, 5, idx);
    }

    void updateHover(int x)
    {
        const int nextHover = starIndexAtX(x);
        if (hoverStar != nextHover)
        {
            hoverStar = nextHover;
            repaint();
        }
    }

    std::function<void(int)> clickCallback;
    int rating = 0;
    int hoverStar = 0;
    juce::Colour accentColour       { 0xff5cb8ff };
    juce::Colour accentBrightColour { 0xffb3ddff };
};

class ChassisRootComponent : public juce::Component
{
public:
    std::function<void(juce::Graphics&)> paintCallback;

    void paint(juce::Graphics& g) override
    {
        if (paintCallback)
            paintCallback(g);
    }
};

// Crisp 1.5px vector gear button pinned in the bottom-right corner above the overlay layer
class SettingsGearButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit SettingsGearButton(std::function<void()> onClicked)
        : clickCallback(std::move(onClicked))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip("Ouvrir / fermer Modification audio (Echap)");
    }

    void setOpen(bool shouldBeOpen)
    {
        if (open != shouldBeOpen)
        {
            open = shouldBeOpen;
            repaint();
        }
    }

    void setAccentColour(juce::Colour accent, juce::Colour bright)
    {
        accentColour = accent;
        accentBrightColour = bright;
        repaint();
    }

    bool isOpen() const noexcept { return open; }

    void paint(juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced(0.5f);
        const juce::Colour accent       = accentColour;
        const juce::Colour accentBright = accentBrightColour;
        const juce::Colour openBg       = juce::Colour(0xff141921).interpolatedWith(accent, 0.20f);
        const juce::Colour openHoverBg  = juce::Colour(0xff141921).interpolatedWith(accent, 0.30f);

        const juce::Colour bg = open
            ? (hovered ? openHoverBg : openBg)
            : (hovered ? juce::Colour(0xff232a36) : juce::Colour(0xff1c212a));
        g.setColour(juce::Colour(0x850a0c10));
        g.fillRoundedRectangle(b.translated(0.0f, 1.5f), 2.0f);
        g.setColour(bg);
        g.fillRoundedRectangle(b, 2.0f);

        g.setColour(juce::Colour(0x14dae8f5));
        g.drawHorizontalLine(static_cast<int>(b.getY() + 1.0f), b.getX() + 2.0f, b.getRight() - 2.0f);
        g.setColour(open ? accent : (hovered ? juce::Colour(0xff3a4556) : juce::Colour(0xff2b3340)));
        g.drawRoundedRectangle(b, 2.0f, 1.0f);

        const float cx = b.getCentreX();
        const float cy = b.getCentreY() + (pressed ? 1.0f : 0.0f);
        const juce::Colour iconCol = open ? accentBright : juce::Colour(0xffdce4ee);

        // 8-tooth precision vector gear (1.5px stroke)
        juce::Path gear;
        const int teeth = 8;
        const float innerR = 5.4f;
        const float outerR = 7.7f;
        for (int i = 0; i < teeth; ++i)
        {
            const float a = static_cast<float>(i) * (juce::MathConstants<float>::twoPi / static_cast<float>(teeth));
            const float a0 = a - 0.16f;
            const float a1 = a - 0.09f;
            const float a2 = a + 0.09f;
            const float a3 = a + 0.16f;
            const auto pt = [cx, cy](float ang, float rad) {
                return juce::Point<float>(cx + std::cos(ang) * rad, cy + std::sin(ang) * rad);
            };
            if (i == 0)
                gear.startNewSubPath(pt(a0, innerR));
            else
                gear.lineTo(pt(a0, innerR));
            gear.lineTo(pt(a1, outerR));
            gear.lineTo(pt(a2, outerR));
            gear.lineTo(pt(a3, innerR));
        }
        gear.closeSubPath();
        g.setColour(iconCol);
        g.strokePath(gear, juce::PathStrokeType(1.45f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        g.drawEllipse(cx - 2.6f, cy - 2.6f, 5.2f, 5.2f, 1.45f);
    }

    void mouseEnter(const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { hovered = false; pressed = false; repaint(); }
    void mouseDown(const juce::MouseEvent&) override { pressed = true; repaint(); }
    void mouseUp(const juce::MouseEvent& e) override
    {
        pressed = false;
        repaint();
        if (getLocalBounds().contains(e.getPosition()) && clickCallback)
            clickCallback();
    }

private:
    std::function<void()> clickCallback;
    bool open = false;
    bool hovered = false;
    bool pressed = false;
    juce::Colour accentColour       { 0xff5cb8ff };
    juce::Colour accentBrightColour { 0xffb3ddff };
};

class ManualBookButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ManualBookButton(std::function<void()> onClicked)
        : clickCallback(std::move(onClicked))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip("Ouvrir / fermer le manuel d'utilisation");
    }

    void setOpen(bool shouldBeOpen)
    {
        if (open != shouldBeOpen)
        {
            open = shouldBeOpen;
            repaint();
        }
    }

    void setAccentColour(juce::Colour accent, juce::Colour bright)
    {
        accentColour = accent;
        accentBrightColour = bright;
        repaint();
    }

    bool isOpen() const noexcept { return open; }

    void paint(juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced(0.5f);
        const juce::Colour openBg       = juce::Colour(0xff141921).interpolatedWith(accentColour, 0.20f);
        const juce::Colour openHoverBg  = juce::Colour(0xff141921).interpolatedWith(accentColour, 0.30f);

        const juce::Colour bg = open
            ? (hovered ? openHoverBg : openBg)
            : (hovered ? juce::Colour(0xff232a36) : juce::Colour(0xff1c212a));
        g.setColour(juce::Colour(0x850a0c10));
        g.fillRoundedRectangle(b.translated(0.0f, 1.5f), 2.0f);
        g.setColour(bg);
        g.fillRoundedRectangle(b, 2.0f);
        g.setColour(juce::Colour(0x14dae8f5));
        g.drawHorizontalLine(static_cast<int>(b.getY() + 1.0f), b.getX() + 2.0f, b.getRight() - 2.0f);
        g.setColour(open ? accentColour : (hovered ? juce::Colour(0xff3a4556) : juce::Colour(0xff2b3340)));
        g.drawRoundedRectangle(b, 2.0f, 1.0f);

        const float cx = b.getCentreX();
        const float cy = b.getCentreY() + (pressed ? 1.0f : 0.0f);
        const juce::Colour iconCol = open ? accentBrightColour : juce::Colour(0xffdce4ee);
        g.setColour(iconCol);

        // Open book precision vector icon (matching gear button weight)
        juce::Path leftPage, rightPage;
        leftPage.startNewSubPath(cx, cy - 5.2f);
        leftPage.quadraticTo(cx - 4.0f, cy - 6.8f, cx - 7.8f, cy - 5.2f);
        leftPage.lineTo(cx - 7.8f, cy + 5.2f);
        leftPage.quadraticTo(cx - 4.0f, cy + 3.8f, cx, cy + 5.5f);
        rightPage.startNewSubPath(cx, cy - 5.2f);
        rightPage.quadraticTo(cx + 4.0f, cy - 6.8f, cx + 7.8f, cy - 5.2f);
        rightPage.lineTo(cx + 7.8f, cy + 5.2f);
        rightPage.quadraticTo(cx + 4.0f, cy + 3.8f, cx, cy + 5.5f);
        g.strokePath(leftPage, juce::PathStrokeType(1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.strokePath(rightPage, juce::PathStrokeType(1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine(cx, cy - 5.2f, cx, cy + 5.5f, 1.25f);
    }

    void mouseEnter(const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { hovered = false; pressed = false; repaint(); }
    void mouseDown(const juce::MouseEvent&) override { pressed = true; repaint(); }
    void mouseUp(const juce::MouseEvent& e) override
    {
        pressed = false;
        repaint();
        if (getLocalBounds().contains(e.getPosition()) && clickCallback)
            clickCallback();
    }

private:
    std::function<void()> clickCallback;
    bool open = false;
    bool hovered = false;
    bool pressed = false;
    juce::Colour accentColour       { 0xff5cb8ff };
    juce::Colour accentBrightColour { 0xffb3ddff };
};

class OneShotForgeAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         public juce::DragAndDropContainer,
                                         private juce::AudioProcessorValueTreeState::Listener,
                                         private juce::Timer
{
public:
    explicit OneShotForgeAudioProcessorEditor(OneShotForgeAudioProcessor&);
    ~OneShotForgeAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void timerCallback() override;

    void updateSoundTypeDropdown();
    void applyCategoryAccent(int catIdx);
    void updateDspControlLabels();
    void refreshPostTransformButtons();
    void applyDefaultDurationForSound(int soundType);
    void clearPromptsForInstrumentSwitch();
    void applyRandomPrompt();
    void refreshOscilloscope();
    void refreshHistoryComboBox();
    void refreshFeedbackUi();
    void triggerExternalDragToFlStudio();
    void chooseAndLoadOnnxModel();
    void chooseAndExportWav();
    void chooseAndExportMp3();
    void paintCanvas(juce::Graphics& g);
    void paintModLayer(juce::Graphics& g);
    void paintManualLayer(juce::Graphics& g);
    void setModLayerVisible(bool visible);
    void setManualLayerVisible(bool visible);
    void refreshBatchButtons();
    void refreshPostChainUi();
    void applyTheme(StudioThemeId id);
    void setInfoHover(const juce::String& text);
    void layoutContent();

    static constexpr int kBaseWidth  = 1120;
    static constexpr int kBaseHeight = 656;

    OneShotForgeAudioProcessor& audioProcessor;
    StudioLookAndFeel studioLookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 500 };
    ChassisRootComponent contentRoot;
    ChassisRootComponent modLayerRoot;
    ChassisRootComponent manualLayerRoot;
    ManualBookButton manualToggleButton;
    SettingsGearButton settingsToggleButton;

    // Top bar
    VerticalModeToggleButton uiModeToggle;
    juce::Label brandLabel;
    std::array<juce::TextButton, 8> categoryTabButtons;
    juce::Label soundTypeLabel { {}, "SON" };
    juce::ComboBox soundTypeBox;
    juce::Label vocalGenderLabel { {}, "VOIX" };
    juce::ComboBox vocalGenderBox;
    juce::Label vocalFormantLabel { {}, "FORMANT" };
    juce::Slider vocalFormantSlider;
    juce::Label vocalMelodyLabel { {}, "PROSODIE" };
    juce::ComboBox vocalMelodyBox;
    juce::ComboBox genreBox;
    juce::ComboBox keyLockBox;
    VerticalModeToggleButton channelModeToggle;
    juce::Slider durationSlider;
    juce::Label durationLabel { {}, "DUREE" };

    // V.0 Scope Notice
    juce::Label v0NoticeLabel;

    // Prompt, Random & ONNX Controls
    juce::Label promptLabel { {}, "DESCRIPTION DE LA VOIX" };
    juce::TextEditor promptEditor;
    juce::Label vocalTextLabel { {}, "TEXTE A PRONONCER" };
    juce::TextEditor vocalTextEditor;
    juce::TextButton generateButton { "Generer" };
    juce::TextButton batchButton { "Batch x4" };
    std::array<juce::TextButton, 4> batchTakeButtons;
    juce::TextButton randomPromptButton { "Random" };
    juce::TextButton loadOnnxButton { "Charger .onnx" };
    juce::Label statusLabel;

    // CRT Oscilloscope + Stereo LED Meter Bridge + compact Trim/Reverse/Norm bar
    WaveformComponent waveformView;
    MeterBridgeComponent meterBridge;
    juce::TextButton themeToggleButton { "" };
    juce::TextButton autoTrimButton { "Trim" };
    juce::TextButton adsrToggleButton { "ADSR" };
    juce::TextButton reverseButton { "Reverse" };
    juce::Label normLabel { {}, "NORM" };
    std::array<juce::TextButton, 3> normButtons;
    juce::Label filenameLabel { {}, "NOM" };
    juce::TextEditor filenameTemplateEditor;
    juce::ComboBox dragFormatBox;

    // Transport + BPM slider directly under Loop button + Export/Drag
    juce::TextButton playButton { "" };
    juce::TextButton loopButton { "Boucle Kick" };
    juce::Slider loopBpmSlider;
    juce::Label loopBpmLabel { {}, "TEMPO" };
    DragToFlButton dragToFlButton;
    juce::TextButton exportWavButton { "Exporter WAV 24-bit" };
    juce::TextButton exportMp3Button { "Exporter MP3 320k" };

    // Historique de session & comparateur A/B + Notation /5
    juce::Label historyLabel { {}, "HISTORIQUE (A/B)" };
    juce::TextButton prevHistoryButton { "< Prec." };
    juce::ComboBox historyBox;
    juce::TextButton nextHistoryButton { "Suiv. >" };
    StarRatingBar starRatingBar;
    juce::TextButton submitFeedbackButton { "Submit" };

    // 10 Vertical Synth Faders (2 banks of 5) + mini Lock padlocks + Tail Rotary Knob + Macro XY Pad + Undo/Redo
    struct DspControl
    {
        juce::String paramId;
        juce::String title;
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<LockPadlockButton> lockButton;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::array<DspControl, 10> dspControls;
    juce::ComboBox tailShapeBox; // Kept hidden to preserve 100% native APVTS ComboBoxAttachment sync
    TailRotaryKnob tailRotaryKnob;
    LockPadlockButton tailLockButton;
    MacroXyPad macroXyPad;
    juce::Label dspTitleLabel;
    juce::Label dspSubtitleLabel;
    juce::Label tailShapeLabel { {}, "COURBE TAIL" };
    juce::TextButton resetAiButton { "Retablir preset IA" };
    juce::TextButton undoButton { "Undo" };
    juce::TextButton redoButton { "Redo" };

    // Master Post-Chain & Transfer Curve inside Modification overlay
    TransferCurveComponent transferCurve;
    juce::Label masterSectionLabel { {}, "MASTER & SYNC" };
    std::array<juce::TextButton, 3> osButtons;
    std::array<juce::TextButton, 3> limiterCeilButtons;
    juce::TextButton limiterModeButton { "Soft" };
    juce::Label clipDriveLabel { {}, "CLIP" };
    juce::Slider clipDriveSlider;
    juce::ComboBox adsrCurveBox;
    juce::ComboBox tempoSyncBox;
    juce::TextButton resetTrimButton { "Reset Edit" };
    juce::Label infoFooterLabel;

    // Layout sub-panel rects painted as flat matte panels in paint()
    juce::Rectangle<int> headerPlateBounds;
    juce::Rectangle<int> promptPlateBounds;
    juce::Rectangle<int> bankABounds;
    juce::Rectangle<int> bankBBounds;
    juce::Rectangle<int> masterBarBounds;
    juce::Rectangle<int> footerBounds;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> vocalGenderAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> vocalFormantAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> vocalMelodyAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyLockAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> durationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> loopBpmAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tailShapeAttachment;
    std::unique_ptr<juce::FileChooser> fileChooser;

    bool updatingFromKeyLock = false;
    bool updatingHistoryBox = false;
    bool updatingSoundTypeUi = false;
    bool simpleStyleMode = false;
    bool modLayerVisible = false;
    bool manualLayerVisible = false;
    KickDspParams xyBaseParams;
    uint64_t lastSyncedHistoryRevision = 0;
    uint64_t lastSyncedUndoRevision = 0;
    uint64_t lastSyncedBatchRevision = 0;
    uint64_t randomPromptCounter = 1;
    StudioThemeId activeTheme = StudioThemeId::DarkMatte;
    juce::String infoHoverText;
    double lastTimerSec = 0.0;
    float genAnimPhase = 0.0f;
    juce::Colour activeAccent       { 0xff5cb8ff };
    juce::Colour activeAccentBright { 0xffb3ddff };
    juce::Colour activeAccentDim    { 0xff2d6c99 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OneShotForgeAudioProcessorEditor)
};
