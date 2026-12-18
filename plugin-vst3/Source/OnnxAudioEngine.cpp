#include "OnnxAudioEngine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <random>

extern "C" {
#include <layer3.h>
}

#ifdef HAS_ONNXRUNTIME
#include <onnxruntime_cxx_api.h>
#endif

struct OnnxAudioEngine::Impl
{
#ifdef HAS_ONNXRUNTIME
    Ort::Env env { ORT_LOGGING_LEVEL_WARNING, "OneShotForge" };
    std::unique_ptr<Ort::Session> session;
    std::unique_ptr<Ort::Session> textSession;
    Ort::MemoryInfo memInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
#endif
};

OnnxAudioEngine::OnnxAudioEngine() : pImpl(std::make_unique<Impl>()) {}
OnnxAudioEngine::~OnnxAudioEngine() = default;

bool OnnxAudioEngine::loadTextEncoderModel(const juce::File& onnxTextEncoderFile)
{
    if (!onnxTextEncoderFile.existsAsFile())
        return false;

#ifdef HAS_ONNXRUNTIME
    try
    {
        Ort::SessionOptions opts;
        opts.SetIntraOpNumThreads(1);
        opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

       #if JUCE_WINDOWS
        pImpl->textSession = std::make_unique<Ort::Session>(
            pImpl->env, onnxTextEncoderFile.getFullPathName().toWideCharPointer(), opts);
       #else
        pImpl->textSession = std::make_unique<Ort::Session>(
            pImpl->env, onnxTextEncoderFile.getFullPathName().toRawUTF8(), opts);
       #endif

        textEncoderLoaded = true;
        loadedTextEncoderName = onnxTextEncoderFile.getFileName();
        return true;
    }
    catch (const std::exception&)
    {
        textEncoderLoaded = false;
        loadedTextEncoderName.clear();
        return false;
    }
#else
    juce::ignoreUnused(onnxTextEncoderFile);
    textEncoderLoaded = false;
    loadedTextEncoderName.clear();
    return false;
#endif
}

bool OnnxAudioEngine::loadModel(const juce::File& onnxModelFile)
{
    if (!onnxModelFile.existsAsFile())
        return false;

    if (onnxModelFile.getFileName().containsIgnoreCase("text_encoder"))
        return loadTextEncoderModel(onnxModelFile);

#ifdef HAS_ONNXRUNTIME
    try
    {
        Ort::SessionOptions opts;
        opts.SetIntraOpNumThreads(2);
        opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

       #if JUCE_WINDOWS
        pImpl->session = std::make_unique<Ort::Session>(
            pImpl->env, onnxModelFile.getFullPathName().toWideCharPointer(), opts);
       #else
        pImpl->session = std::make_unique<Ort::Session>(
            pImpl->env, onnxModelFile.getFullPathName().toRawUTF8(), opts);
       #endif

        modelLoaded = true;
        loadedModelName = onnxModelFile.getFileName();

        const auto siblingTextModel = onnxModelFile.getParentDirectory()
                                                   .getChildFile("oneshot_text_encoder_int8.onnx");
        if (!textEncoderLoaded && siblingTextModel.existsAsFile())
            loadTextEncoderModel(siblingTextModel);

        return true;
    }
    catch (const std::exception&)
    {
        modelLoaded = false;
        loadedModelName.clear();
        return false;
    }
#else
    juce::ignoreUnused(onnxModelFile);
    modelLoaded = false;
    loadedModelName.clear();
    return false;
#endif
}

void OnnxAudioEngine::unloadModel()
{
#ifdef HAS_ONNXRUNTIME
    pImpl->session.reset();
    pImpl->textSession.reset();
#endif
    modelLoaded = false;
    textEncoderLoaded = false;
    loadedModelName.clear();
    loadedTextEncoderName.clear();
}

bool OnnxAudioEngine::autoDiscoverDefaultModel()
{
    const std::array<juce::File, 4> dirs = {
        juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory(),
        juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory().getChildFile("Resources"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("OneShotForge/models"),
        juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("OneShotForge")
    };

    for (const auto& dir : dirs)
    {
        const auto textCandidate = dir.getChildFile("oneshot_text_encoder_int8.onnx");
        if (!textEncoderLoaded && textCandidate.existsAsFile())
            loadTextEncoderModel(textCandidate);
    }

    for (const auto& dir : dirs)
    {
        const auto candidate = dir.getChildFile("oneshot_kick_int8.onnx");
        if (candidate.existsAsFile() && loadModel(candidate))
            return true;
    }
    return false;
}

bool OnnxAudioEngine::runOnnxInference(const juce::String& prompt,
                                       const juce::String& genre,
                                       const KickDspParams& dspParams,
                                       uint64_t variationSeed,
                                       std::vector<float>& outMonoSamples,
                                       std::vector<float>& outFullRawMono)
{
#ifdef HAS_ONNXRUNTIME
    if (!modelLoaded || !pImpl->session)
        return false;

    try
    {
        std::array<float, PromptConditioner::kTextEmbedDim> textEmb {};
        bool hasTextEmb = false;

        if (textEncoderLoaded && pImpl->textSession)
        {
            try
            {
                auto tokBatch = PromptConditioner::tokenizePromptForTextEncoder(prompt, genre);
                const std::array<int64_t, 2> tShape { 1, static_cast<int64_t>(PromptConditioner::kMaxTextTokens) };
                std::array<Ort::Value, 2> txtInputs {
                    Ort::Value::CreateTensor<int64_t>(
                        pImpl->memInfo, tokBatch.tokenIds.data(), tokBatch.tokenIds.size(), tShape.data(), tShape.size()),
                    Ort::Value::CreateTensor<float>(
                        pImpl->memInfo, tokBatch.attentionMask.data(), tokBatch.attentionMask.size(), tShape.data(), tShape.size())
                };
                const char* txtInNames[] = { "token_ids", "attention_mask" };
                const char* txtOutNames[] = { "text_embedding" };
                auto txtOut = pImpl->textSession->Run(
                    Ort::RunOptions { nullptr }, txtInNames, txtInputs.data(), 2, txtOutNames, 1);
                const float* embPtr = txtOut[0].GetTensorData<float>();
                const size_t embCount = static_cast<size_t>(txtOut[0].GetTensorTypeAndShapeInfo().GetElementCount());
                if (embCount >= PromptConditioner::kTextEmbedDim)
                {
                    std::copy_n(embPtr, PromptConditioner::kTextEmbedDim, textEmb.data());
                    hasTextEmb = true;
                }
            }
            catch (const std::exception&)
            {
                hasTextEmb = false;
            }
        }

        std::array<float, 64> latentZ {};
        const uint32_t mixedSeed = static_cast<uint32_t>(std::abs(prompt.hashCode()))
                                 ^ static_cast<uint32_t>(dspParams.durationMs * 31)
                                 ^ static_cast<uint32_t>(variationSeed * 2654435761u);
        std::mt19937 rng(mixedSeed);
        std::normal_distribution<float> dist(0.0f, 1.0f);
        for (float& v : latentZ) v = dist(rng);

        const double subHz = dspParams.lockedKeyIndex > 0 ? dspParams.endFreqHz : 0.0;
        auto cond = PromptConditioner::encodeConditioningVector(
            prompt, genre, dspParams.durationMs, subHz, hasTextEmb ? &textEmb : nullptr);

        const std::array<int64_t, 2> zShape { 1, 64 };
        const std::array<int64_t, 2> cShape { 1, 128 };

        std::array<Ort::Value, 2> inputs {
            Ort::Value::CreateTensor<float>(pImpl->memInfo, latentZ.data(), latentZ.size(), zShape.data(), zShape.size()),
            Ort::Value::CreateTensor<float>(pImpl->memInfo, cond.data(), cond.size(), cShape.data(), cShape.size())
        };

        const char* inputNames[] = { "latent_z", "conditioning" };
        const char* outputNames[] = { "waveform" };

        auto outputs = pImpl->session->Run(
            Ort::RunOptions { nullptr }, inputNames, inputs.data(), 2, outputNames, 1);

        const float* rawOut = outputs[0].GetTensorData<float>();
        const auto info = outputs[0].GetTensorTypeAndShapeInfo();
        const size_t totalOut = static_cast<size_t>(info.GetElementCount());

        outFullRawMono.assign(rawOut, rawOut + totalOut);

        const size_t targetSamples = static_cast<size_t>(
            juce::jlimit(0.15, 1.25, dspParams.durationMs / 1000.0) * kSampleRate);
        const size_t copyCount = std::min(targetSamples, totalOut);

        outMonoSamples.assign(targetSamples, 0.0f);
        std::copy_n(rawOut, copyCount, outMonoSamples.data());
        return true;
    }
    catch (const std::exception&)
    {
        outFullRawMono.clear();
        return false;
    }
#else
    juce::ignoreUnused(prompt, genre, dspParams, variationSeed, outMonoSamples, outFullRawMono);
    return false;
#endif
}

void OnnxAudioEngine::synthesizePhysicalKick(const KickDspParams& params, std::vector<float>& outMonoSamples) const
{
    const double durationSec = juce::jlimit(0.15, 1.25, params.durationMs / 1000.0);
    const size_t totalSamples = static_cast<size_t>(durationSec * kSampleRate);
    outMonoSamples.assign(totalSamples, 0.0f);

    const double startHz = juce::jlimit(90.0, 500.0, params.startFreqHz);
    const double endHz = juce::jlimit(28.0, 85.0, params.endFreqHz);
    const double pitchTau = juce::jmax(0.004, (params.pitchDecayMs / 1000.0) / 3.2);
    const double bodyTau = juce::jmax(0.025, (params.bodyDecayMs / 1000.0) / 2.6);
    const double subHarmonic = juce::jlimit(0.0, 1.0, params.subHarmonicBoost);

    uint32_t seed = static_cast<uint32_t>(params.transientToneHz * 13.0 + params.startFreqHz * 7.0 + 101.0);
    auto nextRand = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 4294967295.0) * 2.0 - 1.0;
    };

    // Bandpass simple pour la couche transitoire click (borne chaudement selon lowpassCutoffHz)
    const double maxClickHz = juce::jmax(900.0, params.lowpassCutoffHz * 1.15);
    juce::IIRFilter clickFilter;
    clickFilter.setCoefficients(juce::IIRCoefficients::makeBandPass(
        kSampleRate, juce::jlimit(650.0, maxClickHz, params.transientToneHz), 1.1));

    double phase = 0.0;
    for (size_t i = 0; i < totalSamples; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double instHz = endHz + (startHz - endHz) * std::exp(-t / pitchTau);
        phase += (2.0 * juce::MathConstants<double>::pi * instHz) / kSampleRate;

        const double fundamental = std::sin(phase);
        const double harmonic2 = std::sin(phase * 2.0 + 0.12) * (subHarmonic * 0.26);
        const double bodyOsc = fundamental + harmonic2;

        double ampEnv = 1.0;
        const double bodySec = params.bodyDecayMs / 1000.0;
        const double progress = t / juce::jmax(0.05, bodySec);

        if (params.tailShape == TailShape::Tight)
        {
            ampEnv = std::exp(-t / (bodyTau * 0.78));
        }
        else if (params.tailShape == TailShape::Round)
        {
            ampEnv = progress < 0.18 ? 1.0 : std::exp(-(t - 0.18 * bodySec) / bodyTau);
        }
        else if (params.tailShape == TailShape::Boomy)
        {
            ampEnv = progress < 0.32 ? 1.0 : std::exp(-(t - 0.32 * bodySec) / (bodyTau * 1.25));
        }
        else
        {
            const double gateTime = bodySec * 0.92;
            ampEnv = (t < gateTime)
                ? (1.0 - 0.22 * (t / juce::jmax(0.01, gateTime)))
                : (0.78 * std::exp(-(t - gateTime) / 0.008));
        }

        const double attackEnv = (t < 0.0004) ? (t / 0.0004) : 1.0;
        double clickSample = 0.0;
        if (t < 0.016)
        {
            const double clickEnv = std::exp(-t / 0.0028);
            const double impulse = (t < 0.0018) ? std::sin((t / 0.0018) * juce::MathConstants<double>::pi) * 0.85 : 0.0;
            const double rawNoise = (impulse + nextRand() * 0.65) * clickEnv;
            clickSample = clickFilter.processSingleSampleRaw(static_cast<float>(rawNoise))
                        * juce::jlimit(0.0, 1.0, params.transientClickGain) * 0.65;
        }

        outMonoSamples[i] = static_cast<float>(bodyOsc * ampEnv * attackEnv + clickSample);
    }
}

void OnnxAudioEngine::synthesizePhysicalPercussion(int soundType, const KickDspParams& params,
                                                    std::vector<float>& out, uint64_t variationSeed) const
{
    if (soundType == 1)
    {
        synthesizePhysicalSnare(params, out, variationSeed);
    }
    else if (soundType == 2 || soundType == 6)
    {
        synthesizePhysicalHiHat(params, out, variationSeed, soundType == 6);
    }
    else if (soundType == 7)
    {
        synthesizePhysicalTom(params, out, variationSeed);
    }
    else
    {
        synthesizePhysicalKick(params, out);
    }
}

void OnnxAudioEngine::synthesizePhysicalSnare(const KickDspParams& params,
                                              std::vector<float>& out, uint64_t variationSeed) const
{
    const size_t n = static_cast<size_t>(juce::jlimit(0.15, 1.25, params.durationMs / 1000.0) * kSampleRate);
    out.assign(n, 0.0f);
    uint32_t seed = static_cast<uint32_t>(variationSeed + params.durationMs * 313u + 0x51A7u);
    auto noise = [&seed]() { seed = seed * 1664525u + 1013904223u; return (static_cast<float>(seed) / 2147483648.0f) - 1.0f; };
    const double shellHz = juce::jlimit(110.0, 330.0, params.startFreqHz * 0.72);
    // A snare should sit in the upper spectrum by default. Keep the existing
    // tone control responsive while shifting its useful range upward.
    const double wireHz = juce::jlimit(1800.0, 10500.0, 1800.0 + params.transientToneHz * 1.15);
    juce::IIRFilter shellFilter, wireFilter, dcHpf, toneLpf;
    shellFilter.setCoefficients(juce::IIRCoefficients::makeBandPass(kSampleRate, shellHz, 0.75));
    wireFilter.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, wireHz, 0.707));
    dcHpf.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, 28.0, 0.707));
    toneLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(
        kSampleRate, juce::jlimit(1200.0, 18000.0, params.lowpassCutoffHz), 0.707));

    const double wireMix = juce::jlimit(0.08, 1.4, params.transientClickGain * 1.35);
    // Sub-harmonic amount is intentionally subtle on snares; the default Kick
    // setting must not make the snare sound bass-heavy.
    const double shellMix = 0.045 + juce::jlimit(0.0, 1.0, params.subHarmonicBoost) * 0.25;
    const double punch = juce::Decibels::decibelsToGain(juce::jlimit(0.0, 9.0, params.punchBoostDb));
    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 7.0;
    const double normDrive = std::max(0.1, std::tanh(drive));
    const double bodySeconds = juce::jlimit(0.06, 1.1, params.bodyDecayMs / 1000.0);

    double shapeScale = 1.0;
    if (params.tailShape == TailShape::Tight)       shapeScale = 0.76;
    else if (params.tailShape == TailShape::Round)  shapeScale = 1.05;
    else if (params.tailShape == TailShape::Boomy)  shapeScale = 1.28;

    const double wireTau = juce::jlimit(0.032, 0.55, bodySeconds * (0.32 + wireMix * 0.42) * shapeScale);
    const double pitchTau = juce::jlimit(0.004, 0.08, params.pitchDecayMs / 1000.0);
    double phase = 0.0;
    float peak = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double shellEnv = std::exp(-t / (bodySeconds * 0.52 * shapeScale));
        double wireEnv = std::exp(-t / wireTau);
        if (params.tailShape == TailShape::Gated && t > bodySeconds * 0.72)
            wireEnv *= std::exp(-(t - bodySeconds * 0.72) / 0.006);
        const double pitch = shellHz + 0.34 * shellHz * std::exp(-t / pitchTau);
        phase += 2.0 * juce::MathConstants<double>::pi * pitch / kSampleRate;
        const float shell = shellFilter.processSingleSampleRaw(static_cast<float>(std::sin(phase)));
        const float wires = wireFilter.processSingleSampleRaw(noise());
        const double attackSec = juce::jmap(juce::jlimit(0.0, 1.0, params.transientClickGain), 0.0015, 0.00008);
        const double attack = t < attackSec ? t / attackSec : 1.0;
        double s = (shellMix * shell * shellEnv * punch + wireMix * wires * wireEnv) * attack;
        s = std::tanh(s * drive) / normDrive;
        s = dcHpf.processSingleSampleRaw(static_cast<float>(s));
        s = toneLpf.processSingleSampleRaw(static_cast<float>(s));
        out[i] = static_cast<float>(s);
        peak = std::max(peak, std::abs(out[i]));
    }
    const float gain = peak > 1e-5f ? 0.955f / peak : 1.0f;
    const size_t fadeN = std::min(n, static_cast<size_t>(0.008 * kSampleRate));
    for (size_t i = 0; i < n; ++i)
    {
        const size_t remain = n - 1 - i;
        out[i] *= gain * (remain < fadeN ? static_cast<float>(remain) / static_cast<float>(fadeN) : 1.0f);
    }
}

void OnnxAudioEngine::synthesizePhysicalHiHat(const KickDspParams& params,
                                              std::vector<float>& out,
                                              uint64_t variationSeed,
                                              bool isOpen) const
{
    const size_t n = static_cast<size_t>(juce::jlimit(0.15, 1.25, params.durationMs / 1000.0) * kSampleRate);
    out.assign(n, 0.0f);

    uint32_t seed = static_cast<uint32_t>(variationSeed + params.durationMs * 419u + (isOpen ? 0x0FE4u : 0x4A71u));
    auto noise = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 2147483648.0) - 1.0;
    };

    // Banc de 6 oscillateurs métalliques inharmoniques type TR-808/909 + bruit haute-fréquence
    static constexpr std::array<double, 6> kRatios = { 1.0, 1.4827, 1.8003, 2.5460, 2.6303, 3.8967 };
    const double baseMetalHz = 215.0 + juce::jlimit(650.0, 6500.0, params.transientToneHz) * 0.048;
    std::array<double, 6> phases {};

    const double hpfCutoff = juce::jlimit(2600.0, 9500.0, 2200.0 + params.transientToneHz * 0.92);
    const double metalPeakHz = juce::jlimit(3800.0, 12500.0, 3200.0 + params.transientToneHz * 1.15);
    const double lpfCutoff = juce::jlimit(2400.0, 18000.0, juce::jmax(params.lowpassCutoffHz, 2600.0));

    juce::IIRFilter hpf1, hpf2, metalBp, masterLpf;
    hpf1.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, hpfCutoff, 0.707));
    hpf2.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, hpfCutoff * 0.85, 0.707));
    metalBp.setCoefficients(juce::IIRCoefficients::makeBandPass(kSampleRate, metalPeakHz, 1.25));
    masterLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(kSampleRate, lpfCutoff, 0.707));

    const double bodySec = juce::jlimit(0.05, 1.15, params.bodyDecayMs / 1000.0);
    double shapeFactor = 1.0;
    if (params.tailShape == TailShape::Tight)       shapeFactor = 0.72;
    else if (params.tailShape == TailShape::Round)  shapeFactor = 1.12;
    else if (params.tailShape == TailShape::Boomy)  shapeFactor = 1.35;

    const double baseTau = isOpen
        ? juce::jlimit(0.085, 0.72, bodySec * 0.62 * shapeFactor)
        : juce::jlimit(0.018, 0.16, bodySec * 0.24 * shapeFactor);
    const double clickGain = juce::jlimit(0.0, 1.0, params.transientClickGain);
    const double metalMix = 0.42 + juce::jlimit(0.0, 1.0, params.subHarmonicBoost) * 0.35;
    const double noiseMix = 0.58 + clickGain * 0.38;
    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 4.5;
    const double normDrive = std::max(0.1, std::tanh(drive));

    float peak = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        double metalSum = 0.0;
        const double pitchBend = 1.0 + 0.08 * std::exp(-t / juce::jlimit(0.004, 0.06, params.pitchDecayMs / 1000.0));
        for (size_t k = 0; k < kRatios.size(); ++k)
        {
            const double f = baseMetalHz * kRatios[k] * pitchBend;
            phases[k] += (2.0 * juce::MathConstants<double>::pi * f) / kSampleRate;
            const double sq = (std::sin(phases[k]) >= 0.0) ? 1.0 : -1.0;
            metalSum += sq;
        }
        metalSum /= static_cast<double>(kRatios.size());

        const double white = noise();
        const float raw = static_cast<float>(metalMix * metalSum + noiseMix * white);
        float s = hpf1.processSingleSampleRaw(raw);
        s = hpf2.processSingleSampleRaw(s);
        const float shimmer = metalBp.processSingleSampleRaw(static_cast<float>(metalSum * 0.8 + white * 0.5));
        s = s * 0.78f + shimmer * 0.42f;

        double env = std::exp(-t / baseTau);
        if (isOpen && params.tailShape == TailShape::Gated)
        {
            const double gateAt = bodySec * 0.68;
            if (t > gateAt)
                env *= std::exp(-(t - gateAt) / 0.007);
        }
        else if (!isOpen && params.tailShape == TailShape::Gated)
        {
            const double gateAt = juce::jmin(0.095, bodySec * 0.35);
            if (t > gateAt)
                env *= std::exp(-(t - gateAt) / 0.004);
        }

        const double attackSec = 0.00018;
        const double attack = (t < attackSec) ? (t / attackSec) : 1.0;
        const double clickSpike = (t < 0.006) ? (clickGain * 0.45 * std::exp(-t / 0.0014) * white) : 0.0;

        double shaped = (static_cast<double>(s) + clickSpike) * env * attack;
        if (params.driveAmount > 0.02)
            shaped = std::tanh(shaped * drive) / normDrive;

        const float finalSample = masterLpf.processSingleSampleRaw(static_cast<float>(shaped));
        out[i] = finalSample;
        peak = std::max(peak, std::abs(finalSample));
    }

    const float gain = peak > 1e-5f ? 0.955f / peak : 1.0f;
    const size_t fadeN = std::min(n, static_cast<size_t>(0.008 * kSampleRate));
    for (size_t i = 0; i < n; ++i)
    {
        const size_t remain = n - 1 - i;
        out[i] *= gain * (remain < fadeN ? static_cast<float>(remain) / static_cast<float>(fadeN) : 1.0f);
    }
}

void OnnxAudioEngine::synthesizePhysicalTom(const KickDspParams& params,
                                            std::vector<float>& out,
                                            uint64_t variationSeed) const
{
    const size_t n = static_cast<size_t>(juce::jlimit(0.15, 1.25, params.durationMs / 1000.0) * kSampleRate);
    out.assign(n, 0.0f);

    uint32_t seed = static_cast<uint32_t>(variationSeed + params.durationMs * 257u + 0x70A1u);
    auto noise = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 2147483648.0) - 1.0;
    };

    // Accordage du Tom (1 octave au-dessus du sub verrouille, ex: G1 49Hz -> G2 98Hz)
    const double tomEndHz = juce::jlimit(64.0, 175.0, params.endFreqHz * 2.0);
    const double tomStartHz = juce::jmax(tomEndHz * 1.45, juce::jlimit(110.0, 420.0, params.startFreqHz * 0.85));
    const double pitchTau = juce::jmax(0.008, (params.pitchDecayMs / 1000.0) / 2.6);
    const double bodySec = juce::jlimit(0.09, 1.15, params.bodyDecayMs / 1000.0);
    const double bodyTau = juce::jmax(0.04, bodySec / 2.5);
    const double harmLevel = juce::jlimit(0.0, 1.0, params.subHarmonicBoost);
    const double clickGain = juce::jlimit(0.0, 1.0, params.transientClickGain);

    juce::IIRFilter stickBp, punchEq, dcHpf, masterLpf;
    stickBp.setCoefficients(juce::IIRCoefficients::makeBandPass(
        kSampleRate, juce::jlimit(650.0, 6500.0, params.transientToneHz), 1.0));
    punchEq.setCoefficients(juce::IIRCoefficients::makePeakFilter(
        kSampleRate, tomEndHz * 1.35, 1.25, juce::Decibels::decibelsToGain(static_cast<float>(params.punchBoostDb))));
    dcHpf.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, 28.0, 0.707));
    masterLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(
        kSampleRate, juce::jlimit(450.0, 14000.0, params.lowpassCutoffHz), 0.707));

    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 5.0;
    const double normDrive = std::max(0.1, std::tanh(drive));

    double phase = 0.0;
    float peak = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double instHz = tomEndHz + (tomStartHz - tomEndHz) * std::exp(-t / pitchTau);
        phase += (2.0 * juce::MathConstants<double>::pi * instHz) / kSampleRate;

        // Membrane de tom : fondamentale + mode partiel 1.58 (peau circulaire) + harmonique 2.0
        const double body = std::sin(phase)
                          + std::sin(phase * 1.58 + 0.2) * (0.14 + harmLevel * 0.22) * std::exp(-t / (bodyTau * 0.55))
                          + std::sin(phase * 2.0) * (harmLevel * 0.20) * std::exp(-t / (bodyTau * 0.75));

        double env = 1.0;
        const double progress = t / bodySec;
        if (params.tailShape == TailShape::Tight)
            env = std::exp(-t / (bodyTau * 0.75));
        else if (params.tailShape == TailShape::Round)
            env = progress < 0.16 ? 1.0 : std::exp(-(t - 0.16 * bodySec) / bodyTau);
        else if (params.tailShape == TailShape::Boomy)
            env = progress < 0.28 ? 1.0 : std::exp(-(t - 0.28 * bodySec) / (bodyTau * 1.28));
        else
        {
            const double gateTime = bodySec * 0.85;
            env = (t < gateTime) ? (1.0 - 0.18 * (t / gateTime)) : (0.82 * std::exp(-(t - gateTime) / 0.008));
        }

        const double attack = (t < 0.0005) ? (t / 0.0005) : 1.0;
        float stick = 0.0f;
        if (t < 0.018 && clickGain > 0.01)
        {
            const double stickEnv = std::exp(-t / 0.0032);
            stick = stickBp.processSingleSampleRaw(static_cast<float>(noise() * stickEnv))
                  * static_cast<float>(clickGain * 0.55);
        }

        float s = static_cast<float>(body * env * attack) + stick;
        s = punchEq.processSingleSampleRaw(s);
        if (params.driveAmount > 0.02)
            s = static_cast<float>(std::tanh(static_cast<double>(s) * drive) / normDrive);
        s = dcHpf.processSingleSampleRaw(s);
        s = masterLpf.processSingleSampleRaw(s);
        out[i] = s;
        peak = std::max(peak, std::abs(s));
    }

    const float gain = peak > 1e-5f ? 0.955f / peak : 1.0f;
    const size_t fadeN = std::min(n, static_cast<size_t>(0.008 * kSampleRate));
    for (size_t i = 0; i < n; ++i)
    {
        const size_t remain = n - 1 - i;
        out[i] *= gain * (remain < fadeN ? static_cast<float>(remain) / static_cast<float>(fadeN) : 1.0f);
    }
}

void OnnxAudioEngine::applyHybridSubLockAndPostDsp(std::vector<float>& monoSamples,
                                                   const KickDspParams& params,
                                                   bool blendSubOnly) const
{
    if (monoSamples.empty())
        return;

    const size_t n = monoSamples.size();

    // Si issu du modèle ONNX :
    // 1. Hybride le sub (< 135 Hz) avec la courbe pitch-drop du prompt (startFreqHz -> endFreqHz)
    // 2. Atténue dynamiquement le grésillement haute fréquence (> 210 Hz) après le transitoire
    // 3. Injecte la couche transitoire click/timbre pilotée par le prompt
    if (blendSubOnly)
    {
        const bool applySubLock = (params.lockedKeyIndex > 0) || (std::abs(params.endFreqHz - 50.0) > 0.25);
        const double startHz = juce::jlimit(90.0, 500.0, params.startFreqHz);
        const double endHz = juce::jlimit(28.0, 85.0, params.endFreqHz);
        const double pitchTau = juce::jmax(0.004, (params.pitchDecayMs / 1000.0) / 3.2);
        const double bodySec = juce::jmax(0.05, params.bodyDecayMs / 1000.0);
        const double bodyTau = juce::jmax(0.025, bodySec / 2.6);
        const double subHarmonic = juce::jlimit(0.0, 1.0, params.subHarmonicBoost);
        const double driveNorm = juce::jlimit(0.0, 1.0, params.driveAmount);
        const double upperDecayTau = 0.011 + driveNorm * 0.048;
        const double clickGain = juce::jlimit(0.0, 1.0, params.transientClickGain);

        juce::IIRFilter subSplitLpf;
        subSplitLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(kSampleRate, 135.0, 0.707));

        juce::IIRFilter midSplitLpf;
        midSplitLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(kSampleRate, 210.0, 0.707));

        const double maxClickHz = juce::jmax(900.0, params.lowpassCutoffHz * 1.15);
        juce::IIRFilter clickFilter;
        clickFilter.setCoefficients(juce::IIRCoefficients::makeBandPass(
            kSampleRate, juce::jlimit(650.0, maxClickHz, params.transientToneHz), 1.1));

        uint32_t seed = static_cast<uint32_t>(params.transientToneHz * 17.0 + params.startFreqHz * 11.0 + 137.0);
        auto nextRand = [&seed]() -> double {
            seed = seed * 1664525u + 1013904223u;
            return (static_cast<double>(seed) / 4294967295.0) * 2.0 - 1.0;
        };

        double phase = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double instHz = endHz + (startHz - endHz) * std::exp(-t / pitchTau);
            phase += (2.0 * juce::MathConstants<double>::pi * instHz) / kSampleRate;

            const float rawSample = monoSamples[i];
            const float lowPart = subSplitLpf.processSingleSampleRaw(rawSample);
            const float restPart = rawSample - lowPart;
            const float midBand = midSplitLpf.processSingleSampleRaw(restPart);
            const float highBand = restPart - midBand;

            const double envSub = std::exp(-t / bodyTau);
            const double attackEnv = (t < 0.0004) ? (t / 0.0004) : 1.0;
            const float pitchBody = static_cast<float>(
                (std::sin(phase) + std::sin(phase * 2.0 + 0.12) * (subHarmonic * 0.28)) * envSub * attackEnv);

            // Hybride sub + sweep : poids plus fort si Key Lock actif, mais toujours pilote par startFreq/pitchDecay
            const float neuralWeight = applySubLock ? 0.42f : 0.56f;
            const float synthWeight = 1.0f - neuralWeight;
            const float combinedLow = neuralWeight * lowPart + synthWeight * pitchBody;

            // Porte spectrale dynamique : coupe le gresillement > 210 Hz hors transitoire
            const float hfGate = static_cast<float>((0.45 + 0.55 * driveNorm) * std::exp(-t / upperDecayTau));
            float shaped = combinedLow + midBand * 0.90f + highBand * hfGate;

            // Enveloppe TailShape (Tight / Round / Boomy / Gated)
            double tailGain = 1.0;
            const double progress = t / bodySec;
            if (params.tailShape == TailShape::Tight)
            {
                tailGain = (t < 0.018) ? 1.0 : std::exp(-(t - 0.018) / (bodyTau * 1.12));
            }
            else if (params.tailShape == TailShape::Round)
            {
                tailGain = progress < 0.24 ? 1.0 : std::exp(-(t - 0.24 * bodySec) / (bodyTau * 1.45));
            }
            else if (params.tailShape == TailShape::Boomy)
            {
                tailGain = progress < 0.42 ? 1.0 : std::exp(-(t - 0.42 * bodySec) / (bodyTau * 1.8));
            }
            else // Gated
            {
                const double gateTime = bodySec * 0.92;
                tailGain = (t < gateTime) ? 1.0 : std::exp(-(t - gateTime) / 0.008);
            }
            shaped *= static_cast<float>(tailGain);

            // Couche transitoire click/beater pilotee par le prompt (0..18 ms)
            if (t < 0.018 && clickGain > 0.01)
            {
                const double clickEnv = std::exp(-t / 0.0028);
                const double impulse = (t < 0.0018) ? std::sin((t / 0.0018) * juce::MathConstants<double>::pi) * 0.85 : 0.0;
                const double rawNoise = (impulse + nextRand() * 0.65) * clickEnv;
                const float clickSample = clickFilter.processSingleSampleRaw(static_cast<float>(rawNoise))
                                        * static_cast<float>(clickGain * 0.60);
                shaped += clickSample;
            }

            monoSamples[i] = shaped;
        }
    }

    // Chaleur sub (+2.2 dB <= 85 Hz) + Pre-LPF anti-gresillement + Punch 105 Hz + DC HPF + LPF 24 dB/oct
    juce::IIRFilter warmLowShelf;
    warmLowShelf.setCoefficients(juce::IIRCoefficients::makeLowShelf(kSampleRate, 85.0, 0.707, 1.29f));

    juce::IIRFilter preDriveDeFizzLpf;
    const double preCutoff = juce::jlimit(320.0, 4800.0, params.lowpassCutoffHz * (blendSubOnly ? 1.15 : 1.65));
    preDriveDeFizzLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(kSampleRate, preCutoff, 0.707));

    juce::IIRFilter punchEq;
    punchEq.setCoefficients(juce::IIRCoefficients::makePeakFilter(
        kSampleRate, 105.0, 1.35, juce::Decibels::decibelsToGain(static_cast<float>(params.punchBoostDb))));

    juce::IIRFilter dcHpf;
    dcHpf.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, 24.0, 0.707));

    const double clampedCutoff = juce::jlimit(280.0, 10000.0, params.lowpassCutoffHz);
    juce::IIRFilter masterLpf1;
    masterLpf1.setCoefficients(juce::IIRCoefficients::makeLowPass(kSampleRate, clampedCutoff, 0.707));
    juce::IIRFilter masterLpf2;
    masterLpf2.setCoefficients(juce::IIRCoefficients::makeLowPass(kSampleRate, clampedCutoff, 0.707));

    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 6.5;
    const double asymBias = juce::jlimit(0.0, 1.0, params.driveAmount) * 0.08;
    const double normDrive = std::max(0.1, std::tanh(drive));

    float maxAbs = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        float s = warmLowShelf.processSingleSampleRaw(monoSamples[i]);
        s = preDriveDeFizzLpf.processSingleSampleRaw(s);
        s = punchEq.processSingleSampleRaw(s);
        if (params.driveAmount > 0.02)
        {
            const double shaped = std::tanh((static_cast<double>(s) + asymBias) * drive)
                                - std::tanh(asymBias * drive);
            s = static_cast<float>(shaped / normDrive);
        }
        s = dcHpf.processSingleSampleRaw(s);
        s = masterLpf1.processSingleSampleRaw(s);
        s = masterLpf2.processSingleSampleRaw(s);
        monoSamples[i] = s;
        maxAbs = std::max(maxAbs, std::abs(s));
    }

    // Normalisation à -0.4 dBFS + fade-out propre 8 ms anti-clic
    const float targetPeak = 0.955f;
    const float normGain = maxAbs > 0.0001f ? (targetPeak / maxAbs) : 1.0f;
    const size_t fadeSamples = std::min(static_cast<size_t>(0.008 * kSampleRate), n);

    for (size_t i = 0; i < n; ++i)
    {
        const size_t distFromEnd = n - 1 - i;
        const float tailScale = (distFromEnd < fadeSamples)
            ? static_cast<float>(distFromEnd) / static_cast<float>(fadeSamples)
            : 1.0f;
        monoSamples[i] *= normGain * tailScale;
    }
}

KickRenderResult OnnxAudioEngine::buildStereoResult(const std::vector<float>& mono,
                                                  bool usedOnnx,
                                                  const juce::String& statusMsg,
                                                  std::vector<float> rawFull) const
{
    auto outBuf = std::make_shared<juce::AudioBuffer<float>>(2, static_cast<int>(mono.size()));
    float* left = outBuf->getWritePointer(0);
    float* right = outBuf->getWritePointer(1);

    double sumSq = 0.0;
    float peak = 0.0f;
    for (size_t i = 0; i < mono.size(); ++i)
    {
        const float v = mono[i];
        left[i] = v;
        right[i] = v;
        peak = std::max(peak, std::abs(v));
        sumSq += static_cast<double>(v) * static_cast<double>(v);
    }

    const float rms = static_cast<float>(std::sqrt(sumSq / std::max<size_t>(1, mono.size())));

    KickRenderResult res;
    res.buffer = outBuf;
    res.rawOnnxMono = std::move(rawFull);
    res.peakDb = peak > 1e-5f ? juce::Decibels::gainToDecibels(peak) : -60.0f;
    res.rmsDb = rms > 1e-5f ? juce::Decibels::gainToDecibels(rms) : -60.0f;
    res.usedOnnxModel = usedOnnx;
    res.statusMessage = statusMsg;
    return res;
}

KickRenderResult OnnxAudioEngine::renderFromDspParams(const juce::String& prompt,
                                                      const juce::String& genre,
                                                      const KickDspParams& dspParams,
                                                      bool tryOnnxInference,
                                                      uint64_t variationSeed,
                                                      int soundType)
{
    std::vector<float> mono;
    std::vector<float> rawFull;
    bool usedOnnx = false;

    if (tryOnnxInference && modelLoaded && soundType == 0)
        usedOnnx = runOnnxInference(prompt, genre, dspParams, variationSeed, mono, rawFull);

    if (!usedOnnx && soundType != 0)
    {
        rawFull.clear();
        synthesizePhysicalPercussion(
            soundType, dspParams, mono,
            variationSeed ^ static_cast<uint64_t>(static_cast<uint32_t>(prompt.hashCode())));
    }
    else if (!usedOnnx)
    {
        rawFull.clear();
        synthesizePhysicalKick(dspParams, mono);
    }

    if (soundType == 0)
        applyHybridSubLockAndPostDsp(mono, dspParams, usedOnnx);

    juce::String statusMsg;
    if (usedOnnx)
    {
        statusMsg = "Inférence ONNX locale (" + loadedModelName + (textEncoderLoaded ? " + texte" : "") + ")";
    }
    else
    {
        switch (soundType)
        {
            case 1:  statusMsg = "Synthèse DSP locale Snare"; break;
            case 2:  statusMsg = "Synthèse DSP locale Hi-Hat"; break;
            case 6:  statusMsg = "Synthèse DSP locale OpenHat"; break;
            case 7:  statusMsg = "Synthèse DSP locale Tom"; break;
            default: statusMsg = "Synthèse DSP locale Kick"; break;
        }
    }

    return buildStereoResult(mono, usedOnnx, statusMsg, std::move(rawFull));
}

KickRenderResult OnnxAudioEngine::reprocessRawMonoWithDsp(const std::vector<float>& rawOnnxMono,
                                                          const KickDspParams& dspParams) const
{
    const size_t targetSamples = static_cast<size_t>(
        juce::jlimit(0.15, 1.25, dspParams.durationMs / 1000.0) * kSampleRate);
    std::vector<float> mono(targetSamples, 0.0f);
    const size_t copyCount = std::min(targetSamples, rawOnnxMono.size());
    std::copy_n(rawOnnxMono.data(), copyCount, mono.data());

    applyHybridSubLockAndPostDsp(mono, dspParams, true);

    const juce::String modelTag = loadedModelName.isNotEmpty() ? loadedModelName : juce::String("cache session");
    return buildStereoResult(
        mono,
        true,
        "Inférence ONNX locale (" + modelTag + ") · Post-DSP",
        rawOnnxMono);
}

KickRenderResult OnnxAudioEngine::renderKickOneShot(const KickGenerationRequestParams& request)
{
    const auto dspParams = PromptConditioner::parsePromptToDsp(
        request.prompt, request.genre, request.durationMs, request.lockedKeyIndex);
    return renderFromDspParams(request.prompt, request.genre, dspParams, true, request.variationSeed);
}

bool OnnxAudioEngine::exportWavToFile(const juce::AudioBuffer<float>& buffer,
                                      const juce::File& targetFile,
                                      int bitDepth)
{
    if (buffer.getNumSamples() <= 0)
        return false;

    const int sanitizedBitDepth = (bitDepth == 16 || bitDepth == 32) ? bitDepth : 24;

    targetFile.getParentDirectory().createDirectory();
    targetFile.deleteFile();

    juce::WavAudioFormat wavFormat;
    if (auto stream = std::unique_ptr<juce::FileOutputStream>(targetFile.createOutputStream()))
    {
        std::unique_ptr<juce::AudioFormatWriter> writer(
            wavFormat.createWriterFor(
                stream.get(), kSampleRate, static_cast<unsigned int>(buffer.getNumChannels()),
                sanitizedBitDepth, {}, 0));
        if (writer != nullptr)
        {
            stream.release();
            return writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
        }
    }
    return false;
}

bool OnnxAudioEngine::exportMp3ToFile(const juce::AudioBuffer<float>& buffer,
                                      const juce::File& targetFile,
                                      int bitrateKbps)
{
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return false;

    const int numChannels = juce::jlimit(1, 2, buffer.getNumChannels());

    shine_config_t config {};
    shine_set_config_mpeg_defaults(&config.mpeg);
    config.wave.samplerate = static_cast<int>(kSampleRate);
    config.wave.channels = (numChannels == 1) ? PCM_MONO : PCM_STEREO;
    config.mpeg.bitr = bitrateKbps;
    config.mpeg.mode = (numChannels == 1) ? MONO : STEREO;

    if (shine_check_config(config.wave.samplerate, config.mpeg.bitr) < 0)
        return false;

    shine_t encoder = shine_initialise(&config);
    if (encoder == nullptr)
        return false;

    targetFile.getParentDirectory().createDirectory();
    targetFile.deleteFile();
    auto stream = std::unique_ptr<juce::FileOutputStream>(targetFile.createOutputStream());
    if (!stream)
    {
        shine_close(encoder);
        return false;
    }

    const int samplesPerPass = shine_samples_per_pass(encoder);
    std::vector<int16_t> ch0(static_cast<size_t>(samplesPerPass), 0);
    std::vector<int16_t> ch1(static_cast<size_t>(samplesPerPass), 0);
    int16_t* dataPtrs[2] = { ch0.data(), (numChannels > 1) ? ch1.data() : ch0.data() };

    const float* src0 = buffer.getReadPointer(0);
    const float* src1 = (numChannels > 1) ? buffer.getReadPointer(1) : src0;

    for (int offset = 0; offset < numSamples; offset += samplesPerPass)
    {
        const int count = juce::jmin(samplesPerPass, numSamples - offset);
        for (int i = 0; i < count; ++i)
        {
            const float s0 = juce::jlimit(-1.0f, 1.0f, src0[offset + i]);
            ch0[static_cast<size_t>(i)] = static_cast<int16_t>(std::lrintf(s0 * 32767.0f));
            if (numChannels > 1)
            {
                const float s1 = juce::jlimit(-1.0f, 1.0f, src1[offset + i]);
                ch1[static_cast<size_t>(i)] = static_cast<int16_t>(std::lrintf(s1 * 32767.0f));
            }
        }
        for (int i = count; i < samplesPerPass; ++i)
        {
            ch0[static_cast<size_t>(i)] = 0;
            if (numChannels > 1)
                ch1[static_cast<size_t>(i)] = 0;
        }

        int written = 0;
        unsigned char* mp3Data = shine_encode_buffer(encoder, dataPtrs, &written);
        if (written > 0 && mp3Data != nullptr)
            stream->write(mp3Data, static_cast<size_t>(written));
    }

    int flushed = 0;
    unsigned char* tailData = shine_flush(encoder, &flushed);
    if (flushed > 0 && tailData != nullptr)
        stream->write(tailData, static_cast<size_t>(flushed));

    shine_close(encoder);
    stream->flush();
    return targetFile.existsAsFile() && targetFile.getSize() > 0;
}

juce::File OnnxAudioEngine::writeTempWavForDragDrop(const juce::AudioBuffer<float>& buffer,
                                                    const juce::String& baseName)
{
    auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("OneShotForge");
    tempDir.createDirectory();

    const juce::String safeName = baseName.isNotEmpty() ? baseName : "oneshot_kick";
    auto wavFile = tempDir.getChildFile(safeName + ".wav");
    exportWavToFile(buffer, wavFile);
    return wavFile;
}
