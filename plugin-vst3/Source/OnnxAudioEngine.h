#pragma once

#include "PromptConditioner.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <cstdint>
#include <memory>
#include <vector>

struct KickGenerationRequestParams
{
    juce::String prompt;
    juce::String genre;
    int durationMs = 360;
    int lockedKeyIndex = 0;
    uint64_t variationSeed = 0;
};

struct KickRenderResult
{
    std::shared_ptr<const juce::AudioBuffer<float>> buffer;
    std::vector<float> rawOnnxMono;
    float peakDb = -0.4f;
    float rmsDb = -10.0f;
    bool usedOnnxModel = false;
    juce::String statusMessage;
};

class OnnxAudioEngine
{
public:
    OnnxAudioEngine();
    ~OnnxAudioEngine();

    bool loadModel(const juce::File& onnxModelFile);
    bool loadTextEncoderModel(const juce::File& onnxTextEncoderFile);
    bool autoDiscoverDefaultModel();
    void unloadModel();
    bool isModelLoaded() const noexcept { return modelLoaded; }
    bool isMultiInstrumentLoaded() const noexcept { return modelLoaded && multiInstrumentModel; }
    bool supportsSoundType(int soundType) const noexcept;
    bool isTextEncoderLoaded() const noexcept { return textEncoderLoaded; }
    juce::String getLoadedModelName() const { return loadedModelName; }
    juce::String getLoadedTextEncoderName() const { return loadedTextEncoderName; }

    /**
     * Génère un kick one-shot stéréo 44.1 kHz :
     * - Si un modèle .onnx est chargé et HAS_ONNXRUNTIME est activé : inférence locale ONNX Runtime
     *   suivie d'un verrouillage sub sous 80 Hz si lockedKeyIndex > 0, puis post-DSP.
     * - Sinon : synthèse physique haute précision pilotée par KickDspParams.
     */
    KickRenderResult renderKickOneShot(const KickGenerationRequestParams& request);

    /**
     * Variante directe depuis des paramètres DSP déjà calculés/ajustés par l'utilisateur.
     */
    KickRenderResult renderFromDspParams(const juce::String& prompt,
                                         const juce::String& genre,
                                         const KickDspParams& dspParams,
                                         bool tryOnnxInference,
                                         uint64_t variationSeed = 0,
                                         int soundType = 0);

    /**
     * Ré-applique le verrouillage sub (< 85 Hz) et le post-DSP sur une forme d'onde brute ONNX
     * déjà générée, afin de préserver le timbre neural lors des réglages DSP en temps réel.
     */
    KickRenderResult reprocessRawMonoWithDsp(const std::vector<float>& rawOnnxMono,
                                             const KickDspParams& dspParams,
                                             int soundType = 0) const;

    juce::File writeTempWavForDragDrop(const juce::AudioBuffer<float>& buffer,
                                       const juce::String& baseName);

    juce::File writeTempFileForDragDrop(const juce::AudioBuffer<float>& buffer,
                                        const juce::String& baseName,
                                        bool asMp3);

    bool exportWavToFile(const juce::AudioBuffer<float>& buffer,
                         const juce::File& targetFile,
                         int bitDepth = 24);

    bool exportMp3ToFile(const juce::AudioBuffer<float>& buffer,
                         const juce::File& targetFile,
                         int bitrateKbps = 320);

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;

    bool modelLoaded = false;
    bool multiInstrumentModel = false;
    bool textEncoderLoaded = false;
    std::vector<int> supportedSoundTypes;
    juce::String loadedModelName;
    juce::String loadedTextEncoderName;
    static constexpr double kSampleRate = 44100.0;

    bool runOnnxInference(const juce::String& prompt,
                          const juce::String& genre,
                          const KickDspParams& dspParams,
                          uint64_t variationSeed,
                          int soundType,
                          std::vector<float>& outMonoSamples,
                          std::vector<float>& outFullRawMono);

    void synthesizePhysicalKick(const KickDspParams& params,
                                std::vector<float>& outMonoSamples,
                                uint64_t variationSeed = 0) const;
    void synthesizePhysicalPercussion(int soundType, const KickDspParams& params,
                                      std::vector<float>& outMonoSamples, uint64_t seed) const;
    void synthesizePhysicalSnare(const KickDspParams& params, std::vector<float>& outMonoSamples,
                                 uint64_t seed) const;
    void synthesizePhysicalHiHat(const KickDspParams& params, std::vector<float>& outMonoSamples,
                                 uint64_t seed, bool isOpen) const;
    void synthesizePhysicalTom(const KickDspParams& params, std::vector<float>& outMonoSamples,
                               uint64_t seed) const;
    void synthesizePhysicalBass(const KickDspParams& params, std::vector<float>& outMonoSamples,
                                uint64_t seed) const;
    void synthesizePhysicalMelodicInstrument(int soundType, const KickDspParams& params,
                                             std::vector<float>& outMonoSamples, uint64_t seed) const;
    void applyHybridSubLockAndPostDsp(std::vector<float>& monoSamples,
                                      const KickDspParams& params,
                                      bool blendSubOnly,
                                      uint64_t variationSeed = 0) const;
    void applyNonKickOnnxPostDsp(std::vector<float>& monoSamples,
                                 const KickDspParams& params,
                                 int soundType) const;
    KickRenderResult buildStereoResult(const std::vector<float>& mono,
                                       bool usedOnnx,
                                       const juce::String& statusMsg,
                                       std::vector<float> rawFull) const;
};
