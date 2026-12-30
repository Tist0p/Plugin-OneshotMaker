#include "MeterBridgeComponent.h"
#include "AudioPostChain.h"
#include <cmath>

namespace
{
    float ampToMeterNorm(float amp) noexcept
    {
        if (amp <= 1.0e-4f)
            return 0.0f;
        const float db = 20.0f * std::log10(amp);
        return juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f);
    }
} // namespace

MeterBridgeComponent::MeterBridgeComponent()
{
    setRepaintsOnMouseActivity(true);
}

void MeterBridgeComponent::setTheme(StudioThemeId id)
{
    themeId = id;
    repaint();
}

void MeterBridgeComponent::setAccentColour(juce::Colour accent)
{
    accentColour = accent;
    repaint();
}

void MeterBridgeComponent::updateLevels(float livePeakL, float livePeakR,
                                        float liveRmsL, float liveRmsR,
                                        bool clipEvent, float staticGrDb,
                                        float dtSeconds)
{
    const float dt = juce::jlimit(0.004f, 0.1f, dtSeconds);
    const float decay = std::exp(-dt * 7.5f);
    const float rmsDecay = std::exp(-dt * 5.2f);

    const float inPL = ampToMeterNorm(livePeakL);
    const float inPR = ampToMeterNorm(livePeakR);
    const float inRL = ampToMeterNorm(liveRmsL);
    const float inRR = ampToMeterNorm(liveRmsR);

    peakL = (inPL >= peakL) ? inPL : (peakL * decay);
    peakR = (inPR >= peakR) ? inPR : (peakR * decay);
    rmsL  = (inRL >= rmsL)  ? inRL : (rmsL * rmsDecay);
    rmsR  = (inRR >= rmsR)  ? inRR : (rmsR * rmsDecay);

    if (peakL >= holdL) { holdL = peakL; holdTimerL = 1.2f; }
    else if (holdTimerL > 0.0f) { holdTimerL -= dt; }
    else { holdL *= std::exp(-dt * 2.8f); }

    if (peakR >= holdR) { holdR = peakR; holdTimerR = 1.2f; }
    else if (holdTimerR > 0.0f) { holdTimerR -= dt; }
    else { holdR *= std::exp(-dt * 2.8f); }

    grDb = juce::jlimit(0.0f, 18.0f, staticGrDb);
    grSmoothDb = grSmoothDb * std::exp(-dt * 8.0f) + grDb * (1.0f - std::exp(-dt * 8.0f));

    if (clipEvent)
    {
        clipLatched = true;
        clipFlashTimer = 2.0f;
    }
    else if (clipFlashTimer > 0.0f)
    {
        clipFlashTimer -= dt;
    }

    repaint();
}

void MeterBridgeComponent::mouseDown(const juce::MouseEvent&)
{
    clipLatched = false;
    holdL = 0.0f;
    holdR = 0.0f;
    clipFlashTimer = 0.0f;
    repaint();
}

void MeterBridgeComponent::mouseEnter(const juce::MouseEvent&)
{
    if (onHoverInfo)
        onHoverInfo("Crete-metre stereo LED (Peak / RMS / Hold) + reduction de gain (GR) - clic pour reinitialiser CLIP");
}

void MeterBridgeComponent::mouseExit(const juce::MouseEvent&)
{
    if (onHoverInfo)
        onHoverInfo({});
}

void MeterBridgeComponent::paint(juce::Graphics& g)
{
    const auto p = StudioTheme::getPalette(themeId);
    const auto bounds = getLocalBounds().toFloat();
    StudioTheme::paintRecessedBay(g, bounds, p, p.well, 1.0f);

    const float pad = 5.0f;
    auto inner = bounds.reduced(pad);

    // CLIP LED at top
    const auto clipRect = inner.removeFromTop(10.0f);
    g.setColour(clipLatched ? p.clip : p.ledOff);
    g.fillRect(clipRect.reduced(0.0f, 1.0f));
    g.setColour(clipLatched ? juce::Colour(0xfffef0ef) : p.textMuted.withAlpha(0.55f));
    g.setFont(StudioTheme::makeMono(7.5f, true));
    g.drawText("CLIP", clipRect, juce::Justification::centred, false);

    inner.removeFromTop(4.0f);
    const auto labelsRow = inner.removeFromBottom(11.0f);

    // Split meter columns: L, R, GR
    const float gap = 3.0f;
    const float colW = juce::jmax(5.0f, (inner.getWidth() - gap * 2.0f) / 3.0f);
    const float colTop = inner.getY();
    const float colH = inner.getHeight();

    constexpr int kSegs = 20;
    const float segGap = 1.5f;
    const float segH = juce::jmax(1.5f, (colH - segGap * (kSegs - 1)) / static_cast<float>(kSegs));

    auto drawLedCol = [&](float x, float peakVal, float rmsVal, float holdVal)
    {
        for (int i = 0; i < kSegs; ++i)
        {
            const float normBot = static_cast<float>(i) / static_cast<float>(kSegs);
            const float normTop = static_cast<float>(i + 1) / static_cast<float>(kSegs);
            const float sy = colTop + colH - (i + 1) * segH - i * segGap;

            juce::Colour onCol = p.ok;
            if (normTop > 0.90f)      onCol = p.clip;
            else if (normTop > 0.72f) onCol = p.warn;

            const bool isPeakOn = peakVal >= normBot + 0.02f;
            const bool isRmsOn = rmsVal >= normBot + 0.02f;
            const bool isHold = holdVal > 0.04f && holdVal >= normBot && holdVal < normTop + 0.01f;

            if (isHold)
                g.setColour(onCol.brighter(0.35f));
            else if (isRmsOn)
                g.setColour(onCol);
            else if (isPeakOn)
                g.setColour(onCol.withAlpha(0.65f));
            else
                g.setColour(p.ledOff);

            g.fillRect(x, sy, colW, segH);
        }
    };

    const float xL = inner.getX();
    const float xR = xL + colW + gap;
    const float xG = xR + colW + gap;

    drawLedCol(xL, peakL, rmsL, holdL);
    drawLedCol(xR, peakR, rmsR, holdR);

    // GR bar descends from top in warm amber
    const float grNorm = juce::jlimit(0.0f, 1.0f, grSmoothDb / 12.0f);
    for (int i = 0; i < kSegs; ++i)
    {
        const float normFromTop = static_cast<float>(i) / static_cast<float>(kSegs);
        const float sy = colTop + i * (segH + segGap);
        const bool isOn = grNorm > normFromTop + 0.01f;
        g.setColour(isOn ? (normFromTop > 0.65f ? p.clip : p.warn) : p.ledOff);
        g.fillRect(xG, sy, colW, segH);
    }

    // Silkscreen column captions
    g.setFont(StudioTheme::makeMono(7.5f, true));
    g.setColour(p.textMuted);
    g.drawText("L", juce::Rectangle<float>(xL, labelsRow.getY(), colW, labelsRow.getHeight()), juce::Justification::centred, false);
    g.drawText("R", juce::Rectangle<float>(xR, labelsRow.getY(), colW, labelsRow.getHeight()), juce::Justification::centred, false);
    g.setColour(grSmoothDb > 0.2f ? p.warn : p.textMuted);
    g.drawText("GR", juce::Rectangle<float>(xG - 1.0f, labelsRow.getY(), colW + 2.0f, labelsRow.getHeight()), juce::Justification::centred, false);
}

// =============================================================================
TransferCurveComponent::TransferCurveComponent()
{
    setRepaintsOnMouseActivity(true);
}

void TransferCurveComponent::setTheme(StudioThemeId id)
{
    themeId = id;
    repaint();
}

void TransferCurveComponent::setAccentColour(juce::Colour accent)
{
    accentColour = accent;
    repaint();
}

void TransferCurveComponent::setCurveParams(float drv, float ceilDb, bool hard, float gr)
{
    drive = juce::jlimit(0.0f, 1.0f, drv);
    ceilingDb = juce::jlimit(-6.0f, -0.05f, ceilDb);
    hardClip = hard;
    grDb = juce::jlimit(0.0f, 18.0f, gr);
    repaint();
}

void TransferCurveComponent::mouseEnter(const juce::MouseEvent&)
{
    if (onHoverInfo)
        onHoverInfo("Courbe de transfert du limiteur/clipper master (" + juce::String(hardClip ? "Hard" : "Soft tanh")
                    + ", plafond " + juce::String(ceilingDb, 1) + " dBTP)");
}

void TransferCurveComponent::mouseExit(const juce::MouseEvent&)
{
    if (onHoverInfo)
        onHoverInfo({});
}

void TransferCurveComponent::paint(juce::Graphics& g)
{
    const auto p = StudioTheme::getPalette(themeId);
    const auto bounds = getLocalBounds().toFloat();
    StudioTheme::paintRecessedBay(g, bounds, p, p.well, 1.0f);

    const auto plot = bounds.reduced(6.0f, 6.0f);
    const float w = plot.getWidth();
    const float h = plot.getHeight();
    const float cx = plot.getCentreX();
    const float cy = plot.getCentreY();

    // Subtle calibration grid + unity diagonal
    g.setColour(juce::Colour(0x16dce8f5));
    g.drawHorizontalLine(static_cast<int>(cy), plot.getX(), plot.getRight());
    g.drawVerticalLine(static_cast<int>(cx), plot.getY(), plot.getBottom());
    g.drawLine(plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 0.8f);

    const float ceilLin = std::pow(10.0f, ceilingDb / 20.0f);
    const float ceilYTop = cy - ceilLin * (h * 0.48f);
    const float ceilYBot = cy + ceilLin * (h * 0.48f);
    g.setColour(p.warn.withAlpha(0.45f));
    g.drawHorizontalLine(static_cast<int>(ceilYTop), plot.getX(), plot.getRight());
    g.drawHorizontalLine(static_cast<int>(ceilYBot), plot.getX(), plot.getRight());

    // Exact DSP transfer function curve
    juce::Path curve;
    constexpr int kPts = 64;
    for (int i = 0; i <= kPts; ++i)
    {
        const float normX = static_cast<float>(i) / static_cast<float>(kPts);
        const float xIn = normX * 2.0f - 1.0f;
        const float yOut = AudioPostChain::evalTransferSample(xIn, drive, ceilLin, hardClip);
        const float px = plot.getX() + normX * w;
        const float py = cy - yOut * (h * 0.48f);
        if (i == 0)
            curve.startNewSubPath(px, py);
        else
            curve.lineTo(px, py);
    }

    g.setColour(accentColour);
    g.strokePath(curve, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Tiny technical readout inside OLED corner
    g.setFont(StudioTheme::makeMono(7.8f, true));
    g.setColour(juce::Colour(0xff9aa7b8));
    g.drawText(hardClip ? "HARD" : "SOFT",
               plot.toNearestInt(), juce::Justification::topLeft, false);
    if (grDb > 0.1f)
    {
        g.setColour(p.warn);
        g.drawText("-" + juce::String(grDb, 1),
                   plot.toNearestInt(), juce::Justification::bottomRight, false);
    }
}
