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
        "soundType", "Type de son", juce::StringArray { "Kick", "Snare", "Hi-Hat", "Synth", "Vocal", "Bass" }, 0));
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
        "startFreqHz", "Attaque Pitch", juce::NormalisableRange<float>(110.0f, 460.0f, 1.0f), 240.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "endFreqHz", "Sub Fondamental", juce::NormalisableRange<float>(32.0f, 78.0f, 0.05f), 50.0f));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "pitchDecayMs", "Pitch Decay", 14, 160, 38));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "bodyDecayMs", "Body Decay", 90, 1150, 255));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "transientClickGain", "Click Transitoire", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.54f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "transientToneHz", "Timbre Click", juce::NormalisableRange<float>(900.0f, 6500.0f, 50.0f), 3200.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "driveAmount", "Drive Saturation", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.34f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "subHarmonicBoost", "Sub Harmonique", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.32f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lowpassCutoffHz", "Filtre Passe-Bas", juce::NormalisableRange<float>(450.0f, 16000.0f, 50.0f), 7800.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "punchBoostDb", "Punch 105 Hz", juce::NormalisableRange<float>(0.0f, 9.0f, 0.5f), 3.5f));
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
        initReq.prompt, initReq.genre, initReq.durationMs, initReq.lockedKeyIndex);
    aiBaselineDspParams = cachedDspParams;
    auto initialResult = onnxEngine.renderFromDspParams(initReq.prompt, initReq.genre, cachedDspParams, onnxEngine.isModelLoaded());
    commitRenderedResult(initialResult, false);
}

OneShotForgeAudioProcessor::~OneShotForgeAudioProcessor()
{
    workerPool.removeAllJobs(true, 2000);
}

void OneShotForgeAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
    playheadSample = 0;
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
        playheadSample = 0;
        isPlayingSample = true;
    }

    // 2. Déclenchement MIDI (Channel Rack / Piano Roll FL Studio)
    for (const auto metadata : midiMessages)
    {
        if (metadata.getMessage().isNoteOn())
        {
            playheadSample = 0;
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
        playheadSample = 0;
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

    for (int i = 0; i < numOutSamples; ++i)
    {
        if (loopOn)
        {
            loopSampleAccumulator += 1.0;
            if (loopSampleAccumulator >= samplesPerBeat)
            {
                loopSampleAccumulator -= samplesPerBeat;
                playheadSample = 0;
                isPlayingSample = true;
            }
        }

        if (isPlayingSample)
        {
            for (int ch = 0; ch < channels; ++ch)
                buffer.setSample(ch, i, localBuf->getSample(ch, playheadSample));

            ++playheadSample;
            if (playheadSample >= totalSampleLen)
            {
                isPlayingSample = false;
                playheadSample = 0;
            }
        }
    }

    playingFlag.store(isPlayingSample);
    playheadProgress.store(isPlayingSample
        ? static_cast<float>(playheadSample) / static_cast<float>(totalSampleLen)
        : 0.0f);
}

void OneShotForgeAudioProcessor::commitRenderedResult(const KickRenderResult& result, bool autoPlay)
{
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        activeBuffer = result.buffer;
        lastEngineStatus = result.statusMessage;
    }
    lastPeakDb.store(result.peakDb);
    lastRmsDb.store(result.rmsDb);
    if (autoPlay)
        manualTriggerRequested.store(true);
}

void OneShotForgeAudioProcessor::requestGenerateFromPrompt(const juce::String& prompt,
                                                           const juce::String& genre,
                                                           int durationMs,
                                                           int lockedKeyIndex)
{
    setCurrentPrompt(prompt);
    const uint64_t myJobId = ++jobSequenceId;
    generatingFlag.store(true);

    workerPool.addJob(new GenerationJob(myJobId, [this, myJobId, prompt, genre, durationMs, lockedKeyIndex]() {
        auto parsed = PromptConditioner::parsePromptToDsp(prompt, genre, durationMs, lockedKeyIndex);
        auto result = onnxEngine.renderFromDspParams(prompt, genre, parsed, true);

        if (myJobId == jobSequenceId.load())
        {
            {
                const juce::SpinLock::ScopedLockType lock(stateLock);
                cachedDspParams = parsed;
                aiBaselineDspParams = parsed;
            }
            applyDspParamsToApvts(parsed);
            commitRenderedResult(result, true);
            generatingFlag.store(false);
        }
    }), true);
}

void OneShotForgeAudioProcessor::requestRenderFromCurrentDsp()
{
    const uint64_t myJobId = ++jobSequenceId;
    const auto dsp = readDspParamsFromApvts();
    const auto promptCopy = getCurrentPrompt();
    const int genreIdx = juce::roundToInt(apvts.getRawParameterValue("genreIndex")->load());
    const auto& genres = PromptConditioner::getGenres();
    const juce::String genre = genres[static_cast<size_t>(juce::jlimit(0, static_cast<int>(genres.size()) - 1, genreIdx))];

    workerPool.addJob(new GenerationJob(myJobId, [this, myJobId, promptCopy, genre, dsp]() {
        auto result = onnxEngine.renderFromDspParams(promptCopy, genre, dsp, false);
        if (myJobId == jobSequenceId.load())
        {
            {
                const juce::SpinLock::ScopedLockType lock(stateLock);
                cachedDspParams = dsp;
            }
            commitRenderedResult(result, false);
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
    applyDspParamsToApvts(baseline);
    requestRenderFromCurrentDsp();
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

void OneShotForgeAudioProcessor::applyDspParamsToApvts(const KickDspParams& p)
{
    auto setParam = [this](const juce::String& id, float rawValue) {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(rawValue));
    };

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
