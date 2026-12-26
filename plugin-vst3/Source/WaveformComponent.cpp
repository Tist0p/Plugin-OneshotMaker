#include "WaveformComponent.h"

namespace
{
const juce::Colour kSurface2     { 0xff1c212a };
const juce::Colour kWell         { 0xff0e1116 };
const juce::Colour kBorder       { 0xff2b3340 };
const juce::Colour kHighlightTop { 0x18dae8f5 };
const juce::Colour kTextPrimary  { 0xffdce4ee };
const juce::Colour kTextMuted    { 0xff8592a3 };
} // namespace

WaveformComponent::WaveformComponent()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void WaveformComponent::setWaveformData(std::vector<float> bins, int durationMs, float peakDb, float rmsDb)
{
    waveformBins = std::move(bins);
    currentDurationMs = durationMs;
    currentPeakDb = peakDb;
    currentRmsDb = rmsDb;
    repaint();
}

void WaveformComponent::setStructureMarkers(int pitchDecayMs, int bodyDecayMs, float subHz, const juce::String& loopLabel, bool looping)
{
    if (markerPitchDecayMs != pitchDecayMs || markerBodyDecayMs != bodyDecayMs
        || std::abs(markerSubHz - subHz) > 0.1f || markerLoopLabel != loopLabel || markerLooping != looping)
    {
        markerPitchDecayMs = pitchDecayMs;
        markerBodyDecayMs = bodyDecayMs;
        markerSubHz = subHz;
        markerLoopLabel = loopLabel;
        markerLooping = looping;
        repaint();
    }
}

void WaveformComponent::setPlayhead(bool playing, float progress)
{
    if (isPlaying != playing || std::abs(playheadProgress - progress) > 0.005f)
    {
        isPlaying = playing;
        playheadProgress = juce::jlimit(0.0f, 1.0f, progress);
        repaint();
    }
}

void WaveformComponent::setAccentColour(juce::Colour accent)
{
    if (accentColour != accent)
    {
        accentColour = accent;
        repaint();
    }
}

void WaveformComponent::setOnClickAudition(std::function<void()> cb)
{
    onClickAudition = std::move(cb);
}

void WaveformComponent::mouseDown(const juce::MouseEvent&)
{
    if (onClickAudition)
        onClickAudition();
}

void WaveformComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Flat matte scope bezel with 1px hairline border + top directional highlight
    g.setColour(kSurface2);
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);
    g.setColour(kHighlightTop);
    g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + 3.0f, bounds.getRight() - 3.0f);

    // Top silkscreen readout strip (uppercase micro-labels + exact dB/ms)
    auto topBar = bounds.removeFromTop(24.0f).reduced(12.0f, 2.0f);
    g.setColour(accentColour);
    g.fillRect(topBar.getX(), topBar.getCentreY() - 2.0f, 7.0f, 4.0f);

    g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    g.setColour(kTextMuted);
    const juce::String infoText = "SCOPE  ·  44.1 kHz / 24-bit   |   DUR "
        + juce::String(currentDurationMs) + " ms   |   PEAK "
        + juce::String(currentPeakDb, 1) + " dB   |   RMS "
        + juce::String(currentRmsDb, 1) + " dB";
    g.drawText(infoText, topBar.withTrimmedLeft(13.0f), juce::Justification::centredLeft);

    // Bottom calibrated time-base ticks label strip
    auto bottomBar = bounds.removeFromBottom(17.0f).reduced(12.0f, 0.0f);
    auto timeLabelArea = bottomBar.withTrimmedLeft(42.0f);
    g.setFont(juce::Font(juce::FontOptions(9.5f)));
    g.setColour(kTextMuted);
    const int qs[5] = { 0, currentDurationMs / 4, currentDurationMs / 2, (currentDurationMs * 3) / 4, currentDurationMs };
    for (int i = 0; i < 5; ++i)
    {
        const float cellW = timeLabelArea.getWidth() / 5.0f;
        const juce::Justification just = (i == 0) ? juce::Justification::centredLeft
                                       : (i == 4) ? juce::Justification::centredRight
                                                  : juce::Justification::centred;
        g.drawText(juce::String(qs[i]) + " ms",
                   juce::Rectangle<float>(timeLabelArea.getX() + static_cast<float>(i) * cellW,
                                          timeLabelArea.getY(), cellW, timeLabelArea.getHeight()),
                   just, false);
    }

    // Inset matte scope display
    auto screen = bounds.reduced(10.0f, 2.0f);
    g.setColour(kWell);
    g.fillRoundedRectangle(screen, 2.0f);

    const float leftPad = 42.0f;
    const float plotX = screen.getX() + leftPad;
    const float plotW = juce::jmax(100.0f, screen.getWidth() - leftPad - 6.0f);
    const float midY = screen.getCentreY();
    const float maxAmp = screen.getHeight() * 0.44f;

    g.saveState();
    g.reduceClipRegion(screen.toNearestInt());

    // Hairline vertical time grid (10 divisions)
    g.setColour(kTextMuted.withAlpha(0.12f));
    for (int i = 0; i <= 10; ++i)
    {
        const float gx = plotX + (plotW * static_cast<float>(i)) / 10.0f;
        g.drawVerticalLine(static_cast<int>(gx), screen.getY(), screen.getBottom());
    }

    // Calibrated dB amplitude lines & labels (0dB, -6dB, -12dB, -24dB)
    struct DbMark { const char* label; float db; };
    static constexpr DbMark kDbMarks[] = {
        { "0 dB", 0.0f }, { "-6 dB", -6.0f }, { "-12 dB", -12.0f }, { "-24 dB", -24.0f }
    };
    g.setFont(juce::Font(juce::FontOptions(9.0f)));
    for (const auto& m : kDbMarks)
    {
        const float lin = std::pow(10.0f, m.db / 20.0f);
        const float yTop = midY - lin * maxAmp;
        const float yBot = midY + lin * maxAmp;
        g.setColour(m.db == 0.0f ? accentColour.withAlpha(0.24f) : kTextMuted.withAlpha(0.14f));
        g.drawHorizontalLine(static_cast<int>(yTop), plotX, screen.getRight());
        g.drawHorizontalLine(static_cast<int>(yBot), plotX, screen.getRight());

        g.setColour(kTextPrimary.withAlpha(0.52f));
        g.drawText(m.label,
                   juce::Rectangle<float>(screen.getX() + 2.0f, yTop - 6.0f, leftPad - 7.0f, 12.0f),
                   juce::Justification::centredRight, false);
    }

    // Center axis with precision subdivision ticks
    g.setColour(accentColour.withAlpha(0.28f));
    g.drawHorizontalLine(static_cast<int>(midY), plotX, screen.getRight());
    for (int t = 1; t < 40; ++t)
    {
        const float tx = plotX + (plotW * static_cast<float>(t)) / 40.0f;
        const float tickH = (t % 4 == 0) ? 4.0f : 2.0f;
        g.drawVerticalLine(static_cast<int>(tx), midY - tickH, midY + tickH);
    }

    // Crisp vector waveform trace (zero diffuse halo)
    if (!waveformBins.empty())
    {
        const float stepX = plotW / static_cast<float>(juce::jmax<size_t>(1, waveformBins.size() - 1));

        juce::Path envArea;
        juce::Path topTrace;
        juce::Path botTrace;
        envArea.startNewSubPath(plotX, midY);

        for (size_t i = 0; i < waveformBins.size(); ++i)
        {
            const float px = plotX + static_cast<float>(i) * stepX;
            const float pyTop = midY - waveformBins[i] * maxAmp;
            envArea.lineTo(px, pyTop);
            if (i == 0) topTrace.startNewSubPath(px, pyTop);
            else topTrace.lineTo(px, pyTop);
        }
        for (int i = static_cast<int>(waveformBins.size()) - 1; i >= 0; --i)
        {
            const float px = plotX + static_cast<float>(i) * stepX;
            const float pyBot = midY + waveformBins[static_cast<size_t>(i)] * maxAmp;
            envArea.lineTo(px, pyBot);
        }
        envArea.closeSubPath();

        for (size_t i = 0; i < waveformBins.size(); ++i)
        {
            const float px = plotX + static_cast<float>(i) * stepX;
            const float pyBot = midY + waveformBins[i] * maxAmp;
            if (i == 0) botTrace.startNewSubPath(px, pyBot);
            else botTrace.lineTo(px, pyBot);
        }

        g.setColour(accentColour.withAlpha(0.12f));
        g.fillPath(envArea);

        g.setColour(accentColour.withAlpha(0.22f));
        for (size_t i = 0; i < waveformBins.size(); ++i)
        {
            const float px = plotX + static_cast<float>(i) * stepX;
            const float h = juce::jmax(1.0f, waveformBins[i] * maxAmp * 2.0f);
            g.fillRect(px, midY - h * 0.5f, juce::jmax(1.0f, stepX * 0.48f), h);
        }

        g.setColour(accentColour);
        g.strokePath(topTrace, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.strokePath(botTrace, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Subtle CRT structural markers: transient end (TR), body end (CORPS), sub peak diamond (PK) & loop label
    if (currentDurationMs > 0)
    {
        g.setFont(juce::Font(juce::FontOptions(8.2f)));
        if (markerPitchDecayMs > 0 && markerPitchDecayMs < currentDurationMs)
        {
            const float xTr = plotX + (static_cast<float>(markerPitchDecayMs) / static_cast<float>(currentDurationMs)) * plotW;
            const float dashLengths[2] = { 3.0f, 3.0f };
            g.setColour(accentColour.withAlpha(0.24f));
            g.drawDashedLine(juce::Line<float>(xTr, screen.getY() + 2.0f, xTr, screen.getBottom() - 2.0f), dashLengths, 2, 0.8f);
            g.setColour(accentColour.withAlpha(0.42f));
            g.drawText("TR " + juce::String(markerPitchDecayMs) + "ms",
                       juce::Rectangle<float>(xTr + 3.0f, screen.getY() + 3.0f, 56.0f, 11.0f),
                       juce::Justification::centredLeft, false);
        }
        if (markerBodyDecayMs > 0 && markerBodyDecayMs <= currentDurationMs)
        {
            const float xBody = plotX + (static_cast<float>(markerBodyDecayMs) / static_cast<float>(currentDurationMs)) * plotW;
            const float dashLengths[2] = { 4.0f, 4.0f };
            g.setColour(kTextMuted.withAlpha(0.22f));
            g.drawDashedLine(juce::Line<float>(xBody, screen.getY() + 2.0f, xBody, screen.getBottom() - 2.0f), dashLengths, 2, 0.8f);
            g.setColour(kTextMuted.withAlpha(0.42f));
            g.drawText("CORPS " + juce::String(markerBodyDecayMs) + "ms",
                       juce::Rectangle<float>(xBody - 68.0f, screen.getBottom() - 13.0f, 65.0f, 11.0f),
                       juce::Justification::centredRight, false);
        }
        if (!waveformBins.empty())
        {
            size_t peakIdx = 0;
            float peakVal = 0.0f;
            for (size_t i = 0; i < waveformBins.size(); ++i)
            {
                if (waveformBins[i] > peakVal) { peakVal = waveformBins[i]; peakIdx = i; }
            }
            const float xPk = plotX + (static_cast<float>(peakIdx) / static_cast<float>(juce::jmax<size_t>(1, waveformBins.size() - 1))) * plotW;
            const float yPk = midY - peakVal * maxAmp;
            juce::Path diamond;
            diamond.startNewSubPath(xPk, yPk - 3.5f);
            diamond.lineTo(xPk + 3.5f, yPk);
            diamond.lineTo(xPk, yPk + 3.5f);
            diamond.lineTo(xPk - 3.5f, yPk);
            diamond.closeSubPath();
            g.setColour(accentColour.withAlpha(0.45f));
            g.fillPath(diamond);
            if (markerSubHz > 10.0f)
            {
                g.setColour(kTextPrimary.withAlpha(0.36f));
                g.drawText("PK " + juce::String(std::round(markerSubHz), 0) + "Hz",
                           juce::Rectangle<float>(xPk + 5.0f, juce::jmax(screen.getY() + 2.0f, yPk - 6.0f), 64.0f, 11.0f),
                           juce::Justification::centredLeft, false);
            }
        }
        if (markerLoopLabel.isNotEmpty())
        {
            g.setColour(markerLooping ? accentColour.withAlpha(0.50f) : kTextMuted.withAlpha(0.28f));
            const juce::String prefix = markerLooping ? "LOOP · " : "";
            g.drawText(prefix + markerLoopLabel,
                       juce::Rectangle<float>(screen.getRight() - 180.0f, screen.getY() + 3.0f, 172.0f, 11.0f),
                       juce::Justification::centredRight, false);
        }
    }

    // Crisp playhead cursor beam
    if (isPlaying)
    {
        const float px = plotX + playheadProgress * plotW;
        g.setColour(kTextPrimary);
        g.drawLine(px, screen.getY(), px, screen.getBottom(), 1.4f);
    }

    g.restoreState();

    // Crisp inner hairline frame border
    g.setColour(juce::Colour(0xff242c38));
    g.drawRoundedRectangle(screen, 2.0f, 1.0f);
}
