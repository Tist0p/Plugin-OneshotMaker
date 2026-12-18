#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
class GenerationJob : public juce::ThreadPoolJob
{
public:
    GenerationJob(uint64_t id, std::function<void()> fn)
        : juce::ThreadPoolJob("OneShotForgeGen"), jobId(id), workFn(std::move(fn)) {}

    JobStatus runJob() override
    {
        if (!shouldExit() && workFn)
            workFn();
        return jobHasFinished;
    }

private:
    uint64_t jobId;
    std::function<void()> workFn;
};
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout OneShotForgeAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "category", "Categorie", juce::StringArray { "Drums", "Melodies" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "soundType", "Type de son", juce::StringArray { "Kick", "Snare", "Hi-Hat", "Synth", "Vocal", "Bass", "OpenHat", "Tom" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "genreIndex", "Genre", 0, static_cast<int>(PromptConditioner::getGenres().size()) - 1, 0));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "lockedKeyIndex", "Tonalite Sub", 0, static_cast<int>(PromptConditioner::getMusicalKeys().size()) - 1, 0));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "durationMs", "Duree One-Shot", 150, 1200, 360));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "loopEnabled", "Boucle 4 Temps", false));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "loopBpm", "Tempo Boucle", 60, 180, 128));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "startFreqHz", "Attaque Pitch", juce::NormalisableRange<float>(110.0f, 460.0f, 1.0f), 235.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "endFreqHz", "Sub Fondamental", juce::NormalisableRange<float>(32.0f, 78.0f, 0.05f), 50.0f));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "pitchDecayMs", "Pitch Decay", 14, 160, 36));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "bodyDecayMs", "Body Decay", 90, 1150, 252));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "transientClickGain", "Click Transitoire", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.42f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "transientToneHz", "Timbre Click", juce::NormalisableRange<float>(650.0f, 6500.0f, 50.0f), 1550.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "driveAmount", "Drive Saturation", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.32f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "subHarmonicBoost", "Sub Harmonique", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.34f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lowpassCutoffHz", "Filtre Passe-Bas", juce::NormalisableRange<float>(280.0f, 10000.0f, 20.0f, 0.35f), 1450.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "punchBoostDb", "Punch 105 Hz", juce::NormalisableRange<float>(0.0f, 9.0f, 0.5f), 3.8f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "tailShape", "Courbe Tail", juce::StringArray { "Tight", "Round", "Boomy", "Gated" }, 0));

    return { params.begin(), params.end() };
}

OneShotForgeAudioProcessor::OneShotForgeAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "OneShotForgeState", createParameterLayout())
{
    onnxEngine.autoDiscoverDefaultModel();

    KickGenerationRequestParams initReq;
    initReq.prompt = currentPrompt;
    initReq.genre = "Techno";
    initReq.durationMs = 360;
    initReq.lockedKeyIndex = 0;

    cachedDspParams = PromptConditioner::parsePromptToDsp(
        initReq.prompt, initReq.genre, initReq.durationMs, initReq.lockedKeyIndex, 0);
    aiBaselineDspParams = cachedDspParams;
    auto initialResult = onnxEngine.renderFromDspParams(initReq.prompt, initReq.genre, cachedDspParams, onnxEngine.isModelLoaded(), 0, 0);
    commitRenderedResult(initialResult, false, true, initReq.prompt, initReq.genre, cachedDspParams, aiBaselineDspParams, 0);
}

OneShotForgeAudioProcessor::~OneShotForgeAudioProcessor()
{
    aliveFlag->store(false);
    workerPool.removeAllJobs(true, 2000);
}

void OneShotForgeAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
    playheadPos = 0.0;
    isPlayingSample = false;
    loopSampleAccumulator = 0.0;
    playingFlag.store(false);
    playheadProgress.store(0.0f);
}

void OneShotForgeAudioProcessor::releaseResources() {}

bool OneShotForgeAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void OneShotForgeAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numOutSamples = buffer.getNumSamples();

    // 1. Déclenchement manuel depuis l'UI (bouton Écouter / clic oscilloscope)
    if (manualTriggerRequested.exchange(false))
    {
        lastMidiNote.store(-1);
        playheadPos = 0.0;
        isPlayingSample = true;
    }

    // 2. Déclenchement MIDI (Channel Rack / Piano Roll FL Studio)
    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            lastMidiNote.store(msg.getNoteNumber());
            playheadPos = 0.0;
            isPlayingSample = true;
        }
    }

    // 3. Séquenceur boucle 4 temps piloté par le slider loopBpm (60-180 BPM)
    const bool loopOn = apvts.getRawParameterValue("loopEnabled")->load() >= 0.5f;
    const float bpm = juce::jlimit(60.0f, 180.0f, apvts.getRawParameterValue("loopBpm")->load());
    const double samplesPerBeat = (currentSampleRate * 60.0) / static_cast<double>(bpm);

    if (loopOn && !prevLoopEnabled)
    {
        loopSampleAccumulator = 0.0;
        playheadPos = 0.0;
        isPlayingSample = true;
    }
    prevLoopEnabled = loopOn;

    std::shared_ptr<const juce::AudioBuffer<float>> localBuf;
    {
        const juce::SpinLock::ScopedTryLockType lock(stateLock);
        if (lock.isLocked())
            localBuf = activeBuffer;
    }

    if (!localBuf || localBuf->getNumSamples() == 0)
    {
        playingFlag.store(false);
        playheadProgress.store(0.0f);
        return;
    }

    const int totalSampleLen = localBuf->getNumSamples();
    const int channels = juce::jmin(buffer.getNumChannels(), localBuf->getNumChannels());
    double playbackStep = 44100.0 / currentSampleRate;
    const int midiNote = lastMidiNote.load();
    if (activeSoundType.load() == 5 && midiNote >= 0)
    {
        const int keyIdx = juce::roundToInt(apvts.getRawParameterValue("lockedKeyIndex")->load());
        const int refNote = (keyIdx > 0) ? (23 + keyIdx) : 36; // C1=24..C2=36
        const int semis = juce::jlimit(-24, 24, midiNote - refNote);
        playbackStep *= std::pow(2.0, static_cast<double>(semis) / 12.0);
    }

    for (int i = 0; i < numOutSamples; ++i)
    {
        if (loopOn)
        {
            loopSampleAccumulator += 1.0;
            if (loopSampleAccumulator >= samplesPerBeat)
            {
                loopSampleAccumulator -= samplesPerBeat;
                playheadPos = 0.0;
                isPlayingSample = true;
            }
        }

        if (isPlayingSample)
        {
            const int idx0 = static_cast<int>(playheadPos);
            if (idx0 >= 0 && idx0 < totalSampleLen)
            {
                const int idx1 = juce::jmin(idx0 + 1, totalSampleLen - 1);
                const float frac = static_cast<float>(playheadPos - static_cast<double>(idx0));
                for (int ch = 0; ch < channels; ++ch)
                {
                    const float s0 = localBuf->getSample(ch, idx0);
                    const float s1 = localBuf->getSample(ch, idx1);
                    buffer.setSample(ch, i, s0 + frac * (s1 - s0));
                }
            }

            playheadPos += playbackStep;
            if (playheadPos >= static_cast<double>(totalSampleLen))
            {
                isPlayingSample = false;
                playheadPos = 0.0;
            }
        }
    }

    playingFlag.store(isPlayingSample);
    playheadProgress.store(isPlayingSample
        ? static_cast<float>(playheadPos / static_cast<double>(totalSampleLen))
        : 0.0f);
}

void OneShotForgeAudioProcessor::commitRenderedResult(const KickRenderResult& result,
                                                      bool autoPlay,
                                                      bool pushToHistory,
                                                      const juce::String& promptUsed,
                                                      const juce::String& genreUsed,
                                                      const KickDspParams& dspUsed,
                                                      const KickDspParams& aiBaselineUsed,
                                                      int soundTypeUsed)
{
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        activeBuffer = result.buffer;
        activeRawOnnxMono = result.rawOnnxMono;
        currentGenre = genreUsed;
        lastEngineStatus = result.statusMessage;

        if (pushToHistory && result.buffer != nullptr)
        {
            SampleHistoryEntry entry;
            entry.soundType = soundTypeUsed;
            entry.prompt = promptUsed;
            entry.genre = genreUsed;
            entry.dspParams = dspUsed;
            entry.aiBaselineDspParams = aiBaselineUsed;
            entry.buffer = result.buffer;
            entry.rawOnnxMono = result.rawOnnxMono;
            entry.peakDb = result.peakDb;
            entry.rmsDb = result.rmsDb;
            entry.usedOnnxModel = result.usedOnnxModel;
            entry.statusMessage = result.statusMessage;
            activeHistoryId = sampleHistory.push(std::move(entry));
            historyRevision.fetch_add(1);
        }
        else if (!pushToHistory && activeHistoryId > 0 && result.buffer != nullptr)
        {
            if (sampleHistory.updateEntryRender(activeHistoryId, dspUsed, result.buffer, result.peakDb, result.rmsDb))
                historyRevision.fetch_add(1);
        }
    }
    lastPeakDb.store(result.peakDb);
    lastRmsDb.store(result.rmsDb);
    if (autoPlay)
        manualTriggerRequested.store(true);
}

void OneShotForgeAudioProcessor::requestGenerateFromPrompt(const juce::String& prompt,
                                                           const juce::String& genre,
                                                           int durationMs,
                                                           int lockedKeyIndex,
                                                           int soundType)
{
    setCurrentPrompt(prompt);
    activeSoundType.store(soundType);
    const uint64_t myJobId = ++jobSequenceId;
    const uint64_t varSeed = ++generationVariationSeed;
    generatingFlag.store(true);

    workerPool.addJob(new GenerationJob(myJobId, [this, myJobId, varSeed, prompt, genre, durationMs, lockedKeyIndex, soundType]() {
        if (myJobId != jobSequenceId.load())
            return;
        auto parsed = PromptConditioner::parsePromptToDsp(prompt, genre, durationMs, lockedKeyIndex, soundType);
        const bool tryOnnx = onnxEngine.supportsSoundType(soundType);
        auto result = onnxEngine.renderFromDspParams(prompt, genre, parsed, tryOnnx, varSeed, soundType);

        if (myJobId == jobSequenceId.load())
        {
            {
                const juce::SpinLock::ScopedLockType lock(stateLock);
                cachedDspParams = parsed;
                aiBaselineDspParams = parsed;
            }
            applyDspParamsToApvtsSafe(parsed, -1, soundType);
            commitRenderedResult(result, true, true, prompt, genre, parsed, parsed, soundType);
            generatingFlag.store(false);
        }
    }), true);
}

void OneShotForgeAudioProcessor::requestRenderFromCurrentDsp()
{
    const uint64_t myJobId = ++jobSequenceId;
    const auto dsp = readDspParamsFromApvts();
    const int soundType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
    activeSoundType.store(soundType);
    const auto promptCopy = getCurrentPrompt();
    const int genreIdx = juce::roundToInt(apvts.getRawParameterValue("genreIndex")->load());
    const auto& genres = PromptConditioner::getGenres();
    const juce::String genre = genres[static_cast<size_t>(juce::jlimit(0, static_cast<int>(genres.size()) - 1, genreIdx))];

    std::vector<float> rawCopy;
    KickDspParams baselineCopy;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        rawCopy = activeRawOnnxMono;
        baselineCopy = aiBaselineDspParams;
    }

    workerPool.addJob(new GenerationJob(myJobId, [this, myJobId, promptCopy, genre, dsp, soundType, baselineCopy, rawCopy = std::move(rawCopy)]() {
        if (myJobId != jobSequenceId.load())
            return;
        auto result = (!rawCopy.empty() && onnxEngine.supportsSoundType(soundType))
            ? onnxEngine.reprocessRawMonoWithDsp(rawCopy, dsp, soundType)
            : onnxEngine.renderFromDspParams(promptCopy, genre, dsp, false, 0, soundType);

        if (myJobId == jobSequenceId.load())
        {
            {
                const juce::SpinLock::ScopedLockType lock(stateLock);
                cachedDspParams = dsp;
            }
            commitRenderedResult(result, false, false, promptCopy, genre, dsp, baselineCopy, soundType);
            generatingFlag.store(false);
        }
    }), true);
}

void OneShotForgeAudioProcessor::resetDspToAiBaseline()
{
    KickDspParams baseline;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        baseline = aiBaselineDspParams;
        cachedDspParams = baseline;
    }
    applyDspParamsToApvtsSafe(baseline, -1);
    requestRenderFromCurrentDsp();
}

std::vector<SampleHistorySummary> OneShotForgeAudioProcessor::getSampleHistorySummaries() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    std::vector<SampleHistorySummary> out;
    out.reserve(sampleHistory.size());
    for (const auto& entry : sampleHistory.entries())
        out.push_back({ entry.id, entry.label, entry.id == activeHistoryId, entry.userRating, entry.feedbackSubmitted });
    return out;
}

uint64_t OneShotForgeAudioProcessor::getActiveHistoryId() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return activeHistoryId;
}

bool OneShotForgeAudioProcessor::recallHistoryEntry(uint64_t id)
{
    std::optional<SampleHistoryEntry> found;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        found = sampleHistory.getById(id);
        if (!found.has_value())
            return false;

        activeHistoryId = found->id;
        activeBuffer = found->buffer;
        activeRawOnnxMono = found->rawOnnxMono;
        cachedDspParams = found->dspParams;
        aiBaselineDspParams = found->aiBaselineDspParams;
        currentPrompt = found->prompt;
        currentGenre = found->genre;
        lastEngineStatus = "Historique rappele : " + found->label;
    }

    ++jobSequenceId;
    activeSoundType.store(found->soundType);
    generatingFlag.store(false);
    lastPeakDb.store(found->peakDb);
    lastRmsDb.store(found->rmsDb);

    int genreIdx = -1;
    const auto& genres = PromptConditioner::getGenres();
    for (size_t i = 0; i < genres.size(); ++i)
    {
        if (genres[i] == found->genre)
        {
            genreIdx = static_cast<int>(i);
            break;
        }
    }

    applyDspParamsToApvtsSafe(found->dspParams, genreIdx, found->soundType);
    historyRevision.fetch_add(1);
    manualTriggerRequested.store(true);
    return true;
}

bool OneShotForgeAudioProcessor::stepHistory(int delta)
{
    uint64_t targetId = 0;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        const auto count = sampleHistory.size();
        if (count == 0)
            return false;

        int currentIndex = sampleHistory.indexOfId(activeHistoryId);
        if (currentIndex < 0)
            currentIndex = 0;

        const int nextIndex = juce::jlimit(0, static_cast<int>(count) - 1, currentIndex + delta);
        auto nextEntry = sampleHistory.getByIndex(static_cast<size_t>(nextIndex));
        if (!nextEntry.has_value())
            return false;
        targetId = nextEntry->id;
    }
    return recallHistoryEntry(targetId);
}

void OneShotForgeAudioProcessor::setActiveSampleRating(int rating)
{
    const int clamped = juce::jlimit(0, 5, rating);
    const juce::SpinLock::ScopedLockType lock(stateLock);
    if (activeHistoryId > 0)
    {
        auto current = sampleHistory.getById(activeHistoryId);
        const bool alreadySubmitted = current.has_value() && current->feedbackSubmitted && current->userRating == clamped;
        sampleHistory.setFeedbackState(activeHistoryId, clamped, alreadySubmitted);
        historyRevision.fetch_add(1);
    }
}

int OneShotForgeAudioProcessor::getActiveSampleRating() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    if (activeHistoryId > 0)
    {
        if (auto entry = sampleHistory.getById(activeHistoryId))
            return entry->userRating;
    }
    return 0;
}

bool OneShotForgeAudioProcessor::isActiveSampleFeedbackSubmitted() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    if (activeHistoryId > 0)
    {
        if (auto entry = sampleHistory.getById(activeHistoryId))
            return entry->feedbackSubmitted;
    }
    return false;
}

bool OneShotForgeAudioProcessor::submitActiveSampleFeedback(int rating)
{
    const int clampedRating = juce::jlimit(0, 5, rating);
    if (clampedRating < 1 || clampedRating > 5)
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        lastEngineStatus = "Selectionnez une note de 1 a 5 etoiles avant Submit";
        return false;
    }

    FeedbackSubmissionInput input;
    uint64_t targetEntryId = 0;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        targetEntryId = activeHistoryId;
        input.rating = clampedRating;
        input.buffer = activeBuffer;
        input.rawOnnxMono = activeRawOnnxMono;
        input.prompt = currentPrompt;
        input.genre = currentGenre;
        input.soundType = activeSoundType.load();
        input.dspParams = cachedDspParams;
        input.aiBaselineDspParams = aiBaselineDspParams;
        input.peakDb = lastPeakDb.load();
        input.rmsDb = lastRmsDb.load();
        input.usedOnnxModel = false;
        input.modelName = onnxEngine.getLoadedModelName();

        if (targetEntryId > 0)
        {
            if (auto entry = sampleHistory.getById(targetEntryId))
            {
                input.prompt = entry->prompt;
                input.genre = entry->genre;
                input.soundType = entry->soundType;
                input.usedOnnxModel = entry->usedOnnxModel;
                input.sampleUid = "vst3_" + juce::String(juce::Time::getCurrentTime().toMilliseconds())
                                + "_h" + juce::String(entry->id);
            }
        }
    }

    const auto result = FeedbackStore::submitFeedback(FeedbackStore::getDefaultFeedbackDirectory(), input);

    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        lastEngineStatus = result.message;
        if (result.ok && targetEntryId > 0)
        {
            sampleHistory.setFeedbackState(targetEntryId, clampedRating, true);
            historyRevision.fetch_add(1);
        }
    }
    return result.ok;
}

void OneShotForgeAudioProcessor::triggerSingleAudition()
{
    manualTriggerRequested.store(true);
}

bool OneShotForgeAudioProcessor::loadOnnxModelFile(const juce::File& file)
{
    const bool ok = onnxEngine.loadModel(file);
    const juce::SpinLock::ScopedLockType lock(stateLock);
    lastEngineStatus = ok
        ? ("Modele ONNX charge : " + file.getFileName())
        : "Echec chargement ONNX (verifiez HAS_ONNXRUNTIME et le fichier .onnx)";
    return ok;
}

juce::File OneShotForgeAudioProcessor::exportCurrentTempWav()
{
    std::shared_ptr<const juce::AudioBuffer<float>> localBuf;
    juce::String baseName;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        localBuf = activeBuffer;
        baseName = cachedDspParams.suggestedFilename;
    }
    if (!localBuf)
        return {};
    return onnxEngine.writeTempWavForDragDrop(*localBuf, baseName);
}

bool OneShotForgeAudioProcessor::exportCurrentWavTo(const juce::File& targetFile, int bitDepth)
{
    std::shared_ptr<const juce::AudioBuffer<float>> localBuf;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        localBuf = activeBuffer;
    }
    if (!localBuf)
        return false;
    return onnxEngine.exportWavToFile(*localBuf, targetFile, bitDepth);
}

bool OneShotForgeAudioProcessor::exportCurrentMp3To(const juce::File& targetFile, int bitrateKbps)
{
    std::shared_ptr<const juce::AudioBuffer<float>> localBuf;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        localBuf = activeBuffer;
    }
    if (!localBuf)
        return false;
    return onnxEngine.exportMp3ToFile(*localBuf, targetFile, bitrateKbps);
}

std::vector<float> OneShotForgeAudioProcessor::getWaveformBins(int numBins) const
{
    std::vector<float> bins(static_cast<size_t>(juce::jmax(1, numBins)), 0.0f);
    std::shared_ptr<const juce::AudioBuffer<float>> localBuf;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        localBuf = activeBuffer;
    }
    if (!localBuf || localBuf->getNumSamples() == 0)
        return bins;

    const float* data = localBuf->getReadPointer(0);
    const int total = localBuf->getNumSamples();
    const int step = juce::jmax(1, total / numBins);

    for (int b = 0; b < numBins; ++b)
    {
        const int start = b * step;
        const int end = juce::jmin(total, start + step);
        float peak = 0.0f;
        for (int i = start; i < end; ++i)
            peak = juce::jmax(peak, std::abs(data[i]));
        bins[static_cast<size_t>(b)] = peak;
    }
    return bins;
}

void OneShotForgeAudioProcessor::applyDspParamsToApvts(const KickDspParams& p, int genreIndexOverride, int soundTypeOverride)
{
    struct SuppressGuard
    {
        std::atomic<bool>& flag;
        explicit SuppressGuard(std::atomic<bool>& f) : flag(f) { flag.store(true); }
        ~SuppressGuard() { flag.store(false); }
    } guard(suppressDspRerender);

    auto setParam = [this](const juce::String& id, float rawValue) {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(rawValue));
    };

    if (soundTypeOverride >= 0)
    {
        const bool isMelodic = (soundTypeOverride == 3 || soundTypeOverride == 4 || soundTypeOverride == 5);
        setParam("category", isMelodic ? 1.0f : 0.0f);
        setParam("soundType", static_cast<float>(soundTypeOverride));
    }

    if (genreIndexOverride >= 0)
        setParam("genreIndex", static_cast<float>(genreIndexOverride));

    setParam("durationMs", static_cast<float>(p.durationMs));
    setParam("endFreqHz", static_cast<float>(p.endFreqHz));
    setParam("lockedKeyIndex", static_cast<float>(p.lockedKeyIndex));
    setParam("startFreqHz", static_cast<float>(p.startFreqHz));
    setParam("pitchDecayMs", static_cast<float>(p.pitchDecayMs));
    setParam("bodyDecayMs", static_cast<float>(p.bodyDecayMs));
    setParam("transientClickGain", static_cast<float>(p.transientClickGain));
    setParam("transientToneHz", static_cast<float>(p.transientToneHz));
    setParam("driveAmount", static_cast<float>(p.driveAmount));
    setParam("subHarmonicBoost", static_cast<float>(p.subHarmonicBoost));
    setParam("lowpassCutoffHz", static_cast<float>(p.lowpassCutoffHz));
    setParam("punchBoostDb", static_cast<float>(p.punchBoostDb));
    setParam("tailShape", static_cast<float>(static_cast<int>(p.tailShape)));
}

void OneShotForgeAudioProcessor::applyDspParamsToApvtsSafe(const KickDspParams& p, int genreIndexOverride, int soundTypeOverride)
{
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating())
    {
        if (mm->isThisTheMessageThread())
        {
            applyDspParamsToApvts(p, genreIndexOverride, soundTypeOverride);
        }
        else
        {
            auto alive = aliveFlag;
            juce::MessageManager::callAsync([this, alive, p, genreIndexOverride, soundTypeOverride]() {
                if (alive->load())
                    applyDspParamsToApvts(p, genreIndexOverride, soundTypeOverride);
            });
        }
    }
    else
    {
        applyDspParamsToApvts(p, genreIndexOverride, soundTypeOverride);
    }
}

KickDspParams OneShotForgeAudioProcessor::readDspParamsFromApvts() const
{
    KickDspParams p;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        p = cachedDspParams;
    }
    p.durationMs = juce::roundToInt(apvts.getRawParameterValue("durationMs")->load());
    p.lockedKeyIndex = juce::roundToInt(apvts.getRawParameterValue("lockedKeyIndex")->load());
    p.startFreqHz = apvts.getRawParameterValue("startFreqHz")->load();
    p.endFreqHz = apvts.getRawParameterValue("endFreqHz")->load();
    p.pitchDecayMs = juce::roundToInt(apvts.getRawParameterValue("pitchDecayMs")->load());
    p.bodyDecayMs = juce::roundToInt(apvts.getRawParameterValue("bodyDecayMs")->load());
    p.transientClickGain = apvts.getRawParameterValue("transientClickGain")->load();
    p.transientToneHz = apvts.getRawParameterValue("transientToneHz")->load();
    p.driveAmount = apvts.getRawParameterValue("driveAmount")->load();
    p.subHarmonicBoost = apvts.getRawParameterValue("subHarmonicBoost")->load();
    p.lowpassCutoffHz = apvts.getRawParameterValue("lowpassCutoffHz")->load();
    p.punchBoostDb = apvts.getRawParameterValue("punchBoostDb")->load();
    p.tailShape = static_cast<TailShape>(juce::roundToInt(apvts.getRawParameterValue("tailShape")->load()));
    return p;
}

KickDspParams OneShotForgeAudioProcessor::getActiveDspParams() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return cachedDspParams;
}

juce::String OneShotForgeAudioProcessor::getCurrentPrompt() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return currentPrompt;
}

void OneShotForgeAudioProcessor::setCurrentPrompt(const juce::String& p)
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    currentPrompt = p;
}

juce::String OneShotForgeAudioProcessor::getLastEngineStatus() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return lastEngineStatus;
}

void OneShotForgeAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("promptText", getCurrentPrompt(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void OneShotForgeAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            const auto savedPrompt = tree.getProperty("promptText").toString();
            if (savedPrompt.isNotEmpty())
                setCurrentPrompt(savedPrompt);
            apvts.replaceState(tree);
            historyRevision.fetch_add(1);
            requestRenderFromCurrentDsp();
        }
    }
}

juce::AudioProcessorEditor* OneShotForgeAudioProcessor::createEditor()
{
    return new OneShotForgeAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OneShotForgeAudioProcessor();
}
