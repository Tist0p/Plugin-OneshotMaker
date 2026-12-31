#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>
#include <cstdint>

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

struct LoopStepEntry
{
    uint8_t step;
    float gain;
    int8_t semitones;
};

bool lookupLoopStep(int soundType, int step, float& outGain, int& outSemitones) noexcept
{
    static constexpr LoopStepEntry kKick[] = {
        { 0, 0.95f, 0 }, { 4, 0.92f, 0 }, { 8, 0.95f, 0 }, { 12, 0.92f, 0 }
    };
    static constexpr LoopStepEntry kSnare[] = {
        { 4, 0.96f, 0 }, { 12, 0.94f, 0 }
    };
    static constexpr LoopStepEntry kHiHat[] = {
        { 0, 0.92f, 0 }, { 2, 0.56f, 0 }, { 4, 0.88f, 0 }, { 6, 0.58f, 0 },
        { 8, 0.92f, 0 }, { 10, 0.56f, 0 }, { 12, 0.88f, 0 }, { 14, 0.72f, 0 }
    };
    static constexpr LoopStepEntry kOpenHat[] = {
        { 2, 0.86f, 0 }, { 6, 0.82f, 0 }, { 10, 0.88f, 0 }, { 14, 0.82f, 0 }
    };
    static constexpr LoopStepEntry kTom[] = {
        { 0, 0.94f, 0 }, { 6, 0.76f, 2 }, { 10, 0.84f, -2 }, { 14, 0.74f, 0 }
    };
    static constexpr LoopStepEntry kBass[] = {
        { 0, 0.95f, 0 }, { 3, 0.82f, 0 }, { 6, 0.90f, 3 },
        { 10, 0.86f, 5 }, { 12, 0.92f, 0 }, { 14, 0.80f, -2 }
    };
    static constexpr LoopStepEntry kArp[] = {
        { 0, 0.90f, 0 }, { 2, 0.78f, 3 }, { 4, 0.84f, 7 }, { 6, 0.82f, 12 },
        { 8, 0.88f, 7 }, { 10, 0.76f, 5 }, { 12, 0.82f, 3 }, { 14, 0.74f, 0 }
    };
    static constexpr LoopStepEntry kMelody[] = {
        { 0, 0.90f, 0 }, { 4, 0.84f, 3 }, { 8, 0.88f, 7 }, { 12, 0.82f, 5 }
    };

    const LoopStepEntry* ptr = kKick;
    size_t count = sizeof(kKick) / sizeof(kKick[0]);
    switch (soundType)
    {
        case 1:
        case 24:
        case 28: ptr = kSnare;   count = sizeof(kSnare) / sizeof(kSnare[0]); break;
        case 2:
        case 25: ptr = kHiHat;   count = sizeof(kHiHat) / sizeof(kHiHat[0]); break;
        case 6:
        case 27: ptr = kOpenHat; count = sizeof(kOpenHat) / sizeof(kOpenHat[0]); break;
        case 7:  ptr = kTom;     count = sizeof(kTom) / sizeof(kTom[0]); break;
        case 5:
        case 20:
        case 29:
        case 30:
        case 31:
        case 32:
        case 33: ptr = kBass;    count = sizeof(kBass) / sizeof(kBass[0]); break;
        case 3:
        case 8:
        case 10:
        case 12:
        case 13:
        case 19:
        case 22:
        case 34:
        case 35:
        case 40:
        case 41:
        case 42: ptr = kArp;     count = sizeof(kArp) / sizeof(kArp[0]); break;
        case 9:
        case 11:
        case 14:
        case 16:
        case 21:
        case 36:
        case 37:
        case 38:
        case 39:
        case 43: ptr = kMelody;  count = sizeof(kMelody) / sizeof(kMelody[0]); break;
        case 18:
        {
            static constexpr LoopStepEntry kPad[] = { { 0, 0.88f, 0 }, { 8, 0.82f, 5 } };
            ptr = kPad; count = 2; break;
        }
        case 4:
        case 23:
        {
            static constexpr LoopStepEntry kVocal[] = { { 0, 0.94f, 0 } };
            ptr = kVocal; count = 1; break;
        }
        case 15:
        case 26:
        case 44:
        case 45:
        case 46:
        case 47:
        case 48:
        case 49:
        case 50:
        case 51:
        case 54:
        case 56:
        case 57:
        case 58:
        {
            static constexpr LoopStepEntry kRiser[] = { { 0, 0.90f, 0 } };
            ptr = kRiser; count = 1; break;
        }
        case 17:
        case 52:
        case 53:
        case 55:
        case 59:
        {
            static constexpr LoopStepEntry kTexture[] = { { 0, 0.84f, 0 }, { 8, 0.78f, 0 } };
            ptr = kTexture; count = 2; break;
        }
        default: break;
    }

    for (size_t i = 0; i < count; ++i)
    {
        if (static_cast<int>(ptr[i].step) == step)
        {
            outGain = ptr[i].gain;
            outSemitones = static_cast<int>(ptr[i].semitones);
            return true;
        }
    }
    return false;
}

float snapNormTargetDb(float db) noexcept
{
    if (db <= -4.5f) return -6.0f;
    if (db <= -1.5f) return -3.0f;
    return -0.1f;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout OneShotForgeAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "category", "Categorie", juce::StringArray { "Drums", "Basse", "Cordes", "Vent", "Claviers", "Synth", "Vocals", "VFX" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "soundType", "Type de son",
        juce::StringArray { "Kick", "Snare", "Hi-Hat", "Synth Lead", "Vocal (EN)", "Bass", "OpenHat", "Tom",
                            "Bell", "Flute traversiere", "Harpe", "Violon", "Piano", "Guitare", "Accordeon",
                            "Riser", "Trompette", "Noise / Texture", "Synth Pad", "Synth Stab",
                            "Synth Acid 303", "Synth Brass", "Pluck", "Vocal (FR)",
                            "Clap", "Shaker", "Crash", "Ride", "Cowbell",
                            "808 Sub", "808 Spinz", "Reese Bass", "Contrebasse", "FM Growl Bass",
                            "Koto", "Banjo", "Violoncelle",
                            "Saxophone", "Flute de pan", "Ocarina",
                            "Rhodes", "Marimba", "Vibraphone",
                            "Vocal Chop / Choir",
                            "Downlifter / Fall", "Impact / Boom", "Sub Drop", "Whoosh",
                            "Braam", "Glitch / Stutter", "Laser / Zap", "Tape Stop",
                            "Vinyl Crackle", "Ambience / Drone", "Alarm / Siren", "Radio Static",
                            "Camera Shutter", "Heartbeat", "Thunder / Storm", "Rain / Water Drop" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "vocalGender", "Genre de voix", juce::StringArray { "Femme", "Homme" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocalFormantShift", "Formant Voix", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.05f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "vocalMelodyMode", "Prosodie Voix",
        juce::StringArray { "Parle", "Montant", "Descendant", "Arche", "Trap Chop", "Ad-lib" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "genreIndex", "Genre", 0, static_cast<int>(PromptConditioner::getGenres().size()) - 1, 0));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "lockedKeyIndex", "Tonalite Sub", 0, static_cast<int>(PromptConditioner::getMusicalKeys().size()) - 1, 0));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "durationMs", "Duree One-Shot", 150, 3500, 360));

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
        "bodyDecayMs", "Body Decay", 90, 3200, 252));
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
    for (auto& lockFlag : paramLocks)
        lockFlag.store(false);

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
    loopStepIndex = 0;
    currentTriggerGain = 1.0f;
    currentLoopSemitones = 0;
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
    const double blockStartTicks = juce::Time::getHighResolutionTicks();
    buffer.clear();

    const int numOutSamples = buffer.getNumSamples();
    const int st = activeSoundType.load();

    // 0. Host DAW tempo detection (zero allocation)
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpmOpt = pos->getBpm())
            {
                const float hb = static_cast<float>(*bpmOpt);
                if (hb >= 40.0f && hb <= 240.0f)
                    hostBpm.store(hb);
            }
        }
    }

    // 1. Déclenchement manuel depuis l'UI (bouton Écouter / clic oscilloscope)
    if (manualTriggerRequested.exchange(false))
    {
        lastMidiNote.store(-1);
        currentTriggerGain = 1.0f;
        currentLoopSemitones = 0;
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
            currentTriggerGain = 1.0f;
            currentLoopSemitones = 0;
            playheadPos = 0.0;
            isPlayingSample = true;
        }
    }

    // 3. Séquenceur boucle contextuelle 16 pas (1 mesure 4/4) piloté par loopBpm (60-180 BPM)
    const bool loopOn = apvts.getRawParameterValue("loopEnabled")->load() >= 0.5f;
    const float bpm = juce::jlimit(60.0f, 180.0f, apvts.getRawParameterValue("loopBpm")->load());
    const double samplesPerSixteenth = (currentSampleRate * 60.0) / (static_cast<double>(bpm) * 4.0);

    if (loopOn && !prevLoopEnabled)
    {
        lastMidiNote.store(-1);
        loopSampleAccumulator = 0.0;
        loopStepIndex = 0;
        float g = 1.0f;
        int semi = 0;
        if (lookupLoopStep(st, 0, g, semi))
        {
            currentTriggerGain = g;
            currentLoopSemitones = semi;
            playheadPos = 0.0;
            isPlayingSample = true;
        }
        else
        {
            isPlayingSample = false;
        }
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
        livePeakL.store(0.0f);
        livePeakR.store(0.0f);
        liveRmsL.store(0.0f);
        liveRmsR.store(0.0f);
        playingFlag.store(false);
        playheadProgress.store(0.0f);
        return;
    }

    const int totalSampleLen = localBuf->getNumSamples();
    const int channels = juce::jmin(buffer.getNumChannels(), localBuf->getNumChannels());
    const double baseStep = 44100.0 / currentSampleRate;
    const int midiNote = lastMidiNote.load();
    const bool isPitchTracked = (st == 3 || st == 4 || st == 5 || (st >= 8 && st <= 14) || st == 16
                              || (st >= 18 && st <= 23) || (st >= 29 && st <= 43));
    const bool isBassPitch = (st == 5 || (st >= 29 && st <= 33));
    const int keyIdx = juce::roundToInt(apvts.getRawParameterValue("lockedKeyIndex")->load());
    const int refNote = isBassPitch ? ((keyIdx > 0) ? (23 + keyIdx) : 36)
                                    : ((keyIdx > 0) ? (47 + keyIdx) : 60);

    for (int i = 0; i < numOutSamples; ++i)
    {
        if (loopOn)
        {
            loopSampleAccumulator += 1.0;
            if (loopSampleAccumulator >= samplesPerSixteenth)
            {
                loopSampleAccumulator -= samplesPerSixteenth;
                loopStepIndex = (loopStepIndex + 1) % 16;
                float g = 1.0f;
                int semi = 0;
                if (lookupLoopStep(st, loopStepIndex, g, semi))
                {
                    currentTriggerGain = g;
                    currentLoopSemitones = semi;
                    playheadPos = 0.0;
                    isPlayingSample = true;
                }
            }
        }

        if (isPlayingSample)
        {
            double playbackStep = baseStep;
            if (isPitchTracked && midiNote >= 0)
            {
                const int semis = juce::jlimit(-24, 24, midiNote - refNote);
                playbackStep *= std::pow(2.0, static_cast<double>(semis) / 12.0);
            }
            else if (loopOn && currentLoopSemitones != 0)
            {
                playbackStep *= std::pow(2.0, static_cast<double>(currentLoopSemitones) / 12.0);
            }

            const int idx0 = static_cast<int>(playheadPos);
            if (idx0 >= 0 && idx0 < totalSampleLen)
            {
                const int idx1 = juce::jmin(idx0 + 1, totalSampleLen - 1);
                const float frac = static_cast<float>(playheadPos - static_cast<double>(idx0));
                const float gain = loopOn ? currentTriggerGain : 1.0f;
                for (int ch = 0; ch < channels; ++ch)
                {
                    const float s0 = localBuf->getSample(ch, idx0);
                    const float s1 = localBuf->getSample(ch, idx1);
                    buffer.setSample(ch, i, (s0 + frac * (s1 - s0)) * gain);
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

    // 4. Zero-alloc live stereo Peak/RMS/Clip telemetry
    float peakL = 0.0f;
    float peakR = 0.0f;
    double sqL = 0.0;
    double sqR = 0.0;
    if (numOutSamples > 0 && buffer.getNumChannels() > 0)
    {
        const float* outL = buffer.getReadPointer(0);
        const float* outR = buffer.getNumChannels() > 1 ? buffer.getReadPointer(1) : outL;
        for (int i = 0; i < numOutSamples; ++i)
        {
            const float l = outL[i];
            const float r = outR[i];
            const float al = std::abs(l);
            const float ar = std::abs(r);
            if (al > peakL) peakL = al;
            if (ar > peakR) peakR = ar;
            sqL += static_cast<double>(l) * l;
            sqR += static_cast<double>(r) * r;
        }
        const float invN = 1.0f / static_cast<float>(numOutSamples);
        livePeakL.store(peakL);
        livePeakR.store(peakR);
        liveRmsL.store(std::sqrt(static_cast<float>(sqL) * invN));
        liveRmsR.store(std::sqrt(static_cast<float>(sqR) * invN));
        if (peakL >= 0.999f || peakR >= 0.999f)
            liveClipFlag.store(true);
    }

    const double elapsedSec = juce::Time::highResolutionTicksToSeconds(
        juce::Time::getHighResolutionTicks() - blockStartTicks);
    const double blockSec = static_cast<double>(juce::jmax(1, numOutSamples)) / juce::jmax(8000.0, currentSampleRate);
    const float cpuInst = juce::jlimit(0.0f, 100.0f, static_cast<float>((elapsedSec / blockSec) * 100.0));
    const float prevCpu = cpuLoadPct.load();
    cpuLoadPct.store(prevCpu * 0.85f + cpuInst * 0.15f);

    playingFlag.store(isPlayingSample);
    playheadProgress.store(isPlayingSample
        ? static_cast<float>(playheadPos / static_cast<double>(totalSampleLen))
        : 0.0f);
}

std::shared_ptr<const juce::AudioBuffer<float>> OneShotForgeAudioProcessor::applyPostTransformToBuffer(
    const juce::AudioBuffer<float>& src, bool reverse, float targetPeakDb, bool stereoOutput,
    float& outPeakDb, float& outRmsDb, PostChainMetrics* outMetrics,
    std::array<float, AudioPostChain::kSpectrumBins>* outSpectrum) const
{
    PostChainParams pc;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        pc = postChainParams;
    }
    pc.tempoBpm = getEffectiveBpm();

    PostChainMetrics metrics;
    auto dst = AudioPostChain::process(src, 44100.0, reverse, snapNormTargetDb(targetPeakDb),
                                       stereoOutput, pc, metrics);
    outPeakDb = metrics.peakDb;
    outRmsDb = metrics.rmsDb;
    if (outMetrics != nullptr)
        *outMetrics = metrics;
    if (outSpectrum != nullptr && dst != nullptr && dst->getNumSamples() > 0)
        AudioPostChain::computeSpectrumBins(*dst, 44100.0, *outSpectrum);
    return dst;
}

void OneShotForgeAudioProcessor::refreshPostProcessedBuffer(bool autoPlay)
{
    std::shared_ptr<const juce::AudioBuffer<float>> rawCopy;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        rawCopy = rawRenderedBuffer;
    }
    if (!rawCopy)
        return;

    float peakDb = -0.1f;
    float rmsDb = -10.0f;
    PostChainMetrics metrics;
    std::array<float, AudioPostChain::kSpectrumBins> spec {};
    auto transformed = applyPostTransformToBuffer(
        *rawCopy, reverseEnabled.load(), normTargetDb.load(), stereoOutputEnabled.load(),
        peakDb, rmsDb, &metrics, &spec);

    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        activeBuffer = transformed;
        lastPostMetrics = metrics;
        cachedSpectrum = spec;
        if (activeHistoryId > 0)
            sampleHistory.updateEntryRender(activeHistoryId, cachedDspParams, rawCopy, peakDb, rmsDb);
    }
    lastPeakDb.store(peakDb);
    lastRmsDb.store(rmsDb);
    historyRevision.fetch_add(1);
    if (autoPlay)
        manualTriggerRequested.store(true);
}

void OneShotForgeAudioProcessor::setPostChainParams(const PostChainParams& params, bool rerender)
{
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        postChainParams = params;
        postChainParams.trimStartNorm = juce::jlimit(0.0f, 0.92f, postChainParams.trimStartNorm);
        postChainParams.trimEndNorm = juce::jlimit(postChainParams.trimStartNorm + 0.04f, 1.0f, postChainParams.trimEndNorm);
        postChainParams.fadeInMs = juce::jlimit(0.0f, 120.0f, postChainParams.fadeInMs);
        postChainParams.fadeOutMs = juce::jlimit(0.0f, 250.0f, postChainParams.fadeOutMs);
        postChainParams.adsrAttackMs = juce::jlimit(0.0f, 600.0f, postChainParams.adsrAttackMs);
        postChainParams.adsrDecayMs = juce::jlimit(5.0f, 1500.0f, postChainParams.adsrDecayMs);
        postChainParams.adsrSustain = juce::jlimit(0.0f, 1.0f, postChainParams.adsrSustain);
        postChainParams.adsrReleaseMs = juce::jlimit(5.0f, 1500.0f, postChainParams.adsrReleaseMs);
        postChainParams.adsrCurveMode = juce::jlimit(0, 2, postChainParams.adsrCurveMode);
        postChainParams.clipperDrive = juce::jlimit(0.0f, 1.0f, postChainParams.clipperDrive);
        postChainParams.tempoSyncDiv = juce::jlimit(0, 5, postChainParams.tempoSyncDiv);
        if (postChainParams.oversamplingFactor >= 4) postChainParams.oversamplingFactor = 4;
        else if (postChainParams.oversamplingFactor >= 2) postChainParams.oversamplingFactor = 2;
        else postChainParams.oversamplingFactor = 1;
        if (postChainParams.limiterCeilingDb <= -0.65f) postChainParams.limiterCeilingDb = -1.0f;
        else if (postChainParams.limiterCeilingDb <= -0.2f) postChainParams.limiterCeilingDb = -0.3f;
        else postChainParams.limiterCeilingDb = -0.1f;
    }
    if (rerender)
        refreshPostProcessedBuffer(false);
}

PostChainParams OneShotForgeAudioProcessor::getPostChainParams() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return postChainParams;
}

PostChainMetrics OneShotForgeAudioProcessor::getPostChainMetrics() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return lastPostMetrics;
}

std::array<float, AudioPostChain::kSpectrumBins> OneShotForgeAudioProcessor::getSpectrumBins() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return cachedSpectrum;
}

void OneShotForgeAudioProcessor::applyAutoTrimZeroCross()
{
    std::shared_ptr<const juce::AudioBuffer<float>> rawCopy;
    PostChainParams pc;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        rawCopy = rawRenderedBuffer;
        pc = postChainParams;
    }
    if (!rawCopy || rawCopy->getNumSamples() < 64)
        return;

    float sNorm = 0.0f;
    float eNorm = 1.0f;
    AudioPostChain::detectAutoTrimBounds(*rawCopy, true, sNorm, eNorm, -52.0f);
    if (reverseEnabled.load())
    {
        const float rs = 1.0f - eNorm;
        const float re = 1.0f - sNorm;
        sNorm = rs;
        eNorm = re;
    }
    pc.autoTrimSilence = false;
    pc.zeroCrossSnap = true;
    pc.trimStartNorm = sNorm;
    pc.trimEndNorm = eNorm;
    setPostChainParams(pc, true);
}

void OneShotForgeAudioProcessor::resetTrimAndFades()
{
    PostChainParams defaults;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        defaults.tempoBpm = postChainParams.tempoBpm;
    }
    reverseEnabled.store(false);
    setPostChainParams(defaults, true);
}

float OneShotForgeAudioProcessor::getEffectiveBpm() const noexcept
{
    const float hb = hostBpm.load();
    if (hb >= 40.0f && hb <= 240.0f)
        return hb;
    if (auto* p = apvts.getRawParameterValue("loopBpm"))
        return juce::jlimit(60.0f, 180.0f, p->load());
    return 128.0f;
}

void OneShotForgeAudioProcessor::setParamLocked(int index, bool locked)
{
    if (index >= 0 && index < kNumLockableParams)
        paramLocks[static_cast<size_t>(index)].store(locked);
}

bool OneShotForgeAudioProcessor::isParamLocked(int index) const noexcept
{
    if (index >= 0 && index < kNumLockableParams)
        return paramLocks[static_cast<size_t>(index)].load();
    return false;
}

KickDspParams OneShotForgeAudioProcessor::mergeDspWithLocks(const KickDspParams& incoming, const KickDspParams& current) const
{
    KickDspParams m = incoming;
    if (isParamLocked(0)) m.startFreqHz = current.startFreqHz;
    if (isParamLocked(1)) { m.endFreqHz = current.endFreqHz; m.lockedKeyIndex = current.lockedKeyIndex; }
    if (isParamLocked(2)) m.pitchDecayMs = current.pitchDecayMs;
    if (isParamLocked(3)) m.bodyDecayMs = current.bodyDecayMs;
    if (isParamLocked(4)) m.transientClickGain = current.transientClickGain;
    if (isParamLocked(5)) m.transientToneHz = current.transientToneHz;
    if (isParamLocked(6)) m.driveAmount = current.driveAmount;
    if (isParamLocked(7)) m.subHarmonicBoost = current.subHarmonicBoost;
    if (isParamLocked(8)) m.lowpassCutoffHz = current.lowpassCutoffHz;
    if (isParamLocked(9)) m.punchBoostDb = current.punchBoostDb;
    if (isParamLocked(10)) m.tailShape = current.tailShape;
    return m;
}

void OneShotForgeAudioProcessor::setReverseEnabled(bool enabled)
{
    if (reverseEnabled.load() == enabled)
        return;
    pushUndoSnapshot();
    reverseEnabled.store(enabled);
    refreshPostProcessedBuffer(true);
}

void OneShotForgeAudioProcessor::setStereoOutputEnabled(bool enabled)
{
    if (stereoOutputEnabled.load() == enabled)
        return;
    pushUndoSnapshot();
    stereoOutputEnabled.store(enabled);
    refreshPostProcessedBuffer(false);
    undoRevision.fetch_add(1);
}

void OneShotForgeAudioProcessor::setNormTargetDb(float targetDb)
{
    const float snapped = snapNormTargetDb(targetDb);
    if (std::abs(normTargetDb.load() - snapped) < 0.05f)
        return;
    pushUndoSnapshot();
    normTargetDb.store(snapped);
    refreshPostProcessedBuffer(false);
}

void OneShotForgeAudioProcessor::pushUndoSnapshot()
{
    UndoSnapshot snap;
    snap.dsp = readDspParamsFromApvts();
    snap.reverse = reverseEnabled.load();
    snap.normDb = normTargetDb.load();
    snap.stereo = stereoOutputEnabled.load();

    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        undoStack.push_back(snap);
        while (undoStack.size() > kMaxUndoSteps)
            undoStack.pop_front();
        redoStack.clear();
    }
    undoRevision.fetch_add(1);
}

void OneShotForgeAudioProcessor::applyUndoSnapshot(const UndoSnapshot& snap)
{
    reverseEnabled.store(snap.reverse);
    stereoOutputEnabled.store(snap.stereo);
    normTargetDb.store(snapNormTargetDb(snap.normDb));
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        cachedDspParams = snap.dsp;
    }
    applyDspParamsToApvtsSafe(snap.dsp, -1, -1);
    requestRenderFromCurrentDsp();
    undoRevision.fetch_add(1);
}

bool OneShotForgeAudioProcessor::undo()
{
    const UndoSnapshot current { readDspParamsFromApvts(), reverseEnabled.load(), normTargetDb.load(), stereoOutputEnabled.load() };
    UndoSnapshot target;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        if (undoStack.empty())
            return false;
        redoStack.push_back(current);
        while (redoStack.size() > kMaxUndoSteps)
            redoStack.pop_front();
        target = undoStack.back();
        undoStack.pop_back();
    }
    applyUndoSnapshot(target);
    return true;
}

bool OneShotForgeAudioProcessor::redo()
{
    const UndoSnapshot current { readDspParamsFromApvts(), reverseEnabled.load(), normTargetDb.load(), stereoOutputEnabled.load() };
    UndoSnapshot target;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        if (redoStack.empty())
            return false;
        undoStack.push_back(current);
        while (undoStack.size() > kMaxUndoSteps)
            undoStack.pop_front();
        target = redoStack.back();
        redoStack.pop_back();
    }
    applyUndoSnapshot(target);
    return true;
}

bool OneShotForgeAudioProcessor::canUndo() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return !undoStack.empty();
}

bool OneShotForgeAudioProcessor::canRedo() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return !redoStack.empty();
}

void OneShotForgeAudioProcessor::applyXyMacro(const KickDspParams& baseParams, float normX, float normY)
{
    const KickDspParams current = readDspParamsFromApvts();
    const double dx = static_cast<double>(juce::jlimit(0.0f, 1.0f, normX) - 0.5f) * 2.0; // -1 (Sombre) .. +1 (Brillant)
    const double dy = static_cast<double>(juce::jlimit(0.0f, 1.0f, normY) - 0.5f) * 2.0; // -1 (Sec) .. +1 (Long)

    KickDspParams next = current;
    if (!isParamLocked(8))
        next.lowpassCutoffHz = juce::jlimit(280.0, 10000.0, std::round((baseParams.lowpassCutoffHz * std::pow(2.4, dx)) / 20.0) * 20.0);
    if (!isParamLocked(5))
        next.transientToneHz = juce::jlimit(650.0, 6500.0, std::round((baseParams.transientToneHz + dx * 1800.0) / 50.0) * 50.0);
    if (!isParamLocked(6))
        next.driveAmount = juce::jlimit(0.0, 1.0, baseParams.driveAmount + dx * 0.25);
    if (!isParamLocked(3))
        next.bodyDecayMs = juce::jlimit(90, 3200, juce::roundToInt(static_cast<double>(baseParams.bodyDecayMs) * std::pow(1.9, dy)));
    if (!isParamLocked(2))
        next.pitchDecayMs = juce::jlimit(14, 160, baseParams.pitchDecayMs + juce::roundToInt(dy * 35.0));
    if (!isParamLocked(7))
        next.subHarmonicBoost = juce::jlimit(0.0, 1.0, baseParams.subHarmonicBoost + dy * 0.22);

    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        cachedDspParams = next;
    }
    applyDspParamsToApvtsSafe(next, -1, -1);
    requestRenderFromCurrentDsp();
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
    float finalPeakDb = result.peakDb;
    float finalRmsDb = result.rmsDb;
    std::shared_ptr<const juce::AudioBuffer<float>> rawBuf = result.buffer;
    std::shared_ptr<const juce::AudioBuffer<float>> processedBuf = rawBuf;

    PostChainMetrics postMetrics;
    std::array<float, AudioPostChain::kSpectrumBins> spec {};
    if (rawBuf != nullptr && rawBuf->getNumSamples() > 0)
    {
        processedBuf = applyPostTransformToBuffer(
            *rawBuf, reverseEnabled.load(), normTargetDb.load(), stereoOutputEnabled.load(),
            finalPeakDb, finalRmsDb, &postMetrics, &spec);
    }

    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        rawRenderedBuffer = rawBuf;
        activeBuffer = processedBuf;
        lastPostMetrics = postMetrics;
        cachedSpectrum = spec;
        activeRawOnnxMono = result.rawOnnxMono;
        currentGenre = genreUsed;
        lastEngineStatus = result.statusMessage;

        if (pushToHistory && rawBuf != nullptr)
        {
            SampleHistoryEntry entry;
            entry.soundType = soundTypeUsed;
            entry.prompt = promptUsed;
            entry.genre = genreUsed;
            entry.dspParams = dspUsed;
            entry.aiBaselineDspParams = aiBaselineUsed;
            entry.buffer = rawBuf;
            entry.rawOnnxMono = result.rawOnnxMono;
            entry.peakDb = finalPeakDb;
            entry.rmsDb = finalRmsDb;
            entry.usedOnnxModel = result.usedOnnxModel;
            entry.statusMessage = result.statusMessage;
            activeHistoryId = sampleHistory.push(std::move(entry));
            historyRevision.fetch_add(1);
        }
        else if (!pushToHistory && activeHistoryId > 0 && rawBuf != nullptr)
        {
            if (sampleHistory.updateEntryRender(activeHistoryId, dspUsed, rawBuf, finalPeakDb, finalRmsDb))
                historyRevision.fetch_add(1);
        }
    }
    lastPeakDb.store(finalPeakDb);
    lastRmsDb.store(finalRmsDb);
    if (autoPlay)
        manualTriggerRequested.store(true);
}

void OneShotForgeAudioProcessor::requestGenerateFromPrompt(const juce::String& prompt,
                                                           const juce::String& genre,
                                                           int durationMs,
                                                           int lockedKeyIndex,
                                                           int soundType)
{
    pushUndoSnapshot();
    const KickDspParams currentDsp = readDspParamsFromApvts();
    setCurrentPrompt(prompt);
    activeSoundType.store(soundType);
    const uint64_t myJobId = ++jobSequenceId;
    const uint64_t varSeed = ++generationVariationSeed;
    generatingFlag.store(true);

    const auto vocalTextCopy = getCurrentVocalText();
    const auto pcCopy = getPostChainParams();
    int effectiveDurationMs = durationMs;
    if (pcCopy.tempoSyncDiv > 0)
    {
        const float synced = AudioPostChain::computeTempoSyncMs(pcCopy.tempoSyncDiv, getEffectiveBpm());
        if (synced >= 80.0f)
            effectiveDurationMs = juce::jlimit(120, 4500, juce::roundToInt(synced));
    }

    workerPool.addJob(new GenerationJob(myJobId, [this, myJobId, varSeed, prompt, vocalTextCopy, genre, effectiveDurationMs, lockedKeyIndex, soundType, currentDsp]() {
        if (myJobId != jobSequenceId.load())
            return;
        auto rawParsed = PromptConditioner::parsePromptToDsp(prompt, genre, effectiveDurationMs, lockedKeyIndex, soundType);
        rawParsed.vocalText = vocalTextCopy;
        rawParsed.vocalGender = currentDsp.vocalGender;
        rawParsed.vocalFormantShift = currentDsp.vocalFormantShift;
        rawParsed.vocalMelodyMode = currentDsp.vocalMelodyMode;
        auto parsed = mergeDspWithLocks(rawParsed, currentDsp);
        parsed.vocalText = vocalTextCopy;
        parsed.vocalGender = currentDsp.vocalGender;
        parsed.vocalFormantShift = currentDsp.vocalFormantShift;
        parsed.vocalMelodyMode = currentDsp.vocalMelodyMode;
        const bool tryOnnx = onnxEngine.supportsSoundType(soundType);
        auto result = onnxEngine.renderFromDspParams(prompt, genre, parsed, tryOnnx, varSeed, soundType);

        if (myJobId == jobSequenceId.load())
        {
            {
                const juce::SpinLock::ScopedLockType lock(stateLock);
                cachedDspParams = parsed;
                aiBaselineDspParams = rawParsed;
                batchTakes.clear();
            }
            activeBatchIndex.store(-1);
            batchRevision.fetch_add(1);
            applyDspParamsToApvtsSafe(parsed, -1, soundType);
            commitRenderedResult(result, true, true, prompt, genre, parsed, rawParsed, soundType);
            generatingFlag.store(false);
        }
    }), true);
}

void OneShotForgeAudioProcessor::requestBatchGenerate(const juce::String& prompt,
                                                      const juce::String& genre,
                                                      int durationMs,
                                                      int lockedKeyIndex,
                                                      int soundType)
{
    pushUndoSnapshot();
    const KickDspParams currentDsp = readDspParamsFromApvts();
    setCurrentPrompt(prompt);
    activeSoundType.store(soundType);
    const uint64_t myJobId = ++jobSequenceId;
    generatingFlag.store(true);
    const auto vocalTextCopy = getCurrentVocalText();
    const int catIdx = juce::roundToInt(apvts.getRawParameterValue("category")->load());
    static constexpr const char* kCatNames[8] = { "drums", "bass", "strings", "wind", "keys", "synth", "vocals", "vfx" };
    const juce::String catName(kCatNames[juce::jlimit(0, 7, catIdx)]);

    workerPool.addJob(new GenerationJob(myJobId, [this, myJobId, prompt, vocalTextCopy, genre, durationMs, lockedKeyIndex, soundType, catName, currentDsp]() {
        if (myJobId != jobSequenceId.load())
            return;

        auto rawBase = PromptConditioner::parsePromptToDsp(prompt, genre, durationMs, lockedKeyIndex, soundType);
        rawBase.vocalText = vocalTextCopy;
        rawBase.vocalGender = currentDsp.vocalGender;
        rawBase.vocalFormantShift = currentDsp.vocalFormantShift;
        rawBase.vocalMelodyMode = currentDsp.vocalMelodyMode;
        auto baseParsed = mergeDspWithLocks(rawBase, currentDsp);
        baseParsed.vocalText = vocalTextCopy;
        baseParsed.vocalGender = currentDsp.vocalGender;
        baseParsed.vocalFormantShift = currentDsp.vocalFormantShift;
        baseParsed.vocalMelodyMode = currentDsp.vocalMelodyMode;

        const bool tryOnnx = onnxEngine.supportsSoundType(soundType);
        std::vector<BatchTakeEntry> newTakes;
        newTakes.reserve(4);
        KickRenderResult firstResult;

        for (int i = 0; i < 4; ++i)
        {
            if (myJobId != jobSequenceId.load())
                return;
            const uint64_t seed = ++generationVariationSeed;
            KickDspParams vDsp = baseParsed;
            const double jFactor = static_cast<double>(i - 1.5);
            if (!isParamLocked(6))
                vDsp.driveAmount = juce::jlimit(0.02, 0.96, vDsp.driveAmount * (1.0 + jFactor * 0.08));
            if (!isParamLocked(8))
                vDsp.lowpassCutoffHz = juce::jlimit(320.0, 14000.0, vDsp.lowpassCutoffHz * (1.0 + jFactor * 0.07));

            auto res = onnxEngine.renderFromDspParams(prompt, genre, vDsp, tryOnnx, seed, soundType);
            if (i == 0)
                firstResult = res;

            BatchTakeEntry take;
            take.seed = seed;
            take.soundType = soundType;
            take.category = catName;
            take.genre = genre;
            take.prompt = prompt;
            take.dsp = vDsp;
            take.aiBaseline = rawBase;
            take.rawBuffer = res.buffer;
            take.rawOnnxMono = res.rawOnnxMono;
            take.peakDb = res.peakDb;
            take.rmsDb = res.rmsDb;
            newTakes.push_back(std::move(take));
        }

        if (myJobId == jobSequenceId.load() && !newTakes.empty())
        {
            const juce::String newBatchId = "batch_" + juce::String(juce::Time::getCurrentTime().toMilliseconds());
            const auto firstDsp = newTakes[0].dsp;
            {
                const juce::SpinLock::ScopedLockType lock(stateLock);
                batchTakes = std::move(newTakes);
                currentBatchId = newBatchId;
                cachedDspParams = firstDsp;
                aiBaselineDspParams = rawBase;
                lastEngineStatus = "Batch x4 pret - choisissez A/B/C/D pour sauvegarder votre preference IA";
            }
            activeBatchIndex.store(0);
            batchRevision.fetch_add(1);
            applyDspParamsToApvtsSafe(firstDsp, -1, soundType);
            commitRenderedResult(firstResult, true, true, prompt, genre, firstDsp, rawBase, soundType);
            generatingFlag.store(false);
        }
    }), true);
}

int OneShotForgeAudioProcessor::getBatchTakeCount() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return static_cast<int>(batchTakes.size());
}

bool OneShotForgeAudioProcessor::selectBatchTake(int index)
{
    BatchTakeEntry chosen;
    BatchPreferenceInput prefInput;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        if (index < 0 || static_cast<size_t>(index) >= batchTakes.size())
            return false;
        chosen = batchTakes[static_cast<size_t>(index)];
        rawRenderedBuffer = chosen.rawBuffer;
        activeRawOnnxMono = chosen.rawOnnxMono;
        cachedDspParams = chosen.dsp;
        aiBaselineDspParams = chosen.aiBaseline;
        currentPrompt = chosen.prompt;
        currentVocalText = chosen.dsp.vocalText;
        currentGenre = chosen.genre;

        prefInput.batchId = currentBatchId;
        prefInput.soundType = chosen.soundType;
        prefInput.category = chosen.category;
        prefInput.prompt = chosen.prompt;
        prefInput.vocalText = chosen.dsp.vocalText;
        prefInput.vocalGender = chosen.dsp.vocalGender;
        prefInput.vocalFormantShift = chosen.dsp.vocalFormantShift;
        prefInput.vocalMelodyMode = chosen.dsp.vocalMelodyMode;
        prefInput.genre = chosen.genre;
        prefInput.lockedKeyIndex = chosen.dsp.lockedKeyIndex;
        prefInput.chosenIndex = index;
        prefInput.chosenDspParams = chosen.dsp;
        for (const auto& t : batchTakes)
        {
            prefInput.candidateSeeds.push_back(t.seed);
            prefInput.candidatePeakDb.push_back(t.peakDb);
            prefInput.candidateRmsDb.push_back(t.rmsDb);
        }
    }

    activeBatchIndex.store(index);
    applyDspParamsToApvtsSafe(chosen.dsp, -1, chosen.soundType);
    refreshPostProcessedBuffer(true);
    const auto prefRes = FeedbackStore::recordBatchPreference(FeedbackStore::getDefaultFeedbackDirectory(), prefInput);
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        lastEngineStatus = prefRes.ok ? prefRes.message : ("Prise " + juce::String(index + 1) + " active");
    }
    batchRevision.fetch_add(1);
    return true;
}

void OneShotForgeAudioProcessor::requestRenderFromCurrentDsp()
{
    const uint64_t myJobId = ++jobSequenceId;
    auto dsp = readDspParamsFromApvts();
    dsp.vocalText = getCurrentVocalText();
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
    pushUndoSnapshot();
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
    }
    if (!found.has_value())
        return false;

    float finalPeakDb = found->peakDb;
    float finalRmsDb = found->rmsDb;
    PostChainMetrics postMetrics;
    std::array<float, AudioPostChain::kSpectrumBins> spec {};
    std::shared_ptr<const juce::AudioBuffer<float>> processedBuf = found->buffer;

    // Crucial: applyPostTransformToBuffer acquires stateLock internally, so it MUST
    // run outside the stateLock scope (juce::SpinLock is non-recursive).
    if (found->buffer != nullptr && found->buffer->getNumSamples() > 0)
    {
        processedBuf = applyPostTransformToBuffer(
            *found->buffer, reverseEnabled.load(), normTargetDb.load(), stereoOutputEnabled.load(),
            finalPeakDb, finalRmsDb, &postMetrics, &spec);
    }

    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        activeHistoryId = found->id;
        rawRenderedBuffer = found->buffer;
        activeBuffer = processedBuf;
        lastPostMetrics = postMetrics;
        cachedSpectrum = spec;
        activeRawOnnxMono = found->rawOnnxMono;
        cachedDspParams = found->dspParams;
        aiBaselineDspParams = found->aiBaselineDspParams;
        currentPrompt = found->prompt;
        currentVocalText = found->dspParams.vocalText;
        currentGenre = found->genre;
        lastEngineStatus = "Historique rappele : " + found->label;
    }

    ++jobSequenceId;
    activeSoundType.store(found->soundType);
    generatingFlag.store(false);
    lastPeakDb.store(finalPeakDb);
    lastRmsDb.store(finalRmsDb);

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
        if (nextIndex == currentIndex)
            return false;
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

juce::String OneShotForgeAudioProcessor::getFormattedExportBaseName() const
{
    const int catIdx = juce::roundToInt(apvts.getRawParameterValue("category")->load());
    static constexpr const char* kCatNames[8] = { "drums", "bass", "strings", "wind", "keys", "synth", "vocals", "vfx" };
    const juce::String catName(kCatNames[juce::jlimit(0, 7, catIdx)]);
    const int st = activeSoundType.load();
    const juce::String soundName = FeedbackStore::soundTypeToName(st);
    const int keyIdx = juce::roundToInt(apvts.getRawParameterValue("lockedKeyIndex")->load());
    const auto& keys = PromptConditioner::getMusicalKeys();
    const juce::String keyLabel = (keyIdx > 0 && static_cast<size_t>(keyIdx) < keys.size())
        ? juce::String(keys[static_cast<size_t>(keyIdx)].id)
        : juce::String("free");
    const int bpm = juce::roundToInt(apvts.getRawParameterValue("loopBpm")->load());

    juce::String tmpl, genreCopy;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        tmpl = filenameTemplate;
        genreCopy = currentGenre;
    }
    return PromptConditioner::formatExportFilename(tmpl, catName, soundName, genreCopy, keyLabel, bpm, generationVariationSeed.load());
}

void OneShotForgeAudioProcessor::setFilenameTemplate(const juce::String& tmpl)
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    filenameTemplate = tmpl.trim().isNotEmpty() ? tmpl.trim() : juce::String("{sound}_{genre}_{key}_{bpm}_{date}");
}

juce::String OneShotForgeAudioProcessor::getFilenameTemplate() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return filenameTemplate;
}

void OneShotForgeAudioProcessor::setDragExportFormatMp3(bool asMp3)
{
    dragExportAsMp3.store(asMp3);
}

juce::File OneShotForgeAudioProcessor::exportCurrentTempWav()
{
    std::shared_ptr<const juce::AudioBuffer<float>> localBuf;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        localBuf = activeBuffer;
    }
    if (!localBuf)
        return {};
    return onnxEngine.writeTempFileForDragDrop(*localBuf, getFormattedExportBaseName(), false);
}

juce::File OneShotForgeAudioProcessor::exportCurrentTempDragFile()
{
    std::shared_ptr<const juce::AudioBuffer<float>> localBuf;
    {
        const juce::SpinLock::ScopedLockType lock(stateLock);
        localBuf = activeBuffer;
    }
    if (!localBuf)
        return {};
    return onnxEngine.writeTempFileForDragDrop(*localBuf, getFormattedExportBaseName(), dragExportAsMp3.load());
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
        int catIdx = 0; // Drums (0, 1, 2, 6, 7, 24..28)
        if (soundTypeOverride == 5 || (soundTypeOverride >= 29 && soundTypeOverride <= 33))
            catIdx = 1; // Basse
        else if (soundTypeOverride == 10 || soundTypeOverride == 11 || soundTypeOverride == 13
              || (soundTypeOverride >= 34 && soundTypeOverride <= 36))
            catIdx = 2; // Cordes
        else if (soundTypeOverride == 9 || soundTypeOverride == 14 || soundTypeOverride == 16
              || (soundTypeOverride >= 37 && soundTypeOverride <= 39))
            catIdx = 3; // Vent
        else if (soundTypeOverride == 8 || soundTypeOverride == 12 || soundTypeOverride == 22
              || (soundTypeOverride >= 40 && soundTypeOverride <= 42))
            catIdx = 4; // Claviers
        else if (soundTypeOverride == 3 || (soundTypeOverride >= 18 && soundTypeOverride <= 21))
            catIdx = 5; // Synth
        else if (soundTypeOverride == 4 || soundTypeOverride == 23 || soundTypeOverride == 43)
            catIdx = 6; // Vocals
        else if (soundTypeOverride == 15 || soundTypeOverride == 17
              || (soundTypeOverride >= 44 && soundTypeOverride <= 59))
            catIdx = 7; // VFX
        setParam("category", static_cast<float>(catIdx));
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
    setParam("vocalGender", static_cast<float>(juce::jlimit(0, 1, p.vocalGender)));
    setParam("vocalFormantShift", static_cast<float>(juce::jlimit(-1.0, 1.0, p.vocalFormantShift)));
    setParam("vocalMelodyMode", static_cast<float>(juce::jlimit(0, 5, p.vocalMelodyMode)));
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
    p.vocalGender = juce::jlimit(0, 1, juce::roundToInt(apvts.getRawParameterValue("vocalGender")->load()));
    p.vocalFormantShift = juce::jlimit(-1.0, 1.0, static_cast<double>(apvts.getRawParameterValue("vocalFormantShift")->load()));
    p.vocalMelodyMode = juce::jlimit(0, 5, juce::roundToInt(apvts.getRawParameterValue("vocalMelodyMode")->load()));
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

juce::String OneShotForgeAudioProcessor::getCurrentVocalText() const
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    return currentVocalText;
}

void OneShotForgeAudioProcessor::setCurrentVocalText(const juce::String& t)
{
    const juce::SpinLock::ScopedLockType lock(stateLock);
    currentVocalText = t;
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
    state.setProperty("vocalText", getCurrentVocalText(), nullptr);
    state.setProperty("filenameTemplate", getFilenameTemplate(), nullptr);
    state.setProperty("dragExportAsMp3", dragExportAsMp3.load(), nullptr);
    state.setProperty("reverseEnabled", reverseEnabled.load(), nullptr);
    state.setProperty("stereoOutputEnabled", stereoOutputEnabled.load(), nullptr);
    state.setProperty("normTargetDb", static_cast<double>(normTargetDb.load()), nullptr);
    state.setProperty("themeMode", themeMode.load(), nullptr);
    const auto pc = getPostChainParams();
    state.setProperty("pc_trimStart", static_cast<double>(pc.trimStartNorm), nullptr);
    state.setProperty("pc_trimEnd", static_cast<double>(pc.trimEndNorm), nullptr);
    state.setProperty("pc_fadeInMs", static_cast<double>(pc.fadeInMs), nullptr);
    state.setProperty("pc_fadeOutMs", static_cast<double>(pc.fadeOutMs), nullptr);
    state.setProperty("pc_zeroCross", pc.zeroCrossSnap, nullptr);
    state.setProperty("pc_adsrOn", pc.adsrEnabled, nullptr);
    state.setProperty("pc_adsrA", static_cast<double>(pc.adsrAttackMs), nullptr);
    state.setProperty("pc_adsrD", static_cast<double>(pc.adsrDecayMs), nullptr);
    state.setProperty("pc_adsrS", static_cast<double>(pc.adsrSustain), nullptr);
    state.setProperty("pc_adsrR", static_cast<double>(pc.adsrReleaseMs), nullptr);
    state.setProperty("pc_adsrCurve", pc.adsrCurveMode, nullptr);
    state.setProperty("pc_os", pc.oversamplingFactor, nullptr);
    state.setProperty("pc_drive", static_cast<double>(pc.clipperDrive), nullptr);
    state.setProperty("pc_ceil", static_cast<double>(pc.limiterCeilingDb), nullptr);
    state.setProperty("pc_hardClip", pc.limiterHardClip, nullptr);
    state.setProperty("pc_tempoSync", pc.tempoSyncDiv, nullptr);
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
            if (tree.hasProperty("vocalText"))
                setCurrentVocalText(tree.getProperty("vocalText").toString());
            if (tree.hasProperty("filenameTemplate"))
                setFilenameTemplate(tree.getProperty("filenameTemplate").toString());
            if (tree.hasProperty("dragExportAsMp3"))
                dragExportAsMp3.store(static_cast<bool>(tree.getProperty("dragExportAsMp3")));
            if (tree.hasProperty("reverseEnabled"))
                reverseEnabled.store(static_cast<bool>(tree.getProperty("reverseEnabled")));
            if (tree.hasProperty("stereoOutputEnabled"))
                stereoOutputEnabled.store(static_cast<bool>(tree.getProperty("stereoOutputEnabled")));
            if (tree.hasProperty("normTargetDb"))
                normTargetDb.store(snapNormTargetDb(static_cast<float>(static_cast<double>(tree.getProperty("normTargetDb")))));
            if (tree.hasProperty("themeMode"))
                setThemeMode(static_cast<int>(tree.getProperty("themeMode")));
            auto pc = getPostChainParams();
            if (tree.hasProperty("pc_trimStart")) pc.trimStartNorm = static_cast<float>(static_cast<double>(tree.getProperty("pc_trimStart")));
            if (tree.hasProperty("pc_trimEnd")) pc.trimEndNorm = static_cast<float>(static_cast<double>(tree.getProperty("pc_trimEnd")));
            if (tree.hasProperty("pc_fadeInMs")) pc.fadeInMs = static_cast<float>(static_cast<double>(tree.getProperty("pc_fadeInMs")));
            if (tree.hasProperty("pc_fadeOutMs")) pc.fadeOutMs = static_cast<float>(static_cast<double>(tree.getProperty("pc_fadeOutMs")));
            if (tree.hasProperty("pc_zeroCross")) pc.zeroCrossSnap = static_cast<bool>(tree.getProperty("pc_zeroCross"));
            if (tree.hasProperty("pc_adsrOn")) pc.adsrEnabled = static_cast<bool>(tree.getProperty("pc_adsrOn"));
            if (tree.hasProperty("pc_adsrA")) pc.adsrAttackMs = static_cast<float>(static_cast<double>(tree.getProperty("pc_adsrA")));
            if (tree.hasProperty("pc_adsrD")) pc.adsrDecayMs = static_cast<float>(static_cast<double>(tree.getProperty("pc_adsrD")));
            if (tree.hasProperty("pc_adsrS")) pc.adsrSustain = static_cast<float>(static_cast<double>(tree.getProperty("pc_adsrS")));
            if (tree.hasProperty("pc_adsrR")) pc.adsrReleaseMs = static_cast<float>(static_cast<double>(tree.getProperty("pc_adsrR")));
            if (tree.hasProperty("pc_adsrCurve")) pc.adsrCurveMode = static_cast<int>(tree.getProperty("pc_adsrCurve"));
            if (tree.hasProperty("pc_os")) pc.oversamplingFactor = static_cast<int>(tree.getProperty("pc_os"));
            if (tree.hasProperty("pc_drive")) pc.clipperDrive = static_cast<float>(static_cast<double>(tree.getProperty("pc_drive")));
            if (tree.hasProperty("pc_ceil")) pc.limiterCeilingDb = static_cast<float>(static_cast<double>(tree.getProperty("pc_ceil")));
            if (tree.hasProperty("pc_hardClip")) pc.limiterHardClip = static_cast<bool>(tree.getProperty("pc_hardClip"));
            if (tree.hasProperty("pc_tempoSync")) pc.tempoSyncDiv = static_cast<int>(tree.getProperty("pc_tempoSync"));
            setPostChainParams(pc, false);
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
