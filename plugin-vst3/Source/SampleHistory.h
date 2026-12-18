#pragma once

#include "PromptConditioner.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

struct SampleHistoryEntry
{
    uint64_t id = 0;
    juce::String label;
    int soundType = 0;
    juce::String prompt;
    juce::String genre;
    KickDspParams dspParams;
    KickDspParams aiBaselineDspParams;
    std::shared_ptr<const juce::AudioBuffer<float>> buffer;
    std::vector<float> rawOnnxMono;
    float peakDb = -0.4f;
    float rmsDb = -10.0f;
    bool usedOnnxModel = false;
    juce::String statusMessage;
    int userRating = 0; // 0 = non note, 1..5 = note utilisateur
    bool feedbackSubmitted = false;
};

struct SampleHistorySummary
{
    uint64_t id = 0;
    juce::String label;
    bool isActive = false;
    int userRating = 0;
    bool feedbackSubmitted = false;
};

class SampleHistoryStore
{
public:
    static constexpr size_t kMaxEntries = 10;

    uint64_t push(SampleHistoryEntry entry);
    size_t size() const noexcept { return items.size(); }
    const std::vector<SampleHistoryEntry>& entries() const noexcept { return items; }

    std::optional<SampleHistoryEntry> getById(uint64_t id) const;
    std::optional<SampleHistoryEntry> getByIndex(size_t index) const;
    int indexOfId(uint64_t id) const noexcept;
    bool setFeedbackState(uint64_t id, int rating, bool submitted);
    bool updateEntryRender(uint64_t id,
                           const KickDspParams& dspParams,
                           const std::shared_ptr<const juce::AudioBuffer<float>>& buffer,
                           float peakDb,
                           float rmsDb);
    bool removeById(uint64_t id);
    void clear();

private:
    std::vector<SampleHistoryEntry> items;
    uint64_t nextId = 1;
};
