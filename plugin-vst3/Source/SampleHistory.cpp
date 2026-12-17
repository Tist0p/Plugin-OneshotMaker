#include "SampleHistory.h"

uint64_t SampleHistoryStore::push(SampleHistoryEntry entry)
{
    entry.id = nextId++;

    if (entry.label.isEmpty())
    {
        const juce::String engineTag = entry.usedOnnxModel ? "[ONNX]" : "[DSP]";
        const juce::String baseName = entry.dspParams.suggestedFilename.isNotEmpty()
            ? entry.dspParams.suggestedFilename
            : "oneshot_kick";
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
