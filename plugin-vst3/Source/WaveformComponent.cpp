#include "WaveformComponent.h"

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

    // Boîtier OLED sombre
    g.setColour(juce::Colour(0xff0b0d10));
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);

    // Barre supérieure métriques
    auto topBar = bounds.removeFromTop(28.0f);
    g.setColour(juce::Colour(0xff111419));
    g.fillRect(topBar);
    g.setColour(juce::Colours::white.withAlpha(0.07f));
    g.drawHorizontalLine(static_cast<int>(topBar.getBottom()), bounds.getX(), bounds.getRight());

    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(juce::Colour(0xff9aa3b2));
    const juce::String infoText = "44.1 kHz / 24-bit · One-Shot   |   Duree: "
        + juce::String(currentDurationMs) + " ms   |   Peak: "
        + juce::String(currentPeakDb, 1) + " dB   |   RMS: "
        + juce::String(currentRmsDb, 1) + " dB";
    g.drawText(infoText, topBar.reduced(12.0f, 0.0f), juce::Justification::centredLeft);

    auto waveArea = bounds.reduced(8.0f, 10.0f);
    const float midY = waveArea.getCentreY();

    // Grille de précision
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    for (int i = 1; i < 8; ++i)
    {
        const float x = waveArea.getX() + (waveArea.getWidth() * static_cast<float>(i)) / 8.0f;
        g.drawVerticalLine(static_cast<int>(x), waveArea.getY(), waveArea.getBottom());
    }
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.drawHorizontalLine(static_cast<int>(midY), waveArea.getX(), waveArea.getRight());

    if (!waveformBins.empty())
    {
        const float maxAmp = waveArea.getHeight() * 0.45f;
        const float barW = waveArea.getWidth() / static_cast<float>(waveformBins.size());

        g.setColour(juce::Colour(0xffff8c24));
        for (size_t i = 0; i < waveformBins.size(); ++i)
        {
            const float x = waveArea.getX() + static_cast<float>(i) * barW;
            const float h = juce::jmax(2.0f, waveformBins[i] * maxAmp * 2.0f);
            g.fillRect(x, midY - h * 0.5f, juce::jmax(1.2f, barW - 1.0f), h);
        }
    }

    if (isPlaying)
    {
        const float px = waveArea.getX() + playheadProgress * waveArea.getWidth();
        g.setColour(juce::Colour(0xfff8fafc));
        g.drawLine(px, waveArea.getY(), px, waveArea.getBottom(), 1.5f);
    }
}
