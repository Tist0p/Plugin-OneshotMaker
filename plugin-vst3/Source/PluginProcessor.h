#pragma once

#include "AudioPostChain.h"
#include "FeedbackStore.h"
#include "OnnxAudioEngine.h"
#include "PromptConditioner.h"
#include "SampleHistory.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <deque>
#include <memory>

class OneShotForgeAudioProcessor : public juce::AudioProcessor
{
public:
    OneShotForgeAudioProcessor();
    ~OneShotForgeAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Actions déclenchées depuis l'éditeur (hors thread audio)
    void requestGenerateFromPrompt(const juce::String& prompt, const juce::String& genre,
                                   int durationMs, int lockedKeyIndex, int soundType = 0);
    void requestBatchGenerate(const juce::String& prompt, const juce::String& genre,
                              int durationMs, int lockedKeyIndex, int soundType = 0);
    int getBatchTakeCount() const;
    int getActiveBatchIndex() const noexcept { return activeBatchIndex.load(); }
    uint64_t getBatchRevision() const noexcept { return batchRevision.load(); }
    bool selectBatchTake(int index);
    void requestRenderFromCurrentDsp();
    void resetDspToAiBaseline();
    void triggerSingleAudition();

    // Verrouillage par paramètre (0..9 = faders DSP, 10 = tailShape)
    static constexpr int kNumLockableParams = 11;
    void setParamLocked(int index, bool locked);
    bool isParamLocked(int index) const noexcept;

    // Inversion (Reverse), Sortie Mono/Stéréo & Normalisation non destructives (-0.1 / -3 / -6 dB)
    void setReverseEnabled(bool enabled);
    bool isReverseEnabled() const noexcept { return reverseEnabled.load(); }
    void setStereoOutputEnabled(bool enabled);
    bool isStereoOutputEnabled() const noexcept { return stereoOutputEnabled.load(); }
    void setNormTargetDb(float targetDb);
    float getNormTargetDb() const noexcept { return normTargetDb.load(); }

    // Post-chain mastering: Trim/Fades/ZeroCross, ADSR, Oversampling 1x/2x/4x, Limiter/Clipper, Tempo Sync
    void setPostChainParams(const PostChainParams& params, bool rerender = true);
    PostChainParams getPostChainParams() const;
    PostChainMetrics getPostChainMetrics() const;
    std::array<float, AudioPostChain::kSpectrumBins> getSpectrumBins() const;
    void applyAutoTrimZeroCross();
    void resetTrimAndFades();

    // Theme mode (0 = Dark Matte, 1 = Light Lab)
    void setThemeMode(int mode) noexcept { themeMode.store(mode == 1 ? 1 : 0); }
    int getThemeMode() const noexcept { return themeMode.load(); }

    // Live metering & host telemetry (zero-alloc atomics written in processBlock)
    float getLivePeakL() const noexcept { return livePeakL.load(); }
    float getLivePeakR() const noexcept { return livePeakR.load(); }
    float getLiveRmsL() const noexcept { return liveRmsL.load(); }
    float getLiveRmsR() const noexcept { return liveRmsR.load(); }
    bool consumeLiveClipFlag() noexcept { return liveClipFlag.exchange(false); }
    float getHostBpm() const noexcept { return hostBpm.load(); }
    float getEffectiveBpm() const noexcept;
    float getCpuLoadPercent() const noexcept { return cpuLoadPct.load(); }

    // Undo / Redo (max 20 actions)
    void pushUndoSnapshot();
    bool undo();
    bool redo();
    bool canUndo() const;
    bool canRedo() const;
    uint64_t getUndoRevision() const noexcept { return undoRevision.load(); }

    // Macro Pad / XY (respecte les cadenas Lock)
    void applyXyMacro(const KickDspParams& baseParams, float normX, float normY);

    // Historique de session & comparateur A/B (sans ré-inférence)
    std::vector<SampleHistorySummary> getSampleHistorySummaries() const;
    uint64_t getActiveHistoryId() const;
    uint64_t getHistoryRevision() const noexcept { return historyRevision.load(); }
    bool recallHistoryEntry(uint64_t id);
    bool stepHistory(int delta);
    bool isSuppressingDspRerender() const noexcept { return suppressDspRerender.load(); }

    void setActiveSampleRating(int rating);
    bool submitActiveSampleFeedback(int rating);
    int getActiveSampleRating() const;
    bool isActiveSampleFeedbackSubmitted() const;

    bool loadOnnxModelFile(const juce::File& file);
    bool isOnnxModelLoaded() const noexcept { return onnxEngine.isModelLoaded(); }
    bool isMultiInstrumentOnnxLoaded() const noexcept { return onnxEngine.isMultiInstrumentLoaded(); }
    juce::String getLoadedOnnxModelName() const { return onnxEngine.getLoadedModelName(); }

    juce::File exportCurrentTempWav();
    juce::File exportCurrentTempDragFile();
    juce::String getFormattedExportBaseName() const;
    void setFilenameTemplate(const juce::String& tmpl);
    juce::String getFilenameTemplate() const;
    void setDragExportFormatMp3(bool asMp3);
    bool isDragExportFormatMp3() const noexcept { return dragExportAsMp3.load(); }
    bool exportCurrentWavTo(const juce::File& targetFile, int bitDepth = 24);
    bool exportCurrentMp3To(const juce::File& targetFile, int bitrateKbps = 320);

    // Lecture état pour l'oscilloscope & l'éditeur
    std::vector<float> getWaveformBins(int numBins) const;
    float getPlayheadProgress() const noexcept { return playheadProgress.load(); }
    bool isCurrentlyPlaying() const noexcept { return playingFlag.load(); }
    bool isGeneratingAsync() const noexcept { return generatingFlag.load(); }
    float getLastPeakDb() const noexcept { return lastPeakDb.load(); }
    float getLastRmsDb() const noexcept { return lastRmsDb.load(); }

    KickDspParams getActiveDspParams() const;
    juce::String getCurrentPrompt() const;
    void setCurrentPrompt(const juce::String& p);
    juce::String getCurrentVocalText() const;
    void setCurrentVocalText(const juce::String& t);
    juce::String getLastEngineStatus() const;

private:
    struct UndoSnapshot
    {
        KickDspParams dsp;
        bool reverse = false;
        float normDb = -0.1f;
        bool stereo = true;
    };

    static constexpr size_t kMaxUndoSteps = 20;

    std::shared_ptr<const juce::AudioBuffer<float>> applyPostTransformToBuffer(
        const juce::AudioBuffer<float>& src, bool reverse, float targetPeakDb, bool stereoOutput,
        float& outPeakDb, float& outRmsDb, PostChainMetrics* outMetrics = nullptr,
        std::array<float, AudioPostChain::kSpectrumBins>* outSpectrum = nullptr) const;
    void refreshPostProcessedBuffer(bool autoPlay);
    KickDspParams mergeDspWithLocks(const KickDspParams& incoming, const KickDspParams& current) const;
    void applyUndoSnapshot(const UndoSnapshot& snap);

    void applyDspParamsToApvts(const KickDspParams& params, int genreIndexOverride = -1, int soundTypeOverride = -1);
    void applyDspParamsToApvtsSafe(const KickDspParams& params, int genreIndexOverride = -1, int soundTypeOverride = -1);
    KickDspParams readDspParamsFromApvts() const;
    void commitRenderedResult(const KickRenderResult& result,
                              bool autoPlay,
                              bool pushToHistory,
                              const juce::String& promptUsed,
                              const juce::String& genreUsed,
                              const KickDspParams& dspUsed,
                              const KickDspParams& aiBaselineUsed,
                              int soundTypeUsed = 0);

    juce::AudioProcessorValueTreeState apvts;
    OnnxAudioEngine onnxEngine;
    juce::ThreadPool workerPool { 1 };

    mutable juce::SpinLock stateLock;
    std::shared_ptr<const juce::AudioBuffer<float>> rawRenderedBuffer;
    std::shared_ptr<const juce::AudioBuffer<float>> activeBuffer;
    std::vector<float> activeRawOnnxMono;
    SampleHistoryStore sampleHistory;
    uint64_t activeHistoryId = 0;

    std::deque<UndoSnapshot> undoStack;
    std::deque<UndoSnapshot> redoStack;
    std::array<std::atomic<bool>, kNumLockableParams> paramLocks {};
    std::atomic<bool> reverseEnabled { false };
    std::atomic<bool> stereoOutputEnabled { true };
    std::atomic<float> normTargetDb { -0.1f };
    std::atomic<int> themeMode { 0 };
    std::atomic<uint64_t> undoRevision { 0 };
    PostChainParams postChainParams;
    PostChainMetrics lastPostMetrics;
    std::array<float, AudioPostChain::kSpectrumBins> cachedSpectrum {};

    juce::String currentPrompt {
        "Kick techno industriel tres sec et percutant, sub propre a 50Hz, attaque claquante et saturation analogique."
    };
    juce::String currentVocalText;
    juce::String currentGenre { "Techno" };
    juce::String lastEngineStatus { "Synthèse DSP locale prête" };
    KickDspParams cachedDspParams;
    KickDspParams aiBaselineDspParams;

    // État thread audio (strictement atomique / sans allocation)
    double currentSampleRate = 44100.0;
    bool isPlayingSample = false;
    double playheadPos = 0.0;
    double loopSampleAccumulator = 0.0;
    int loopStepIndex = 0;
    float currentTriggerGain = 1.0f;
    int currentLoopSemitones = 0;
    bool prevLoopEnabled = false;

    std::atomic<bool> manualTriggerRequested { false };
    std::atomic<bool> playingFlag { false };
    std::atomic<bool> generatingFlag { false };
    std::atomic<bool> suppressDspRerender { false };
    std::atomic<float> playheadProgress { 0.0f };
    std::atomic<float> lastPeakDb { -0.4f };
    std::atomic<float> lastRmsDb { -9.5f };
    std::atomic<float> livePeakL { 0.0f };
    std::atomic<float> livePeakR { 0.0f };
    std::atomic<float> liveRmsL { 0.0f };
    std::atomic<float> liveRmsR { 0.0f };
    std::atomic<bool> liveClipFlag { false };
    std::atomic<float> hostBpm { 0.0f };
    std::atomic<float> cpuLoadPct { 0.0f };
    std::atomic<uint64_t> jobSequenceId { 0 };
    std::atomic<uint64_t> generationVariationSeed { 0 };
    std::atomic<uint64_t> historyRevision { 0 };
    std::atomic<int> activeSoundType { 0 };
    std::atomic<int> lastMidiNote { -1 };
    std::shared_ptr<std::atomic<bool>> aliveFlag { std::make_shared<std::atomic<bool>>(true) };

    struct BatchTakeEntry
    {
        uint64_t seed = 0;
        int soundType = 0;
        juce::String category;
        juce::String genre;
        juce::String prompt;
        KickDspParams dsp;
        KickDspParams aiBaseline;
        std::shared_ptr<const juce::AudioBuffer<float>> rawBuffer;
        std::vector<float> rawOnnxMono;
        float peakDb = -0.1f;
        float rmsDb = -10.0f;
    };

    std::vector<BatchTakeEntry> batchTakes;
    juce::String currentBatchId;
    std::atomic<int> activeBatchIndex { -1 };
    std::atomic<uint64_t> batchRevision { 0 };
    juce::String filenameTemplate { "{sound}_{genre}_{key}_{bpm}_{date}" };
    std::atomic<bool> dragExportAsMp3 { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OneShotForgeAudioProcessor)
};
