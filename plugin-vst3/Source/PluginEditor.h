#pragma once

#include "PluginProcessor.h"
#include "StudioLookAndFeel.h"
#include "WaveformComponent.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

class DragToFlButton : public juce::TextButton
{
public:
    explicit DragToFlButton(std::function<void()> onStartDrag)
        : juce::TextButton("Glisser-Deposer vers FL Studio"),
          startDragCallback(std::move(onStartDrag))
    {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragTriggered = false;
        juce::TextButton::mouseDown(e);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!dragTriggered && e.getDistanceFromDragStart() > 4)
        {
            dragTriggered = true;
            if (startDragCallback)
                startDragCallback();
        }
    }

private:
    std::function<void()> startDragCallback;
    bool dragTriggered = false;
};

class OneShotForgeAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         public juce::DragAndDropContainer,
                                         private juce::AudioProcessorValueTreeState::Listener,
                                         private juce::Timer
{
public:
    explicit OneShotForgeAudioProcessorEditor(OneShotForgeAudioProcessor&);
    ~OneShotForgeAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void timerCallback() override;

    void updateSoundTypeDropdown();
    void applyPreset(int presetIndex);
    void refreshOscilloscope();
    void refreshHistoryComboBox();
    void triggerExternalDragToFlStudio();
    void chooseAndLoadOnnxModel();
    void chooseAndExportWav();
    void chooseAndExportMp3();

    OneShotForgeAudioProcessor& audioProcessor;
    StudioLookAndFeel studioLookAndFeel;

    // Top bar
    juce::Label brandLabel;
    juce::TextButton drumsTabButton { "Drums" };
    juce::TextButton melodicTabButton { "Melodies" };
    juce::ComboBox soundTypeBox;
    juce::ComboBox genreBox;
    juce::ComboBox keyLockBox;
    juce::Slider durationSlider;
    juce::Label durationLabel { {}, "Duree (ms)" };

    // V.0 Scope Notice
    juce::Label v0NoticeLabel;

    // Prompt, Presets & ONNX Controls
    juce::TextEditor promptEditor;
    juce::TextButton generateButton { "Generer le One-Shot" };
    juce::TextButton loadOnnxButton { "Charger .onnx" };
    std::array<juce::TextButton, 5> presetButtons;
    juce::Label statusLabel;

    // Oscilloscope
    WaveformComponent waveformView;

    // Transport + BPM slider directly under Loop button + Export/Drag
    juce::TextButton playButton { "Ecouter One-Shot" };
    juce::TextButton loopButton { "Boucle 4 Temps" };
    juce::Slider loopBpmSlider;
    juce::Label loopBpmLabel { {}, "Tempo (BPM)" };
    DragToFlButton dragToFlButton;
    juce::TextButton exportWavButton { "Exporter WAV 24-bit" };
    juce::TextButton exportMp3Button { "Exporter MP3 320k" };

    // Historique de session & comparateur A/B
    juce::Label historyLabel { {}, "Historique (A/B)" };
    juce::TextButton prevHistoryButton { "< Prec." };
    juce::ComboBox historyBox;
    juce::TextButton nextHistoryButton { "Suiv. >" };

    // 10 DSP Sliders + Tail Shape + Reset
    struct DspControl
    {
        juce::String paramId;
        juce::String title;
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::array<DspControl, 10> dspControls;
    juce::ComboBox tailShapeBox;
    juce::Label tailShapeLabel { {}, "Courbe Tail" };
    juce::TextButton resetAiButton { "Retablir preset IA" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyLockAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> durationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> loopBpmAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tailShapeAttachment;
    std::unique_ptr<juce::FileChooser> fileChooser;

    bool updatingFromKeyLock = false;
    bool updatingHistoryBox = false;
    uint64_t lastSyncedHistoryRevision = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OneShotForgeAudioProcessorEditor)
};
