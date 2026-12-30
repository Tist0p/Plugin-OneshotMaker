#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <memory>

struct PostChainParams
{
    float trimStartNorm = 0.0f;       // 0.0 .. 0.92
    float trimEndNorm = 1.0f;         // 0.08 .. 1.0
    float fadeInMs = 1.5f;            // 0 .. 120 ms
    float fadeOutMs = 4.0f;           // 0 .. 250 ms
    bool autoTrimSilence = false;
    bool zeroCrossSnap = true;

    bool adsrEnabled = false;
    float adsrAttackMs = 2.0f;        // 0 .. 600 ms
    float adsrDecayMs = 180.0f;       // 5 .. 1500 ms
    float adsrSustain = 0.72f;        // 0 .. 1
    float adsrReleaseMs = 140.0f;     // 5 .. 1500 ms
    int adsrCurveMode = 0;            // 0 = Exp, 1 = Lin, 2 = Log

    int oversamplingFactor = 2;       // 1, 2, or 4
    float clipperDrive = 0.0f;        // 0 .. 1
    float limiterCeilingDb = -0.1f;   // -0.1, -0.3, -1.0 dBTP
    bool limiterHardClip = false;     // false = Soft (tanh), true = Hard

    int tempoSyncDiv = 0;             // 0 = Free, 1 = 1/16, 2 = 1/8, 3 = 1/4, 4 = 1/2, 5 = 1 Bar
    float tempoBpm = 128.0f;          // 60 .. 200 BPM
};

struct PostChainMetrics
{
    float peakDb = -60.0f;
    float truePeakDb = -60.0f;
    float rmsDb = -60.0f;
    float dcOffsetBefore = 0.0f;
    float dcOffsetAfter = 0.0f;
    float gainReductionDb = 0.0f;
    float effectiveTrimStart = 0.0f;
    float effectiveTrimEnd = 1.0f;
    float trimmedMs = 0.0f;
};

namespace AudioPostChain
{
    static constexpr int kSpectrumBins = 64;

    float computeTempoSyncMs(int div, float bpm) noexcept;
    const char* getTempoSyncLabel(int div) noexcept;
    float evalAdsrCurve(float t01, int curveMode) noexcept;
    float evalTransferSample(float x, float drive, float ceilingLin, bool hardClip) noexcept;

    void detectAutoTrimBounds(const juce::AudioBuffer<float>& src,
                              bool zeroCrossSnap,
                              float& outStartNorm,
                              float& outEndNorm,
                              float thresholdDb = -52.0f) noexcept;

    std::shared_ptr<const juce::AudioBuffer<float>> process(
        const juce::AudioBuffer<float>& src,
        double sampleRate,
        bool reverse,
        float targetPeakDb,
        bool stereoOutput,
        const PostChainParams& params,
        PostChainMetrics& outMetrics);

    void computeSpectrumBins(const juce::AudioBuffer<float>& src,
                             double sampleRate,
                             std::array<float, kSpectrumBins>& outBins);
}
