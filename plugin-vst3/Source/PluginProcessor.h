#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "OnnxAudioEngine.h"

class OneShotForgeAudioProcessor : public juce::AudioProcessor
{
public:
    OneShotForgeAudioProcessor();
    ~OneShotForgeAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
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

    void triggerNewGeneration(const KickGenerationRequest& req);
    juce::File exportCurrentTempWav(const juce::String& name);

private:
    OnnxAudioEngine onnxEngine;
    juce::AudioBuffer<float> activeSampleBuffer;
    juce::CriticalSection sampleLock;

    bool isPlayingSample = false;
    int playheadPosition = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OneShotForgeAudioProcessor)
};
