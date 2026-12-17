#include "PluginProcessor.h"
#include "PluginEditor.h"

OneShotForgeAudioProcessor::OneShotForgeAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    KickGenerationRequest initialReq;
    initialReq.prompt = "Kick techno sec";
    initialReq.genre = "Techno";
    initialReq.durationMs = 360;
    activeSampleBuffer = onnxEngine.generateKickOneShot(initialReq);
}

void OneShotForgeAudioProcessor::prepareToPlay(double, int)
{
    playheadPosition = 0;
    isPlayingSample = false;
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

    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            playheadPosition = 0;
            isPlayingSample = true;
        }
    }

    const juce::ScopedLock sl(sampleLock);
    if (!isPlayingSample || activeSampleBuffer.getNumSamples() == 0)
        return;

    const int numOutSamples = buffer.getNumSamples();
    const int totalSampleLen = activeSampleBuffer.getNumSamples();
    const int channels = juce::jmin(buffer.getNumChannels(), activeSampleBuffer.getNumChannels());

    int samplesToCopy = juce::jmin(numOutSamples, totalSampleLen - playheadPosition);
    if (samplesToCopy > 0)
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            buffer.copyFrom(ch, 0, activeSampleBuffer, ch, playheadPosition, samplesToCopy);
        }
        playheadPosition += samplesToCopy;
    }

    if (playheadPosition >= totalSampleLen)
    {
        isPlayingSample = false;
        playheadPosition = 0;
    }
}

void OneShotForgeAudioProcessor::triggerNewGeneration(const KickGenerationRequest& req)
{
    auto rendered = onnxEngine.generateKickOneShot(req);
    const juce::ScopedLock sl(sampleLock);
    activeSampleBuffer = std::move(rendered);
    playheadPosition = 0;
}

juce::File OneShotForgeAudioProcessor::exportCurrentTempWav(const juce::String& name)
{
    const juce::ScopedLock sl(sampleLock);
    return onnxEngine.writeTempWavForDragDrop(activeSampleBuffer, name);
}

void OneShotForgeAudioProcessor::getStateInformation(juce::MemoryBlock&) {}
void OneShotForgeAudioProcessor::setStateInformation(const void*, int) {}

juce::AudioProcessorEditor* OneShotForgeAudioProcessor::createEditor()
{
    return new OneShotForgeAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OneShotForgeAudioProcessor();
}
