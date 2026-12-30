#pragma once

#include "AudioPostChain.h"
#include "StudioTheme.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include <vector>

class WaveformComponent : public juce::Component
{
public:
    WaveformComponent();

    void setWaveformData(std::vector<float> bins, int durationMs, float peakDb, float rmsDb);
    void setSpectrumBins(const std::array<float, AudioPostChain::kSpectrumBins>& bins);
    void setStructureMarkers(int pitchDecayMs, int bodyDecayMs, float subHz, const juce::String& loopLabel, bool looping);
    void setPostChainParams(const PostChainParams& params);
    void setPlayhead(bool playing, float progress);
    void setGenerating(bool generating, float phase01 = 0.0f);
    void setTheme(StudioThemeId id);
    void setAccentColour(juce::Colour accent);
    void setOnClickAudition(std::function<void()> cb);

    std::function<void(const PostChainParams&, bool commit)> onPostChainChanged;
    std::function<void(const juce::String&)> onHoverInfo;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;

private:
    enum class DragHandle
    {
        None = 0,
        TrimStart,
        TrimEnd,
        FadeIn,
        FadeOut,
        AdsrAttack,
        AdsrDecay,
        AdsrSustain,
        AdsrRelease
    };

    juce::Rectangle<float> getPlotArea() const noexcept;
    DragHandle hitTestHandle(juce::Point<float> pos) const noexcept;
    void updateHandleFromMouse(DragHandle h, juce::Point<float> pos, bool commit);
    juce::String describeHandle(DragHandle h) const;

    std::vector<float> waveformBins;
    std::array<float, AudioPostChain::kSpectrumBins> spectrumBins {};
    PostChainParams postParams;
    StudioThemeId themeId = StudioThemeId::DarkMatte;
    juce::Colour accentColour { 0xff4fa8eb };
    int currentDurationMs = 360;
    float currentPeakDb = -0.4f;
    float currentRmsDb = -9.5f;
    int markerPitchDecayMs = 0;
    int markerBodyDecayMs = 0;
    float markerSubHz = 0.0f;
    juce::String markerLoopLabel;
    bool markerLooping = false;
    bool isPlaying = false;
    float playheadProgress = 0.0f;
    bool isGenerating = false;
    float genSweepPhase = 0.0f;
    DragHandle activeHandle = DragHandle::None;
    DragHandle hoverHandle = DragHandle::None;
    std::function<void()> onClickAudition;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveformComponent)
};
