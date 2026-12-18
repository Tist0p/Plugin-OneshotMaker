#include "SampleHistory.h"

uint64_t SampleHistoryStore::push(SampleHistoryEntry entry)
{
    entry.id = nextId++;

    if (entry.label.isEmpty())
    {
        const juce::String engineTag = entry.usedOnnxModel ? "[ONNX]" : "[DSP]";
        juce::String fallbackBase = "oneshot_kick";
        if (entry.soundType == 1)      fallbackBase = "oneshot_snare";
        else if (entry.soundType == 2) fallbackBase = "oneshot_hihat";
        else if (entry.soundType == 6) fallbackBase = "oneshot_openhat";
        else if (entry.soundType == 7) fallbackBase = "oneshot_tom";
        const juce::String baseName = entry.dspParams.suggestedFilename.isNotEmpty()
            ? entry.dspParams.suggestedFilename
            : fallbackBase;
        entry.label = "#" + juce::String(entry.id) + " " + engineTag + " " + baseName
                    + " (" + juce::String(entry.dspParams.durationMs) + " ms)";
    }

    items.insert(items.begin(), std::move(entry));
    if (items.size() > kMaxEntries)
        items.resize(kMaxEntries);

    return items.front().id;
}

std::optional<SampleHistoryEntry> SampleHistoryStore::getById(uint64_t id) const
{
    for (const auto& item : items)
    {
        if (item.id == id)
            return item;
    }
    return std::nullopt;
}

std::optional<SampleHistoryEntry> SampleHistoryStore::getByIndex(size_t index) const
{
    if (index >= items.size())
        return std::nullopt;
    return items[index];
}

int SampleHistoryStore::indexOfId(uint64_t id) const noexcept
{
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (items[i].id == id)
            return static_cast<int>(i);
    }
    return -1;
}

bool SampleHistoryStore::setFeedbackState(uint64_t id, int rating, bool submitted)
{
    for (auto& item : items)
    {
        if (item.id == id)
        {
            item.userRating = juce::jlimit(0, 5, rating);
            item.feedbackSubmitted = submitted;
            return true;
        }
    }
    return false;
}

bool SampleHistoryStore::updateEntryRender(uint64_t id,
                                           const KickDspParams& dspParams,
                                           const std::shared_ptr<const juce::AudioBuffer<float>>& buffer,
                                           float peakDb,
                                           float rmsDb)
{
    for (auto& item : items)
    {
        if (item.id == id)
        {
            item.dspParams = dspParams;
            item.buffer = buffer;
            item.peakDb = peakDb;
            item.rmsDb = rmsDb;
            item.feedbackSubmitted = false;
            return true;
        }
    }
    return false;
}

bool SampleHistoryStore::removeById(uint64_t id)
{
    for (auto it = items.begin(); it != items.end(); ++it)
    {
        if (it->id == id)
        {
            items.erase(it);
            return true;
        }
    }
    return false;
}

void SampleHistoryStore::clear()
{
    items.clear();
}
