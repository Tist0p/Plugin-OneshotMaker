#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <string>
#include <vector>

enum class TailShape
{
    Tight = 0,
    Round = 1,
    Boomy = 2,
    Gated = 3
};

struct MusicalKeyDef
{
    const char* id;
    const char* label;
    double freqHz; // 0.0 = Libre
};

struct KickDspParams
{
    double startFreqHz = 240.0;
    double endFreqHz = 50.0;
    int pitchDecayMs = 38;
    int bodyDecayMs = 255;
    double transientClickGain = 0.54;
    double transientToneHz = 3200.0;
    double driveAmount = 0.34;
    double subHarmonicBoost = 0.32;
    double lowpassCutoffHz = 7800.0;
    double punchBoostDb = 3.5;
    TailShape tailShape = TailShape::Tight;
    int durationMs = 360;
    int lockedKeyIndex = 0; // 0 = Libre
    juce::String suggestedFilename { "kick_techno_50hz" };
    juce::String notes;
};

class PromptConditioner
{
public:
    static const std::vector<MusicalKeyDef>& getMusicalKeys();
    static const std::vector<juce::String>& getGenres();

    /**
     * Analyse 100 % locale du prompt + genre + durée + tonalité verrouillée
     * pour produire les paramètres DSP de mise en forme.
     */
    static KickDspParams parsePromptToDsp(const juce::String& prompt,
                                          const juce::String& genre,
                                          int durationMs,
                                          int lockedKeyIndex);

    /**
     * Encode exactement le même vecteur float32[128] que model/scripts/prompt_conditioning.py
     * pour alimenter l'entrée "conditioning" du modèle ONNX.
     */
    static std::array<float, 128> encodeConditioningVector(const juce::String& prompt,
                                                           const juce::String& genre,
                                                           int durationMs,
                                                           double lockedSubHz);

    static juce::String normalizeAsciiLower(const juce::String& input);
};
