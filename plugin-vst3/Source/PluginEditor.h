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

class VerticalModeToggleButton : public juce::Component
{
public:
    explicit VerticalModeToggleButton(std::function<void(bool)> onToggled)
        : toggleCallback(std::move(onToggled))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip("Basculer entre termes techniques (Pro) et controles contextuels (Style)");
    }

    void setStyleMode(bool isStyle)
    {
        if (styleMode != isStyle)
        {
            styleMode = isStyle;
            repaint();
        }
    }

    bool isStyleMode() const noexcept { return styleMode; }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float labelH = 13.0f;
        const float pillW = 16.0f;
        const float pillH = juce::jmax(22.0f, bounds.getHeight() - labelH - 3.0f);
        const float pillX = (bounds.getWidth() - pillW) * 0.5f;
        const float pillY = 1.0f;
        const juce::Rectangle<float> pill(pillX, pillY, pillW, pillH);

        const juce::Colour orange { 0xffff8c24 };
        const juce::Colour dark   { 0xff111419 };

        if (styleMode)
        {
            g.setColour(orange);
            g.fillRoundedRectangle(pill, pillW * 0.5f);
            g.setColour(juce::Colours::white.withAlpha(0.28f));
            g.drawRoundedRectangle(pill.reduced(0.5f), pillW * 0.5f, 1.0f);
        }
        else
        {
            g.setColour(dark);
            g.fillRoundedRectangle(pill, pillW * 0.5f);
            g.setColour(orange.withAlpha(0.92f));
            g.drawRoundedRectangle(pill.reduced(0.75f), pillW * 0.5f, 1.5f);
        }

        const float thumbSize = pillW - 5.0f;
        const float thumbX = pillX + (pillW - thumbSize) * 0.5f;
        const float thumbY = styleMode ? (pill.getBottom() - thumbSize - 2.5f) : (pill.getY() + 2.5f);
        g.setColour(styleMode ? dark : orange);
        g.fillEllipse(thumbX, thumbY, thumbSize, thumbSize);

        g.setColour(orange);
        g.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
        g.drawText(styleMode ? "Style" : "Pro",
                   juce::Rectangle<float>(0.0f, pill.getBottom() + 2.0f, bounds.getWidth(), labelH),
                   juce::Justification::centred,
                   false);
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        styleMode = !styleMode;
        repaint();
        if (toggleCallback)
            toggleCallback(styleMode);
    }

private:
    std::function<void(bool)> toggleCallback;
    bool styleMode = false;
};

class StarRatingBar : public juce::Component
{
public:
    explicit StarRatingBar(std::function<void(int)> onStarClicked)
        : clickCallback(std::move(onStarClicked))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setRating(int newRating)
    {
        const int clamped = juce::jlimit(0, 5, newRating);
        if (rating != clamped)
        {
            rating = clamped;
            repaint();
        }
    }

    int getRating() const noexcept { return rating; }

    void paint(juce::Graphics& g) override
    {
        const int starCount = 5;
        const float cellW = static_cast<float>(getWidth()) / static_cast<float>(starCount);
        const float h = static_cast<float>(getHeight());
        const int displayRating = (hoverStar > 0) ? hoverStar : rating;

        for (int i = 0; i < starCount; ++i)
        {
            const float cx = (static_cast<float>(i) + 0.5f) * cellW;
            const float cy = h * 0.5f;
            const float outerR = juce::jmin(cellW, h) * 0.40f;
            const float innerR = outerR * 0.44f;

            juce::Path star;
            for (int p = 0; p < 10; ++p)
            {
                const float angle = juce::MathConstants<float>::pi * (-0.5f + static_cast<float>(p) * 0.2f);
                const float r = (p % 2 == 0) ? outerR : innerR;
                const float px = cx + r * std::cos(angle);
                const float py = cy + r * std::sin(angle);
                if (p == 0)
                    star.startNewSubPath(px, py);
                else
                    star.lineTo(px, py);
            }
            star.closeSubPath();

            const bool filled = (i + 1) <= displayRating;
            if (filled)
            {
                g.setColour(juce::Colour(0xffff8c24));
                g.fillPath(star);
            }
            else
            {
                g.setColour(juce::Colour(0xff232832));
                g.fillPath(star);
                g.setColour(juce::Colour(0xff6f7887));
                g.strokePath(star, juce::PathStrokeType(1.2f));
            }
        }
    }

    void mouseMove(const juce::MouseEvent& e) override { updateHover(e.x); }
    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoverStar != 0)
        {
            hoverStar = 0;
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const int clicked = starIndexAtX(e.x);
        if (clicked >= 1 && clicked <= 5)
        {
            setRating(clicked);
            if (clickCallback)
                clickCallback(clicked);
        }
    }

private:
    int starIndexAtX(int x) const
    {
        if (getWidth() <= 0)
            return 0;
        const int idx = (x * 5) / getWidth() + 1;
        return juce::jlimit(1, 5, idx);
    }

    void updateHover(int x)
    {
        const int nextHover = starIndexAtX(x);
        if (hoverStar != nextHover)
        {
            hoverStar = nextHover;
            repaint();
        }
    }

    std::function<void(int)> clickCallback;
    int rating = 0;
    int hoverStar = 0;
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
    void updateDspControlLabels();
    void applyRandomPrompt();
    void refreshOscilloscope();
    void refreshHistoryComboBox();
    void refreshFeedbackUi();
    void triggerExternalDragToFlStudio();
    void chooseAndLoadOnnxModel();
    void chooseAndExportWav();
    void chooseAndExportMp3();

    OneShotForgeAudioProcessor& audioProcessor;
    StudioLookAndFeel studioLookAndFeel;

    // Top bar
    VerticalModeToggleButton uiModeToggle;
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

    // Prompt, Random & ONNX Controls
    juce::TextEditor promptEditor;
    juce::TextButton generateButton { "Generer le One-Shot" };
    juce::TextButton randomPromptButton { "Random" };
    juce::TextButton loadOnnxButton { "Charger .onnx" };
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

    // Historique de session & comparateur A/B + Notation /5
    juce::Label historyLabel { {}, "Historique (A/B)" };
    juce::TextButton prevHistoryButton { "< Prec." };
    juce::ComboBox historyBox;
    juce::TextButton nextHistoryButton { "Suiv. >" };
    StarRatingBar starRatingBar;
    juce::TextButton submitFeedbackButton { "Submit" };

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
    bool updatingSoundTypeUi = false;
    bool simpleStyleMode = false;
    uint64_t lastSyncedHistoryRevision = 0;
    uint64_t randomPromptCounter = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OneShotForgeAudioProcessorEditor)
};
