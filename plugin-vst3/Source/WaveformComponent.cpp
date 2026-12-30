#include "WaveformComponent.h"
#include <algorithm>
#include <cmath>

WaveformComponent::WaveformComponent()
{
    setRepaintsOnMouseActivity(true);
    setMouseCursor(juce::MouseCursor::CrosshairCursor);
}

void WaveformComponent::setWaveformData(std::vector<float> bins, int durationMs, float peakDb, float rmsDb)
{
    waveformBins = std::move(bins);
    currentDurationMs = juce::jmax(10, durationMs);
    currentPeakDb = peakDb;
    currentRmsDb = rmsDb;
    repaint();
}

void WaveformComponent::setSpectrumBins(const std::array<float, AudioPostChain::kSpectrumBins>& bins)
{
    spectrumBins = bins;
    repaint();
}

void WaveformComponent::setStructureMarkers(int pitchDecayMs, int bodyDecayMs, float subHz,
                                            const juce::String& loopLabel, bool looping)
{
    markerPitchDecayMs = pitchDecayMs;
    markerBodyDecayMs = bodyDecayMs;
    markerSubHz = subHz;
    markerLoopLabel = loopLabel;
    markerLooping = looping;
    repaint();
}

void WaveformComponent::setPostChainParams(const PostChainParams& params)
{
    if (activeHandle == DragHandle::None)
    {
        postParams = params;
        repaint();
    }
}

void WaveformComponent::setPlayhead(bool playing, float progress)
{
    if (isPlaying != playing || std::abs(playheadProgress - progress) > 0.002f)
    {
        isPlaying = playing;
        playheadProgress = juce::jlimit(0.0f, 1.0f, progress);
        repaint();
    }
}

void WaveformComponent::setGenerating(bool generating, float phase01)
{
    if (isGenerating != generating || generating)
    {
        isGenerating = generating;
        genSweepPhase = phase01;
        repaint();
    }
}

void WaveformComponent::setTheme(StudioThemeId id)
{
    themeId = id;
    repaint();
}

void WaveformComponent::setAccentColour(juce::Colour accent)
{
    accentColour = accent;
    repaint();
}

void WaveformComponent::setOnClickAudition(std::function<void()> cb)
{
    onClickAudition = std::move(cb);
}

juce::Rectangle<float> WaveformComponent::getPlotArea() const noexcept
{
    return getLocalBounds().toFloat().reduced(10.0f, 16.0f).withTrimmedTop(8.0f).withTrimmedBottom(6.0f);
}

WaveformComponent::DragHandle WaveformComponent::hitTestHandle(juce::Point<float> pos) const noexcept
{
    const auto plot = getPlotArea();
    const float w = plot.getWidth();
    const float h = plot.getHeight();
    if (w < 20.0f || h < 20.0f)
        return DragHandle::None;

    const float xStart = plot.getX() + postParams.trimStartNorm * w;
    const float xEnd = plot.getX() + postParams.trimEndNorm * w;
    const float trimW = juce::jmax(10.0f, xEnd - xStart);

    // ADSR draggable nodes when ADSR is enabled
    if (postParams.adsrEnabled)
    {
        const float totalMs = static_cast<float>(juce::jmax(20, currentDurationMs));
        float aN = juce::jlimit(0.0f, 0.8f, postParams.adsrAttackMs / totalMs);
        float dN = juce::jlimit(0.01f, 0.85f, postParams.adsrDecayMs / totalMs);
        float rN = juce::jlimit(0.01f, 0.85f, postParams.adsrReleaseMs / totalMs);
        const float sum = aN + dN + rN;
        if (sum > 0.96f)
        {
            const float sc = 0.96f / sum;
            aN *= sc; dN *= sc; rN *= sc;
        }
        const float sust = juce::jlimit(0.0f, 1.0f, postParams.adsrSustain);

        const juce::Point<float> ptA(xStart + aN * trimW, plot.getY() + 2.0f);
        const juce::Point<float> ptD(xStart + (aN + dN) * trimW, plot.getBottom() - sust * h);
        const juce::Point<float> ptR(xEnd - rN * trimW, plot.getBottom() - sust * h);

        if (pos.getDistanceFrom(ptA) <= 10.0f) return DragHandle::AdsrAttack;
        if (pos.getDistanceFrom(ptD) <= 10.0f) return DragHandle::AdsrDecay;
        if (pos.getDistanceFrom(ptR) <= 10.0f) return DragHandle::AdsrRelease;
        if (std::abs(pos.y - ptD.y) <= 8.0f && pos.x > ptD.x + 8.0f && pos.x < ptR.x - 8.0f)
            return DragHandle::AdsrSustain;
    }

    // Fade In / Fade Out top corner handles
    const float durMs = static_cast<float>(juce::jmax(20, currentDurationMs));
    const float xFi = juce::jlimit(xStart, xEnd, xStart + (postParams.fadeInMs / durMs) * trimW);
    const float xFo = juce::jlimit(xStart, xEnd, xEnd - (postParams.fadeOutMs / durMs) * trimW);
    if (pos.getDistanceFrom({ xFi, plot.getY() + 6.0f }) <= 9.0f)
        return DragHandle::FadeIn;
    if (pos.getDistanceFrom({ xFo, plot.getY() + 6.0f }) <= 9.0f)
        return DragHandle::FadeOut;

    // Vertical Trim Start / End rails
    if (std::abs(pos.x - xStart) <= 8.0f)
        return DragHandle::TrimStart;
    if (std::abs(pos.x - xEnd) <= 8.0f)
        return DragHandle::TrimEnd;

    return DragHandle::None;
}

void WaveformComponent::updateHandleFromMouse(DragHandle h, juce::Point<float> pos, bool commit)
{
    const auto plot = getPlotArea();
    const float w = juce::jmax(10.0f, plot.getWidth());
    const float hPx = juce::jmax(10.0f, plot.getHeight());
    const float normX = juce::jlimit(0.0f, 1.0f, (pos.x - plot.getX()) / w);
    const float normY = juce::jlimit(0.0f, 1.0f, (plot.getBottom() - pos.y) / hPx);
    const float totalMs = static_cast<float>(juce::jmax(20, currentDurationMs));

    const float xStart = plot.getX() + postParams.trimStartNorm * w;
    const float xEnd = plot.getX() + postParams.trimEndNorm * w;
    const float trimW = juce::jmax(10.0f, xEnd - xStart);
    const float relTrim = juce::jlimit(0.0f, 1.0f, (pos.x - xStart) / trimW);

    switch (h)
    {
        case DragHandle::TrimStart:
            postParams.trimStartNorm = juce::jlimit(0.0f, postParams.trimEndNorm - 0.05f, normX);
            postParams.autoTrimSilence = false;
            break;
        case DragHandle::TrimEnd:
            postParams.trimEndNorm = juce::jlimit(postParams.trimStartNorm + 0.05f, 1.0f, normX);
            postParams.autoTrimSilence = false;
            break;
        case DragHandle::FadeIn:
            postParams.fadeInMs = juce::jlimit(0.0f, 120.0f, relTrim * totalMs);
            break;
        case DragHandle::FadeOut:
            postParams.fadeOutMs = juce::jlimit(0.0f, 250.0f, (1.0f - relTrim) * totalMs);
            break;
        case DragHandle::AdsrAttack:
            postParams.adsrAttackMs = juce::jlimit(0.0f, 600.0f, relTrim * totalMs);
            break;
        case DragHandle::AdsrDecay:
        {
            const float aMs = postParams.adsrAttackMs;
            postParams.adsrDecayMs = juce::jlimit(5.0f, 1500.0f, relTrim * totalMs - aMs);
            postParams.adsrSustain = juce::jlimit(0.0f, 1.0f, normY);
            break;
        }
        case DragHandle::AdsrSustain:
            postParams.adsrSustain = juce::jlimit(0.0f, 1.0f, normY);
            break;
        case DragHandle::AdsrRelease:
            postParams.adsrReleaseMs = juce::jlimit(5.0f, 1500.0f, (1.0f - relTrim) * totalMs);
            postParams.adsrSustain = juce::jlimit(0.0f, 1.0f, normY);
            break;
        case DragHandle::None:
        default:
            return;
    }

    if (onHoverInfo)
        onHoverInfo(describeHandle(h));
    if (onPostChainChanged)
        onPostChainChanged(postParams, commit);
    repaint();
}

juce::String WaveformComponent::describeHandle(DragHandle h) const
{
    switch (h)
    {
        case DragHandle::TrimStart:   return "Trim Debut: " + juce::String(postParams.trimStartNorm * 100.0f, 1) + "% (zero-crossing " + juce::String(postParams.zeroCrossSnap ? "ON" : "OFF") + ")";
        case DragHandle::TrimEnd:     return "Trim Fin: " + juce::String(postParams.trimEndNorm * 100.0f, 1) + "% (zero-crossing " + juce::String(postParams.zeroCrossSnap ? "ON" : "OFF") + ")";
        case DragHandle::FadeIn:      return "Fade In: " + juce::String(postParams.fadeInMs, 1) + " ms (micro-fade cosinus)";
        case DragHandle::FadeOut:     return "Fade Out: " + juce::String(postParams.fadeOutMs, 1) + " ms (anti-clic)";
        case DragHandle::AdsrAttack:  return "ADSR Attack: " + juce::String(postParams.adsrAttackMs, 0) + " ms";
        case DragHandle::AdsrDecay:   return "ADSR Decay: " + juce::String(postParams.adsrDecayMs, 0) + " ms  |  Sustain: " + juce::String(juce::roundToInt(postParams.adsrSustain * 100.0f)) + "%";
        case DragHandle::AdsrSustain: return "ADSR Sustain: " + juce::String(juce::roundToInt(postParams.adsrSustain * 100.0f)) + "%";
        case DragHandle::AdsrRelease: return "ADSR Release: " + juce::String(postParams.adsrReleaseMs, 0) + " ms";
        case DragHandle::None:
        default:
            return "Oscilloscope: clic pour ecouter | glisser les rails Debut/Fin, Fade ou noeuds ADSR";
    }
}

void WaveformComponent::mouseDown(const juce::MouseEvent& e)
{
    const auto h = hitTestHandle(e.position);
    if (h != DragHandle::None)
    {
        activeHandle = h;
        updateHandleFromMouse(h, e.position, false);
        return;
    }
    if (onClickAudition)
        onClickAudition();
}

void WaveformComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (activeHandle != DragHandle::None)
        updateHandleFromMouse(activeHandle, e.position, false);
}

void WaveformComponent::mouseUp(const juce::MouseEvent& e)
{
    if (activeHandle != DragHandle::None)
    {
        const auto h = activeHandle;
        updateHandleFromMouse(h, e.position, true);
        activeHandle = DragHandle::None;
    }
}

void WaveformComponent::mouseMove(const juce::MouseEvent& e)
{
    const auto h = hitTestHandle(e.position);
    if (h != hoverHandle)
    {
        hoverHandle = h;
        if (h == DragHandle::TrimStart || h == DragHandle::TrimEnd)
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        else if (h == DragHandle::AdsrSustain)
            setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
        else if (h != DragHandle::None)
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        else
            setMouseCursor(juce::MouseCursor::CrosshairCursor);
        repaint();
    }
    if (onHoverInfo)
        onHoverInfo(describeHandle(h));
}

void WaveformComponent::mouseExit(const juce::MouseEvent&)
{
    hoverHandle = DragHandle::None;
    if (onHoverInfo)
        onHoverInfo({});
    repaint();
}

void WaveformComponent::paint(juce::Graphics& g)
{
    const auto p = StudioTheme::getPalette(themeId);
    const auto bounds = getLocalBounds().toFloat();
    StudioTheme::paintRecessedBay(g, bounds, p, p.well, 1.0f);

    const auto plot = getPlotArea();
    const float w = plot.getWidth();
    const float h = plot.getHeight();
    const float midY = plot.getCentreY();

    // 1. Subtle log-frequency FFT spectrum behind waveform
    float maxSpec = 0.0f;
    for (float v : spectrumBins) maxSpec = std::max(maxSpec, v);
    if (maxSpec > 0.02f)
    {
        const int n = static_cast<int>(spectrumBins.size());
        const float barW = w / static_cast<float>(n);
        juce::Path specFill;
        specFill.startNewSubPath(plot.getX(), plot.getBottom());
        for (int i = 0; i < n; ++i)
        {
            const float x = plot.getX() + (static_cast<float>(i) + 0.5f) * barW;
            const float y = plot.getBottom() - juce::jlimit(0.0f, 1.0f, spectrumBins[static_cast<size_t>(i)]) * (h * 0.62f);
            specFill.lineTo(x, y);
        }
        specFill.lineTo(plot.getRight(), plot.getBottom());
        specFill.closeSubPath();
        g.setColour(accentColour.withAlpha(0.11f));
        g.fillPath(specFill);
        g.setColour(accentColour.withAlpha(0.24f));
        g.strokePath(specFill, juce::PathStrokeType(0.85f));
    }

    // 2. Calibrated oscilloscope graticule (0 dB, -6 dB, time divisions)
    g.setColour(juce::Colour(0x16dce8f5));
    for (int i = 1; i < 8; ++i)
        g.drawVerticalLine(static_cast<int>(plot.getX() + w * (static_cast<float>(i) / 8.0f)), plot.getY(), plot.getBottom());
    g.drawHorizontalLine(static_cast<int>(midY - h * 0.25f), plot.getX(), plot.getRight());
    g.drawHorizontalLine(static_cast<int>(midY + h * 0.25f), plot.getX(), plot.getRight());

    g.setColour(juce::Colour(0x36dce8f5));
    g.drawHorizontalLine(static_cast<int>(midY), plot.getX(), plot.getRight());

    // 3. Subtle structure markers (pitch/body decay)
    if (markerPitchDecayMs > 0 && currentDurationMs > 0)
    {
        const float px = plot.getX() + juce::jlimit(0.04f, 0.96f, static_cast<float>(markerPitchDecayMs) / static_cast<float>(currentDurationMs)) * w;
        g.setColour(juce::Colour(0x285cb8ff));
        g.drawVerticalLine(static_cast<int>(px), plot.getY(), plot.getBottom());
    }
    if (markerBodyDecayMs > 0 && currentDurationMs > 0)
    {
        const float bx = plot.getX() + juce::jlimit(0.08f, 0.98f, static_cast<float>(markerBodyDecayMs) / static_cast<float>(currentDurationMs)) * w;
        g.setColour(juce::Colour(0x224ac48c));
        g.drawVerticalLine(static_cast<int>(bx), plot.getY(), plot.getBottom());
    }

    // 4. Crisp waveform fill + center trace
    if (!waveformBins.empty())
    {
        const int n = static_cast<int>(waveformBins.size());
        const float maxAmp = h * 0.45f;
        juce::Path envFill;
        juce::Path centerLine;

        envFill.startNewSubPath(plot.getX(), midY);
        for (int i = 0; i < n; ++i)
        {
            const float x = plot.getX() + (static_cast<float>(i) / static_cast<float>(juce::jmax(1, n - 1))) * w;
            const float amp = std::abs(waveformBins[static_cast<size_t>(i)]) * maxAmp;
            envFill.lineTo(x, midY - amp);
        }
        for (int i = n - 1; i >= 0; --i)
        {
            const float x = plot.getX() + (static_cast<float>(i) / static_cast<float>(juce::jmax(1, n - 1))) * w;
            const float amp = std::abs(waveformBins[static_cast<size_t>(i)]) * maxAmp;
            envFill.lineTo(x, midY + amp);
        }
        envFill.closeSubPath();

        g.setColour(accentColour.withAlpha(0.24f));
        g.fillPath(envFill);
        g.setColour(accentColour.withAlpha(0.88f));
        g.strokePath(envFill, juce::PathStrokeType(1.05f));

        for (int i = 0; i < n; ++i)
        {
            const float x = plot.getX() + (static_cast<float>(i) / static_cast<float>(juce::jmax(1, n - 1))) * w;
            const float y = midY - waveformBins[static_cast<size_t>(i)] * maxAmp * 0.92f;
            if (i == 0) centerLine.startNewSubPath(x, y);
            else centerLine.lineTo(x, y);
        }
        g.setColour(accentColour.brighter(0.45f).withAlpha(0.55f));
        g.strokePath(centerLine, juce::PathStrokeType(0.95f));
    }

    // 5. Dimmed Trim Start / End regions + vertical draggable rails
    const float xStart = plot.getX() + juce::jlimit(0.0f, 0.95f, postParams.trimStartNorm) * w;
    const float xEnd = plot.getX() + juce::jlimit(postParams.trimStartNorm + 0.04f, 1.0f, postParams.trimEndNorm) * w;
    const float trimW = juce::jmax(8.0f, xEnd - xStart);

    if (postParams.trimStartNorm > 0.004f)
    {
        g.setColour(juce::Colour(0x9006080c));
        g.fillRect(plot.getX(), plot.getY(), xStart - plot.getX(), h);
    }
    if (postParams.trimEndNorm < 0.996f)
    {
        g.setColour(juce::Colour(0x9006080c));
        g.fillRect(xEnd, plot.getY(), plot.getRight() - xEnd, h);
    }

    // Fade In / Out curve shades
    const float durMs = static_cast<float>(juce::jmax(20, currentDurationMs));
    const float xFi = juce::jlimit(xStart, xEnd, xStart + (postParams.fadeInMs / durMs) * trimW);
    const float xFo = juce::jlimit(xStart, xEnd, xEnd - (postParams.fadeOutMs / durMs) * trimW);

    juce::Path fadeLine;
    fadeLine.startNewSubPath(xStart, plot.getBottom());
    fadeLine.quadraticTo((xStart + xFi) * 0.5f, plot.getY() + h * 0.25f, xFi, plot.getY() + 3.0f);
    fadeLine.startNewSubPath(xFo, plot.getY() + 3.0f);
    fadeLine.quadraticTo((xFo + xEnd) * 0.5f, plot.getY() + h * 0.25f, xEnd, plot.getBottom());
    g.setColour(juce::Colour(0x90e0a13e));
    g.strokePath(fadeLine, juce::PathStrokeType(1.1f));

    auto drawRail = [&](float rx, bool isStart, bool active)
    {
        const juce::Colour rc = active ? juce::Colour(0xffffd479) : juce::Colour(0xc8e0a13e);
        g.setColour(rc);
        g.fillRect(rx - 0.75f, plot.getY(), 1.5f, h);
        // Tiny tab handle at top
        juce::Path tab;
        const float dir = isStart ? 1.0f : -1.0f;
        tab.addTriangle(rx, plot.getY(), rx + dir * 7.0f, plot.getY(), rx, plot.getY() + 8.0f);
        g.fillPath(tab);
    };
    drawRail(xStart, true, activeHandle == DragHandle::TrimStart || hoverHandle == DragHandle::TrimStart);
    drawRail(xEnd, false, activeHandle == DragHandle::TrimEnd || hoverHandle == DragHandle::TrimEnd);

    // Fade drag dots
    auto drawDot = [&](float dx, float dy, juce::Colour c, bool hl)
    {
        const float r = hl ? 4.5f : 3.2f;
        g.setColour(juce::Colour(0xff0b0e12));
        g.fillEllipse(dx - r - 1.0f, dy - r - 1.0f, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f);
        g.setColour(c);
        g.fillEllipse(dx - r, dy - r, r * 2.0f, r * 2.0f);
    };
    drawDot(xFi, plot.getY() + 5.0f, juce::Colour(0xffe0a13e),
            activeHandle == DragHandle::FadeIn || hoverHandle == DragHandle::FadeIn);
    drawDot(xFo, plot.getY() + 5.0f, juce::Colour(0xffe0a13e),
            activeHandle == DragHandle::FadeOut || hoverHandle == DragHandle::FadeOut);

    // 6. Graphic ADSR Envelope Overlay (Exp / Lin / Log)
    if (postParams.adsrEnabled)
    {
        float aN = juce::jlimit(0.0f, 0.8f, postParams.adsrAttackMs / durMs);
        float dN = juce::jlimit(0.01f, 0.85f, postParams.adsrDecayMs / durMs);
        float rN = juce::jlimit(0.01f, 0.85f, postParams.adsrReleaseMs / durMs);
        const float sum = aN + dN + rN;
        if (sum > 0.96f)
        {
            const float sc = 0.96f / sum;
            aN *= sc; dN *= sc; rN *= sc;
        }
        const float sust = juce::jlimit(0.0f, 1.0f, postParams.adsrSustain);
        const float xA = xStart + aN * trimW;
        const float xD = xStart + (aN + dN) * trimW;
        const float xR = xEnd - rN * trimW;
        const float yS = plot.getBottom() - sust * h;

        juce::Path env;
        env.startNewSubPath(xStart, plot.getBottom());
        constexpr int kSegs = 20;
        for (int i = 1; i <= kSegs; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(kSegs);
            const float gVal = AudioPostChain::evalAdsrCurve(u, postParams.adsrCurveMode);
            env.lineTo(xStart + u * (xA - xStart), plot.getBottom() - gVal * h);
        }
        for (int i = 1; i <= kSegs; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(kSegs);
            const float gVal = 1.0f + (sust - 1.0f) * AudioPostChain::evalAdsrCurve(u, postParams.adsrCurveMode);
            env.lineTo(xA + u * (xD - xA), plot.getBottom() - gVal * h);
        }
        env.lineTo(xR, yS);
        for (int i = 1; i <= kSegs; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(kSegs);
            const float gVal = sust * (1.0f - AudioPostChain::evalAdsrCurve(u, postParams.adsrCurveMode));
            env.lineTo(xR + u * (xEnd - xR), plot.getBottom() - gVal * h);
        }

        const juce::Colour envCol(0xff4ac48c);
        g.setColour(envCol.withAlpha(0.92f));
        g.strokePath(env, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        drawDot(xA, plot.getY() + 2.0f, envCol, activeHandle == DragHandle::AdsrAttack || hoverHandle == DragHandle::AdsrAttack);
        drawDot(xD, yS, envCol, activeHandle == DragHandle::AdsrDecay || hoverHandle == DragHandle::AdsrDecay);
        drawDot(xR, yS, envCol, activeHandle == DragHandle::AdsrRelease || hoverHandle == DragHandle::AdsrRelease);
    }

    // 7. Crisp Playhead Beam
    if (isPlaying)
    {
        const float px = plot.getX() + playheadProgress * w;
        g.setColour(juce::Colour(0xffe8eef6).withAlpha(0.92f));
        g.fillRect(px - 0.75f, plot.getY(), 1.5f, h);
    }

    // 8. Generation Sweep Progress Bar
    if (isGenerating)
    {
        const float barY = bounds.getBottom() - 3.0f;
        g.setColour(accentColour.withAlpha(0.18f));
        g.fillRect(bounds.getX() + 1.0f, barY, bounds.getWidth() - 2.0f, 2.0f);
        const float sweepW = bounds.getWidth() * 0.28f;
        const float sweepX = bounds.getX() + std::fmod(genSweepPhase, 1.0f) * (bounds.getWidth() + sweepW) - sweepW;
        g.setColour(accentColour);
        g.fillRect(juce::jlimit(bounds.getX() + 1.0f, bounds.getRight() - 1.0f, sweepX),
                   barY, sweepW, 2.0f);
    }

    // 9. Minimalist calibrated telemetry corners inside OLED glass (zero clutter prose)
    g.setFont(StudioTheme::makeMono(9.2f, true));
    g.setColour(juce::Colour(0xff9aa7b8));
    juce::String topLeft = juce::String(currentDurationMs) + " ms";
    if (markerSubHz >= 20.0f)
        topLeft += "  |  " + juce::String(markerSubHz, 0) + " Hz";
    g.drawText(topLeft, static_cast<int>(plot.getX()), 4, 220, 14, juce::Justification::centredLeft, false);

    g.setColour(currentPeakDb > -0.25f ? juce::Colour(0xffe0a13e) : juce::Colour(0xff9aa7b8));
    g.drawText("PK " + juce::String(currentPeakDb, 1) + " dB   RMS " + juce::String(currentRmsDb, 1) + " dB",
               static_cast<int>(plot.getRight() - 210), 4, 210, 14, juce::Justification::centredRight, false);

    // Subtle bottom time ticks
    g.setFont(StudioTheme::makeMono(8.0f));
    g.setColour(juce::Colour(0x669aa7b8));
    for (int i = 0; i <= 4; ++i)
    {
        const float t = static_cast<float>(i) * 0.25f;
        const int ms = juce::roundToInt(static_cast<float>(currentDurationMs) * t);
        const float tx = plot.getX() + w * t;
        const juce::Justification j = (i == 0) ? juce::Justification::centredLeft
                                    : (i == 4) ? juce::Justification::centredRight
                                               : juce::Justification::centred;
        g.drawText(juce::String(ms) + (i == 4 ? " ms" : ""),
                   static_cast<int>(tx - 24), static_cast<int>(plot.getBottom() + 1), 48, 12, j, false);
    }

    if (markerLooping && markerLoopLabel.isNotEmpty())
    {
        g.setColour(accentColour.brighter(0.25f));
        g.setFont(StudioTheme::makeMono(8.5f, true));
        g.drawText("LOOP " + markerLoopLabel, static_cast<int>(plot.getCentreX() - 90), 4, 180, 14,
                   juce::Justification::centred, false);
    }
}
