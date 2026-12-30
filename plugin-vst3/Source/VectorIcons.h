#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Crisp uniform-stroke geometric vector icons (zero Unicode/emoji glyphs)
namespace VectorIcons
{
    inline juce::PathStrokeType stroke(float w = 1.4f)
    {
        return juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    }

    // Minimalist engraved geometric brand mark: transient forge wave inside rigid square reticle
    inline void drawBrandMark(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const auto sq = r.reduced(1.0f);
        g.setColour(ink.withAlpha(0.75f));
        g.drawRect(sq, 1.1f);

        // Corner calibration notches
        const float n = 2.6f;
        g.setColour(accent);
        g.fillRect(sq.getX(), sq.getY(), n, 1.2f);
        g.fillRect(sq.getRight() - n, sq.getBottom() - 1.2f, n, 1.2f);

        juce::Path wave;
        const float cy = sq.getCentreY();
        const float h = sq.getHeight() * 0.30f;
        const float x0 = sq.getX() + 3.0f;
        const float w = sq.getWidth() - 6.0f;
        wave.startNewSubPath(x0, cy);
        wave.lineTo(x0 + w * 0.16f, cy);
        wave.lineTo(x0 + w * 0.30f, cy - h);
        wave.lineTo(x0 + w * 0.48f, cy + h * 0.85f);
        wave.lineTo(x0 + w * 0.65f, cy - h * 0.42f);
        wave.lineTo(x0 + w * 0.80f, cy + h * 0.18f);
        wave.lineTo(x0 + w, cy);
        g.setColour(accent);
        g.strokePath(wave, stroke(1.5f));
    }

    inline void drawPlay(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX() + 0.8f;
        const float cy = r.getCentreY();
        const float s = juce::jmin(r.getWidth(), r.getHeight()) * 0.38f;
        juce::Path p;
        p.addTriangle(cx - s * 0.72f, cy - s, cx - s * 0.72f, cy + s, cx + s * 0.95f, cy);
        g.setColour(c);
        g.fillPath(p);
    }

    inline void drawStop(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float s = juce::jmin(r.getWidth(), r.getHeight()) * 0.32f;
        g.setColour(c);
        g.fillRect(r.getCentreX() - s, r.getCentreY() - s, s * 2.0f, s * 2.0f);
    }

    inline void drawLoop(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto box = r.reduced(r.getWidth() * 0.22f, r.getHeight() * 0.28f);
        juce::Path p;
        p.startNewSubPath(box.getX() + 2.0f, box.getY());
        p.lineTo(box.getRight() - 1.0f, box.getY());
        p.lineTo(box.getRight() - 1.0f, box.getCentreY());
        p.startNewSubPath(box.getRight() - 3.5f, box.getY() - 2.2f);
        p.lineTo(box.getRight() - 1.0f, box.getY());
        p.lineTo(box.getRight() - 3.5f, box.getY() + 2.2f);

        p.startNewSubPath(box.getRight() - 2.0f, box.getBottom());
        p.lineTo(box.getX() + 1.0f, box.getBottom());
        p.lineTo(box.getX() + 1.0f, box.getCentreY());
        p.startNewSubPath(box.getX() + 3.5f, box.getBottom() - 2.2f);
        p.lineTo(box.getX() + 1.0f, box.getBottom());
        p.lineTo(box.getX() + 3.5f, box.getBottom() + 2.2f);
        g.setColour(c);
        g.strokePath(p, stroke(1.3f));
    }

    inline void drawChevronLeft(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        const float s = juce::jmin(r.getWidth(), r.getHeight()) * 0.24f;
        juce::Path p;
        p.startNewSubPath(cx + s * 0.6f, cy - s);
        p.lineTo(cx - s * 0.5f, cy);
        p.lineTo(cx + s * 0.6f, cy + s);
        g.setColour(c);
        g.strokePath(p, stroke(1.5f));
    }

    inline void drawChevronRight(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        const float s = juce::jmin(r.getWidth(), r.getHeight()) * 0.24f;
        juce::Path p;
        p.startNewSubPath(cx - s * 0.6f, cy - s);
        p.lineTo(cx + s * 0.5f, cy);
        p.lineTo(cx - s * 0.6f, cy + s);
        g.setColour(c);
        g.strokePath(p, stroke(1.5f));
    }

    inline void drawUndo(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        juce::Path p;
        p.startNewSubPath(cx - 4.0f, cy - 1.5f);
        p.lineTo(cx + 1.5f, cy - 1.5f);
        p.quadraticTo(cx + 5.0f, cy - 1.5f, cx + 5.0f, cy + 1.8f);
        p.quadraticTo(cx + 5.0f, cy + 4.5f, cx + 1.5f, cy + 4.5f);
        p.lineTo(cx - 2.0f, cy + 4.5f);
        p.startNewSubPath(cx - 1.2f, cy - 4.0f);
        p.lineTo(cx - 4.2f, cy - 1.5f);
        p.lineTo(cx - 1.2f, cy + 1.0f);
        g.setColour(c);
        g.strokePath(p, stroke(1.3f));
    }

    inline void drawRedo(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        juce::Path p;
        p.startNewSubPath(cx + 4.0f, cy - 1.5f);
        p.lineTo(cx - 1.5f, cy - 1.5f);
        p.quadraticTo(cx - 5.0f, cy - 1.5f, cx - 5.0f, cy + 1.8f);
        p.quadraticTo(cx - 5.0f, cy + 4.5f, cx - 1.5f, cy + 4.5f);
        p.lineTo(cx + 2.0f, cy + 4.5f);
        p.startNewSubPath(cx + 1.2f, cy - 4.0f);
        p.lineTo(cx + 4.2f, cy - 1.5f);
        p.lineTo(cx + 1.2f, cy + 1.0f);
        g.setColour(c);
        g.strokePath(p, stroke(1.3f));
    }

    inline void drawLock(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool locked)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY() + 1.0f;
        const juce::Rectangle<float> body(cx - 4.0f, cy - 2.0f, 8.0f, 6.2f);
        g.setColour(c);
        if (locked)
            g.fillRoundedRectangle(body, 1.0f);
        else
            g.drawRoundedRectangle(body, 1.0f, 1.2f);

        juce::Path shackle;
        if (locked)
        {
            shackle.startNewSubPath(cx - 2.5f, cy - 2.0f);
            shackle.lineTo(cx - 2.5f, cy - 4.6f);
            shackle.quadraticTo(cx, cy - 7.0f, cx + 2.5f, cy - 4.6f);
            shackle.lineTo(cx + 2.5f, cy - 2.0f);
        }
        else
        {
            shackle.startNewSubPath(cx - 2.5f, cy - 2.0f);
            shackle.lineTo(cx - 2.5f, cy - 4.8f);
            shackle.quadraticTo(cx, cy - 7.2f, cx + 2.5f, cy - 4.8f);
        }
        g.strokePath(shackle, stroke(1.25f));
    }

    inline void drawDice(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float s = juce::jmin(r.getWidth(), r.getHeight()) * 0.56f;
        const juce::Rectangle<float> sq(r.getCentreX() - s * 0.5f, r.getCentreY() - s * 0.5f, s, s);
        g.setColour(c);
        g.drawRoundedRectangle(sq, 1.6f, 1.25f);
        const float d = s * 0.24f;
        g.fillEllipse(sq.getCentreX() - d - 0.9f, sq.getCentreY() - d - 0.9f, 1.9f, 1.9f);
        g.fillEllipse(sq.getCentreX() + d - 0.9f, sq.getCentreY() + d - 0.9f, 1.9f, 1.9f);
        g.fillEllipse(sq.getCentreX() - 0.95f, sq.getCentreY() - 0.95f, 1.9f, 1.9f);
    }

    inline void drawExport(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        juce::Path p;
        p.startNewSubPath(cx, cy - 4.5f);
        p.lineTo(cx, cy + 2.0f);
        p.startNewSubPath(cx - 3.2f, cy - 0.8f);
        p.lineTo(cx, cy + 2.2f);
        p.lineTo(cx + 3.2f, cy - 0.8f);
        p.startNewSubPath(cx - 5.0f, cy + 1.5f);
        p.lineTo(cx - 5.0f, cy + 4.8f);
        p.lineTo(cx + 5.0f, cy + 4.8f);
        p.lineTo(cx + 5.0f, cy + 1.5f);
        g.setColour(c);
        g.strokePath(p, stroke(1.3f));
    }

    inline void drawReset(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        const float rad = 4.2f;
        juce::Path p;
        p.addCentredArc(cx, cy, rad, rad, 0.0f, 0.55f, juce::MathConstants<float>::twoPi - 0.25f, true);
        g.setColour(c);
        g.strokePath(p, stroke(1.3f));
        juce::Path arr;
        arr.startNewSubPath(cx + 0.5f, cy - rad - 1.2f);
        arr.lineTo(cx + 3.5f, cy - rad + 0.6f);
        arr.lineTo(cx + 0.5f, cy - rad + 2.4f);
        g.strokePath(arr, stroke(1.2f));
    }

    inline void drawDragGrip(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        g.setColour(c);
        for (int row = -1; row <= 1; ++row)
        {
            for (int col = -1; col <= 1; col += 2)
            {
                g.fillEllipse(cx + col * 2.1f - 0.9f, cy + row * 3.0f - 0.9f, 1.8f, 1.8f);
            }
        }
    }

    inline void drawSun(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        g.setColour(c);
        g.drawEllipse(cx - 2.6f, cy - 2.6f, 5.2f, 5.2f, 1.2f);
        for (int i = 0; i < 8; ++i)
        {
            const float a = static_cast<float>(i) * juce::MathConstants<float>::pi * 0.25f;
            const float x0 = cx + std::cos(a) * 4.2f;
            const float y0 = cy + std::sin(a) * 4.2f;
            const float x1 = cx + std::cos(a) * 5.8f;
            const float y1 = cy + std::sin(a) * 5.8f;
            g.drawLine(x0, y0, x1, y1, 1.15f);
        }
    }

    inline void drawMoon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        juce::Path p;
        p.addCentredArc(cx, cy, 4.4f, 4.4f, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 1.1f, true);
        p.quadraticTo(cx - 0.6f, cy - 0.5f, cx + 2.8f, cy - 3.3f);
        g.setColour(c);
        g.strokePath(p, stroke(1.25f));
    }

    inline void drawGear(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        g.setColour(c);
        g.drawEllipse(cx - 3.6f, cy - 3.6f, 7.2f, 7.2f, 1.25f);
        g.drawEllipse(cx - 1.5f, cy - 1.5f, 3.0f, 3.0f, 1.1f);
        for (int i = 0; i < 8; ++i)
        {
            const float a = static_cast<float>(i) * juce::MathConstants<float>::pi * 0.25f;
            g.drawLine(cx + std::cos(a) * 3.8f, cy + std::sin(a) * 3.8f,
                       cx + std::cos(a) * 5.6f, cy + std::sin(a) * 5.6f, 1.4f);
        }
    }

    inline void drawBook(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        juce::Path p;
        p.addRectangle(cx - 5.0f, cy - 3.8f, 10.0f, 7.6f);
        p.startNewSubPath(cx, cy - 3.8f);
        p.lineTo(cx, cy + 3.8f);
        g.setColour(c);
        g.strokePath(p, stroke(1.2f));
    }

    inline void drawBatch(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        g.setColour(c);
        g.drawRect(cx - 4.5f, cy - 4.5f, 3.6f, 3.6f, 1.1f);
        g.drawRect(cx + 0.9f, cy - 4.5f, 3.6f, 3.6f, 1.1f);
        g.drawRect(cx - 4.5f, cy + 0.9f, 3.6f, 3.6f, 1.1f);
        g.drawRect(cx + 0.9f, cy + 0.9f, 3.6f, 3.6f, 1.1f);
    }

    inline void drawReverse(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        juce::Path p;
        p.startNewSubPath(cx + 4.5f, cy - 2.2f);
        p.lineTo(cx - 3.5f, cy - 2.2f);
        p.startNewSubPath(cx - 1.5f, cy - 4.2f);
        p.lineTo(cx - 4.0f, cy - 2.2f);
        p.lineTo(cx - 1.5f, cy - 0.2f);

        p.startNewSubPath(cx - 4.5f, cy + 2.2f);
        p.lineTo(cx + 3.5f, cy + 2.2f);
        p.startNewSubPath(cx + 1.5f, cy + 0.2f);
        p.lineTo(cx + 4.0f, cy + 2.2f);
        p.lineTo(cx + 1.5f, cy + 4.2f);
        g.setColour(c);
        g.strokePath(p, stroke(1.25f));
    }

    inline void drawScissors(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX();
        const float cy = r.getCentreY();
        g.setColour(c);
        g.drawEllipse(cx - 4.8f, cy - 3.8f, 3.2f, 3.2f, 1.1f);
        g.drawEllipse(cx - 4.8f, cy + 0.6f, 3.2f, 3.2f, 1.1f);
        g.drawLine(cx - 1.8f, cy - 1.6f, cx + 4.6f, cy + 2.8f, 1.25f);
        g.drawLine(cx - 1.8f, cy + 1.6f, cx + 4.6f, cy - 2.8f, 1.25f);
    }
} // namespace VectorIcons
