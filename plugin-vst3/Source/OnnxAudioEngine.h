#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <string>

struct KickGenerationRequest
{
    std::string prompt;
    std::string genre;
    int durationMs = 380;
    double lockedSubHz = 0.0; // 0.0 = libre, sinon ex: 43.65 (F1) ou 49.0 (G1)
};

class OnnxAudioEngine
{
public:
    OnnxAudioEngine();
    ~OnnxAudioEngine();

    bool loadModel(const juce::File& onnxModelFile);
    bool isModelLoaded() const noexcept { return modelLoaded; }

    /**
     * Génère un AudioBuffer one-shot (44.1 kHz stéréo) localement via ONNX Runtime,
     * puis exporte un WAV temporaire prêt pour le glisser-déposer vers FL Studio.
     */
    juce::AudioBuffer<float> generateKickOneShot(const KickGenerationRequest& req);

    /**
     * Écrit le buffer courant dans un fichier .wav temporaire sur disque et retourne son chemin.
     */
    juce::File writeTempWavForDragDrop(const juce::AudioBuffer<float>& buffer, const juce::String& baseName);

private:
    bool modelLoaded = false;
    static constexpr double kSampleRate = 44100.0;
};
