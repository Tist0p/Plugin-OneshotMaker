#pragma once

#include "PromptConditioner.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <memory>
#include <vector>

struct FeedbackSubmissionInput
{
    int rating = 0; // 1..5
    juce::String sampleUid;
    int soundType = 0;
    juce::String prompt;
    juce::String genre;
    KickDspParams dspParams;
    KickDspParams aiBaselineDspParams;
    float peakDb = -0.4f;
    float rmsDb = -10.0f;
    bool usedOnnxModel = false;
    juce::String modelName;
    std::shared_ptr<const juce::AudioBuffer<float>> buffer;
    std::vector<float> rawOnnxMono;
};

struct FeedbackSubmissionResult
{
    bool ok = false;
    juce::File wavFile;
    juce::File rawOnnxWavFile;
    juce::File jsonlFile;
    juce::String message;
};

struct BatchPreferenceInput
{
    juce::String batchId;
    int soundType = 0;
    juce::String category;
    juce::String prompt;
    juce::String vocalText;
    int vocalGender = 0;
    double vocalFormantShift = 0.0;
    int vocalMelodyMode = 0;
    juce::String genre;
    int lockedKeyIndex = 0;
    int chosenIndex = 0; // 0..3 (A..D)
    std::vector<uint64_t> candidateSeeds;
    std::vector<float> candidatePeakDb;
    std::vector<float> candidateRmsDb;
    KickDspParams chosenDspParams;
};

struct BatchPreferenceResult
{
    bool ok = false;
    juce::File jsonlFile;
    juce::String message;
};

class FeedbackStore
{
public:
    static juce::File getDefaultFeedbackDirectory();
    static juce::String soundTypeToName(int soundType);
    static juce::String tailShapeToName(TailShape shape);

    static FeedbackSubmissionResult submitFeedback(const juce::File& baseDir,
                                                   const FeedbackSubmissionInput& input);

    static BatchPreferenceResult recordBatchPreference(const juce::File& baseDir,
                                                       const BatchPreferenceInput& input);

private:
    static juce::String sanitizeSlug(const juce::String& raw);
    static bool writeWav24(const juce::AudioBuffer<float>& buffer, const juce::File& targetFile, double sampleRate = 44100.0);
    static juce::DynamicObject::Ptr dspParamsToObject(const KickDspParams& p);
};
