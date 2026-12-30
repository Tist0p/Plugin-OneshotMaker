#include "AudioPostChain.h"

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace AudioPostChain
{
namespace
{
    int sanitizeOversamplingFactor(int factor) noexcept
    {
        if (factor >= 4)
            return 4;
        if (factor >= 2)
            return 2;
        return 1;
    }

    int snapToZeroCrossing(const juce::AudioBuffer<float>& buf, int index, int windowSamples) noexcept
    {
        const int numSamples = buf.getNumSamples();
        const int numChannels = buf.getNumChannels();
        if (numSamples <= 2 || numChannels <= 0)
            return juce::jlimit(0, juce::jmax(0, numSamples - 1), index);

        const int center = juce::jlimit(1, numSamples - 2, index);
        const int lo = juce::jmax(1, center - windowSamples);
        const int hi = juce::jmin(numSamples - 2, center + windowSamples);

        auto monoAt = [&](int i) noexcept -> float
        {
            if (numChannels == 1)
                return buf.getSample(0, i);
            return 0.5f * (buf.getSample(0, i) + buf.getSample(1, i));
        };

        int bestIdx = center;
        int bestDist = windowSamples + 1;
        float prev = monoAt(lo - 1);
        for (int i = lo; i <= hi; ++i)
        {
            const float cur = monoAt(i);
            if ((prev <= 0.0f && cur >= 0.0f) || (prev >= 0.0f && cur <= 0.0f))
            {
                const int d = std::abs(i - center);
                if (d < bestDist)
                {
                    bestDist = d;
                    bestIdx = i;
                }
            }
            prev = cur;
        }
        return bestIdx;
    }

    void removeDcOffset(juce::AudioBuffer<float>& buf, double sampleRate, float& outBefore, float& outAfter) noexcept
    {
        const int numChannels = buf.getNumChannels();
        const int numSamples = buf.getNumSamples();
        if (numChannels <= 0 || numSamples <= 0)
        {
            outBefore = 0.0f;
            outAfter = 0.0f;
            return;
        }

        double maxAbsBefore = 0.0;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float* d = buf.getReadPointer(ch);
            double sum = 0.0;
            for (int i = 0; i < numSamples; ++i)
                sum += static_cast<double>(d[i]);
            const double mean = sum / static_cast<double>(numSamples);
            maxAbsBefore = std::max(maxAbsBefore, std::abs(mean));

            if (std::abs(mean) > 1e-6)
            {
                float* w = buf.getWritePointer(ch);
                for (int i = 0; i < numSamples; ++i)
                    w[i] -= static_cast<float>(mean);
            }
        }

        // Gentle 1-pole DC blocker (~12 Hz) only when low residual drift remains
        const float r = static_cast<float>(std::exp(-2.0 * juce::MathConstants<double>::pi * 12.0 / std::max(8000.0, sampleRate)));
        double maxAbsAfter = 0.0;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* w = buf.getWritePointer(ch);
            float xPrev = 0.0f;
            float yPrev = 0.0f;
            double sumAfter = 0.0;
            for (int i = 0; i < numSamples; ++i)
            {
                const float x = w[i];
                const float y = x - xPrev + r * yPrev;
                xPrev = x;
                yPrev = y;
                w[i] = y;
                sumAfter += static_cast<double>(y);
            }
            const double meanAfter = sumAfter / static_cast<double>(numSamples);
            maxAbsAfter = std::max(maxAbsAfter, std::abs(meanAfter));
        }

        outBefore = static_cast<float>(maxAbsBefore);
        outAfter = static_cast<float>(maxAbsAfter);
    }

    float evalAdsrGain(int sampleIdx,
                       int totalSamples,
                       double sampleRate,
                       const PostChainParams& params) noexcept
    {
        if (totalSamples <= 1)
            return 1.0f;

        const double totalMs = (static_cast<double>(totalSamples) * 1000.0) / std::max(8000.0, sampleRate);
        const double attackMs = juce::jlimit(0.0, std::max(0.0, totalMs * 0.85), static_cast<double>(params.adsrAttackMs));
        const double decayMs = juce::jlimit(1.0, std::max(1.0, totalMs * 0.90), static_cast<double>(params.adsrDecayMs));
        const double releaseMs = juce::jlimit(1.0, std::max(1.0, totalMs * 0.85), static_cast<double>(params.adsrReleaseMs));
        const float sustain = juce::jlimit(0.0f, 1.0f, params.adsrSustain);

        double aLen = attackMs;
        double dLen = decayMs;
        double rLen = releaseMs;
        const double sumADR = aLen + dLen + rLen;
        if (sumADR > totalMs && sumADR > 1e-6)
        {
            const double scale = totalMs / sumADR;
            aLen *= scale;
            dLen *= scale;
            rLen *= scale;
        }

        const double tMs = (static_cast<double>(sampleIdx) * 1000.0) / std::max(8000.0, sampleRate);
        const double relStartMs = std::max(aLen + dLen, totalMs - rLen);

        if (tMs < aLen && aLen > 0.01)
        {
            const float u = juce::jlimit(0.0f, 1.0f, static_cast<float>(tMs / aLen));
            return evalAdsrCurve(u, params.adsrCurveMode);
        }
        if (tMs < aLen + dLen && dLen > 0.01)
        {
            const float u = juce::jlimit(0.0f, 1.0f, static_cast<float>((tMs - aLen) / dLen));
            const float shaped = evalAdsrCurve(u, params.adsrCurveMode);
            return 1.0f + (sustain - 1.0f) * shaped;
        }
        if (tMs < relStartMs)
            return sustain;

        if (rLen > 0.01)
        {
            const float u = juce::jlimit(0.0f, 1.0f, static_cast<float>((tMs - relStartMs) / rLen));
            const float shaped = evalAdsrCurve(u, params.adsrCurveMode);
            return sustain * (1.0f - shaped);
        }
        return 0.0f;
    }
} // namespace

float computeTempoSyncMs(int div, float bpm) noexcept
{
    const float safeBpm = juce::jlimit(40.0f, 240.0f, bpm);
    const float quarterMs = 60000.0f / safeBpm;
    switch (div)
    {
        case 1:  return quarterMs * 0.25f;   // 1/16
        case 2:  return quarterMs * 0.5f;    // 1/8
        case 3:  return quarterMs * 1.0f;    // 1/4
        case 4:  return quarterMs * 2.0f;    // 1/2
        case 5:  return quarterMs * 4.0f;    // 1 Bar
        default: return 0.0f;                // Free
    }
}

const char* getTempoSyncLabel(int div) noexcept
{
    switch (div)
    {
        case 1:  return "1/16";
        case 2:  return "1/8";
        case 3:  return "1/4";
        case 4:  return "1/2";
        case 5:  return "1B";
        default: return "FREE";
    }
}

float evalAdsrCurve(float t01, int curveMode) noexcept
{
    const float t = juce::jlimit(0.0f, 1.0f, t01);
    if (curveMode == 1) // Linear
        return t;
    if (curveMode == 2) // Logarithmic (fast initial rise/drop, gentle tail)
        return std::log1p(t * 9.0f) / std::log(10.0f);
    // Exponential (default: punchy curve)
    return t * t;
}

float evalTransferSample(float x, float drive, float ceilingLin, bool hardClip) noexcept
{
    const float safeCeil = juce::jlimit(0.25f, 1.0f, ceilingLin);
    const float drv = juce::jlimit(0.0f, 1.0f, drive);
    const float preGain = 1.0f + drv * 3.2f;
    const float driven = x * preGain;

    if (hardClip)
    {
        return juce::jlimit(-safeCeil, safeCeil, driven);
    }

    // Soft-clipper calibrated so low levels stay linear and peak asymptotically meets ceiling
    const float norm = driven / safeCeil;
    if (drv <= 0.001f)
    {
        const float absN = std::abs(norm);
        if (absN <= 0.72f)
            return driven;
        const float knee = 0.72f + (1.0f - 0.72f) * std::tanh((absN - 0.72f) / (1.0f - 0.72f));
        return std::copysign(knee * safeCeil, norm);
    }
    const float shaped = std::tanh(norm);
    const float denom = std::tanh(preGain);
    const float unityComp = denom > 0.05f ? std::min(1.6f, preGain / denom * 0.52f + 0.48f) : 1.0f;
    return juce::jlimit(-safeCeil, safeCeil, shaped * safeCeil * juce::jlimit(0.85f, 1.0f, unityComp * 0.72f + 0.28f));
}

void detectAutoTrimBounds(const juce::AudioBuffer<float>& src,
                          bool zeroCrossSnap,
                          float& outStartNorm,
                          float& outEndNorm,
                          float thresholdDb) noexcept
{
    const int numSamples = src.getNumSamples();
    const int numChannels = src.getNumChannels();
    if (numSamples <= 64 || numChannels <= 0)
    {
        outStartNorm = 0.0f;
        outEndNorm = 1.0f;
        return;
    }

    const float threshLin = std::pow(10.0f, thresholdDb / 20.0f);
    int startIdx = 0;
    int endIdx = numSamples - 1;

    for (int i = 0; i < numSamples; ++i)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            peak = std::max(peak, std::abs(src.getSample(ch, i)));
        if (peak >= threshLin)
        {
            startIdx = juce::jmax(0, i - 16);
            break;
        }
    }

    for (int i = numSamples - 1; i > startIdx; --i)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            peak = std::max(peak, std::abs(src.getSample(ch, i)));
        if (peak >= threshLin)
        {
            endIdx = juce::jmin(numSamples - 1, i + 96);
            break;
        }
    }

    if (endIdx - startIdx < 64)
    {
        startIdx = 0;
        endIdx = numSamples - 1;
    }
    else if (zeroCrossSnap)
    {
        startIdx = snapToZeroCrossing(src, startIdx, 128);
        endIdx = snapToZeroCrossing(src, endIdx, 128);
        if (endIdx - startIdx < 64)
        {
            startIdx = 0;
            endIdx = numSamples - 1;
        }
    }

    outStartNorm = juce::jlimit(0.0f, 0.90f, static_cast<float>(startIdx) / static_cast<float>(numSamples - 1));
    outEndNorm = juce::jlimit(outStartNorm + 0.05f, 1.0f, static_cast<float>(endIdx) / static_cast<float>(numSamples - 1));
}

std::shared_ptr<const juce::AudioBuffer<float>> process(
    const juce::AudioBuffer<float>& src,
    double sampleRate,
    bool reverse,
    float targetPeakDb,
    bool stereoOutput,
    const PostChainParams& params,
    PostChainMetrics& outMetrics)
{
    const double safeSr = std::max(8000.0, sampleRate);
    const int srcLen = src.getNumSamples();
    if (srcLen <= 0)
    {
        outMetrics = {};
        return std::make_shared<juce::AudioBuffer<float>>(2, 1);
    }

    // 1. Copy & optional Reverse
    juce::AudioBuffer<float> base(2, srcLen);
    const int srcCh = src.getNumChannels();
    for (int i = 0; i < srcLen; ++i)
    {
        const int srcIdx = reverse ? (srcLen - 1 - i) : i;
        const float lIn = srcCh > 0 ? src.getSample(0, srcIdx) : 0.0f;
        const float rIn = srcCh > 1 ? src.getSample(1, srcIdx) : lIn;
        base.setSample(0, i, lIn);
        base.setSample(1, i, rIn);
    }

    // 2. Trim start/end (+ optional auto-trim silence & zero-crossing snap)
    float startNorm = juce::jlimit(0.0f, 0.92f, params.trimStartNorm);
    float endNorm = juce::jlimit(startNorm + 0.04f, 1.0f, params.trimEndNorm);
    if (params.autoTrimSilence)
        detectAutoTrimBounds(base, params.zeroCrossSnap, startNorm, endNorm, -52.0f);

    int startIdx = juce::jlimit(0, juce::jmax(0, srcLen - 2), static_cast<int>(std::round(startNorm * (srcLen - 1))));
    int endIdx = juce::jlimit(startIdx + 1, srcLen - 1, static_cast<int>(std::round(endNorm * (srcLen - 1))));
    if (params.zeroCrossSnap && srcLen > 128)
    {
        if (startIdx > 0)
            startIdx = snapToZeroCrossing(base, startIdx, 128);
        if (endIdx < srcLen - 1)
            endIdx = snapToZeroCrossing(base, endIdx, 128);
        if (endIdx - startIdx < 32)
        {
            startIdx = 0;
            endIdx = srcLen - 1;
        }
    }

    const int numSamples = juce::jmax(1, endIdx - startIdx + 1);
    auto out = std::make_shared<juce::AudioBuffer<float>>(2, numSamples);
    out->clear();

    // 3. Mono/Stereo complementary high-band widening
    constexpr int kSideDelaySamples = 19;
    std::array<float, kSideDelaySamples> sideDelay {};
    int delayIdx = 0;
    float lpMid = 0.0f;
    const float lpAlpha = 0.028f;

    for (int i = 0; i < numSamples; ++i)
    {
        const int idx = startIdx + i;
        const float lIn = base.getSample(0, idx);
        const float rIn = base.getSample(1, idx);
        const float mid = 0.5f * (lIn + rIn);
        const float sideIn = 0.5f * (lIn - rIn);

        if (!stereoOutput)
        {
            out->setSample(0, i, mid);
            out->setSample(1, i, mid);
        }
        else
        {
            lpMid += lpAlpha * (mid - lpMid);
            const float hiMid = mid - lpMid;
            const float delayedHi = sideDelay[static_cast<size_t>(delayIdx)];
            sideDelay[static_cast<size_t>(delayIdx)] = hiMid;
            delayIdx = (delayIdx + 1) % kSideDelaySamples;

            const float wideSide = sideIn * 1.15f + delayedHi * 0.36f;
            out->setSample(0, i, lpMid + hiMid + wideSide);
            out->setSample(1, i, lpMid + hiMid - wideSide);
        }
    }

    // 4. Graphic ADSR Envelope (Exp / Lin / Log)
    if (params.adsrEnabled)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = evalAdsrGain(i, numSamples, safeSr, params);
            out->setSample(0, i, out->getSample(0, i) * g);
            out->setSample(1, i, out->getSample(1, i) * g);
        }
    }

    // 5. Raised-cosine micro-fades (click-free head & tail)
    const int fadeInSamples = juce::jlimit(0, numSamples / 2, static_cast<int>(std::round(params.fadeInMs * 0.001 * safeSr)));
    const int fadeOutSamples = juce::jlimit(0, numSamples / 2, static_cast<int>(std::round(params.fadeOutMs * 0.001 * safeSr)));
    if (fadeInSamples > 1)
    {
        for (int i = 0; i < fadeInSamples; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(fadeInSamples - 1);
            const float g = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::pi * u);
            out->setSample(0, i, out->getSample(0, i) * g);
            out->setSample(1, i, out->getSample(1, i) * g);
        }
    }
    if (fadeOutSamples > 1)
    {
        for (int i = 0; i < fadeOutSamples; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(fadeOutSamples - 1);
            const float g = 0.5f + 0.5f * std::cos(juce::MathConstants<float>::pi * u);
            const int dst = numSamples - fadeOutSamples + i;
            out->setSample(0, dst, out->getSample(0, dst) * g);
            out->setSample(1, dst, out->getSample(1, dst) * g);
        }
    }

    // 6. Automatic DC offset detection & removal
    float dcBefore = 0.0f;
    float dcAfter = 0.0f;
    removeDcOffset(*out, safeSr, dcBefore, dcAfter);

    // 7. Normalization toward targetPeakDb (before master limiter/clipper)
    float preNormPeak = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        preNormPeak = std::max(preNormPeak, out->getMagnitude(ch, 0, numSamples));

    const float targetLin = std::pow(10.0f, juce::jlimit(-24.0f, 0.0f, targetPeakDb) / 20.0f);
    const float normGain = preNormPeak > 1e-5f ? (targetLin / preNormPeak) : 1.0f;
    out->applyGain(normGain);

    // 8. Switchable Oversampling (1x / 2x / 4x) Master Soft-Clipper / Limiter
    const int osFactor = sanitizeOversamplingFactor(params.oversamplingFactor);
    const float ceilingDb = juce::jlimit(-6.0f, -0.05f, params.limiterCeilingDb);
    const float ceilingLin = std::pow(10.0f, ceilingDb / 20.0f);
    const float drive = juce::jlimit(0.0f, 1.0f, params.clipperDrive);

    float maxInputAbs = 0.0f;
    float maxTruePeakAbs = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        maxInputAbs = std::max(maxInputAbs, out->getMagnitude(ch, 0, numSamples));

    if (osFactor > 1 && numSamples >= 8)
    {
        const size_t order = (osFactor == 4) ? 2 : 1;
        juce::dsp::Oversampling<float> os(2, order, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os.initProcessing(static_cast<size_t>(numSamples));
        juce::dsp::AudioBlock<float> block(*out);
        auto upBlock = os.processSamplesUp(block);
        const size_t upLen = upBlock.getNumSamples();
        for (size_t ch = 0; ch < upBlock.getNumChannels(); ++ch)
        {
            float* ptr = upBlock.getChannelPointer(ch);
            for (size_t i = 0; i < upLen; ++i)
            {
                const float dry = ptr[i] * (1.0f + drive * 3.2f);
                const float wet = evalTransferSample(ptr[i], drive, ceilingLin, params.limiterHardClip);
                maxTruePeakAbs = std::max(maxTruePeakAbs, std::abs(dry));
                ptr[i] = wet;
            }
        }
        os.processSamplesDown(block);
        // Final safety ceiling guard against any residual IIR ring overshoot
        for (int ch = 0; ch < 2; ++ch)
        {
            float* w = out->getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                w[i] = juce::jlimit(-ceilingLin, ceilingLin, w[i]);
        }
    }
    else
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            float* w = out->getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                const float dry = w[i] * (1.0f + drive * 3.2f);
                maxTruePeakAbs = std::max(maxTruePeakAbs, std::abs(dry));
                w[i] = evalTransferSample(w[i], drive, ceilingLin, params.limiterHardClip);
            }
        }
    }

    // 9. Final Peak / True-Peak / RMS / Gain Reduction telemetry
    float finalPeak = 0.0f;
    double squares = 0.0;
    for (int i = 0; i < numSamples; ++i)
    {
        const float l = out->getSample(0, i);
        const float r = out->getSample(1, i);
        finalPeak = std::max(finalPeak, std::max(std::abs(l), std::abs(r)));
        squares += 0.5 * (static_cast<double>(l) * l + static_cast<double>(r) * r);
    }

    const float rms = static_cast<float>(std::sqrt(squares / static_cast<double>(numSamples)));
    const float grLin = (finalPeak > 1e-5f && maxTruePeakAbs > finalPeak) ? (maxTruePeakAbs / finalPeak) : 1.0f;

    outMetrics.peakDb = finalPeak > 1e-5f ? 20.0f * std::log10(finalPeak) : -60.0f;
    outMetrics.truePeakDb = maxTruePeakAbs > 1e-5f ? std::min(ceilingDb, 20.0f * std::log10(finalPeak)) : -60.0f;
    outMetrics.rmsDb = rms > 1e-5f ? 20.0f * std::log10(rms) : -60.0f;
    outMetrics.dcOffsetBefore = dcBefore;
    outMetrics.dcOffsetAfter = dcAfter;
    outMetrics.gainReductionDb = grLin > 1.0001f ? (20.0f * std::log10(grLin)) : 0.0f;
    outMetrics.effectiveTrimStart = static_cast<float>(startIdx) / static_cast<float>(juce::jmax(1, srcLen - 1));
    outMetrics.effectiveTrimEnd = static_cast<float>(endIdx) / static_cast<float>(juce::jmax(1, srcLen - 1));
    outMetrics.trimmedMs = static_cast<float>(numSamples) * 1000.0f / static_cast<float>(safeSr);

    // Silence unused warning if drive==0 path
    (void) maxInputAbs;
    return out;
}

void computeSpectrumBins(const juce::AudioBuffer<float>& src,
                         double sampleRate,
                         std::array<float, kSpectrumBins>& outBins)
{
    outBins.fill(0.0f);
    const int numSamples = src.getNumSamples();
    const int numChannels = src.getNumChannels();
    if (numSamples <= 32 || numChannels <= 0)
        return;

    constexpr int kFftOrder = 11; // 2048-point FFT
    constexpr int kFftSize = 1 << kFftOrder;
    juce::dsp::FFT fft(kFftOrder);
    std::vector<float> fftData(static_cast<size_t>(kFftSize * 2), 0.0f);

    // Use up to kFftSize samples centered on the loudest window so short transients stay crisp
    const int winLen = std::min(numSamples, kFftSize);
    int bestOffset = 0;
    float bestPeak = 0.0f;
    const int hop = std::max(64, winLen / 4);
    for (int off = 0; off + winLen <= numSamples; off += hop)
    {
        const float p = src.getMagnitude(0, off, winLen);
        if (p > bestPeak)
        {
            bestPeak = p;
            bestOffset = off;
        }
    }

    for (int i = 0; i < winLen; ++i)
    {
        const int idx = bestOffset + i;
        const float mono = (numChannels > 1)
            ? 0.5f * (src.getSample(0, idx) + src.getSample(1, idx))
            : src.getSample(0, idx);
        const float w = 0.5f - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi * static_cast<float>(i)
                                               / static_cast<float>(std::max(1, winLen - 1)));
        fftData[static_cast<size_t>(i)] = mono * w;
    }

    fft.performFrequencyOnlyForwardTransform(fftData.data());

    const double safeSr = std::max(8000.0, sampleRate);
    const double minFreq = 35.0;
    const double maxFreq = std::min(19000.0, safeSr * 0.48);
    const double logRatio = std::log(maxFreq / minFreq);
    const float normScale = 1.0f / static_cast<float>(winLen * 0.35f);

    for (int b = 0; b < kSpectrumBins; ++b)
    {
        const double f0 = minFreq * std::exp(logRatio * (static_cast<double>(b) / kSpectrumBins));
        const double f1 = minFreq * std::exp(logRatio * (static_cast<double>(b + 1) / kSpectrumBins));
        const int i0 = juce::jlimit(1, kFftSize / 2 - 1, static_cast<int>(std::floor(f0 * kFftSize / safeSr)));
        const int i1 = juce::jlimit(i0, kFftSize / 2 - 1, static_cast<int>(std::ceil(f1 * kFftSize / safeSr)));

        float peakMag = 0.0f;
        for (int i = i0; i <= i1; ++i)
            peakMag = std::max(peakMag, fftData[static_cast<size_t>(i)]);

        const float magNorm = peakMag * normScale;
        const float db = 20.0f * std::log10(std::max(1e-5f, magNorm));
        outBins[static_cast<size_t>(b)] = juce::jlimit(0.0f, 1.0f, (db + 62.0f) / 62.0f);
    }
}
} // namespace AudioPostChain
