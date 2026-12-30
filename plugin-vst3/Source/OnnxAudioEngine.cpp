#include "OnnxAudioEngine.h"
#include "VocalSynth.h"
#include "ExtendedSynth.h"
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
    std::unique_ptr<Ort::Env> env;
    std::unique_ptr<Ort::Session> session;
    std::unique_ptr<Ort::Session> textSession;
    std::unique_ptr<Ort::MemoryInfo> memInfo;

    void ensureEnv()
    {
        if (!env)
            env = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "OneShotForge");
        if (!memInfo)
            memInfo = std::make_unique<Ort::MemoryInfo>(
                Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault));
    }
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
        pImpl->ensureEnv();
        Ort::SessionOptions opts;
        opts.SetIntraOpNumThreads(1);
        opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

       #if JUCE_WINDOWS
        pImpl->textSession = std::make_unique<Ort::Session>(
            *pImpl->env, onnxTextEncoderFile.getFullPathName().toWideCharPointer(), opts);
       #else
        pImpl->textSession = std::make_unique<Ort::Session>(
            *pImpl->env, onnxTextEncoderFile.getFullPathName().toRawUTF8(), opts);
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
        pImpl->ensureEnv();
        Ort::SessionOptions opts;
        opts.SetIntraOpNumThreads(2);
        opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

       #if JUCE_WINDOWS
        pImpl->session = std::make_unique<Ort::Session>(
            *pImpl->env, onnxModelFile.getFullPathName().toWideCharPointer(), opts);
       #else
        pImpl->session = std::make_unique<Ort::Session>(
            *pImpl->env, onnxModelFile.getFullPathName().toRawUTF8(), opts);
       #endif

        modelLoaded = true;
        loadedModelName = onnxModelFile.getFileName();
        multiInstrumentModel = false;
        supportedSoundTypes = { 0 };

        const auto metaFile = onnxModelFile.getParentDirectory().getChildFile("oneshot_model_meta.json");
        if (metaFile.existsAsFile())
        {
            const juce::var parsed = juce::JSON::parse(metaFile);
            if (auto* obj = parsed.getDynamicObject())
            {
                const bool isMulti = static_cast<bool>(obj->getProperty("multi_instrument"));
                const bool allowNonKick = static_cast<bool>(obj->getProperty("allow_non_kick_onnx"));
                if (allowNonKick)
                {
                    std::vector<int> types;
                    if (const auto* arr = obj->getProperty("supported_sound_types").getArray())
                    {
                        for (const auto& item : *arr)
                            types.push_back(static_cast<int>(item));
                    }
                    if (!types.empty())
                        supportedSoundTypes = std::move(types);
                    multiInstrumentModel = isMulti || supportedSoundTypes.size() > 1;
                }
                else
                {
                    // Garde-fou : sans validation explicite par instrument, un modele unique
                    // oriente Kick ne doit jamais ecraser la synthese DSP des 12 autres instruments.
                    supportedSoundTypes = { 0 };
                    multiInstrumentModel = false;
                }
            }
        }

        const auto siblingTextModel = onnxModelFile.getParentDirectory()
                                                   .getChildFile("oneshot_text_encoder_int8.onnx");
        if (!textEncoderLoaded && siblingTextModel.existsAsFile())
            loadTextEncoderModel(siblingTextModel);

        return true;
    }
    catch (const std::exception&)
    {
        modelLoaded = false;
        multiInstrumentModel = false;
        supportedSoundTypes.clear();
        loadedModelName.clear();
        return false;
    }
#else
    juce::ignoreUnused(onnxModelFile);
    modelLoaded = false;
    multiInstrumentModel = false;
    supportedSoundTypes.clear();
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
    multiInstrumentModel = false;
    supportedSoundTypes.clear();
    textEncoderLoaded = false;
    loadedModelName.clear();
    loadedTextEncoderName.clear();
}

bool OnnxAudioEngine::supportsSoundType(int soundType) const noexcept
{
    if (!modelLoaded)
        return false;
    if (soundType == 0)
        return true;
    if (!multiInstrumentModel)
        return false;
    return std::find(supportedSoundTypes.begin(), supportedSoundTypes.end(), soundType) != supportedSoundTypes.end();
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
                                       int soundType,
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
                pImpl->ensureEnv();
                std::array<Ort::Value, 2> txtInputs {
                    Ort::Value::CreateTensor<int64_t>(
                        *pImpl->memInfo, tokBatch.tokenIds.data(), tokBatch.tokenIds.size(), tShape.data(), tShape.size()),
                    Ort::Value::CreateTensor<float>(
                        *pImpl->memInfo, tokBatch.attentionMask.data(), tokBatch.attentionMask.size(), tShape.data(), tShape.size())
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
            prompt, genre, dspParams.durationMs, subHz, hasTextEmb ? &textEmb : nullptr, soundType);

        const std::array<int64_t, 2> zShape { 1, 64 };
        const std::array<int64_t, 2> cShape { 1, 128 };

        pImpl->ensureEnv();
        std::array<Ort::Value, 2> inputs {
            Ort::Value::CreateTensor<float>(*pImpl->memInfo, latentZ.data(), latentZ.size(), zShape.data(), zShape.size()),
            Ort::Value::CreateTensor<float>(*pImpl->memInfo, cond.data(), cond.size(), cShape.data(), cShape.size())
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
    juce::ignoreUnused(prompt, genre, dspParams, variationSeed, soundType, outMonoSamples, outFullRawMono);
    return false;
#endif
}

void OnnxAudioEngine::synthesizePhysicalKick(const KickDspParams& params,
                                             std::vector<float>& outMonoSamples,
                                             uint64_t variationSeed) const
{
    const double durationSec = juce::jlimit(0.15, 1.25, params.durationMs / 1000.0);
    const size_t totalSamples = static_cast<size_t>(durationSec * kSampleRate);
    outMonoSamples.assign(totalSamples, 0.0f);

    uint32_t seed = static_cast<uint32_t>(params.transientToneHz * 13.0 + params.startFreqHz * 7.0 + 101.0)
                  ^ static_cast<uint32_t>(variationSeed * 2654435761u);
    auto nextRand = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 4294967295.0) * 2.0 - 1.0;
    };
    const double varA = (variationSeed > 0) ? nextRand() : 0.0;
    const double varB = (variationSeed > 0) ? nextRand() : 0.0;

    const double startHz = juce::jlimit(90.0, 500.0, params.startFreqHz * (1.0 + 0.035 * varA));
    const double endHz = juce::jlimit(28.0, 85.0, params.endFreqHz);
    const double pitchTau = juce::jmax(0.004, ((params.pitchDecayMs * (1.0 + 0.05 * varB)) / 1000.0) / 3.2);
    const double bodyTau = juce::jmax(0.025, (params.bodyDecayMs / 1000.0) / 2.6);
    const double subHarmonic = juce::jlimit(0.0, 1.0, params.subHarmonicBoost);
    const double harmPhaseOffset = 0.12 + 0.25 * varA;

    // Bandpass simple pour la couche transitoire click (borne chaudement selon lowpassCutoffHz)
    const double maxClickHz = juce::jmax(900.0, params.lowpassCutoffHz * 1.15);
    juce::IIRFilter clickFilter;
    clickFilter.setCoefficients(juce::IIRCoefficients::makeBandPass(
        kSampleRate, juce::jlimit(650.0, maxClickHz, params.transientToneHz * (1.0 + 0.05 * varB)), 1.1));

    double phase = 0.0;
    for (size_t i = 0; i < totalSamples; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double instHz = endHz + (startHz - endHz) * std::exp(-t / pitchTau);
        phase += (2.0 * juce::MathConstants<double>::pi * instHz) / kSampleRate;

        const double fundamental = std::sin(phase);
        const double harmonic2 = std::sin(phase * 2.0 + harmPhaseOffset) * (subHarmonic * 0.26);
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
            const double clickEnv = std::exp(-t / (0.0028 * (1.0 + 0.12 * varA)));
            const double impulseWidth = 0.0018 * (1.0 + 0.14 * varB);
            const double impulse = (t < impulseWidth) ? std::sin((t / impulseWidth) * juce::MathConstants<double>::pi) * 0.85 : 0.0;
            const double rawNoise = (impulse + nextRand() * 0.65) * clickEnv;
            clickSample = clickFilter.processSingleSampleRaw(static_cast<float>(rawNoise))
                        * juce::jlimit(0.0, 1.0, params.transientClickGain) * 0.68;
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
    else if (soundType == 5)
    {
        synthesizePhysicalBass(params, out, variationSeed);
    }
    else if (soundType == 7)
    {
        synthesizePhysicalTom(params, out, variationSeed);
    }
    else if (soundType == 4 || soundType == 23)
    {
        synthesizePhysicalVocal(soundType == 23, params, out, variationSeed, kSampleRate, nullptr);
    }
    else if (soundType == 3 || (soundType >= 8 && soundType <= 22))
    {
        synthesizePhysicalMelodicInstrument(soundType, params, out, variationSeed);
    }
    else
    {
        synthesizePhysicalKick(params, out, variationSeed);
    }
}

void OnnxAudioEngine::synthesizePhysicalSnare(const KickDspParams& params,
                                              std::vector<float>& out, uint64_t variationSeed) const
{
    const size_t n = static_cast<size_t>(juce::jlimit(0.15, 1.25, params.durationMs / 1000.0) * kSampleRate);
    out.assign(n, 0.0f);
    uint32_t seed = static_cast<uint32_t>(variationSeed * 2654435761u + params.durationMs * 313u + 0x51A7u);
    auto noise = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 2147483648.0) - 1.0;
    };
    const double vA = noise();
    const double vB = noise();
    const double vC = noise();

    // Caisse boisee chaude (~165-235 Hz) + timbre moins strident (filtre chaud) + click baguette prononce
    const double shellHz = juce::jlimit(135.0, 290.0, params.startFreqHz * 0.78 * (1.0 + 0.04 * vA));
    const double wireHpHz = juce::jlimit(1150.0, 3800.0, 1050.0 + params.transientToneHz * 0.58 * (1.0 + 0.07 * vB));
    const double stickBpHz = juce::jlimit(1450.0, 3400.0, 1400.0 + params.transientToneHz * 0.45 * (1.0 + 0.06 * vC));

    juce::IIRFilter shellFilter, wireFilter, wireBodyBp, stickBp, dcHpf, toneLpf;
    shellFilter.setCoefficients(juce::IIRCoefficients::makeBandPass(kSampleRate, shellHz, 1.05));
    wireFilter.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, wireHpHz, 0.707));
    wireBodyBp.setCoefficients(juce::IIRCoefficients::makeBandPass(kSampleRate, juce::jlimit(1800.0, 3600.0, wireHpHz * 1.15), 0.9));
    stickBp.setCoefficients(juce::IIRCoefficients::makeBandPass(kSampleRate, stickBpHz, 1.15));
    dcHpf.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, 32.0, 0.707));
    toneLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(
        kSampleRate, juce::jlimit(1200.0, 11500.0, params.lowpassCutoffHz), 0.707));

    const double clickNorm = juce::jlimit(0.0, 1.0, params.transientClickGain);
    const double wireMix = juce::jlimit(0.14, 0.95, 0.24 + clickNorm * 0.58);
    const double shellMix = 0.22 + juce::jlimit(0.0, 1.0, params.subHarmonicBoost) * 0.34;
    const double stickClickMix = 0.48 + clickNorm * 0.92;
    const double punch = juce::Decibels::decibelsToGain(juce::jlimit(0.0, 9.0, params.punchBoostDb));
    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 5.5;
    const double normDrive = std::max(0.1, std::tanh(drive));
    const double bodySeconds = juce::jlimit(0.06, 1.1, params.bodyDecayMs / 1000.0);

    double shapeScale = 1.0;
    if (params.tailShape == TailShape::Tight)       shapeScale = 0.68;
    else if (params.tailShape == TailShape::Round)  shapeScale = 0.98;
    else if (params.tailShape == TailShape::Boomy)  shapeScale = 1.18;

    // Snare plus courte et sèche par defaut
    const double shellTau = juce::jlimit(0.016, 0.14, bodySeconds * 0.26 * shapeScale * (1.0 + 0.06 * vB));
    const double wireTau = juce::jlimit(0.020, 0.16, bodySeconds * (0.20 + clickNorm * 0.16) * shapeScale * (1.0 + 0.08 * vA));
    const double pitchTau = juce::jlimit(0.003, 0.045, params.pitchDecayMs / 1000.0);

    double phase = 0.0;
    double overtonePhase = 0.0;
    float peak = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double shellEnv = std::exp(-t / shellTau);
        double wireEnv = std::exp(-t / wireTau);
        if (params.tailShape == TailShape::Gated && t > bodySeconds * 0.45)
            wireEnv *= std::exp(-(t - bodySeconds * 0.45) / 0.005);

        const double pitch = shellHz + 0.45 * shellHz * std::exp(-t / pitchTau);
        phase += 2.0 * juce::MathConstants<double>::pi * pitch / kSampleRate;
        overtonePhase += 2.0 * juce::MathConstants<double>::pi * (pitch * 1.56) / kSampleRate;

        const double rawShell = std::sin(phase) + 0.35 * std::sin(overtonePhase) * std::exp(-t / (shellTau * 0.5));
        const float shell = shellFilter.processSingleSampleRaw(static_cast<float>(rawShell));
        const double white = noise();
        const float wires = wireFilter.processSingleSampleRaw(static_cast<float>(white)) * 0.65f
                          + wireBodyBp.processSingleSampleRaw(static_cast<float>(white)) * 0.55f;

        // Couche click baguette / rim attack (0..10 ms) tres presente et punchy
        double clickLayer = 0.0;
        if (t < 0.011)
        {
            const double stickEnv = std::exp(-t / 0.0022);
            const double woodImp = (t < 0.0014) ? std::sin((t / 0.0014) * juce::MathConstants<double>::pi) * 0.95 : 0.0;
            const double shellSlap = std::sin(2.0 * juce::MathConstants<double>::pi * 365.0 * t) * std::exp(-t / 0.0042) * 0.65;
            const float crack = stickBp.processSingleSampleRaw(static_cast<float>((woodImp + white * 0.85) * stickEnv));
            clickLayer = (static_cast<double>(crack) + shellSlap) * stickClickMix;
        }

        const double attackSec = 0.00012;
        const double attack = t < attackSec ? t / attackSec : 1.0;
        double s = (shellMix * shell * shellEnv * punch + wireMix * wires * wireEnv + clickLayer) * attack;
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

    uint32_t seed = static_cast<uint32_t>(variationSeed * 2654435761u + params.durationMs * 419u + (isOpen ? 0x0FE4u : 0x4A71u));
    auto noise = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 2147483648.0) - 1.0;
    };

    // 8 partiels inharmoniques de cymbale bronze B20 avec modulation FM croisee organique (sans onde carree mecanique)
    static constexpr std::array<double, 8> kBronzeRatios = { 1.0, 1.372, 1.789, 2.241, 2.794, 3.418, 4.167, 5.083 };
    const double detuneGlobal = 1.0 + 0.045 * noise();
    const double baseMetalHz = (isOpen ? 295.0 : 340.0) + juce::jlimit(650.0, 6500.0, params.transientToneHz) * 0.042;
    std::array<double, 8> phases {};
    std::array<double, 8> ratioJitter {};
    for (size_t k = 0; k < kBronzeRatios.size(); ++k)
    {
        phases[k] = (noise() + 1.0) * juce::MathConstants<double>::pi;
        ratioJitter[k] = detuneGlobal * (1.0 + 0.025 * noise());
    }

    const double hpfCutoff = isOpen
        ? juce::jlimit(2400.0, 6800.0, 1850.0 + params.transientToneHz * 0.58)
        : juce::jlimit(3200.0, 8800.0, 2600.0 + params.transientToneHz * 0.72);
    const double shimmerCenterHz = isOpen
        ? juce::jlimit(3200.0, 8200.0, 2600.0 + params.transientToneHz * 0.85)
        : juce::jlimit(4400.0, 11000.0, 3600.0 + params.transientToneHz * 0.95);
    const double lpfCutoff = juce::jlimit(2600.0, 16000.0, juce::jmax(params.lowpassCutoffHz, 2600.0));

    juce::IIRFilter hpf1, shimmerBp, warmBronzeBp, masterLpf;
    hpf1.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, hpfCutoff, 0.707));
    shimmerBp.setCoefficients(juce::IIRCoefficients::makeBandPass(kSampleRate, shimmerCenterHz, 0.85));
    warmBronzeBp.setCoefficients(juce::IIRCoefficients::makeBandPass(kSampleRate, isOpen ? 540.0 : 950.0, 1.1));
    masterLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(kSampleRate, lpfCutoff, 0.707));

    const double bodySec = juce::jlimit(0.05, 1.15, params.bodyDecayMs / 1000.0);
    const double bodyNorm = juce::jlimit(0.0, 1.0, (bodySec - 0.09) / 0.95);
    double shapeFactor = 1.0;
    if (params.tailShape == TailShape::Tight)       shapeFactor = 0.76;
    else if (params.tailShape == TailShape::Round)  shapeFactor = 1.08;
    else if (params.tailShape == TailShape::Boomy)  shapeFactor = 1.28;

    // Closed Hi-Hat : tres court (10-55 ms tau). OpenHat : bronze organique progressif (75-380 ms tau)
    const double baseTau = isOpen
        ? juce::jlimit(0.075, 0.40, (0.11 + bodyNorm * 0.28) * shapeFactor * (1.0 + 0.07 * noise()))
        : juce::jlimit(0.009, 0.056, (0.011 + bodyNorm * 0.044) * shapeFactor * (1.0 + 0.08 * noise()));

    const double clickGain = juce::jlimit(0.0, 1.0, params.transientClickGain);
    const double bronzeMix = isOpen ? (0.34 + juce::jlimit(0.0, 1.0, params.subHarmonicBoost) * 0.24)
                                    : (0.38 + juce::jlimit(0.0, 1.0, params.subHarmonicBoost) * 0.26);
    const double airMix = isOpen ? (0.64 + clickGain * 0.24) : (0.62 + clickGain * 0.34);
    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * (isOpen ? 2.6 : 3.6);
    const double normDrive = std::max(0.1, std::tanh(drive));
    const double flutterHz = 6.2 + 3.8 * (noise() * 0.5 + 0.5);
    const double flutterPhase0 = (noise() + 1.0) * juce::MathConstants<double>::pi;

    double prevMetal = 0.0;
    double airPrev = 0.0;
    float peak = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double pitchBend = 1.0 + (isOpen ? 0.025 : 0.05) * std::exp(-t / juce::jlimit(0.004, 0.04, params.pitchDecayMs / 1000.0));
        const double fmDepth = (isOpen ? 0.42 : 0.65) * std::exp(-t / (isOpen ? 0.16 : 0.022));

        double bronzeSum = 0.0;
        for (size_t k = 0; k < kBronzeRatios.size(); ++k)
        {
            const double f = baseMetalHz * kBronzeRatios[k] * ratioJitter[k] * pitchBend;
            phases[k] += (2.0 * juce::MathConstants<double>::pi * f) / kSampleRate;
            const double partialWeight = 1.0 / (1.0 + 0.14 * static_cast<double>(k));
            const double osc = std::sin(phases[k] + fmDepth * prevMetal * (k % 2 == 0 ? 1.0 : -0.7));
            bronzeSum += (isOpen ? osc : std::tanh(osc * 1.8)) * partialWeight;
        }
        bronzeSum /= 5.2;
        prevMetal = bronzeSum;

        // Velvet-like smoothed white noise + shimmer naturel
        const double w = noise();
        const double air = 0.78 * w - 0.22 * airPrev;
        airPrev = w;

        const float rawAir = hpf1.processSingleSampleRaw(static_cast<float>(bronzeMix * bronzeSum + airMix * air));
        const float shimmer = shimmerBp.processSingleSampleRaw(static_cast<float>(bronzeSum * 0.55 + air * 0.75));
        const float warmBody = warmBronzeBp.processSingleSampleRaw(static_cast<float>(bronzeSum * 0.9 + air * 0.25));

        double s = isOpen
            ? (static_cast<double>(rawAir) * 0.62 + static_cast<double>(shimmer) * 0.48 + static_cast<double>(warmBody) * 0.24)
            : (static_cast<double>(rawAir) * 0.74 + static_cast<double>(shimmer) * 0.36);

        double env = std::exp(-t / baseTau);
        if (isOpen)
        {
            // Sensation d'ouverture acoustique + leger flutter de cymbale vibrante
            const double bloom = 0.72 + 0.28 * (1.0 - std::exp(-t / 0.008));
            const double flutter = 1.0 + 0.11 * std::sin(2.0 * juce::MathConstants<double>::pi * flutterHz * t + flutterPhase0);
            env *= bloom * flutter;
            if (params.tailShape == TailShape::Gated && t > bodySec * 0.58)
                env *= std::exp(-(t - bodySec * 0.58) / 0.008);
        }
        else if (params.tailShape == TailShape::Gated)
        {
            const double gateAt = juce::jmin(0.055, bodySec * 0.28);
            if (t > gateAt)
                env *= std::exp(-(t - gateAt) / 0.003);
        }

        const double attack = (t < 0.00022) ? (t / 0.00022) : 1.0;
        const double stickTransient = (t < 0.0055)
            ? (clickGain * (isOpen ? 0.32 : 0.44) * std::exp(-t / 0.0012) * (0.6 * w + 0.4 * std::sin(2.0 * juce::MathConstants<double>::pi * 2200.0 * t)))
            : 0.0;

        double shaped = (s + stickTransient) * env * attack;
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

    uint32_t seed = static_cast<uint32_t>(variationSeed * 2654435761u + params.durationMs * 257u + 0x70A1u);
    auto noise = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 2147483648.0) - 1.0;
    };
    const double vA = noise();
    const double vB = noise();
    const double vC = noise();

    // Vrai fut acoustique : accordage plus haut (evite la sensation 808) + 5 modes circulaires de Bessel
    const double tomEndHz = juce::jlimit(78.0, 185.0, params.endFreqHz * 2.35 * (1.0 + 0.025 * vA));
    const double tomStartHz = juce::jmax(tomEndHz * 1.32, juce::jlimit(135.0, 390.0, params.startFreqHz * 0.92));
    const double pitchTau = juce::jlimit(0.005, 0.026, (params.pitchDecayMs / 1000.0) / 3.4);
    const double bodySec = juce::jlimit(0.09, 1.15, params.bodyDecayMs / 1000.0);
    const double bodyTau = juce::jlimit(0.032, 0.28, bodySec / 2.6);
    const double harmLevel = juce::jlimit(0.0, 1.0, params.subHarmonicBoost);
    const double clickGain = juce::jlimit(0.0, 1.0, params.transientClickGain);

    juce::IIRFilter stickBp, shellBodyBp, punchEq, dcHpf, masterLpf;
    stickBp.setCoefficients(juce::IIRCoefficients::makeBandPass(
        kSampleRate, juce::jlimit(650.0, 4200.0, params.transientToneHz * (1.0 + 0.06 * vB)), 1.05));
    shellBodyBp.setCoefficients(juce::IIRCoefficients::makeBandPass(kSampleRate, tomEndHz * 1.24, 1.4));
    punchEq.setCoefficients(juce::IIRCoefficients::makePeakFilter(
        kSampleRate, tomEndHz * 1.28, 1.15, juce::Decibels::decibelsToGain(static_cast<float>(params.punchBoostDb))));
    dcHpf.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, 35.0, 0.707));
    masterLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(
        kSampleRate, juce::jlimit(550.0, 9500.0, params.lowpassCutoffHz), 0.707));

    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 4.0;
    const double normDrive = std::max(0.1, std::tanh(drive));

    // Ratios circulaires d'une peau de tom reelle (Bessel membrane modes)
    const double m1Gain = 0.26 + harmLevel * 0.26 + 0.04 * vB;
    const double m2Gain = 0.14 + harmLevel * 0.16 + 0.03 * vC;
    const double m3Gain = 0.09 + harmLevel * 0.12;
    const double m4Gain = 0.07 + clickGain * 0.08;

    double phase = 0.0;
    float peak = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double instHz = tomEndHz + (tomStartHz - tomEndHz) * std::exp(-t / pitchTau);
        phase += (2.0 * juce::MathConstants<double>::pi * instHz) / kSampleRate;

        // Membrane reelle : chaque harmonique circulaire a sa propre vitesse d'amortissement
        const double mode0 = std::sin(phase);
        const double mode1 = std::sin(phase * 1.594 + 0.18) * m1Gain * std::exp(-t / (bodyTau * 0.48));
        const double mode2 = std::sin(phase * 2.136 + 0.45) * m2Gain * std::exp(-t / (bodyTau * 0.30));
        const double mode3 = std::sin(phase * 2.296 + 0.90) * m3Gain * std::exp(-t / (bodyTau * 0.22));
        const double mode4 = std::sin(phase * 2.653 + 1.20) * m4Gain * std::exp(-t / (bodyTau * 0.11));
        const double head = mode0 + mode1 + mode2 + mode3 + mode4;

        // Enveloppe acoustique naturelle (evite le plateau 808)
        double env = 1.0;
        if (params.tailShape == TailShape::Tight)
            env = std::exp(-t / (bodyTau * 0.72));
        else if (params.tailShape == TailShape::Round)
            env = 0.55 * std::exp(-t / (bodyTau * 0.65)) + 0.45 * std::exp(-t / (bodyTau * 1.08));
        else if (params.tailShape == TailShape::Boomy)
            env = 0.45 * std::exp(-t / (bodyTau * 0.85)) + 0.55 * std::exp(-t / (bodyTau * 1.35));
        else
        {
            const double gateTime = bodySec * 0.62;
            env = (t < gateTime) ? std::exp(-t / (bodyTau * 1.1)) : std::exp(-gateTime / (bodyTau * 1.1)) * std::exp(-(t - gateTime) / 0.007);
        }

        const double attack = (t < 0.00035) ? (t / 0.00035) : 1.0;

        // Impact feutre/bois de mailloche sur la peau (0..14 ms)
        float mallet = 0.0f;
        if (t < 0.015)
        {
            const double stickEnv = std::exp(-t / 0.0026);
            const double headThump = std::sin(2.0 * juce::MathConstants<double>::pi * 340.0 * t) * std::exp(-t / 0.0040) * 0.48;
            const float stickSnap = stickBp.processSingleSampleRaw(static_cast<float>(noise() * stickEnv))
                                  * static_cast<float>(0.32 + clickGain * 0.58);
            mallet = stickSnap + static_cast<float>(headThump * (0.35 + clickGain * 0.45));
        }

        const float shellRes = shellBodyBp.processSingleSampleRaw(static_cast<float>(head * env)) * 0.34f;
        float s = static_cast<float>(head * env * attack) + shellRes + mallet;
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

void OnnxAudioEngine::synthesizePhysicalBass(const KickDspParams& params,
                                             std::vector<float>& out,
                                             uint64_t variationSeed) const
{
    const double durationSec = juce::jlimit(0.15, 1.25, params.durationMs / 1000.0);
    const size_t n = static_cast<size_t>(durationSec * kSampleRate);
    out.assign(n, 0.0f);

    uint32_t seed = static_cast<uint32_t>(variationSeed * 2654435761u + params.durationMs * 509u + 0xBA55u);
    auto noise = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 2147483648.0) - 1.0;
    };
    const double vA = (variationSeed > 0) ? noise() : 0.0;
    const double vB = (variationSeed > 0) ? noise() : 0.0;

    // Note fondamentale verrouillee (C1..C2 par defaut)
    const double rootHz = juce::jlimit(32.0, 98.0, params.endFreqHz);
    const double startHz = juce::jmax(rootHz, juce::jlimit(rootHz, 260.0, params.startFreqHz * 0.75 * (1.0 + 0.02 * vA)));
    const double pitchTau = juce::jlimit(0.004, 0.065, (params.pitchDecayMs / 1000.0) / 3.0);
    const double bodySec = juce::jlimit(0.09, 1.18, params.bodyDecayMs / 1000.0);
    const double harmRichness = juce::jlimit(0.0, 1.0, params.subHarmonicBoost);
    const double envAmt = juce::jlimit(0.0, 1.0, params.transientClickGain);
    const double driveNorm = juce::jlimit(0.0, 1.0, params.driveAmount);

    // Character mapped from transientToneHz (650..6500 Hz):
    // < 1700 = Analog/808, 1700..2900 = Acid 303, 2900..4400 = Reese Detuned, > 4400 = FM Growl
    const double toneHz = params.transientToneHz;
    const bool isAcid = (toneHz >= 1700.0 && toneHz < 2900.0);
    const bool isReese = (toneHz >= 2900.0 && toneHz < 4400.0);
    const bool isFm = (toneHz >= 4400.0);

    const double baseCutoff = juce::jlimit(85.0, 4200.0, params.lowpassCutoffHz * 0.55);
    const double peakCutoff = juce::jlimit(baseCutoff, 9200.0, baseCutoff + envAmt * (isAcid ? 4200.0 : 2800.0));
    const double filterTau = juce::jlimit(0.028, 0.36, bodySec * (isAcid ? 0.38 : 0.30) * (1.0 + 0.06 * vB));
    const double reso = juce::jlimit(0.08, 0.80, (isAcid ? 0.42 : 0.14) + (params.punchBoostDb / 9.0) * 0.32);
    const double detune = isReese ? (0.009 + 0.007 * (0.5 + 0.5 * vA) + harmRichness * 0.008) : 0.0;
    const double drive = 1.0 + driveNorm * 5.2;
    const double normDrive = std::max(0.1, std::tanh(drive));

    juce::IIRFilter dcHpf, subBodyEq;
    dcHpf.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, 26.0, 0.707));
    subBodyEq.setCoefficients(juce::IIRCoefficients::makePeakFilter(
        kSampleRate, juce::jlimit(50.0, 120.0, rootHz * 1.5), 1.1,
        juce::Decibels::decibelsToGain(static_cast<float>(params.punchBoostDb * 0.6))));

    double phase = 0.0;
    double phaseL = 0.0;
    double phaseR = 0.0;
    double lp1 = 0.0;
    double lp2 = 0.0;
    float peak = 0.0f;

    for (size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double instHz = rootHz + (startHz - rootHz) * std::exp(-t / pitchTau);
        const double inc = (2.0 * juce::MathConstants<double>::pi * instHz) / kSampleRate;
        phase += inc;

        const double subSine = std::sin(phase);
        double osc = 0.0;

        if (isReese)
        {
            phaseL += inc * (1.0 - detune);
            phaseR += inc * (1.0 + detune);
            const double sawL = 2.0 * std::fmod(phaseL / (2.0 * juce::MathConstants<double>::pi), 1.0) - 1.0;
            const double sawR = 2.0 * std::fmod(phaseR / (2.0 * juce::MathConstants<double>::pi), 1.0) - 1.0;
            osc = (0.58 * subSine) + (0.34 + 0.36 * harmRichness) * 0.5 * (sawL + sawR);
        }
        else if (isAcid)
        {
            const double saw = 2.0 * std::fmod(phase / (2.0 * juce::MathConstants<double>::pi), 1.0) - 1.0;
            osc = (0.36 * subSine) + (0.64 + 0.22 * harmRichness) * saw;
        }
        else if (isFm)
        {
            const double modIndex = (1.1 + harmRichness * 2.2) * (0.45 + 0.55 * std::exp(-t / (bodySec * 0.42)));
            const double fmCarrier = std::sin(phase + modIndex * std::sin(phase * 2.0));
            const double fmSub = std::sin(phase * 3.0) * (0.14 * harmRichness);
            osc = 0.50 * subSine + 0.58 * fmCarrier + fmSub;
        }
        else
        {
            // Analog / Moog / 808 : sub propre + harmoniques paires/impaires douces
            const double saw = 2.0 * std::fmod(phase / (2.0 * juce::MathConstants<double>::pi), 1.0) - 1.0;
            const double tri = 2.0 * std::abs(saw) - 1.0;
            osc = (0.76 * subSine) + (0.28 * harmRichness * tri) + (0.18 * harmRichness * saw)
                + (0.16 * harmRichness * std::sin(phase * 2.0 + 0.12));
        }

        // Filtre passe-bas SVF 12 dB/oct resonant module par enveloppe
        const double cutHz = baseCutoff + (peakCutoff - baseCutoff) * std::exp(-t / filterTau);
        const double f = juce::jlimit(0.01, 0.72, 2.0 * std::sin(juce::MathConstants<double>::pi * juce::jmin(cutHz, kSampleRate * 0.28) / kSampleRate));
        const double q = juce::jmax(0.18, 1.0 - reso * 0.84);
        const double hp = osc - lp2 - q * (lp1 - lp2);
        lp1 += f * hp;
        lp2 += f * lp1;

        // Enveloppe d'amplitude selon TailShape
        double ampEnv = 1.0;
        const double progress = t / juce::jmax(0.05, bodySec);
        if (params.tailShape == TailShape::Tight)
            ampEnv = std::exp(-t / (bodySec * 0.52));
        else if (params.tailShape == TailShape::Round)
            ampEnv = progress < 0.28 ? 1.0 : std::exp(-(t - 0.28 * bodySec) / (bodySec * 0.55));
        else if (params.tailShape == TailShape::Boomy)
            ampEnv = progress < 0.48 ? 1.0 : std::exp(-(t - 0.48 * bodySec) / (bodySec * 0.85));
        else // Gated
            ampEnv = (t < bodySec * 0.90) ? (1.0 - 0.15 * progress) : (0.85 * std::exp(-(t - bodySec * 0.90) / 0.008));

        const double attack = (t < 0.0025) ? (t / 0.0025) : 1.0;
        double s = lp2 * ampEnv * attack;
        if (driveNorm > 0.02)
            s = std::tanh(s * drive) / normDrive;

        // Legere presence sub / coffre
        float fs = subBodyEq.processSingleSampleRaw(static_cast<float>(s));
        fs = dcHpf.processSingleSampleRaw(fs);
        out[i] = fs;
        peak = std::max(peak, std::abs(fs));
    }

    const float gain = peak > 1e-5f ? 0.955f / peak : 1.0f;
    const size_t fadeN = std::min(n, static_cast<size_t>(0.012 * kSampleRate));
    for (size_t i = 0; i < n; ++i)
    {
        const size_t remain = n - 1 - i;
        out[i] *= gain * (remain < fadeN ? static_cast<float>(remain) / static_cast<float>(fadeN) : 1.0f);
    }
}

void OnnxAudioEngine::synthesizePhysicalMelodicInstrument(int soundType,
                                                          const KickDspParams& params,
                                                          std::vector<float>& out,
                                                          uint64_t variationSeed) const
{
    const bool isVfx = (soundType == 15 || soundType == 17);
    const bool isExtended = isVfx || (soundType == 18);
    const double durationSec = juce::jlimit(0.15, isExtended ? 3.6 : 1.25, params.durationMs / 1000.0);
    const size_t n = static_cast<size_t>(durationSec * kSampleRate);
    out.assign(n, 0.0f);

    uint32_t seed = static_cast<uint32_t>(
        variationSeed * 2654435761u + static_cast<uint32_t>(params.durationMs) * 509u
        + static_cast<uint32_t>(soundType + 1) * 0x9E37u);
    auto noise = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 2147483648.0) - 1.0;
    };
    const double vA = (variationSeed > 0) ? noise() : 0.0;
    const double vB = (variationSeed > 0) ? noise() : 0.0;

    const double pi = juce::MathConstants<double>::pi;
    const double twoPi = 2.0 * pi;
    const double rootSub = juce::jlimit(32.7, 65.41, params.endFreqHz);
    double octScale = 8.0; // bell (8), flute (9), noise_texture (17)
    if (soundType == 20)      octScale = 2.0; // acid 303
    else if (soundType == 13 || soundType == 21) octScale = 3.0; // guitar, synth brass
    else if (soundType == 12 || soundType == 14 || soundType == 15 || soundType == 18 || soundType == 19) octScale = 4.0; // piano, accordion, riser, pad, stab
    else if (soundType == 10 || soundType == 16 || soundType == 22) octScale = 5.0; // harp, trumpet, pluck
    else if (soundType == 11 || soundType == 3) octScale = 6.0; // violin, synth lead

    const double f0 = rootSub * octScale * (1.0 + 0.002 * vA);
    const double bodySec = juce::jlimit(0.09, isExtended ? 3.2 : 1.18, params.bodyDecayMs / 1000.0);
    const double clickGain = juce::jlimit(0.0, 1.0, params.transientClickGain);
    const double harmLevel = juce::jlimit(0.0, 1.0, params.subHarmonicBoost);
    const double driveNorm = juce::jlimit(0.0, 1.0, params.driveAmount);
    const double vibratoDelaySec = juce::jlimit(0.05, 0.28, params.pitchDecayMs / 500.0);

    auto shapeEnv = [&](double t, double tau) -> double {
        if (params.tailShape == TailShape::Tight)
            return std::exp(-t / juce::jmax(0.032, tau * 0.52));
        if (params.tailShape == TailShape::Boomy)
            return std::exp(-t / juce::jmax(0.11, tau * 1.32));
        if (params.tailShape == TailShape::Gated)
        {
            const double g = juce::jmax(0.09, bodySec * 0.85);
            return (t < g) ? (1.0 - 0.14 * (t / g)) : (0.86 * std::exp(-(t - g) / 0.009));
        }
        return std::exp(-t / juce::jmax(0.05, tau));
    };

    if (soundType == 8) // Bell: hybrid percussive/melodic (short FM splash + hard knock + damped bronze partials)
    {
        static constexpr std::array<double, 6> partials = { 1.0, 2.0, 2.404, 2.756, 3.0, 4.07 };
        static constexpr std::array<double, 6> amps     = { 0.78, 0.44, 0.36, 0.24, 0.20, 0.12 };
        static constexpr std::array<double, 6> decays   = { 0.72, 0.48, 0.36, 0.28, 0.24, 0.16 };
        const double beatDetune = 1.0 + 0.0022 + harmLevel * 0.0026;
        const double bellTauBase = juce::jmin(0.42, bodySec * 0.68);
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            double sum = 0.0;
            for (size_t k = 0; k < partials.size(); ++k)
            {
                const double fk = f0 * partials[k];
                const double env = shapeEnv(t, bellTauBase * decays[k]);
                const double osc = std::sin(twoPi * fk * t)
                                 + (k < 3 ? 0.32 * std::sin(twoPi * fk * beatDetune * t) : 0.0);
                sum += osc * amps[k] * env;
            }
            const double fmSplash = (t < 0.055)
                ? std::sin(twoPi * f0 * 1.414 * t
                           + (1.8 + clickGain * 2.2) * std::exp(-t / 0.009) * std::sin(twoPi * f0 * 3.17 * t))
                  * std::exp(-t / 0.016) * (0.28 + clickGain * 0.35)
                : 0.0;
            const double bodyKnock = (t < 0.018)
                ? std::sin(twoPi * (240.0 + 180.0 * clickGain) * t) * std::exp(-t / 0.0042) * (0.28 + 0.34 * clickGain)
                : 0.0;
            const double clapper = (t < 0.010)
                ? (0.35 + clickGain * 0.65) * std::exp(-t / 0.0019)
                  * (noise() * 0.55 + std::sin(twoPi * params.transientToneHz * t) * 0.45)
                : 0.0;
            const double atk = (t < 0.0005) ? (t / 0.0005) : 1.0;
            out[i] = static_cast<float>((sum * 0.46 + fmSplash + bodyKnock + clapper) * atk);
        }
    }
    else if (soundType == 9) // Flute traversiere: open-open cylindrical air-jet model
    {
        const double randA = 0.5 + 0.5 * vA;
        const double randB = 0.5 + 0.5 * vB;
        const double vibHz = 4.6 + 1.4 * randA;
        const double breathAmount = 0.06 + 0.07 * randB + clickGain * 0.08;
        const double chiffDur = 0.022 + 0.022 * randA;
        const double h2Ratio = 0.08 + harmLevel * 0.14 + 0.05 * randB;
        const double h3Ratio = 0.015 + harmLevel * 0.04;
        const double scoopDepth = 0.012 + 0.016 * randA;
        const double atkSec = 0.048 + 0.036 * randB;

        struct BiquadBp { double b0, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0; };
        auto makeBp = [&](double fc, double q) -> BiquadBp {
            const double w0 = (twoPi * juce::jmin(fc, kSampleRate * 0.4)) / kSampleRate;
            const double alpha = std::sin(w0) / (2.0 * q);
            const double a0 = 1.0 + alpha;
            return { alpha / a0, -alpha / a0, (-2.0 * std::cos(w0)) / a0, (1.0 - alpha) / a0 };
        };
        auto tickBp = [](BiquadBp& f, double x) -> double {
            const double y = f.b0 * x + f.b2 * f.x2 - f.a1 * f.y1 - f.a2 * f.y2;
            f.x2 = f.x1; f.x1 = x; f.y2 = f.y1; f.y1 = y;
            return y;
        };
        auto jet1 = makeBp(f0 * (1.02 + 0.04 * vA), 4.8);
        auto jet2 = makeBp(f0 * (2.0 + 0.06 * vB), 3.6);
        auto airHigh = makeBp(juce::jmin(3400.0, f0 * 3.8), 1.8);

        double phase = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double vibEnv = (t > vibratoDelaySec) ? juce::jmin(1.0, (t - vibratoDelaySec) / 0.22) : 0.0;
            const double vibW = std::sin(twoPi * vibHz * t);
            const double pitchVib = 1.0 + vibEnv * (0.0022 + harmLevel * 0.002) * vibW;
            const double ampVib = 1.0 + vibEnv * (0.065 + 0.045 * randA) * vibW;
            const double scoop = 1.0 - scoopDepth * std::exp(-t / 0.036);
            phase += (twoPi * f0 * pitchVib * scoop) / kSampleRate;

            const double w = noise();
            const double n1 = tickBp(jet1, w);
            const double n2 = tickBp(jet2, w);
            const double n3 = tickBp(airHigh, w);

            const double atk = (t < atkSec) ? (0.5 - 0.5 * std::cos((pi * t) / atkSec)) : 1.0;
            const double env = (params.tailShape == TailShape::Gated) ? shapeEnv(t, bodySec) : shapeEnv(t, bodySec * 1.25);
            const double chiffEnv = std::exp(-t / chiffDur) * (t < 0.003 ? (t / 0.003) : 1.0);
            const double chiff = chiffEnv * (0.55 * n2 + 0.35 * n1 + 0.25 * n3) * (0.55 + clickGain * 0.85);
            const double steadyBreath = breathAmount * env * atk * (0.65 * n1 + 0.28 * n2 + 0.14 * n3);
            const double h2Bloom = juce::jmin(1.0, t / (atkSec * 1.4));
            const double tone = std::sin(phase) * 0.88
                              + std::sin(phase * 2.0) * h2Ratio * h2Bloom
                              + std::sin(phase * 3.0) * h3Ratio * h2Bloom;
            out[i] = static_cast<float>(tone * env * atk * ampVib + chiff + steadyBreath);
        }
    }
    else if (soundType == 10) // Harpe: dual sympathetic Karplus-Strong strings + spruce soundboard
    {
        const size_t delayLen = static_cast<size_t>(juce::jlimit(24, 2048, static_cast<int>(std::round(kSampleRate / f0))));
        const size_t sympLen = static_cast<size_t>(juce::jlimit(12, 1024, static_cast<int>(delayLen / 2)));
        std::vector<double> ring(delayLen, 0.0);
        std::vector<double> symp(sympLen, 0.0);
        double lpState = 0.0;
        const double bright = juce::jlimit(0.18, 0.86, 0.28 + clickGain * 0.45);
        for (size_t k = 0; k < delayLen; ++k)
        {
            lpState = lpState * (1.0 - bright) + noise() * bright;
            const double tri = std::sin((pi * static_cast<double>(k)) / static_cast<double>(delayLen));
            ring[k] = lpState * (0.45 + 0.55 * tri);
        }
        const size_t pluckOffset = std::max<size_t>(2, static_cast<size_t>(static_cast<double>(delayLen) * 0.34));
        const std::vector<double> copy = ring;
        for (size_t k = 0; k < delayLen; ++k)
            ring[k] = copy[k] - 0.18 * copy[(k + pluckOffset) % delayLen];

        const double fbMain = (params.tailShape == TailShape::Tight) ? 0.991
                            : (params.tailShape == TailShape::Boomy) ? 0.9982 : 0.9968;
        const double damp = 0.18 + (1.0 - harmLevel) * 0.16;
        size_t idx = 0, sIdx = 0;
        double prevOut = 0.0, bodyLp1 = 0.0, bodyLp2 = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double cur = ring[idx];
            const size_t nextIdx = (idx + 1) % delayLen;
            ring[idx] = (cur * (1.0 - damp) + ring[nextIdx] * damp) * fbMain;
            idx = nextIdx;

            const double sCur = symp[sIdx];
            const size_t sNext = (sIdx + 1) % sympLen;
            symp[sIdx] = (sCur * 0.72 + symp[sNext] * 0.28) * 0.9962 + cur * (0.045 + harmLevel * 0.04);
            sIdx = sNext;

            const double board = 0.16 * std::sin(twoPi * 165.0 * t) * std::exp(-t / 0.26)
                               + 0.11 * std::sin(twoPi * 308.0 * t) * std::exp(-t / 0.18)
                               + 0.07 * std::sin(twoPi * 585.0 * t) * std::exp(-t / 0.12)
                               + 0.18 * std::sin(twoPi * f0 * t) * std::exp(-t / (bodySec * 1.15));
            const double fingerAtk = (t < 0.010)
                ? clickGain * 0.18 * std::exp(-t / 0.0028) * (noise() * 0.5 + 0.5 * std::sin(twoPi * 820.0 * t))
                : 0.0;
            const double envGate = (params.tailShape == TailShape::Gated && t > bodySec * 0.78)
                ? std::exp(-(t - bodySec * 0.78) / 0.012) : 1.0;
            const double mixed = 0.76 * cur + 0.22 * sCur + board * (0.55 + harmLevel * 0.45) + fingerAtk;
            bodyLp1 += 0.32 * (mixed - bodyLp1);
            bodyLp2 += 0.12 * (bodyLp1 - bodyLp2);
            const double warmOut = 0.68 * mixed + 0.32 * (bodyLp1 - 0.35 * bodyLp2);
            out[i] = static_cast<float>((0.86 * warmOut + 0.14 * prevOut) * envGate);
            prevOut = out[i];
        }
    }
    else if (soundType == 13) // Guitare: natural pick impact + tension pitch bend + fractional Karplus-Strong + dreadnought body
    {
        const double baseDelay = kSampleRate / f0;
        const size_t bufSize = static_cast<size_t>(juce::jlimit(64, 2048, static_cast<int>(std::ceil(baseDelay)) + 16));
        std::vector<double> ring(bufSize, 0.0);
        const size_t initLen = static_cast<size_t>(std::floor(baseDelay));
        double lpState = 0.0;
        const double bright = juce::jlimit(0.28, 0.95, 0.46 + clickGain * 0.46);
        for (size_t k = 0; k < initLen; ++k)
        {
            lpState = lpState * (1.0 - bright) + noise() * bright;
            ring[k] = lpState;
        }
        const size_t notchOffset = std::max<size_t>(2, static_cast<size_t>(static_cast<double>(initLen) * 0.19));
        const std::vector<double> copy = ring;
        for (size_t k = 0; k < initLen; ++k)
            ring[k] = copy[k] - 0.42 * copy[(k + notchOffset) % initLen];

        const double feedback = (params.tailShape == TailShape::Tight) ? 0.983
                              : (params.tailShape == TailShape::Boomy) ? 0.9935 : 0.9885;
        const double damp = 0.44 + (1.0 - harmLevel) * 0.14;
        size_t writeIdx = 0;
        double lpLoop = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double pitchMult = 1.0 + (0.009 + 0.007 * clickGain) * std::exp(-t / 0.028);
            const double curDelay = juce::jlimit(12.0, static_cast<double>(bufSize - 2), baseDelay / pitchMult);
            double readPos = static_cast<double>(writeIdx) - curDelay;
            while (readPos < 0.0) readPos += static_cast<double>(bufSize);
            const size_t idx0 = static_cast<size_t>(std::floor(readPos));
            const size_t idx1 = (idx0 + 1) % bufSize;
            const double frac = readPos - static_cast<double>(idx0);
            const double delayed = ring[idx0] * (1.0 - frac) + ring[idx1] * frac;

            lpLoop = lpLoop * damp + delayed * (1.0 - damp);
            ring[writeIdx] = lpLoop * feedback;
            writeIdx = (writeIdx + 1) % bufSize;

            const double pickClick = (t < 0.009)
                ? (0.38 + clickGain * 0.62) * std::exp(-t / 0.0017)
                  * (0.6 * noise() + 0.4 * std::sin(twoPi * (2400.0 + clickGain * 1400.0) * t))
                : 0.0;
            const double fretThump = (t < 0.024)
                ? std::sin(twoPi * 165.0 * t) * std::exp(-t / 0.0065) * (0.24 + 0.22 * clickGain) : 0.0;
            const double bodyRes = 0.16 * std::sin(twoPi * 105.0 * t) * std::exp(-t / 0.075)
                                 + 0.10 * std::sin(twoPi * 212.0 * t) * std::exp(-t / 0.055)
                                 + 0.06 * std::sin(twoPi * 460.0 * t) * std::exp(-t / 0.038);
            const double envGate = (params.tailShape == TailShape::Gated && t > bodySec * 0.68)
                ? std::exp(-(t - bodySec * 0.68) / 0.009) : 1.0;
            const double strFade = std::exp(-t / juce::jmax(0.14, bodySec * 0.85));
            out[i] = static_cast<float>((delayed * strFade + pickClick + fretThump + bodyRes) * envGate);
        }
    }
    else if (soundType == 11) // Violon: warm bowed Helmholtz string + body formants + expressive vibrato
    {
        double phase = 0.0;
        const double vibHz = 5.4 + 0.55 * vA;
        double lpA = 0.0, bpB = 0.0, bpC = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double vibEnv = (t > vibratoDelaySec) ? juce::jmin(1.0, (t - vibratoDelaySec) / 0.19) : 0.0;
            const double vibW = std::sin(twoPi * vibHz * t);
            const double vib = 1.0 + vibEnv * (0.0055 + harmLevel * 0.0045) * vibW;
            const double ampVib = 1.0 + vibEnv * 0.045 * vibW;
            phase += (twoPi * f0 * vib) / kSampleRate;
            const double saw = 2.0 * std::fmod(phase / twoPi, 1.0) - 1.0;
            const double bowed = 0.52 * saw + 0.30 * std::sin(phase) + 0.18 * std::sin(phase * 2.0);
            const double rosin = (t < 0.095)
                ? (clickGain * 0.22 * std::exp(-t / 0.032) * noise())
                : (clickGain * 0.025 * noise());

            const double atk = (t < 0.09) ? (0.5 - 0.5 * std::cos((pi * t) / 0.09)) : 1.0;
            const double env = shapeEnv(t, bodySec * 1.38);
            lpA += 0.15 * (bowed + rosin - lpA);
            bpB += 0.048 * (lpA - bpB);
            bpC += 0.24 * (bowed - bpC);
            const double body = 0.58 * lpA + 0.48 * (lpA - bpB) + 0.18 * (bowed - bpC);
            out[i] = static_cast<float>(body * atk * env * ampVib);
        }
    }
    else if (soundType == 12) // Piano: felt hammer + octave-scaled steel inharmonicity + 2-stage decay + soundboard
    {
        const double B = 0.00042 + std::pow(f0 / 440.0, 2.0) * 0.00035;
        static constexpr std::array<double, 3> detunes = { -0.0011, 0.0, 0.0013 };
        static constexpr std::array<double, 3> pOffsets = { 0.0, 0.42, 0.91 };
        static constexpr int maxH = 10;
        std::array<double, maxH * 3> phases {};
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double fastDrop = std::exp(-t / juce::jmax(0.08, bodySec * 0.28));
            const double slowHold = std::exp(-t / juce::jmax(0.22, bodySec * 1.05));
            double sum = 0.0;
            for (int h = 1; h <= maxH; ++h)
            {
                const double hd = static_cast<double>(h);
                const double fh = f0 * hd * std::sqrt(1.0 + B * hd * hd);
                if (fh > kSampleRate * 0.42) break;
                const double hFade = std::exp(-t / juce::jmax(0.025, (bodySec * 0.85) / (0.45 + 0.52 * hd * hd * 0.22)));
                const double hAmp = (1.0 / std::pow(hd, 1.48)) * (h == 1 ? 1.0 : (0.65 + clickGain * 0.35));
                const double stageMix = (0.58 * fastDrop + 0.42 * slowHold) * hFade;
                for (size_t d = 0; d < 3; ++d)
                {
                    const size_t pIdx = static_cast<size_t>((h - 1) * 3) + d;
                    phases[pIdx] += (twoPi * fh * (1.0 + detunes[d])) / kSampleRate;
                    sum += std::sin(phases[pIdx] + pOffsets[d]) * hAmp * stageMix * 0.33;
                }
            }
            const double keyThump = (t < 0.026)
                ? std::sin(twoPi * 118.0 * t) * std::exp(-t / 0.0068) * (0.26 + 0.20 * clickGain) : 0.0;
            const double feltImpact = (t < 0.015)
                ? clickGain * 0.46 * std::exp(-t / 0.0029)
                  * (0.55 * noise() + 0.45 * std::sin(twoPi * juce::jmin(2200.0, params.transientToneHz) * t))
                : 0.0;
            const double board = 0.075 * std::sin(twoPi * 258.0 * t) * std::exp(-t / 0.16)
                               + 0.045 * std::sin(twoPi * 518.0 * t) * std::exp(-t / 0.12);
            const double atk = (t < 0.0014) ? (t / 0.0014) : 1.0;
            out[i] = static_cast<float>((sum * 0.52 + keyThump + feltImpact + board) * atk);
        }
    }
    else if (soundType == 15) // Riser (VFX): 6 distinct synthesis archetypes via prompt cue or variationSeed
    {
        const juce::String cues = params.notes.toLowerCase();
        int archetype = static_cast<int>((variationSeed + static_cast<uint64_t>(std::abs(std::round(vA * 100.0)))) % 6);
        if (cues.contains("riser:whoosh")) archetype = 0;
        else if (cues.contains("riser:shepard")) archetype = 1;
        else if (cues.contains("riser:braam")) archetype = 2;
        else if (cues.contains("riser:alien")) archetype = 3;
        else if (cues.contains("riser:stutter")) archetype = 4;
        else if (cues.contains("riser:shimmer")) archetype = 5;

        const double totalDur = juce::jmax(0.22, static_cast<double>(n) / kSampleRate);
        const double curveExp = 1.25 + clickGain * 1.45 + static_cast<double>(archetype % 2) * 0.25;
        const double startSweepHz = juce::jmax(58.0, f0 * (archetype == 2 ? 0.35 : (archetype == 3 ? 0.45 : 0.65)));
        const double endSweepHz = juce::jmin(7600.0, juce::jmax(820.0, params.startFreqHz * (archetype == 2 ? 4.2 : 8.5) + harmLevel * 1900.0));

        double p1 = 0.0, p2 = 0.0, p3 = 0.0, pMod = 0.0;
        double bpX1 = 0.0, bpX2 = 0.0, bpY1 = 0.0, bpY2 = 0.0;
        double bp2X1 = 0.0, bp2X2 = 0.0, bp2Y1 = 0.0, bp2Y2 = 0.0;
        double lp = 0.0;
        const std::array<double, 6> bellRatios = { 1.0, 1.414, 1.98, 2.57, 3.19, 4.13 };
        std::array<double, 6> bellPhases {};

        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double u = juce::jlimit(0.0, 1.0, t / totalDur);
            const double shaped = std::pow(u, curveExp);
            const double instHz = startSweepHz * std::pow(endSweepHz / startSweepHz, shaped);
            const double wn = noise();
            double sample = 0.0;

            if (archetype == 0) // Jet / Air Whoosh
            {
                const double fc1 = juce::jmin(kSampleRate * 0.38, 180.0 * std::pow(48.0, shaped));
                const double fc2 = juce::jmin(kSampleRate * 0.42, 420.0 * std::pow(24.0, shaped));
                const double q1 = 2.6 + params.punchBoostDb * 0.48;
                const double q2 = 4.2 + harmLevel * 3.0;
                const double w1 = (twoPi * fc1) / kSampleRate;
                const double a1 = std::sin(w1) / (2.0 * q1);
                const double n1 = 1.0 + a1;
                const double y1 = (a1 / n1) * wn - (a1 / n1) * bpX2 - ((-2.0 * std::cos(w1)) / n1) * bpY1 - ((1.0 - a1) / n1) * bpY2;
                bpX2 = bpX1; bpX1 = wn; bpY2 = bpY1; bpY1 = y1;

                const double w2 = (twoPi * fc2) / kSampleRate;
                const double a2 = std::sin(w2) / (2.0 * q2);
                const double n2 = 1.0 + a2;
                const double y2 = (a2 / n2) * wn - (a2 / n2) * bp2X2 - ((-2.0 * std::cos(w2)) / n2) * bp2Y1 - ((1.0 - a2) / n2) * bp2Y2;
                bp2X2 = bp2X1; bp2X1 = wn; bp2Y2 = bp2Y1; bp2Y1 = y2;

                p1 += (twoPi * fc2 * 0.52) / kSampleRate;
                sample = y1 * 0.72 + y2 * 0.42 + std::sin(p1) * 0.14 * shaped;
            }
            else if (archetype == 1) // Shepard / Detuned Saw Siren Glide
            {
                const double octPos = std::fmod(u * 2.4 + (vB * 0.5 + 0.5), 1.0);
                const double baseShep = f0 * 0.5;
                double shep = 0.0;
                for (int k = 0; k < 3; ++k)
                {
                    const double pos = std::fmod(octPos + static_cast<double>(k) / 3.0, 1.0);
                    const double hz = baseShep * std::pow(8.0, pos);
                    shep += std::sin(twoPi * hz * t + static_cast<double>(k) * 0.9) * std::sin(pi * pos) * 0.45;
                }
                p1 += (twoPi * instHz) / kSampleRate;
                p2 += (twoPi * instHz * 1.012) / kSampleRate;
                const double saw1 = 2.0 * std::fmod(p1 / twoPi, 1.0) - 1.0;
                const double saw2 = 2.0 * std::fmod(p2 / twoPi, 1.0) - 1.0;
                lp += (0.04 + 0.34 * shaped) * ((saw1 + saw2) * 0.35 - lp);
                sample = shep * 0.62 + lp * 0.52;
            }
            else if (archetype == 2) // Cinematic Sub / Braam Fifth Swell
            {
                const double lowHz = juce::jmax(42.0, f0 * (0.25 + 0.5 * shaped));
                p1 += (twoPi * lowHz) / kSampleRate;
                p2 += (twoPi * lowHz * 1.498) / kSampleRate;
                p3 += (twoPi * lowHz * 2.006) / kSampleRate;
                const double s1 = 2.0 * std::fmod(p1 / twoPi, 1.0) - 1.0;
                const double s2 = 2.0 * std::fmod(p2 / twoPi, 1.0) - 1.0;
                const double s3 = 2.0 * std::fmod(p3 / twoPi, 1.0) - 1.0;
                const double raw = std::tanh((s1 * 0.55 + s2 * 0.42 + s3 * 0.34) * (1.2 + driveNorm * 1.8));
                lp += (0.03 + 0.28 * shaped) * (raw - lp);
                sample = lp * 0.85 + std::sin(p1) * 0.32;
            }
            else if (archetype == 3) // Sci-Fi FM / Alien Warp
            {
                const double chirpHz = startSweepHz * std::pow(juce::jmax(2.0, endSweepHz / startSweepHz), std::pow(u, 1.15));
                const double ratio = 1.618 + (vB * 0.5 + 0.5) * 1.8;
                pMod += (twoPi * chirpHz * ratio) / kSampleRate;
                const double fmIndex = (0.4 + 4.8 * shaped) * (0.7 + clickGain * 0.6);
                p1 += (twoPi * chirpHz) / kSampleRate;
                sample = std::sin(p1 + std::sin(pMod) * fmIndex) * 0.72 + std::sin(p1 * 0.5) * 0.25 + wn * 0.08 * shaped;
            }
            else if (archetype == 4) // Rhythmic Stutter / Chopper Pulse
            {
                p1 += (twoPi * instHz * 0.5) / kSampleRate;
                p2 += (twoPi * instHz * 0.749) / kSampleRate;
                p3 += (twoPi * instHz * 1.004) / kSampleRate;
                const double chord =
                    (2.0 * std::fmod(p1 / twoPi, 1.0) - 1.0) * 0.34 +
                    (2.0 * std::fmod(p2 / twoPi, 1.0) - 1.0) * 0.30 +
                    (2.0 * std::fmod(p3 / twoPi, 1.0) - 1.0) * 0.30;
                lp += (0.05 + 0.32 * shaped) * (chord - lp);
                const double gateHz = 2.4 + 24.0 * std::pow(u, 1.55);
                const double gatePhase = std::fmod(gateHz * t, 1.0);
                const double gate = (gatePhase < 0.52) ? 1.0 : (0.08 + 0.28 * u);
                sample = (lp * 0.8 + wn * 0.16 * shaped) * gate;
            }
            else // Shimmer / Reverse Cymbal Wash
            {
                double metal = 0.0;
                const double baseM = juce::jmax(320.0, f0 * 1.45);
                for (size_t b = 0; b < bellRatios.size(); ++b)
                {
                    const double hz = baseM * bellRatios[b] * (0.94 + 0.22 * shaped);
                    bellPhases[b] += (twoPi * hz) / kSampleRate;
                    metal += std::sin(bellPhases[b] + std::sin(bellPhases[b] * 2.1) * 0.45 * shaped);
                }
                metal /= static_cast<double>(bellRatios.size());
                const double fc = juce::jmin(kSampleRate * 0.40, 1200.0 + 6800.0 * shaped);
                const double w0 = (twoPi * fc) / kSampleRate;
                const double alpha = std::sin(w0) / (2.0 * (1.2 + harmLevel * 1.5));
                const double a0 = 1.0 + alpha;
                const double air = (alpha / a0) * wn - (alpha / a0) * bpX2 - ((-2.0 * std::cos(w0)) / a0) * bpY1 - ((1.0 - alpha) / a0) * bpY2;
                bpX2 = bpX1; bpX1 = wn; bpY2 = bpY1; bpY1 = air;
                sample = metal * 0.52 + air * 0.62;
            }

            const double amp = std::pow(u, 1.15);
            const double cutStart = (params.tailShape == TailShape::Gated) ? 0.945 : 0.965;
            const double tailCut = (u > cutStart) ? juce::jmax(0.0, (1.0 - u) / (1.0 - cutStart)) : 1.0;
            out[i] = static_cast<float>(sample * amp * tailCut);
        }
    }
    else if (soundType == 16) // Trompette: brass lip-reed harmonic spectrum + dynamic flare filter + bell formant
    {
        double phase = 0.0, lp1 = 0.0, lp2 = 0.0, bellFmt = 0.0, breathLp = 0.0;
        const double vibHz = 5.1 + 0.65 * vA;
        const double startLipHz = f0 * (0.985 - 0.015 * juce::jmax(0.0, vB));
        const double glideSec = juce::jlimit(0.012, 0.045, params.pitchDecayMs / 1000.0);
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double glide = 1.0 + (startLipHz / f0 - 1.0) * std::exp(-t / glideSec);
            const double vibEnv = (t > vibratoDelaySec) ? juce::jmin(1.0, (t - vibratoDelaySec) / 0.24) : 0.0;
            const double vib = 1.0 + vibEnv * (0.0042 + harmLevel * 0.0045) * std::sin(twoPi * vibHz * t);
            phase += (twoPi * f0 * glide * vib) / kSampleRate;

            const double brightness = 0.35 + 0.55 * (1.0 - std::exp(-t / 0.065)) * std::exp(-t / juce::jmax(0.28, bodySec * 1.15));
            const double cutoffH = 2.5 + brightness * (5.5 + clickGain * 3.5);
            double brass = 0.0;
            for (int h = 1; h <= 12; ++h)
            {
                const double hd = static_cast<double>(h);
                brass += (std::sin(phase * hd + hd * 0.14) / std::pow(hd, 0.72)) * std::exp(-juce::jmax(0.0, hd - 1.0) / cutoffH);
            }
            const double flared = std::tanh(brass * (0.95 + driveNorm * 0.85)) * 0.72;
            breathLp = breathLp * 0.72 + noise() * 0.28;
            const double chiff = (t < 0.024) ? clickGain * 0.28 * std::exp(-t / 0.0075) * breathLp : 0.0;

            const double alpha = juce::jmin(0.42, 0.08 + brightness * 0.24 + clickGain * 0.08);
            lp1 += alpha * (flared + chiff - lp1);
            lp2 += alpha * (lp1 - lp2);
            bellFmt += 0.14 * (lp1 - bellFmt);
            const double voiced = 0.54 * lp2 + 0.46 * (lp1 - bellFmt * 0.65);

            const double atk = (t < 0.022) ? (0.5 - 0.5 * std::cos((pi * t) / 0.022)) : 1.0;
            const double env = (params.tailShape == TailShape::Gated) ? shapeEnv(t, bodySec) : shapeEnv(t, bodySec * 1.32);
            out[i] = static_cast<float>(voiced * atk * env);
        }
    }
    else if (soundType == 17) // Noise / Texture (VFX): melodic sustained chordal pad + high RMS plateau (2x-3x longer) + pink/vinyl air grain
    {
        const juce::String cues = params.notes.toLowerCase();
        int palette = static_cast<int>((variationSeed + static_cast<uint64_t>(std::abs(std::round(vB * 100.0)))) % 4);
        if (cues.contains("tex:maj")) palette = 0;
        else if (cues.contains("tex:min")) palette = 1;
        else if (cues.contains("tex:drone")) palette = 2;
        else if (cues.contains("tex:sus")) palette = 3;

        std::array<double, 5> chordRatios = { 0.5, 1.0, 1.122, 1.498, 2.245 };
        if (palette == 0)      chordRatios = { 0.5, 1.0, 1.26, 1.498, 1.888 };
        else if (palette == 1) chordRatios = { 0.5, 1.0, 1.189, 1.498, 1.782 };
        else if (palette == 2) chordRatios = { 0.5, 1.0, 1.498, 2.0, 2.996 };

        std::array<double, 5> vPhases {};
        std::array<double, 5> vPhasesDet {};
        const double totalDur = juce::jmax(0.24, static_cast<double>(n) / kSampleRate);
        const double baseHz = juce::jlimit(110.0, 440.0, f0 * 0.5);
        const double centerBase = juce::jlimit(320.0, 6800.0, params.transientToneHz * (0.55 + harmLevel * 0.5));
        const double modRate = 0.28 + (params.pitchDecayMs / 160.0) * 1.15;
        const double attackSec = juce::jmin(0.16, totalDur * 0.1);
        const double releaseStart = (params.tailShape == TailShape::Tight) ? 0.62
                                  : (params.tailShape == TailShape::Gated) ? 0.88 : 0.84;
        const double crackleProb = cues.contains("tex:crackle")
            ? (0.0012 + clickGain * 0.0028)
            : (0.00025 + clickGain * 0.0012);

        double pink0 = 0.0, pink1 = 0.0, pink2 = 0.0, lp = 0.0;
        double bpX1 = 0.0, bpX2 = 0.0, bpY1 = 0.0, bpY2 = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double u = juce::jlimit(0.0, 1.0, t / totalDur);
            const double wn = noise();

            double melodicPad = 0.0;
            for (size_t k = 0; k < chordRatios.size(); ++k)
            {
                const double kd = static_cast<double>(k);
                const double drift = 1.0 + 0.0028 * std::sin(twoPi * (0.18 + kd * 0.09) * t + kd * 1.3 + vA);
                const double hz = baseHz * chordRatios[k] * drift;
                const double det = 1.003 + 0.0025 * ((k % 2 == 0) ? 1.0 : -1.0) + harmLevel * 0.003;
                vPhases[k] += (twoPi * hz) / kSampleRate;
                vPhasesDet[k] += (twoPi * hz * det) / kSampleRate;
                const double vw = 0.55 * std::sin(vPhases[k]) + 0.28 * std::sin(vPhasesDet[k]) + 0.17 * std::sin(vPhases[k] * 2.0);
                const double breath = 0.72 + 0.28 * std::sin(twoPi * (0.22 + kd * 0.11) * t + kd * 2.1 + vB);
                const double weight = (k == 0) ? 0.85 : (k <= 2 ? 1.0 : 0.7);
                melodicPad += vw * breath * weight;
            }
            melodicPad /= static_cast<double>(chordRatios.size());

            pink0 = 0.997 * pink0 + wn * 0.029;
            pink1 = 0.985 * pink1 + wn * 0.032;
            pink2 = 0.950 * pink2 + wn * 0.048;
            const double pink = (pink0 + pink1 + pink2 + wn * 0.08) * 0.62;
            const double crackle = (std::abs(noise()) > 1.0 - crackleProb) ? noise() * (0.28 + clickGain * 0.35) : 0.0;

            const double mod = std::sin(twoPi * modRate * t + vA * pi) * 0.5 + 0.5;
            const double fc = juce::jlimit(220.0, kSampleRate * 0.36, centerBase * (0.58 + 0.82 * mod));
            const double q = 0.9 + harmLevel * 2.4;
            const double w0 = (twoPi * fc) / kSampleRate;
            const double alpha = std::sin(w0) / (2.0 * q);
            const double a0 = 1.0 + alpha;
            const double bp = (alpha / a0) * pink - (alpha / a0) * bpX2 - ((-2.0 * std::cos(w0)) / a0) * bpY1 - ((1.0 - alpha) / a0) * bpY2;
            bpX2 = bpX1; bpX1 = pink; bpY2 = bpY1; bpY1 = bp;
            lp += (0.06 + 0.18 * (1.0 - driveNorm * 0.35)) * (pink - lp);

            const double airBed = bp * 0.58 + lp * 0.30 + crackle * 0.45;
            const double mixed = melodicPad * 0.92 + airBed * (0.34 + clickGain * 0.24);
            const double atk = (t < attackSec) ? (0.5 - 0.5 * std::cos((pi * t) / attackSec)) : 1.0;
            const double rel = (u > releaseStart) ? std::cos(((u - releaseStart) / juce::jmax(0.01, 1.0 - releaseStart)) * (pi * 0.5)) : 1.0;
            const double swell = 0.90 + 0.10 * std::sin(twoPi * (0.35 + vA * 0.1) * t);
            out[i] = static_cast<float>(mixed * atk * juce::jmax(0.0, rel) * swell);
        }
    }
    else if (soundType == 22) // Keys Pluck: saw-tri hybrid + FM tine + snappy resonant LP
    {
        double p1 = 0.0, p2 = 0.0, pFm = 0.0, lp1 = 0.0, lp2 = 0.0;
        const double pluckTau = juce::jlimit(0.032, 0.26, bodySec * 0.42);
        const double det = 1.004 + harmLevel * 0.004;
        const double baseCut = juce::jlimit(240.0, 2600.0, params.lowpassCutoffHz * 0.28);
        const double envCut = juce::jlimit(baseCut, 11000.0, params.lowpassCutoffHz * (0.85 + clickGain * 0.5));
        const double qRes = juce::jmin(0.55, 0.14 + (params.punchBoostDb / 9.0) * 0.28);
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            p1 += f0 / kSampleRate; if (p1 >= 1.0) p1 -= 1.0;
            p2 += (f0 * det) / kSampleRate; if (p2 >= 1.0) p2 -= 1.0;
            pFm += (twoPi * f0 * 3.0) / kSampleRate;
            const double saw1 = 2.0 * p1 - 1.0;
            const double tri2 = 4.0 * std::abs(p2 - 0.5) - 1.0;
            const double tine = std::sin(twoPi * p1 + std::sin(pFm) * (1.2 + clickGain * 1.4)) * std::exp(-t / 0.024);
            const double osc = saw1 * 0.52 + tri2 * 0.36 + tine * (0.28 + clickGain * 0.35);
            const double fc = baseCut + (envCut - baseCut) * std::exp(-t / juce::jmax(0.018, pluckTau * 0.58));
            const double f = juce::jmin(0.62, (twoPi * fc) / kSampleRate);
            lp1 += f * (osc - lp1 + qRes * 3.0 * (lp1 - lp2));
            lp2 += f * (lp1 - lp2);
            const double atk = (t < 0.0018) ? (t / 0.0018) : 1.0;
            const double env = (params.tailShape == TailShape::Gated) ? shapeEnv(t, bodySec * 0.72) : shapeEnv(t, pluckTau * 1.45);
            out[i] = static_cast<float>((lp2 * 0.85 + tine * 0.18) * atk * env);
        }
    }
    else if (soundType == 3) // Synth Lead: 5 distinct archetypes (supersaw, fm, square/pwm, vocal formant, hard sync)
    {
        const auto notesLow = params.notes.toLowerCase();
        int arch = static_cast<int>(variationSeed % 5u);
        if (notesLow.contains("lead:supersaw"))    arch = 0;
        else if (notesLow.contains("lead:fm"))     arch = 1;
        else if (notesLow.contains("lead:square")) arch = 2;
        else if (notesLow.contains("lead:vocal"))  arch = 3;
        else if (notesLow.contains("lead:hard"))   arch = 4;

        const double vibHz = (arch == 3) ? (5.2 + 0.4 * vA) : (5.5 + 0.6 * vA);
        const double scoop = (arch == 4) ? 0.90 : ((arch == 1) ? 1.0 : (1.0 - 0.03 * juce::jmin(1.0, clickGain + 0.2)));
        const double glideSec = juce::jlimit(0.012, 0.095, params.pitchDecayMs / 1000.0);
        const double baseCut = juce::jlimit(360.0, 5800.0, params.lowpassCutoffHz * ((arch == 2) ? 0.42 : 0.52));
        const double peakCut = juce::jlimit(baseCut, 12000.0, params.lowpassCutoffHz * ((arch == 4) ? 1.35 : 1.15));
        const double reso = juce::jmin(0.68, ((arch == 4) ? 0.34 : 0.16) + (params.punchBoostDb / 9.0) * 0.36);

        std::array<double, 5> uPh {};
        static constexpr std::array<double, 5> uDet = { -0.019, -0.008, 0.0, 0.0085, 0.0195 };
        double p1 = 0.0, p2 = 0.0, pSub = 0.0, pSync = 0.0, pMod = 0.0;
        double lp1 = 0.0, lp2 = 0.0, f1y1 = 0.0, f1y2 = 0.0, f2y1 = 0.0, f2y2 = 0.0;

        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double glide = 1.0 + (scoop - 1.0) * std::exp(-t / glideSec);
            const double vibEnv = (t > vibratoDelaySec) ? juce::jmin(1.0, (t - vibratoDelaySec) / 0.18) : 0.0;
            const double vibDepth = (arch == 3) ? 0.0095 : ((arch == 2) ? 0.003 : 0.0055);
            const double vib = 1.0 + vibEnv * vibDepth * std::sin(twoPi * vibHz * t);
            const double hz = f0 * glide * vib;
            double osc = 0.0;

            if (arch == 0) // Supersaw 5-voice wide trance unison
            {
                const double spread = 0.65 + harmLevel * 0.95;
                double sum = 0.0;
                for (size_t k = 0; k < 5; ++k)
                {
                    uPh[k] += (hz * (1.0 + uDet[k] * spread)) / kSampleRate;
                    if (uPh[k] >= 1.0) uPh[k] -= 1.0;
                    sum += (2.0 * uPh[k] - 1.0) * ((k == 2) ? 0.9 : 0.72);
                }
                pSub += (hz * 0.5) / kSampleRate; if (pSub >= 1.0) pSub -= 1.0;
                osc = (sum * 0.25) + std::sin(twoPi * pSub) * (0.20 + harmLevel * 0.16);
            }
            else if (arch == 1) // Sharp FM metallic / cyber lead
            {
                const double ratio = ((variationSeed & 1u) == 0u) ? 2.0 : 3.0;
                p1 += hz / kSampleRate; if (p1 >= 1.0) p1 -= 1.0;
                pMod += (hz * ratio) / kSampleRate; if (pMod >= 1.0) pMod -= 1.0;
                pSub += (hz * (ratio * 1.5)) / kSampleRate; if (pSub >= 1.0) pSub -= 1.0;
                const double idxEnv = 1.4 + (3.6 + clickGain * 2.8) * std::exp(-t / juce::jmax(0.04, bodySec * 0.42));
                const double mod = std::sin(twoPi * pMod) * idxEnv + std::sin(twoPi * pSub) * 0.85 * std::exp(-t / 0.09);
                osc = std::sin(twoPi * p1 + mod) * 0.88 + std::sin(twoPi * p1 * 0.5) * 0.22;
            }
            else if (arch == 2) // Retro 8-bit / PWM hollow square
            {
                const double pw = 0.5 + 0.28 * std::sin(twoPi * (2.6 + std::abs(vB)) * t);
                p1 += hz / kSampleRate; if (p1 >= 1.0) p1 -= 1.0;
                p2 += (hz * 2.0) / kSampleRate; if (p2 >= 1.0) p2 -= 1.0;
                const double sq1 = (p1 < pw) ? 0.85 : -0.85;
                const double sq2 = (p2 < 0.25) ? 0.40 : -0.40;
                const double raw = sq1 * 0.72 + sq2 * (0.28 + harmLevel * 0.25);
                osc = std::round(raw * 6.0) / 6.0; // subtle retro chip quantization
            }
            else if (arch == 3) // Vocal formant singing mono lead
            {
                p1 += hz / kSampleRate; if (p1 >= 1.0) p1 -= 1.0;
                p2 += (hz * 1.004) / kSampleRate; if (p2 >= 1.0) p2 -= 1.0;
                const double src = (2.0 * p1 - 1.0) * 0.58 + (2.0 * p2 - 1.0) * 0.42;
                const double u = juce::jlimit(0.0, 1.0, t / juce::jmax(0.18, bodySec));
                const double vf1 = 520.0 + 360.0 * std::sin(pi * u);
                const double vf2 = 1150.0 + 1050.0 * (0.5 + 0.5 * std::cos(pi * u));
                const double w1 = twoPi * vf1 / kSampleRate;
                const double w2 = twoPi * vf2 / kSampleRate;
                const double a1 = 0.96, a2 = 0.94;
                const double y1 = (1.0 - a1) * src + 2.0 * a1 * std::cos(w1) * f1y1 - a1 * a1 * f1y2;
                const double y2 = (1.0 - a2) * src + 2.0 * a2 * std::cos(w2) * f2y1 - a2 * a2 * f2y2;
                f1y2 = f1y1; f1y1 = y1;
                f2y2 = f2y1; f2y1 = y2;
                osc = src * 0.22 + (y1 * 0.72 + y2 * 0.52) * 0.95;
            }
            else // Hard-sync / wavefolded aggressive screech
            {
                const double syncMult = 1.65 + (2.2 + clickGain * 1.6) * std::exp(-t / juce::jmax(0.035, bodySec * 0.46));
                p1 += hz / kSampleRate;
                if (p1 >= 1.0) { p1 -= 1.0; pSync = 0.0; }
                pSync += (hz * syncMult) / kSampleRate;
                if (pSync >= 1.0) pSync -= 1.0;
                const double folded = std::sin((2.0 * pSync - 1.0) * (2.6 + harmLevel * 2.2));
                pSub += (hz * 0.5) / kSampleRate; if (pSub >= 1.0) pSub -= 1.0;
                osc = folded * 0.72 + (2.0 * p1 - 1.0) * 0.28 + std::sin(twoPi * pSub) * 0.22;
            }

            const double fc = baseCut + (peakCut - baseCut) * (0.35 + 0.65 * std::exp(-t / juce::jmax(0.06, bodySec * 0.55)));
            const double f = juce::jmin(0.68, (twoPi * fc) / kSampleRate);
            lp1 += f * (osc - lp1 + reso * 2.6 * (lp1 - lp2));
            lp2 += f * (lp1 - lp2);
            const double atk = (t < ((arch == 3) ? 0.022 : 0.006)) ? (t / ((arch == 3) ? 0.022 : 0.006)) : 1.0;
            const double env = (params.tailShape == TailShape::Gated) ? shapeEnv(t, bodySec) : shapeEnv(t, bodySec * 1.38);
            const double sat = (arch == 4) ? (1.9 + driveNorm * 1.8) : (1.08 + driveNorm * 0.9);
            out[i] = static_cast<float>(std::tanh(lp2 * sat) * atk * env);
        }
    }
    else if (soundType == 18) // Synth Pad: 5 distinct archetypes (analog, glass fm, dark drone, choir formant, strings)
    {
        const auto notesLow = params.notes.toLowerCase();
        int arch = static_cast<int>(variationSeed % 5u);
        if (notesLow.contains("pad:analog"))       arch = 0;
        else if (notesLow.contains("pad:glass"))   arch = 1;
        else if (notesLow.contains("pad:dark"))    arch = 2;
        else if (notesLow.contains("pad:choir"))   arch = 3;
        else if (notesLow.contains("pad:strings")) arch = 4;

        const double totalDur = juce::jmax(0.32, durationSec);
        const double attackSec = juce::jlimit(0.04, 0.42, totalDur * ((arch == 1) ? 0.10 : (0.14 + (1.0 - clickGain) * 0.12)));
        const double relStart = (params.tailShape == TailShape::Tight) ? 0.64 : ((params.tailShape == TailShape::Gated) ? 0.88 : 0.78);
        std::array<double, 6> phases {}, modPhases {};
        double lp1 = 0.0, lp2 = 0.0, f1y1 = 0.0, f1y2 = 0.0, f2y1 = 0.0, f2y2 = 0.0;

        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double u = juce::jlimit(0.0, 1.0, t / totalDur);
            double sum = 0.0;

            if (arch == 0) // Analog warm detuned saw/tri fifth
            {
                static constexpr std::array<double, 5> ratios  = { 0.5, 1.0, 1.006, 1.498, 2.004 };
                static constexpr std::array<double, 5> detunes = { -0.011, -0.004, 0.005, 0.009, -0.007 };
                for (size_t k = 0; k < 5; ++k)
                {
                    const double kd = static_cast<double>(k);
                    const double drift = 1.0 + detunes[k] * (0.7 + harmLevel * 0.9) + 0.0022 * std::sin(twoPi * (0.31 + kd * 0.13) * t + kd * 1.7 + vA);
                    phases[k] += (f0 * 0.5 * ratios[k] * drift) / kSampleRate;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    const double saw = 2.0 * phases[k] - 1.0;
                    const double tri = 4.0 * std::abs(phases[k] - 0.5) - 1.0;
                    sum += (saw * 0.55 + tri * 0.45) * ((k == 0) ? 0.65 : ((k == 3) ? 0.55 : 0.82));
                }
                sum /= 5.0;
            }
            else if (arch == 1) // Glass crystalline FM shimmer pad
            {
                static constexpr std::array<double, 4> cRat = { 1.0, 1.498, 2.0, 3.003 };
                static constexpr std::array<double, 4> mRat = { 2.0, 3.5, 4.0, 5.0 };
                for (size_t k = 0; k < 4; ++k)
                {
                    const double kd = static_cast<double>(k);
                    phases[k] += (f0 * 0.5 * cRat[k] * (1.0 + 0.003 * std::sin(twoPi * (0.4 + kd * 0.17) * t))) / kSampleRate;
                    modPhases[k] += (f0 * 0.5 * mRat[k]) / kSampleRate;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    if (modPhases[k] >= 1.0) modPhases[k] -= 1.0;
                    const double idx = (0.6 + harmLevel * 1.2) * (0.45 + 0.55 * std::sin(pi * u + kd * 0.7));
                    sum += std::sin(twoPi * phases[k] + std::sin(twoPi * modPhases[k]) * idx) * (k == 3 ? 0.35 : 0.72);
                }
                sum /= 3.6;
            }
            else if (arch == 2) // Dark minor-7th brooding sub drone pad
            {
                static constexpr std::array<double, 4> m7 = { 0.5, 1.0, 1.1892, 1.7818 };
                for (size_t k = 0; k < 4; ++k)
                {
                    const double kd = static_cast<double>(k);
                    phases[k] += (f0 * 0.5 * m7[k] * (1.0 + 0.004 * (kd - 1.5))) / kSampleRate;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    const double s = std::sin(twoPi * phases[k]);
                    const double saw = 2.0 * phases[k] - 1.0;
                    sum += (s * 0.65 + saw * 0.35) * (k == 0 ? 1.05 : 0.62);
                }
                sum /= 3.4;
            }
            else if (arch == 3) // Choir vowel formant Aah/Ooh pad
            {
                static constexpr std::array<double, 4> ch = { 1.0, 1.005, 1.498, 2.002 };
                double raw = 0.0;
                for (size_t k = 0; k < 4; ++k)
                {
                    const double kd = static_cast<double>(k);
                    const double vib = 1.0 + 0.0045 * std::sin(twoPi * (4.6 + kd * 0.35) * t + kd);
                    phases[k] += (f0 * 0.5 * ch[k] * vib) / kSampleRate;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    raw += (2.0 * phases[k] - 1.0) * 0.28;
                }
                const double vf1 = 440.0 + 360.0 * (0.5 + 0.5 * std::sin(twoPi * 0.55 * t));
                const double vf2 = 860.0 + 480.0 * (0.5 + 0.5 * std::cos(twoPi * 0.42 * t));
                const double a1 = 0.962, a2 = 0.948;
                const double y1 = (1.0 - a1) * raw + 2.0 * a1 * std::cos(twoPi * vf1 / kSampleRate) * f1y1 - a1 * a1 * f1y2;
                const double y2 = (1.0 - a2) * raw + 2.0 * a2 * std::cos(twoPi * vf2 / kSampleRate) * f2y1 - a2 * a2 * f2y2;
                f1y2 = f1y1; f1y1 = y1;
                f2y2 = f2y1; f2y1 = y2;
                sum = y1 * 0.72 + y2 * 0.48 + raw * 0.14;
            }
            else // Lush bright 6-voice ensemble strings
            {
                static constexpr std::array<double, 6> sDet = { -0.014, -0.007, -0.002, 0.0025, 0.008, 0.015 };
                for (size_t k = 0; k < 6; ++k)
                {
                    const double kd = static_cast<double>(k);
                    const double ens = 1.0 + sDet[k] + 0.0038 * std::sin(twoPi * (1.2 + kd * 0.37) * t + kd * 1.1);
                    const double oct = (k == 5) ? 2.0 : 1.0;
                    phases[k] += (f0 * 0.5 * oct * ens) / kSampleRate;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    sum += (2.0 * phases[k] - 1.0) * ((k == 5) ? 0.55 : 0.78);
                }
                sum /= 5.2;
            }

            const double lfo = 0.5 + 0.5 * std::sin(twoPi * (0.45 + (params.pitchDecayMs / 160.0) * 1.2) * t + vB * pi);
            const double cutScale = (arch == 2) ? 0.22 : ((arch == 1 || arch == 4) ? 0.72 : 0.42);
            const double fc = juce::jlimit(220.0, 9200.0, params.lowpassCutoffHz * (cutScale + 0.42 * lfo));
            const double f = juce::jmin(0.60, (twoPi * fc) / kSampleRate);
            lp1 += f * (sum - lp1);
            lp2 += f * (lp1 - lp2);
            const double atk = (t < attackSec) ? (0.5 - 0.5 * std::cos((pi * t) / attackSec)) : 1.0;
            const double rel = (u > relStart) ? std::cos(((u - relStart) / juce::jmax(0.01, 1.0 - relStart)) * (pi * 0.5)) : 1.0;
            out[i] = static_cast<float>(std::tanh(lp2 * ((arch == 2) ? 1.75 : 1.48)) * atk * juce::jmax(0.0, rel));
        }
    }
    else if (soundType == 19) // Synth Stab: 5 distinct archetypes (minor, major, M1 organ/FM, rave hoover, sus2 ethereal)
    {
        const auto notesLow = params.notes.toLowerCase();
        int arch = static_cast<int>(variationSeed % 5u);
        if (notesLow.contains("stab:minor"))      arch = 0;
        else if (notesLow.contains("stab:major")) arch = 1;
        else if (notesLow.contains("stab:organ")) arch = 2;
        else if (notesLow.contains("stab:rave"))  arch = 3;
        else if (notesLow.contains("stab:sus"))   arch = 4;

        std::array<double, 4> chord = { 1.0, 1.1892, 1.4983, 1.7818 }; // minor7
        if (arch == 1)      chord = { 1.0, 1.2599, 1.4983, 1.8877 }; // major7
        else if (arch == 2) chord = { 1.0, 1.1892, 1.4983, 2.0000 }; // M1 minor organ
        else if (arch == 3) chord = { 1.0, 1.4983, 2.0000, 2.3784 }; // rave fifth power
        else if (arch == 4) chord = { 1.0, 1.1225, 1.4983, 2.2449 }; // sus2/9 ethereal

        std::array<double, 4> phA {}, phB {};
        double lp1 = 0.0, lp2 = 0.0;
        const double stabTau = juce::jlimit(0.045, 0.34, bodySec * ((arch == 2) ? 0.36 : ((arch == 4) ? 0.68 : 0.48)));
        const double baseCut = juce::jlimit(240.0, 3200.0, params.lowpassCutoffHz * ((arch == 3) ? 0.36 : 0.28));
        const double peakCut = juce::jlimit(baseCut, 12000.0, params.lowpassCutoffHz * ((arch == 1 || arch == 3) ? 1.22 : 1.08));
        const double reso = juce::jmin(0.66, ((arch == 3) ? 0.32 : 0.20) + (params.punchBoostDb / 9.0) * 0.34);

        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double raveBend = (arch == 3) ? (1.0 - 0.14 * std::exp(-t / 0.048)) : 1.0;
            double sum = 0.0;
            for (size_t k = 0; k < 4; ++k)
            {
                const double hz = f0 * 0.5 * chord[k] * raveBend;
                phA[k] += hz / kSampleRate; if (phA[k] >= 1.0) phA[k] -= 1.0;
                const double det = (arch == 3) ? 1.018 : ((arch == 4) ? 1.009 : (1.005 + harmLevel * 0.005));
                phB[k] += (hz * det) / kSampleRate; if (phB[k] >= 1.0) phB[k] -= 1.0;

                if (arch == 2) // M1 / House percussive organ FM tone
                {
                    const double fmClick = std::sin(twoPi * phA[k] * 4.0) * (1.5 * std::exp(-t / 0.025));
                    sum += (std::sin(twoPi * phA[k] + fmClick) * 0.55 + std::sin(twoPi * phA[k] * 2.0) * 0.32 + std::sin(twoPi * phB[k] * 3.0) * 0.20);
                }
                else if (arch == 4) // Ethereal triangle/sine-saw blend
                {
                    const double tri = 4.0 * std::abs(phA[k] - 0.5) - 1.0;
                    sum += tri * 0.62 + (2.0 * phB[k] - 1.0) * 0.38;
                }
                else // Saw chord stab (minor, major, or gritty rave)
                {
                    sum += (2.0 * phA[k] - 1.0) * 0.5 + (2.0 * phB[k] - 1.0) * 0.5;
                }
            }
            sum *= 0.25;
            const double fc = baseCut + (peakCut - baseCut) * std::exp(-t / juce::jmax(0.022, stabTau * 0.55));
            const double f = juce::jmin(0.66, (twoPi * fc) / kSampleRate);
            lp1 += f * (sum - lp1 + reso * 2.9 * (lp1 - lp2));
            lp2 += f * (lp1 - lp2);
            const double atk = (t < ((arch == 4) ? 0.012 : 0.0025)) ? (t / ((arch == 4) ? 0.012 : 0.0025)) : 1.0;
            const double env = (params.tailShape == TailShape::Gated) ? shapeEnv(t, bodySec * 0.65) : shapeEnv(t, stabTau * 1.25);
            const double sat = (arch == 3) ? (2.1 + driveNorm * 1.9) : (1.15 + driveNorm * 1.1);
            out[i] = static_cast<float>(std::tanh(lp2 * sat) * atk * env);
        }
    }
    else if (soundType == 20) // Synth Acid 303: 5 distinct archetypes (saw, square, scream, drive/fuzz, liquid)
    {
        const auto notesLow = params.notes.toLowerCase();
        int arch = static_cast<int>(variationSeed % 5u);
        if (notesLow.contains("acid:saw"))         arch = 0;
        else if (notesLow.contains("acid:square")) arch = 1;
        else if (notesLow.contains("acid:scream")) arch = 2;
        else if (notesLow.contains("acid:drive"))  arch = 3;
        else if (notesLow.contains("acid:liquid")) arch = 4;

        double phase = 0.0, lp1 = 0.0, lp2 = 0.0, lp3 = 0.0;
        const double accentTau = juce::jlimit(0.028, 0.30, bodySec * ((arch == 2) ? 0.52 : ((arch == 4) ? 0.44 : 0.34)));
        const double baseCut = juce::jlimit(85.0, 2200.0, params.lowpassCutoffHz * ((arch == 1) ? 0.12 : ((arch == 4) ? 0.24 : 0.16)));
        const double peakCut = juce::jlimit(baseCut, 10800.0, baseCut + (0.45 + clickGain * 0.78) * ((arch == 2) ? 8400.0 : 6200.0));
        const double reso = juce::jmin(0.96, ((arch == 2) ? 0.86 : ((arch == 4) ? 0.74 : 0.58)) + (params.punchBoostDb / 9.0) * 0.26);

        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double slideAmt = (arch == 4) ? 0.30 : ((arch == 2) ? 0.22 : 0.14);
            const double slide = (arch == 4)
                ? (1.0 + slideAmt * std::exp(-t / 0.065) * std::cos(twoPi * 6.0 * t))
                : (1.0 + slideAmt * std::exp(-t / juce::jmax(0.012, params.pitchDecayMs / 1000.0)));
            phase += (f0 * slide) / kSampleRate; if (phase >= 1.0) phase -= 1.0;

            const double saw = 2.0 * phase - 1.0;
            const double sq = (phase < 0.5) ? 0.88 : -0.88;
            double osc = saw;
            if (arch == 1)      osc = sq * 0.84 + saw * 0.16;
            else if (arch == 2) osc = saw * 0.75 + sq * 0.25;
            else if (arch == 3) osc = std::tanh(saw * 2.6) * 0.78 + sq * 0.28;
            else if (arch == 4) osc = std::sin(twoPi * phase) * 0.32 + saw * 0.68;

            const double fEnv = std::exp(-t / accentTau);
            const double fc = baseCut + (peakCut - baseCut) * fEnv * fEnv;
            const double f = juce::jmin(0.70, (twoPi * fc) / kSampleRate);
            lp1 += f * (osc - lp1 - reso * 3.9 * std::tanh(lp3 * ((arch == 2) ? 1.45 : 1.15)));
            lp2 += f * (lp1 - lp2);
            lp3 += f * (lp2 - lp3);

            double sig = (arch == 4) ? (lp2 - lp3 * 0.55) : lp3; // liquid mid-band formant bubble
            if (arch == 3) // heavy asymmetric industrial fuzz
                sig = (sig >= 0.0) ? std::tanh(sig * (3.6 + driveNorm * 3.0)) : std::tanh(sig * (2.2 + driveNorm * 2.4));
            else
                sig = std::tanh(sig * (1.55 + driveNorm * 2.1));

            const double atk = (t < 0.0025) ? (t / 0.0025) : 1.0;
            const double env = (params.tailShape == TailShape::Gated) ? shapeEnv(t, bodySec * 0.82) : shapeEnv(t, bodySec * 0.96);
            out[i] = static_cast<float>(sig * atk * env);
        }
    }
    else if (soundType == 21) // Synth Brass: 5 distinct archetypes (80s OB, FM DX7, cinema braam, warm horn, funk staccato)
    {
        const auto notesLow = params.notes.toLowerCase();
        int arch = static_cast<int>(variationSeed % 5u);
        if (notesLow.contains("brass:80s"))         arch = 0;
        else if (notesLow.contains("brass:fm"))     arch = 1;
        else if (notesLow.contains("brass:cinema")) arch = 2;
        else if (notesLow.contains("brass:warm"))   arch = 3;
        else if (notesLow.contains("brass:funk"))   arch = 4;

        static constexpr std::array<double, 4> detunes = { -0.009, -0.003, 0.003, 0.0095 };
        std::array<double, 4> phases {};
        double pMod = 0.0, lp1 = 0.0, lp2 = 0.0;
        const double scoopSec = juce::jlimit(0.016, 0.08, params.pitchDecayMs / 1000.0);
        const double bloomSec = (arch == 4) ? 0.018 : ((arch == 2) ? 0.14 : juce::jlimit(0.032, 0.16, 0.045 + (1.0 - clickGain) * 0.095));
        const double baseCut = juce::jlimit(180.0, 2200.0, params.lowpassCutoffHz * ((arch == 3) ? 0.16 : 0.22));
        const double peakCut = juce::jlimit(baseCut, 11000.0, params.lowpassCutoffHz * ((arch == 3) ? 0.56 : ((arch == 4) ? 1.15 : 0.92)));

        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double scoopAmt = (arch == 4) ? 0.038 : ((arch == 2) ? 0.015 : 0.022);
            const double scoop = 1.0 - scoopAmt * std::exp(-t / scoopSec);
            double sum = 0.0;

            if (arch == 1) // DX7 FM metallic glassy brass
            {
                phases[0] += (f0 * scoop) / kSampleRate; if (phases[0] >= 1.0) phases[0] -= 1.0;
                pMod += (f0 * scoop) / kSampleRate; if (pMod >= 1.0) pMod -= 1.0;
                const double fmIdx = (1.1 + 3.2 * (1.0 - std::exp(-t / 0.028)) * std::exp(-t / juce::jmax(0.14, bodySec * 0.72)));
                sum = std::sin(twoPi * phases[0] + std::sin(twoPi * pMod) * fmIdx) * 0.85
                    + std::sin(twoPi * phases[0] * 1.005 + std::sin(twoPi * pMod * 2.0) * (fmIdx * 0.42)) * 0.42;
            }
            else if (arch == 2) // Dark epic cinema braam / fifth power horn
            {
                static constexpr std::array<double, 4> cRat = { 0.5, 0.503, 0.749, 1.002 };
                for (size_t k = 0; k < 4; ++k)
                {
                    phases[k] += (f0 * scoop * cRat[k]) / kSampleRate;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    sum += (2.0 * phases[k] - 1.0) * (k == 0 ? 0.95 : 0.70);
                }
                sum *= 0.30;
            }
            else if (arch == 3) // Warm rounded triangle/muted horn
            {
                for (size_t k = 0; k < 4; ++k)
                {
                    phases[k] += (f0 * scoop * (1.0 + detunes[k] * 0.55)) / kSampleRate;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    const double tri = 4.0 * std::abs(phases[k] - 0.5) - 1.0;
                    sum += tri * 0.72 + (2.0 * phases[k] - 1.0) * 0.28;
                }
                sum *= 0.28;
            }
            else // 80s OB/Juno wide saw bloom or punchy funk hit
            {
                for (size_t k = 0; k < 4; ++k)
                {
                    const double spread = (arch == 4) ? 0.45 : (0.7 + harmLevel * 0.8);
                    phases[k] += (f0 * scoop * (1.0 + detunes[k] * spread)) / kSampleRate;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    sum += 2.0 * phases[k] - 1.0;
                }
                sum *= 0.25;
            }

            const double bloomTau = (arch == 4) ? juce::jmax(0.08, bodySec * 0.42) : juce::jmax(0.28, bodySec * 1.15);
            const double bloom = (1.0 - std::exp(-t / bloomSec)) * std::exp(-t / bloomTau);
            const double fc = baseCut + (peakCut - baseCut) * bloom;
            const double f = juce::jmin(0.66, (twoPi * fc) / kSampleRate);
            lp1 += f * (sum - lp1 + ((arch == 4) ? 0.95 : 0.72) * (lp1 - lp2));
            lp2 += f * (lp1 - lp2);
            const double atkSec = (arch == 4) ? 0.005 : ((arch == 2) ? 0.042 : 0.018);
            const double atk = (t < atkSec) ? (0.5 - 0.5 * std::cos((pi * t) / atkSec)) : 1.0;
            const double envTau = (arch == 4) ? (bodySec * 0.58) : ((params.tailShape == TailShape::Gated) ? bodySec : (bodySec * 1.35));
            const double env = shapeEnv(t, envTau);
            const double sat = (arch == 2) ? (1.85 + driveNorm * 1.6) : (1.2 + driveNorm * 0.95);
            out[i] = static_cast<float>(std::tanh(lp2 * sat) * atk * env);
        }
    }
    else // Accordion (14): zero background hiss! Warm asymmetrical free-reeds + grille formant + valve puff
    {
        const double detuneAmt = 0.0052 + harmLevel * 0.0068;
        const std::array<double, 3> ratios = { 1.0 - detuneAmt, 1.0, 1.0 + detuneAmt * 1.08 };
        std::array<double, 3> phases = { 0.0, 0.0, 0.0 };
        double bassPhase = 0.0, fmt1 = 0.0, fmt2 = 0.0, valveLp = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kSampleRate;
            const double bellowSwell = 1.0 + 0.08 * std::sin(twoPi * 2.2 * t);
            double reeds = 0.0;
            for (size_t r = 0; r < 3; ++r)
            {
                phases[r] += (twoPi * f0 * ratios[r]) / kSampleRate;
                const double p = phases[r];
                const double saw = 2.0 * std::fmod(p / twoPi, 1.0) - 1.0;
                const double shaped = std::tanh(saw * 1.35 + 0.35 * std::sin(p));
                reeds += (0.58 * shaped + 0.42 * std::sin(p)) / 3.0;
            }
            bassPhase += (twoPi * f0 * 0.5) / kSampleRate;
            const double bassReed = (0.18 + 0.14 * harmLevel) * std::sin(bassPhase);
            const double rawReed = (reeds * 0.88 + bassReed) * bellowSwell;
            fmt1 += 0.20 * (rawReed - fmt1);
            fmt2 += 0.06 * (fmt1 - fmt2);
            const double voiced = 0.52 * fmt1 + 0.56 * (fmt1 - fmt2);

            double valve = 0.0;
            if (t < 0.020)
            {
                valveLp = valveLp * 0.86 + noise() * 0.14;
                valve = clickGain * 0.14 * std::exp(-t / 0.0055) * valveLp;
            }
            const double atk = (t < 0.026) ? (0.5 - 0.5 * std::cos((pi * t) / 0.026)) : 1.0;
            const double env = (params.tailShape == TailShape::Gated) ? shapeEnv(t, bodySec) : shapeEnv(t, bodySec * 1.25);
            out[i] = static_cast<float>(voiced * atk * env + valve);
        }
    }

    // Shared post-coloration: body EQ, subtle saturation, DC HPF, master LPF
    juce::IIRFilter bodyEq, dcHpf, masterLpf;
    const double bodyHz = juce::jlimit(120.0, 2400.0, f0 * ((soundType == 11 || soundType == 14 || soundType == 16) ? 1.8 : 1.3));
    bodyEq.setCoefficients(juce::IIRCoefficients::makePeakFilter(
        kSampleRate, bodyHz, 1.0,
        juce::Decibels::decibelsToGain(static_cast<float>(params.punchBoostDb * 0.55))));
    dcHpf.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, 35.0, 0.707));
    masterLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(
        kSampleRate, juce::jlimit(450.0, 14000.0, params.lowpassCutoffHz), 0.707));

    const double drive = 1.0 + driveNorm * 3.2;
    const double normDrive = std::max(0.1, std::tanh(drive));
    float peak = 0.0f;

    for (size_t i = 0; i < n; ++i)
    {
        float fs = bodyEq.processSingleSampleRaw(out[i]);
        if (driveNorm > 0.02)
            fs = static_cast<float>(std::tanh(static_cast<double>(fs) * drive) / normDrive);
        fs = dcHpf.processSingleSampleRaw(fs);
        fs = masterLpf.processSingleSampleRaw(fs);
        out[i] = fs;
        peak = std::max(peak, std::abs(fs));
    }

    const float gain = peak > 1e-5f ? 0.955f / peak : 1.0f;
    const size_t fadeN = std::min(n, static_cast<size_t>(0.012 * kSampleRate));
    for (size_t i = 0; i < n; ++i)
    {
        const size_t remain = n - 1 - i;
        out[i] *= gain * (remain < fadeN ? static_cast<float>(remain) / static_cast<float>(fadeN) : 1.0f);
    }
}

void OnnxAudioEngine::applyNonKickOnnxPostDsp(std::vector<float>& monoSamples,
                                              const KickDspParams& params,
                                              int soundType) const
{
    if (monoSamples.empty())
        return;

    const size_t n = monoSamples.size();
    const bool isCymbal = (soundType == 2 || soundType == 6 || soundType == 25 || soundType == 26 || soundType == 27);
    const double clampedCutoff = juce::jlimit(isCymbal ? 2600.0 : 280.0, isCymbal ? 16000.0 : 12000.0, params.lowpassCutoffHz);

    juce::IIRFilter dcHpf, masterLpf;
    dcHpf.setCoefficients(juce::IIRCoefficients::makeHighPass(kSampleRate, isCymbal ? 180.0 : 28.0, 0.707));
    masterLpf.setCoefficients(juce::IIRCoefficients::makeLowPass(kSampleRate, clampedCutoff, 0.707));

    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 4.2;
    const double normDrive = std::max(0.1, std::tanh(drive));

    float maxAbs = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        float s = monoSamples[i];
        if (params.driveAmount > 0.04)
            s = static_cast<float>(std::tanh(static_cast<double>(s) * drive) / normDrive);
        s = dcHpf.processSingleSampleRaw(s);
        s = masterLpf.processSingleSampleRaw(s);
        monoSamples[i] = s;
        maxAbs = std::max(maxAbs, std::abs(s));
    }

    const float normGain = maxAbs > 1e-4f ? (0.94f / maxAbs) : 1.0f;
    const size_t fadeN = std::min(n, static_cast<size_t>(0.008 * kSampleRate));
    for (size_t i = 0; i < n; ++i)
    {
        const size_t remain = n - 1 - i;
        monoSamples[i] *= normGain * (remain < fadeN ? static_cast<float>(remain) / static_cast<float>(fadeN) : 1.0f);
    }
}

void OnnxAudioEngine::applyHybridSubLockAndPostDsp(std::vector<float>& monoSamples,
                                                   const KickDspParams& params,
                                                   bool blendSubOnly,
                                                   uint64_t variationSeed) const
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
        uint32_t seed = static_cast<uint32_t>(params.transientToneHz * 17.0 + params.startFreqHz * 11.0 + 137.0)
                      ^ static_cast<uint32_t>(variationSeed * 2654435761u);
        auto nextRand = [&seed]() -> double {
            seed = seed * 1664525u + 1013904223u;
            return (static_cast<double>(seed) / 4294967295.0) * 2.0 - 1.0;
        };
        const double varA = (variationSeed > 0) ? nextRand() : 0.0;
        const double varB = (variationSeed > 0) ? nextRand() : 0.0;

        const bool applySubLock = (params.lockedKeyIndex > 0) || (std::abs(params.endFreqHz - 50.0) > 0.25);
        const double startHz = juce::jlimit(90.0, 500.0, params.startFreqHz * (1.0 + 0.025 * varA));
        const double endHz = juce::jlimit(28.0, 85.0, params.endFreqHz);
        const double pitchTau = juce::jmax(0.004, ((params.pitchDecayMs * (1.0 + 0.04 * varB)) / 1000.0) / 3.2);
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
            kSampleRate, juce::jlimit(650.0, maxClickHz, params.transientToneHz * (1.0 + 0.04 * varB)), 1.1));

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
                (std::sin(phase) + std::sin(phase * 2.0 + 0.12 + 0.2 * varA) * (subHarmonic * 0.28)) * envSub * attackEnv);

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
                const double clickEnv = std::exp(-t / (0.0028 * (1.0 + 0.1 * varA)));
                const double impulse = (t < 0.0018) ? std::sin((t / 0.0018) * juce::MathConstants<double>::pi) * 0.85 : 0.0;
                const double rawNoise = (impulse + nextRand() * 0.65) * clickEnv;
                const float clickSample = clickFilter.processSingleSampleRaw(static_cast<float>(rawNoise))
                                        * static_cast<float>(clickGain * 0.62);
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
    bool rejectedCollapsedOnnx = false;

    if (tryOnnxInference && supportsSoundType(soundType))
    {
        usedOnnx = runOnnxInference(prompt, genre, dspParams, variationSeed, soundType, mono, rawFull);

        // Runtime anti-collapse safeguard: if a multi-instrument ONNX model collapsed into
        // silence or a sub/kick thump on a mid/high/melodic instrument, fall back cleanly to DSP.
        if (usedOnnx && soundType != 0 && soundType != 5 && soundType != 7 && !mono.empty())
        {
            const double lpAlpha = 1.0 - std::exp((-2.0 * juce::MathConstants<double>::pi * 170.0) / kSampleRate);
            double lp = 0.0;
            double totalE = 0.0;
            double lowE = 0.0;
            float peak = 0.0f;
            for (float s : mono)
            {
                const double ds = static_cast<double>(s);
                lp += lpAlpha * (ds - lp);
                totalE += ds * ds;
                lowE += lp * lp;
                peak = std::max(peak, std::abs(s));
            }
            const double lowRatio = (totalE > 1e-10) ? (lowE / totalE) : 1.0;
            const double maxAllowedLow = (soundType == 2 || soundType == 6) ? 0.30 : 0.62;
            if (peak < 0.018f || lowRatio > maxAllowedLow)
            {
                usedOnnx = false;
                rejectedCollapsedOnnx = true;
                mono.clear();
                rawFull.clear();
            }
        }
    }

    if (!usedOnnx && ExtendedSynth::isExtendedSound(soundType))
    {
        std::vector<float> extL, extR;
        if (ExtendedSynth::renderStereo(soundType, dspParams, prompt, variationSeed, kSampleRate, extL, extR)
            && !extL.empty() && extL.size() == extR.size())
        {
            auto outBuf = std::make_shared<juce::AudioBuffer<float>>(2, static_cast<int>(extL.size()));
            float* left = outBuf->getWritePointer(0);
            float* right = outBuf->getWritePointer(1);
            double sumSq = 0.0;
            float peak = 0.0f;
            for (size_t i = 0; i < extL.size(); ++i)
            {
                const float vL = extL[i];
                const float vR = extR[i];
                left[i] = vL;
                right[i] = vR;
                peak = std::max(peak, std::max(std::abs(vL), std::abs(vR)));
                sumSq += 0.5 * (static_cast<double>(vL) * static_cast<double>(vL)
                              + static_cast<double>(vR) * static_cast<double>(vR));
            }
            const float rms = static_cast<float>(std::sqrt(sumSq / std::max<size_t>(1, extL.size())));
            KickRenderResult res;
            res.buffer = outBuf;
            res.peakDb = peak > 1e-5f ? juce::Decibels::gainToDecibels(peak) : -60.0f;
            res.rmsDb = rms > 1e-5f ? juce::Decibels::gainToDecibels(rms) : -60.0f;
            res.usedOnnxModel = false;
            res.statusMessage = ExtendedSynth::getStatusLabel(soundType);
            if (rejectedCollapsedOnnx)
                res.statusMessage += " (repli auto : ONNX hors profil)";
            return res;
        }
    }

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
        synthesizePhysicalKick(dspParams, mono, variationSeed);
    }

    if (soundType == 0)
        applyHybridSubLockAndPostDsp(mono, dspParams, usedOnnx, variationSeed);
    else if (usedOnnx)
        applyNonKickOnnxPostDsp(mono, dspParams, soundType);

    juce::String statusMsg;
    if (usedOnnx)
    {
        statusMsg = "Inférence ONNX locale (" + loadedModelName
                  + (multiInstrumentModel ? " · multi" : "")
                  + (textEncoderLoaded ? " + texte" : "") + ")";
    }
    else
    {
        switch (soundType)
        {
            case 1:  statusMsg = "Synthèse DSP locale Snare"; break;
            case 2:  statusMsg = "Synthèse DSP locale Hi-Hat"; break;
            case 5:  statusMsg = "Synthèse DSP locale Bass"; break;
            case 6:  statusMsg = "Synthèse DSP locale OpenHat"; break;
            case 7:  statusMsg = "Synthèse DSP locale Tom"; break;
            case 8:  statusMsg = "Synthèse DSP locale Bell"; break;
            case 9:  statusMsg = "Synthèse DSP locale Flute traversiere"; break;
            case 10: statusMsg = "Synthèse DSP locale Harpe"; break;
            case 11: statusMsg = "Synthèse DSP locale Violon"; break;
            case 12: statusMsg = "Synthèse DSP locale Piano"; break;
            case 13: statusMsg = "Synthèse DSP locale Guitare"; break;
            case 14: statusMsg = "Synthèse DSP locale Accordeon"; break;
            case 15: statusMsg = "Synthèse DSP locale Riser (VFX)"; break;
            case 16: statusMsg = "Synthèse DSP locale Trompette"; break;
            case 17: statusMsg = "Synthèse DSP locale Noise / Texture (VFX)"; break;
            case 3:  statusMsg = "Synthèse DSP locale Synth Lead"; break;
            case 4:
                statusMsg = isLocalPiperAvailable(false)
                    ? "TTS Piper local (English)"
                    : "Synthèse vocale locale (English)";
                break;
            case 18: statusMsg = "Synthèse DSP locale Synth Pad"; break;
            case 19: statusMsg = "Synthèse DSP locale Synth Stab"; break;
            case 20: statusMsg = "Synthèse DSP locale Synth Acid 303"; break;
            case 21: statusMsg = "Synthèse DSP locale Synth Brass"; break;
            case 22: statusMsg = "Synthèse DSP locale Pluck"; break;
            case 23:
                statusMsg = isLocalPiperAvailable(true)
                    ? "TTS Piper local (Français)"
                    : "Synthèse vocale locale (Français)";
                break;
            default: statusMsg = "Synthèse DSP locale Kick"; break;
        }
        if (rejectedCollapsedOnnx)
            statusMsg += " (repli auto : ONNX hors profil)";
    }

    return buildStereoResult(mono, usedOnnx, statusMsg, std::move(rawFull));
}

KickRenderResult OnnxAudioEngine::reprocessRawMonoWithDsp(const std::vector<float>& rawOnnxMono,
                                                          const KickDspParams& dspParams,
                                                          int soundType) const
{
    const size_t targetSamples = static_cast<size_t>(
        juce::jlimit(0.15, 1.25, dspParams.durationMs / 1000.0) * kSampleRate);
    std::vector<float> mono(targetSamples, 0.0f);
    const size_t copyCount = std::min(targetSamples, rawOnnxMono.size());
    std::copy_n(rawOnnxMono.data(), copyCount, mono.data());

    if (soundType == 0)
        applyHybridSubLockAndPostDsp(mono, dspParams, true);
    else
        applyNonKickOnnxPostDsp(mono, dspParams, soundType);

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
    return writeTempFileForDragDrop(buffer, baseName, false);
}

juce::File OnnxAudioEngine::writeTempFileForDragDrop(const juce::AudioBuffer<float>& buffer,
                                                     const juce::String& baseName,
                                                     bool asMp3)
{
    auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("OneShotForge");
    tempDir.createDirectory();

    const juce::String safeName = baseName.isNotEmpty() ? baseName : "oneshot_kick";
    if (asMp3)
    {
        auto mp3File = tempDir.getChildFile(safeName + ".mp3");
        exportMp3ToFile(buffer, mp3File, 320);
        return mp3File;
    }
    auto wavFile = tempDir.getChildFile(safeName + ".wav");
    exportWavToFile(buffer, wavFile, 24);
    return wavFile;
}
