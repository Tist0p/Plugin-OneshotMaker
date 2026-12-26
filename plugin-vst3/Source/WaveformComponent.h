#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

class WaveformComponent : public juce::Component
{
public:
    WaveformComponent();

    void setWaveformData(std::vector<float> bins, int durationMs, float peakDb, float rmsDb);
    void setStructureMarkers(int pitchDecayMs, int bodyDecayMs, float subHz, const juce::String& loopLabel, bool looping);
    void setPlayhead(bool playing, float progress);
    void setAccentColour(juce::Colour accent);
    void setOnClickAudition(std::function<void()> cb);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    std::vector<float> waveformBins;
    juce::Colour accentColour { 0xff5cb8ff };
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
    std::function<void()> onClickAudition;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveformComponent)
};
