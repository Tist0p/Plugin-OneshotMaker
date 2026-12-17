#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

class OneShotForgeAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         public juce::DragAndDropContainer
{
public:
    explicit OneShotForgeAudioProcessorEditor(OneShotForgeAudioProcessor&);
    ~OneShotForgeAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void startExternalDragToFlStudio();

    OneShotForgeAudioProcessor& audioProcessor;
    juce::WebBrowserComponent webView;
    juce::TextButton dragToFlButton { "Glisser-Deposer WAV vers FL Studio" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OneShotForgeAudioProcessorEditor)
};
