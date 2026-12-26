#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>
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
    double startFreqHz = 235.0;
    double endFreqHz = 50.0;
    int pitchDecayMs = 36;
    int bodyDecayMs = 252;
    double transientClickGain = 0.42;
    double transientToneHz = 1550.0;
    double driveAmount = 0.32;
    double subHarmonicBoost = 0.34;
    double lowpassCutoffHz = 1450.0;
    double punchBoostDb = 3.8;
    TailShape tailShape = TailShape::Tight;
    int durationMs = 360;
    int lockedKeyIndex = 0; // 0 = Libre
    juce::String suggestedFilename { "kick_techno_50hz" };
    juce::String notes;
    juce::String vocalText;
    int vocalGender = 0; // 0 = Femme (EN Female V3, FR Female V4), 1 = Homme (V4)
};

struct TextTokenBatch
{
    static constexpr size_t kMaxTokens = 48;
    std::array<int64_t, kMaxTokens> tokenIds {};
    std::array<float, kMaxTokens> attentionMask {};
};

class PromptConditioner
{
public:
    static constexpr size_t kMaxTextTokens = TextTokenBatch::kMaxTokens;
    static constexpr size_t kTextVocabSize = 8192;
    static constexpr size_t kTextEmbedDim = 64;

    static const std::vector<MusicalKeyDef>& getMusicalKeys();
    static const std::vector<juce::String>& getGenres();

    /**
     * Analyse 100 % locale du prompt + genre + durée + tonalité verrouillée
     * pour produire les paramètres DSP de mise en forme.
     */
    static KickDspParams parsePromptToDsp(const juce::String& prompt,
                                          const juce::String& genre,
                                          int durationMs,
                                          int lockedKeyIndex,
                                          int soundType = 0);

    /**
     * Tokeniseur déterministe pur C++17 (identique à model/scripts/prompt_conditioning.py)
     * pour alimenter l'encodeur texte ONNX léger sans bibliothèque externe.
     */
    static TextTokenBatch tokenizePromptForTextEncoder(const juce::String& prompt,
                                                       const juce::String& genre);

    /**
     * Embedding de repli déterministe 64-D (normalisé L2) utilisé si
     * oneshot_text_encoder_int8.onnx n'est pas chargé.
     */
    static std::array<float, kTextEmbedDim> computeFallbackTextEmbedding(
        const std::array<int64_t, kMaxTextTokens>& tokenIds);

    /**
     * Encode exactement le même vecteur float32[128] que model/scripts/prompt_conditioning.py
     * pour alimenter l'entrée "conditioning" du modèle ONNX audio.
     */
    static std::array<float, 128> encodeConditioningVector(
        const juce::String& prompt,
        const juce::String& genre,
        int durationMs,
        double lockedSubHz,
        const std::array<float, kTextEmbedDim>* textEmbeddingOverride = nullptr,
        int soundType = 0);

    static juce::String generateRandomPrompt(int soundType, uint64_t seed);

    static juce::String normalizeAsciiLower(const juce::String& input);
};
