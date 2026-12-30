#pragma once

#include "StudioTheme.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

class MeterBridgeComponent : public juce::Component
{
public:
    MeterBridgeComponent();

    void setTheme(StudioThemeId id);
    void setAccentColour(juce::Colour accent);
    void updateLevels(float livePeakL, float livePeakR,
                      float liveRmsL, float liveRmsR,
                      bool clipEvent, float staticGrDb,
                      float dtSeconds);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

    std::function<void(const juce::String&)> onHoverInfo;

private:
    StudioThemeId themeId = StudioThemeId::DarkMatte;
    juce::Colour accentColour { 0xff4fa8eb };

    float peakL = 0.0f;
    float peakR = 0.0f;
    float rmsL = 0.0f;
    float rmsR = 0.0f;
    float holdL = 0.0f;
    float holdR = 0.0f;
    float holdTimerL = 0.0f;
    float holdTimerR = 0.0f;
    float grDb = 0.0f;
    float grSmoothDb = 0.0f;
    bool clipLatched = false;
    float clipFlashTimer = 0.0f;
};

class TransferCurveComponent : public juce::Component
{
public:
    TransferCurveComponent();

    void setTheme(StudioThemeId id);
    void setAccentColour(juce::Colour accent);
    void setCurveParams(float drive, float ceilingDb, bool hardClip, float grDb);

    void paint(juce::Graphics& g) override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

    std::function<void(const juce::String&)> onHoverInfo;

private:
    StudioThemeId themeId = StudioThemeId::DarkMatte;
    juce::Colour accentColour { 0xff4fa8eb };
    float drive = 0.0f;
    float ceilingDb = -0.1f;
    bool hardClip = false;
    float grDb = 0.0f;
};
