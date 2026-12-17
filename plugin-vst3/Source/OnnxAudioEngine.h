#pragma once

#include "PromptConditioner.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <memory>

struct KickGenerationRequestParams
{
    juce::String prompt;
    juce::String genre;
    int durationMs = 360;
    int lockedKeyIndex = 0;
};

struct KickRenderResult
{
    std::shared_ptr<const juce::AudioBuffer<float>> buffer;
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
    bool autoDiscoverDefaultModel();
    void unloadModel();
    bool isModelLoaded() const noexcept { return modelLoaded; }
    juce::String getLoadedModelName() const { return loadedModelName; }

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
                                         bool tryOnnxInference);

    juce::File writeTempWavForDragDrop(const juce::AudioBuffer<float>& buffer,
                                       const juce::String& baseName);

    bool exportWavToFile(const juce::AudioBuffer<float>& buffer,
                         const juce::File& targetFile,
                         int bitDepth = 24);

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;

    bool modelLoaded = false;
    juce::String loadedModelName;
    static constexpr double kSampleRate = 44100.0;

    bool runOnnxInference(const juce::String& prompt,
                          const juce::String& genre,
                          const KickDspParams& dspParams,
                          std::vector<float>& outMonoSamples);

    void synthesizePhysicalKick(const KickDspParams& params, std::vector<float>& outMonoSamples);
    void applyHybridSubLockAndPostDsp(std::vector<float>& monoSamples,
                                      const KickDspParams& params,
                                      bool blendSubOnly);
};
