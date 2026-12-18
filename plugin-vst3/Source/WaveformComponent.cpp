#include "WaveformComponent.h"

namespace
{
void drawScrew(juce::Graphics& g, float cx, float cy, float r)
{
    juce::ColourGradient grad(juce::Colour(0xff667285), cx - r * 0.35f, cy - r * 0.35f,
                              juce::Colour(0xff12151b), cx + r * 0.8f, cy + r * 0.8f, true);
    g.setGradientFill(grad);
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour(juce::Colour(0xff090b0f));
    g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 0.8f);

    const float slot = r * 0.62f;
    g.drawLine(cx - slot, cy - slot * 0.55f, cx + slot, cy + slot * 0.55f, 1.2f);
    g.drawLine(cx - slot * 0.55f, cy + slot, cx + slot * 0.55f, cy - slot, 1.2f);
}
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

void WaveformComponent::setPlayhead(bool playing, float progress)
{
    if (isPlaying != playing || std::abs(playheadProgress - progress) > 0.005f)
    {
        isPlaying = playing;
        playheadProgress = juce::jlimit(0.0f, 1.0f, progress);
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
    const juce::Colour neonBlue { 0xff7ee8ff };
    const juce::Colour neonCore { 0xffd2f9ff };

    // Engraved boxy dark CRT monitor bezel
    juce::ColourGradient bezelGrad(juce::Colour(0xff1d2128), 0.0f, 0.0f,
                                   juce::Colour(0xff0b0e12), 0.0f, bounds.getBottom(), false);
    g.setGradientFill(bezelGrad);
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(juce::Colour(0xff2d3440));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);

    // Four machined corner mounting screws
    drawScrew(g, bounds.getX() + 11.0f, bounds.getY() + 11.0f, 4.5f);
    drawScrew(g, bounds.getRight() - 11.0f, bounds.getY() + 11.0f, 4.5f);
    drawScrew(g, bounds.getX() + 11.0f, bounds.getBottom() - 11.0f, 4.5f);
    drawScrew(g, bounds.getRight() - 11.0f, bounds.getBottom() - 11.0f, 4.5f);

    // Top silkscreen readout strip with rectangular LED indicator
    auto topBar = bounds.removeFromTop(26.0f).reduced(24.0f, 2.0f);
    g.setColour(juce::Colour(0xffb8f5ff).withAlpha(0.32f));
    g.fillRect(topBar.getX() - 1.5f, topBar.getCentreY() - 3.5f, 11.0f, 7.0f);
    g.setColour(juce::Colour(0xffb8f5ff));
    g.fillRect(topBar.getX(), topBar.getCentreY() - 2.0f, 8.0f, 4.0f);

    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(juce::Colour(0xff7f8a99));
    const juce::String infoText = "CRT SCOPE  ·  44.1 kHz / 24-bit   |   DUR: "
        + juce::String(currentDurationMs) + " ms   |   PEAK: "
        + juce::String(currentPeakDb, 1) + " dB   |   RMS: "
        + juce::String(currentRmsDb, 1) + " dB";
    g.drawText(infoText, topBar.withTrimmedLeft(15.0f), juce::Justification::centredLeft);

    // Bottom time-base ticks label strip
    auto bottomBar = bounds.removeFromBottom(18.0f).reduced(24.0f, 0.0f);
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.setColour(juce::Colour(0xff6b7788));
    const int qs[5] = { 0, currentDurationMs / 4, currentDurationMs / 2, (currentDurationMs * 3) / 4, currentDurationMs };
    for (int i = 0; i < 5; ++i)
    {
        const float cellW = bottomBar.getWidth() / 5.0f;
        const juce::Justification just = (i == 0) ? juce::Justification::centredLeft
                                       : (i == 4) ? juce::Justification::centredRight
                                                  : juce::Justification::centred;
        g.drawText(juce::String(qs[i]) + " ms",
                   juce::Rectangle<float>(bottomBar.getX() + static_cast<float>(i) * cellW,
                                          bottomBar.getY(), cellW, bottomBar.getHeight()),
                   just, false);
    }

    // Inset boxy CRT phosphor screen
    auto screen = bounds.reduced(20.0f, 2.0f);
    juce::ColourGradient glassGrad(juce::Colour(0xff0b1b26), screen.getCentreX(), screen.getCentreY(),
                                   juce::Colour(0xff04080d), screen.getX(), screen.getY(), true);
    g.setGradientFill(glassGrad);
    g.fillRoundedRectangle(screen, 2.0f);

    // Fine CRT graticule
    g.saveState();
    g.reduceClipRegion(screen.toNearestInt());

    const float midY = screen.getCentreY();
    g.setColour(neonBlue.withAlpha(0.09f));
    for (int i = 1; i < 10; ++i)
    {
        const float gx = screen.getX() + (screen.getWidth() * static_cast<float>(i)) / 10.0f;
        g.drawVerticalLine(static_cast<int>(gx), screen.getY(), screen.getBottom());
    }
    for (int j = 1; j < 6; ++j)
    {
        const float gy = screen.getY() + (screen.getHeight() * static_cast<float>(j)) / 6.0f;
        g.drawHorizontalLine(static_cast<int>(gy), screen.getX(), screen.getRight());
    }

    // Center axis with fine subdivision ticks
    g.setColour(neonBlue.withAlpha(0.24f));
    g.drawHorizontalLine(static_cast<int>(midY), screen.getX(), screen.getRight());
    for (int t = 1; t < 40; ++t)
    {
        const float tx = screen.getX() + (screen.getWidth() * static_cast<float>(t)) / 40.0f;
        const float tickH = (t % 5 == 0) ? 4.0f : 2.0f;
        g.drawVerticalLine(static_cast<int>(tx), midY - tickH, midY + tickH);
    }

    // Phosphor waveform trace (dual-pass glow + envelope fill)
    if (!waveformBins.empty())
    {
        const float maxAmp = screen.getHeight() * 0.42f;
        const float stepX = screen.getWidth() / static_cast<float>(juce::jmax<size_t>(1, waveformBins.size() - 1));

        juce::Path envArea;
        juce::Path topTrace;
        juce::Path botTrace;
        envArea.startNewSubPath(screen.getX(), midY);

        for (size_t i = 0; i < waveformBins.size(); ++i)
        {
            const float px = screen.getX() + static_cast<float>(i) * stepX;
            const float pyTop = midY - waveformBins[i] * maxAmp;
            envArea.lineTo(px, pyTop);
            if (i == 0)
                topTrace.startNewSubPath(px, pyTop);
            else
                topTrace.lineTo(px, pyTop);
        }

        for (int i = static_cast<int>(waveformBins.size()) - 1; i >= 0; --i)
        {
            const float px = screen.getX() + static_cast<float>(i) * stepX;
            const float pyBot = midY + waveformBins[static_cast<size_t>(i)] * maxAmp;
            envArea.lineTo(px, pyBot);
        }
        envArea.closeSubPath();

        for (size_t i = 0; i < waveformBins.size(); ++i)
        {
            const float px = screen.getX() + static_cast<float>(i) * stepX;
            const float pyBot = midY + waveformBins[i] * maxAmp;
            if (i == 0)
                botTrace.startNewSubPath(px, pyBot);
            else
                botTrace.lineTo(px, pyBot);
        }

        g.setColour(neonBlue.withAlpha(0.11f));
        g.fillPath(envArea);

        // Soft transient inner lines
        g.setColour(neonBlue.withAlpha(0.20f));
        for (size_t i = 0; i < waveformBins.size(); ++i)
        {
            const float px = screen.getX() + static_cast<float>(i) * stepX;
            const float h = juce::jmax(1.2f, waveformBins[i] * maxAmp * 2.0f);
            g.fillRect(px, midY - h * 0.5f, juce::jmax(1.0f, stepX * 0.48f), h);
        }

        // Phosphor outer halo
        g.setColour(neonBlue.withAlpha(0.40f));
        g.strokePath(topTrace, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.strokePath(botTrace, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Hot pale neon core trace
        g.setColour(neonCore);
        g.strokePath(topTrace, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.strokePath(botTrace, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Playhead cursor beam
    if (isPlaying)
    {
        const float px = screen.getX() + playheadProgress * screen.getWidth();
        g.setColour(neonBlue.withAlpha(0.45f));
        g.drawLine(px, screen.getY(), px, screen.getBottom(), 4.0f);
        g.setColour(juce::Colours::white);
        g.drawLine(px, screen.getY(), px, screen.getBottom(), 1.4f);
    }

    // Subtle glass scanlines + diagonal specular sheen
    g.setColour(juce::Colours::black.withAlpha(0.10f));
    for (float sy = screen.getY(); sy < screen.getBottom(); sy += 3.0f)
        g.drawHorizontalLine(static_cast<int>(sy), screen.getX(), screen.getRight());

    juce::ColourGradient sheen(juce::Colours::white.withAlpha(0.05f), screen.getX(), screen.getY(),
                               juce::Colours::transparentWhite, screen.getCentreX(), screen.getCentreY(), false);
    g.setGradientFill(sheen);
    g.fillRect(screen);

    g.restoreState();

    // Inner recessed screen frame border
    g.setColour(juce::Colour(0xff04060a));
    g.drawRoundedRectangle(screen, 6.0f, 2.0f);
    g.setColour(neonBlue.withAlpha(0.16f));
    g.drawRoundedRectangle(screen.expanded(0.8f), 6.5f, 1.0f);
}
