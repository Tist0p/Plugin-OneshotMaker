#include "PluginEditor.h"

namespace
{
const juce::Colour kBgCanvas     { 0xff121417 };
const juce::Colour kChassisBg    { 0xff181b20 };
const juce::Colour kHeaderBg     { 0xff1d2128 };
const juce::Colour kSurfaceDark  { 0xff111419 };
const juce::Colour kAccentOrange { 0xffff8c24 };
const juce::Colour kTextPrimary  { 0xffe6e9ef };
const juce::Colour kTextMuted    { 0xff9aa3b2 };

const std::array<const char*, 10> kDspIds = {
    "startFreqHz", "endFreqHz", "pitchDecayMs", "bodyDecayMs", "transientClickGain",
    "transientToneHz", "driveAmount", "subHarmonicBoost", "lowpassCutoffHz", "punchBoostDb"
};

const std::array<const char*, 10> kDspTitles = {
    "Attaque Pitch (Hz)", "Sub Fondamental (Hz)", "Pitch Decay (ms)", "Body Decay (ms)",
    "Click Transitoire", "Timbre Click (Hz)", "Drive Saturation", "Sub Harmonique",
    "Filtre Passe-Bas (Hz)", "Punch 105 Hz (dB)"
};

std::array<const char*, 10> getContextualStyleLabels(int soundType)
{
    switch (soundType)
    {
        case 1: // Snare
            return { "Tension", "Corps", "Snap", "Ressort", "Baguette",
                     "Timbre", "Grain", "Caisse", "Brillance", "Punch" };
        case 2: // Hi-Hat
        case 6: // OpenHat
            return { "Attaque", "Hauteur", "Morsure", "Ouverture", "Baguette",
                     "Bronze", "Saturation", "Cloche", "Air", "Presence" };
        case 5: // Bass
            return { "Morsure", "Note", "Glide", "Tenue", "Pluck",
                     "Caractere", "Drive", "Sub", "Brillance", "Coffre" };
        case 7: // Tom
            return { "Attaque", "Note", "Chute", "Resonance", "Mailloche",
                     "Peau", "Chaleur", "Fut", "Ouverture", "Impact" };
        default: // Kick
            return { "Attaque", "Sub", "Chute", "Tenue", "Clac",
                     "Grain", "Chaleur", "Rondeur", "Ouverture", "Frappe" };
    }
}
} // namespace

OneShotForgeAudioProcessorEditor::OneShotForgeAudioProcessorEditor(OneShotForgeAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      uiModeToggle([this](bool isStyle) {
          simpleStyleMode = isStyle;
          updateDspControlLabels();
      }),
      dragToFlButton([this] { triggerExternalDragToFlStudio(); }),
      starRatingBar([this](int star) {
          audioProcessor.setActiveSampleRating(star);
          refreshFeedbackUi();
      })
{
    setLookAndFeel(&studioLookAndFeel);
    auto& apvts = audioProcessor.getApvts();

    addAndMakeVisible(uiModeToggle);

    brandLabel.setText("OneShot Forge", juce::dontSendNotification);
    brandLabel.setJustificationType(juce::Justification::centredRight);
    brandLabel.setFont(juce::Font(juce::FontOptions(16.0f).withStyle("Bold")));
    brandLabel.setColour(juce::Label::textColourId, kTextPrimary);
    addAndMakeVisible(brandLabel);

    addAndMakeVisible(drumsTabButton);
    addAndMakeVisible(melodicTabButton);

    drumsTabButton.onClick = [this, &apvts]() {
        const int curType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
        if (curType == 3 || curType == 4 || curType == 5)
        {
            if (auto* st = apvts.getParameter("soundType"))
                st->setValueNotifyingHost(st->convertTo0to1(0.0f));
        }
        if (auto* cat = apvts.getParameter("category"))
            cat->setValueNotifyingHost(0.0f);
        updateSoundTypeDropdown();
    };

    melodicTabButton.onClick = [this, &apvts]() {
        const int curType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
        if (curType != 3 && curType != 4 && curType != 5)
        {
            if (auto* st = apvts.getParameter("soundType"))
                st->setValueNotifyingHost(st->convertTo0to1(5.0f)); // Bass activee par defaut en V.2
        }
        if (auto* cat = apvts.getParameter("category"))
            cat->setValueNotifyingHost(1.0f);
        updateSoundTypeDropdown();
    };

    addAndMakeVisible(soundTypeBox);
    soundTypeBox.onChange = [this, &apvts]() {
        if (updatingSoundTypeUi)
            return;
        const int id = soundTypeBox.getSelectedId();
        if (id > 0)
        {
            if (auto* param = apvts.getParameter("soundType"))
                param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(id - 1)));
        }
        const bool isDrums = juce::roundToInt(apvts.getRawParameterValue("category")->load()) == 0;
        const bool supported = (isDrums && (id == 1 || id == 2 || id == 3 || id == 7 || id == 8))
                            || (!isDrums && id == 6); // Bass (soundType 5)
        const bool wasVisible = v0NoticeLabel.isVisible();
        v0NoticeLabel.setVisible(!supported);
        generateButton.setEnabled(supported);
        randomPromptButton.setEnabled(supported);
        updateDspControlLabels();
        if (wasVisible != v0NoticeLabel.isVisible())
            resized();
    };
    updateSoundTypeDropdown();

    const auto& genres = PromptConditioner::getGenres();
    for (int i = 0; i < static_cast<int>(genres.size()); ++i)
        genreBox.addItem(genres[static_cast<size_t>(i)], i + 1);
    addAndMakeVisible(genreBox);
    genreAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "genreIndex", genreBox);

    const auto& keys = PromptConditioner::getMusicalKeys();
    for (int i = 0; i < static_cast<int>(keys.size()); ++i)
        keyLockBox.addItem(keys[static_cast<size_t>(i)].label, i + 1);
    addAndMakeVisible(keyLockBox);
    keyLockAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "lockedKeyIndex", keyLockBox);

    durationLabel.setColour(juce::Label::textColourId, kTextMuted);
    durationLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    addAndMakeVisible(durationLabel);

    durationSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    durationSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 22);
    addAndMakeVisible(durationSlider);
    durationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "durationMs", durationSlider);

    v0NoticeLabel.setText(
        "Synth et Vocal sont reportes a la V.2. Utilisez Bass (Melodies) ou Drums (Kick, Snare, Hi-Hat, OpenHat, Tom).",
        juce::dontSendNotification);
    v0NoticeLabel.setColour(juce::Label::textColourId, kAccentOrange);
    v0NoticeLabel.setFont(juce::Font(juce::FontOptions(12.5f)));
    v0NoticeLabel.setVisible(false);
    addChildComponent(v0NoticeLabel);

    promptEditor.setMultiLine(true);
    promptEditor.setReturnKeyStartsNewLine(false);
    promptEditor.setText(audioProcessor.getCurrentPrompt(), juce::dontSendNotification);
    promptEditor.onReturnKey = [this]() { generateButton.triggerClick(); };
    promptEditor.setColour(juce::TextEditor::backgroundColourId, kSurfaceDark);
    promptEditor.setColour(juce::TextEditor::textColourId, kTextPrimary);
    promptEditor.setColour(juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha(0.12f));
    promptEditor.setColour(juce::TextEditor::focusedOutlineColourId, kAccentOrange);
    promptEditor.onTextChange = [this]() { audioProcessor.setCurrentPrompt(promptEditor.getText()); };
    addAndMakeVisible(promptEditor);

    generateButton.setColour(juce::TextButton::buttonColourId, kAccentOrange);
    generateButton.setColour(juce::TextButton::textColourOffId, kSurfaceDark);
    addAndMakeVisible(generateButton);
    generateButton.onClick = [this, &apvts]() {
        const int gIdx = juce::roundToInt(apvts.getRawParameterValue("genreIndex")->load());
        const auto& gList = PromptConditioner::getGenres();
        const juce::String genre = gList[static_cast<size_t>(juce::jlimit(0, static_cast<int>(gList.size()) - 1, gIdx))];
        const int dur = juce::roundToInt(apvts.getRawParameterValue("durationMs")->load());
        const int keyIdx = juce::roundToInt(apvts.getRawParameterValue("lockedKeyIndex")->load());
        const int soundType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
        audioProcessor.requestGenerateFromPrompt(promptEditor.getText(), genre, dur, keyIdx, soundType);
    };

    loadOnnxButton.setColour(juce::TextButton::buttonColourId, kHeaderBg);
    loadOnnxButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(loadOnnxButton);
    loadOnnxButton.onClick = [this]() { chooseAndLoadOnnxModel(); };

    randomPromptButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1f242c));
    randomPromptButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    randomPromptButton.onClick = [this]() { applyRandomPrompt(); };
    addAndMakeVisible(randomPromptButton);

    statusLabel.setText(audioProcessor.getLastEngineStatus(), juce::dontSendNotification);
    statusLabel.setColour(juce::Label::textColourId, kTextMuted);
    statusLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    addAndMakeVisible(statusLabel);

    waveformView.setOnClickAudition([this]() { audioProcessor.triggerSingleAudition(); });
    addAndMakeVisible(waveformView);

    playButton.setColour(juce::TextButton::buttonColourId, kHeaderBg);
    playButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(playButton);
    playButton.onClick = [this]() { audioProcessor.triggerSingleAudition(); };

    loopButton.setClickingTogglesState(true);
    loopButton.setToggleState(apvts.getRawParameterValue("loopEnabled")->load() >= 0.5f, juce::dontSendNotification);
    loopButton.setColour(juce::TextButton::buttonColourId, kHeaderBg);
    loopButton.setColour(juce::TextButton::buttonOnColourId, kAccentOrange.withAlpha(0.28f));
    loopButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    loopButton.setColour(juce::TextButton::textColourOnId, kAccentOrange);
    addAndMakeVisible(loopButton);
    loopButton.onClick = [this, &apvts]() {
        if (auto* param = apvts.getParameter("loopEnabled"))
            param->setValueNotifyingHost(loopButton.getToggleState() ? 1.0f : 0.0f);
    };

    loopBpmLabel.setColour(juce::Label::textColourId, kTextMuted);
    loopBpmLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
    addAndMakeVisible(loopBpmLabel);

    loopBpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    loopBpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
    addAndMakeVisible(loopBpmSlider);
    loopBpmAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "loopBpm", loopBpmSlider);

    dragToFlButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff202631));
    dragToFlButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(dragToFlButton);

    exportWavButton.setColour(juce::TextButton::buttonColourId, kAccentOrange);
    exportWavButton.setColour(juce::TextButton::textColourOffId, kSurfaceDark);
    addAndMakeVisible(exportWavButton);
    exportWavButton.onClick = [this]() { chooseAndExportWav(); };

    exportMp3Button.setColour(juce::TextButton::buttonColourId, kHeaderBg);
    exportMp3Button.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(exportMp3Button);
    exportMp3Button.onClick = [this]() { chooseAndExportMp3(); };

    historyLabel.setColour(juce::Label::textColourId, kTextMuted);
    historyLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
    addAndMakeVisible(historyLabel);

    prevHistoryButton.setColour(juce::TextButton::buttonColourId, kHeaderBg);
    prevHistoryButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(prevHistoryButton);
    prevHistoryButton.onClick = [this]() { audioProcessor.stepHistory(-1); };

    nextHistoryButton.setColour(juce::TextButton::buttonColourId, kHeaderBg);
    nextHistoryButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(nextHistoryButton);
    nextHistoryButton.onClick = [this]() { audioProcessor.stepHistory(1); };

    addAndMakeVisible(historyBox);
    historyBox.onChange = [this]() {
        if (updatingHistoryBox)
            return;
        const int selectedId = historyBox.getSelectedId();
        if (selectedId > 0)
            audioProcessor.recallHistoryEntry(static_cast<uint64_t>(selectedId));
    };

    addAndMakeVisible(starRatingBar);
    submitFeedbackButton.setColour(juce::TextButton::buttonColourId, kHeaderBg);
    submitFeedbackButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    submitFeedbackButton.onClick = [this]() {
        const int rating = starRatingBar.getRating();
        audioProcessor.submitActiveSampleFeedback(rating);
        refreshFeedbackUi();
        statusLabel.setText(audioProcessor.getLastEngineStatus(), juce::dontSendNotification);
    };
    addAndMakeVisible(submitFeedbackButton);

    for (size_t i = 0; i < dspControls.size(); ++i)
    {
        auto& ctrl = dspControls[i];
        ctrl.paramId = kDspIds[i];
        ctrl.title = kDspTitles[i];

        ctrl.label.setText(ctrl.title, juce::dontSendNotification);
        ctrl.label.setColour(juce::Label::textColourId, kTextMuted);
        ctrl.label.setFont(juce::Font(juce::FontOptions(11.5f)));
        addAndMakeVisible(ctrl.label);

        ctrl.slider.setSliderStyle(juce::Slider::LinearHorizontal);
        ctrl.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 20);
        addAndMakeVisible(ctrl.slider);

        ctrl.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, ctrl.paramId, ctrl.slider);
    }

    tailShapeLabel.setColour(juce::Label::textColourId, kTextMuted);
    tailShapeLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    addAndMakeVisible(tailShapeLabel);

    tailShapeBox.addItemList({ "Tight", "Round", "Boomy", "Gated" }, 1);
    addAndMakeVisible(tailShapeBox);
    tailShapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "tailShape", tailShapeBox);

    resetAiButton.setColour(juce::TextButton::buttonColourId, kHeaderBg);
    resetAiButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(resetAiButton);
    resetAiButton.onClick = [this]() { audioProcessor.resetDspToAiBaseline(); };

    for (const char* id : kDspIds)
        apvts.addParameterListener(id, this);
    apvts.addParameterListener("durationMs", this);
    apvts.addParameterListener("tailShape", this);
    apvts.addParameterListener("lockedKeyIndex", this);
    apvts.addParameterListener("category", this);
    apvts.addParameterListener("soundType", this);

    refreshHistoryComboBox();
    lastSyncedHistoryRevision = audioProcessor.getHistoryRevision();
    updateDspControlLabels();
    refreshOscilloscope();
    startTimerHz(30);
    setSize(1100, 812);
}

OneShotForgeAudioProcessorEditor::~OneShotForgeAudioProcessorEditor()
{
    stopTimer();
    auto& apvts = audioProcessor.getApvts();
    for (const char* id : kDspIds)
        apvts.removeParameterListener(id, this);
    apvts.removeParameterListener("durationMs", this);
    apvts.removeParameterListener("tailShape", this);
    apvts.removeParameterListener("lockedKeyIndex", this);
    apvts.removeParameterListener("category", this);
    apvts.removeParameterListener("soundType", this);
    setLookAndFeel(nullptr);
}

void OneShotForgeAudioProcessorEditor::applyRandomPrompt()
{
    auto& apvts = audioProcessor.getApvts();
    const bool isDrums = juce::roundToInt(apvts.getRawParameterValue("category")->load()) == 0;
    const int curType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
    const int targetType = (isDrums || curType == 5) ? curType : 0;

    const uint64_t seed = static_cast<uint64_t>(juce::Time::getHighResolutionTicks())
                        ^ (++randomPromptCounter * 2654435761ull);
    const auto newPrompt = PromptConditioner::generateRandomPrompt(targetType, seed);
    promptEditor.setText(newPrompt, juce::dontSendNotification);
    audioProcessor.setCurrentPrompt(newPrompt);
}

void OneShotForgeAudioProcessorEditor::updateDspControlLabels()
{
    const int curType = juce::roundToInt(audioProcessor.getApvts().getRawParameterValue("soundType")->load());
    const auto styleLabels = getContextualStyleLabels(curType);
    for (size_t i = 0; i < dspControls.size(); ++i)
    {
        const juce::String text = simpleStyleMode ? juce::String(styleLabels[i]) : juce::String(kDspTitles[i]);
        dspControls[i].label.setText(text, juce::dontSendNotification);
        dspControls[i].label.setColour(juce::Label::textColourId, simpleStyleMode ? kAccentOrange.brighter(0.2f) : kTextMuted);
    }
    tailShapeLabel.setText(simpleStyleMode ? "Style Queue" : "Courbe Tail", juce::dontSendNotification);
    tailShapeLabel.setColour(juce::Label::textColourId, simpleStyleMode ? kAccentOrange.brighter(0.2f) : kTextMuted);
}

void OneShotForgeAudioProcessorEditor::updateSoundTypeDropdown()
{
    auto& apvts = audioProcessor.getApvts();
    const bool isDrums = juce::roundToInt(apvts.getRawParameterValue("category")->load()) == 0;
    const int currentSoundType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());

    auto styleTab = [](juce::TextButton& btn, bool active) {
        btn.setColour(juce::TextButton::buttonColourId, active ? kAccentOrange : kSurfaceDark);
        btn.setColour(juce::TextButton::textColourOffId, active ? kSurfaceDark : kTextMuted);
    };
    styleTab(drumsTabButton, isDrums);
    styleTab(melodicTabButton, !isDrums);

    updatingSoundTypeUi = true;
    soundTypeBox.clear(juce::dontSendNotification);

    const bool wasVisible = v0NoticeLabel.isVisible();
    if (isDrums)
    {
        soundTypeBox.addItem("Kick", 1);
        soundTypeBox.addItem("Snare", 2);
        soundTypeBox.addItem("Hi-Hat", 3);
        soundTypeBox.addItem("OpenHat", 7);
        soundTypeBox.addItem("Tom", 8);

        const bool validDrum = (currentSoundType == 0 || currentSoundType == 1
                             || currentSoundType == 2 || currentSoundType == 6
                             || currentSoundType == 7);
        const int targetId = validDrum ? (currentSoundType + 1) : 1;
        soundTypeBox.setSelectedId(targetId, juce::dontSendNotification);
        if (!validDrum)
        {
            if (auto* st = apvts.getParameter("soundType"))
                st->setValueNotifyingHost(st->convertTo0to1(0.0f));
        }

        v0NoticeLabel.setVisible(false);
        generateButton.setEnabled(true);
        randomPromptButton.setEnabled(true);
    }
    else
    {
        soundTypeBox.addItem("Bass", 6);
        soundTypeBox.addItem("Synth (V.2)", 4);
        soundTypeBox.addItem("Vocal (V.2)", 5);

        const bool validMelodic = (currentSoundType == 3 || currentSoundType == 4 || currentSoundType == 5);
        const int targetId = validMelodic ? (currentSoundType + 1) : 6;
        soundTypeBox.setSelectedId(targetId, juce::dontSendNotification);
        if (!validMelodic)
        {
            if (auto* st = apvts.getParameter("soundType"))
                st->setValueNotifyingHost(st->convertTo0to1(5.0f));
        }

        const bool bassActive = (targetId == 6);
        v0NoticeLabel.setVisible(!bassActive);
        generateButton.setEnabled(bassActive);
        randomPromptButton.setEnabled(bassActive);
    }
    updatingSoundTypeUi = false;
    updateDspControlLabels();

    if (wasVisible != v0NoticeLabel.isVisible())
        resized();
}

void OneShotForgeAudioProcessorEditor::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "category" || parameterID == "soundType")
    {
        if (!updatingSoundTypeUi)
        {
            juce::Component::SafePointer<OneShotForgeAudioProcessorEditor> safeThis(this);
            juce::MessageManager::callAsync([safeThis]() {
                if (safeThis != nullptr)
                    safeThis->updateSoundTypeDropdown();
            });
        }
        return;
    }

    if (audioProcessor.isSuppressingDspRerender() || updatingFromKeyLock)
        return;

    auto& apvts = audioProcessor.getApvts();
    if (parameterID == "lockedKeyIndex")
    {
        const int idx = juce::roundToInt(newValue);
        const auto& keys = PromptConditioner::getMusicalKeys();
        if (idx > 0 && idx < static_cast<int>(keys.size()))
        {
            const float targetHz = static_cast<float>(keys[static_cast<size_t>(idx)].freqHz);
            juce::Component::SafePointer<OneShotForgeAudioProcessorEditor> safeThis(this);
            juce::MessageManager::callAsync([safeThis, targetHz]() {
                if (safeThis == nullptr)
                    return;
                safeThis->updatingFromKeyLock = true;
                if (auto* endFreq = safeThis->audioProcessor.getApvts().getParameter("endFreqHz"))
                    endFreq->setValueNotifyingHost(endFreq->convertTo0to1(targetHz));
                safeThis->updatingFromKeyLock = false;
            });
        }
    }
    else if (parameterID == "endFreqHz" && !updatingFromKeyLock)
    {
        const int idx = juce::roundToInt(apvts.getRawParameterValue("lockedKeyIndex")->load());
        const auto& keys = PromptConditioner::getMusicalKeys();
        if (idx > 0 && idx < static_cast<int>(keys.size()))
        {
            if (std::abs(newValue - static_cast<float>(keys[static_cast<size_t>(idx)].freqHz)) > 0.1f)
            {
                juce::Component::SafePointer<OneShotForgeAudioProcessorEditor> safeThis(this);
                juce::MessageManager::callAsync([safeThis]() {
                    if (safeThis == nullptr)
                        return;
                    if (auto* keyParam = safeThis->audioProcessor.getApvts().getParameter("lockedKeyIndex"))
                        keyParam->setValueNotifyingHost(0.0f);
                });
            }
        }
    }

    audioProcessor.requestRenderFromCurrentDsp();
}

void OneShotForgeAudioProcessorEditor::refreshHistoryComboBox()
{
    const auto summaries = audioProcessor.getSampleHistorySummaries();
    updatingHistoryBox = true;
    historyBox.clear(juce::dontSendNotification);

    int activeIdx = -1;
    int selectedId = 0;
    for (size_t i = 0; i < summaries.size(); ++i)
    {
        const int itemId = static_cast<int>(summaries[i].id);
        juce::String itemText = summaries[i].label;
        if (summaries[i].userRating > 0)
            itemText << "  [" << summaries[i].userRating << "/5" << (summaries[i].feedbackSubmitted ? " OK" : "") << "]";
        historyBox.addItem(itemText, itemId);
        if (summaries[i].isActive)
        {
            activeIdx = static_cast<int>(i);
            selectedId = itemId;
        }
    }

    if (selectedId > 0)
        historyBox.setSelectedId(selectedId, juce::dontSendNotification);
    else if (!summaries.empty())
        historyBox.setSelectedItemIndex(0, juce::dontSendNotification);

    prevHistoryButton.setEnabled(activeIdx > 0);
    nextHistoryButton.setEnabled(activeIdx >= 0 && activeIdx + 1 < static_cast<int>(summaries.size()));

    const auto procPrompt = audioProcessor.getCurrentPrompt();
    if (!promptEditor.hasKeyboardFocus(true) && promptEditor.getText() != procPrompt)
        promptEditor.setText(procPrompt, juce::dontSendNotification);

    updatingHistoryBox = false;
    refreshFeedbackUi();
    updateSoundTypeDropdown();
}

void OneShotForgeAudioProcessorEditor::refreshFeedbackUi()
{
    const int rating = audioProcessor.getActiveSampleRating();
    const bool submitted = audioProcessor.isActiveSampleFeedbackSubmitted();

    starRatingBar.setRating(rating);
    submitFeedbackButton.setEnabled(rating >= 1 && rating <= 5);
    if (submitted)
    {
        submitFeedbackButton.setButtonText("Envoye ✓");
        submitFeedbackButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e3a2f));
        submitFeedbackButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff6ee7b7));
    }
    else if (rating >= 1)
    {
        submitFeedbackButton.setButtonText("Submit (" + juce::String(rating) + "/5)");
        submitFeedbackButton.setColour(juce::TextButton::buttonColourId, kAccentOrange);
        submitFeedbackButton.setColour(juce::TextButton::textColourOffId, kSurfaceDark);
    }
    else
    {
        submitFeedbackButton.setButtonText("Submit");
        submitFeedbackButton.setColour(juce::TextButton::buttonColourId, kHeaderBg);
        submitFeedbackButton.setColour(juce::TextButton::textColourOffId, kTextMuted);
    }
}

void OneShotForgeAudioProcessorEditor::timerCallback()
{
    const auto rev = audioProcessor.getHistoryRevision();
    if (rev != lastSyncedHistoryRevision)
    {
        lastSyncedHistoryRevision = rev;
        refreshHistoryComboBox();
    }

    const bool loopState = audioProcessor.getApvts().getRawParameterValue("loopEnabled")->load() >= 0.5f;
    if (loopButton.getToggleState() != loopState)
        loopButton.setToggleState(loopState, juce::dontSendNotification);

    waveformView.setPlayhead(audioProcessor.isCurrentlyPlaying(), audioProcessor.getPlayheadProgress());
    refreshOscilloscope();
    statusLabel.setText(
        audioProcessor.isGeneratingAsync()
            ? "Generation locale en cours..."
            : audioProcessor.getLastEngineStatus(),
        juce::dontSendNotification);
}

void OneShotForgeAudioProcessorEditor::refreshOscilloscope()
{
    const int dur = juce::roundToInt(audioProcessor.getApvts().getRawParameterValue("durationMs")->load());
    waveformView.setWaveformData(
        audioProcessor.getWaveformBins(160),
        dur,
        audioProcessor.getLastPeakDb(),
        audioProcessor.getLastRmsDb());
}

void OneShotForgeAudioProcessorEditor::triggerExternalDragToFlStudio()
{
    const auto wavFile = audioProcessor.exportCurrentTempWav();
    if (wavFile.existsAsFile())
    {
        statusLabel.setText("Glisser-deposer actif : " + wavFile.getFileName(), juce::dontSendNotification);
        performExternalDragDropOfFiles(juce::StringArray(wavFile.getFullPathName()), false, &dragToFlButton);
    }
}

void OneShotForgeAudioProcessorEditor::chooseAndLoadOnnxModel()
{
    fileChooser = std::make_unique<juce::FileChooser>(
        "Selectionner un modele audio local (.onnx)",
        juce::File::getSpecialLocation(juce::File::userHomeDirectory),
        "*.onnx");

    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser) {
            const auto file = chooser.getResult();
            if (file.existsAsFile())
            {
                audioProcessor.loadOnnxModelFile(file);
                statusLabel.setText(audioProcessor.getLastEngineStatus(), juce::dontSendNotification);
            }
        });
}

void OneShotForgeAudioProcessorEditor::chooseAndExportWav()
{
    const auto defaultName = audioProcessor.getActiveDspParams().suggestedFilename + ".wav";
    fileChooser = std::make_unique<juce::FileChooser>(
        "Exporter le One-Shot WAV (24-bit)",
        juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile(defaultName),
        "*.wav");

    fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser) {
            const auto target = chooser.getResult();
            if (target != juce::File())
            {
                if (audioProcessor.exportCurrentWavTo(target, 24))
                    statusLabel.setText("Exporte : " + target.getFileName(), juce::dontSendNotification);
            }
        });
}

void OneShotForgeAudioProcessorEditor::chooseAndExportMp3()
{
    const auto defaultName = audioProcessor.getActiveDspParams().suggestedFilename + ".mp3";
    fileChooser = std::make_unique<juce::FileChooser>(
        "Exporter le One-Shot MP3 (320 kbps)",
        juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile(defaultName),
        "*.mp3");

    fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser) {
            const auto target = chooser.getResult();
            if (target != juce::File())
            {
                const bool ok = audioProcessor.exportCurrentMp3To(target, 320);
                statusLabel.setText(
                    ok ? ("MP3 exporte : " + target.getFileName()) : "Erreur export MP3",
                    juce::dontSendNotification);
            }
        });
}

void OneShotForgeAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBgCanvas);

    auto chassis = getLocalBounds().reduced(14).toFloat();
    g.setColour(kChassisBg);
    g.fillRoundedRectangle(chassis, 10.0f);
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawRoundedRectangle(chassis.reduced(0.5f), 10.0f, 1.0f);

    auto header = chassis.removeFromTop(66.0f);
    g.setColour(kHeaderBg);
    g.fillRoundedRectangle(header, 10.0f);
}

void OneShotForgeAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(24);

    // Top bar : bouton vertical Style/Pro tout en haut a gauche avant Drums et Melodies
    auto topBar = area.removeFromTop(48);
    uiModeToggle.setBounds(topBar.removeFromLeft(42).reduced(0, 1));
    topBar.removeFromLeft(8);
    drumsTabButton.setBounds(topBar.removeFromLeft(76).reduced(2, 8));
    melodicTabButton.setBounds(topBar.removeFromLeft(84).reduced(2, 8));
    topBar.removeFromLeft(8);
    soundTypeBox.setBounds(topBar.removeFromLeft(136).reduced(2, 8));
    genreBox.setBounds(topBar.removeFromLeft(132).reduced(2, 8));
    keyLockBox.setBounds(topBar.removeFromLeft(144).reduced(2, 8));
    durationLabel.setBounds(topBar.removeFromLeft(66).reduced(0, 8));
    durationSlider.setBounds(topBar.removeFromLeft(170).reduced(2, 10));
    brandLabel.setBounds(topBar);

    area.removeFromTop(14);

    if (v0NoticeLabel.isVisible())
        v0NoticeLabel.setBounds(area.removeFromTop(24));

    // Prompt + Generer + Random directement en dessous de Generer
    auto promptRow = area.removeFromTop(78);
    auto rightActions = promptRow.removeFromRight(300);
    auto topActionRow = rightActions.removeFromTop(42);
    generateButton.setBounds(topActionRow.removeFromLeft(175).reduced(4, 3));
    loadOnnxButton.setBounds(topActionRow.reduced(4, 3));
    rightActions.removeFromTop(4);
    randomPromptButton.setBounds(rightActions.removeFromLeft(175).reduced(4, 2));
    promptEditor.setBounds(promptRow.reduced(0, 2));

    area.removeFromTop(6);
    statusLabel.setBounds(area.removeFromTop(20));
    area.removeFromTop(6);

    // Oscilloscope
    waveformView.setBounds(area.removeFromTop(182));
    area.removeFromTop(12);

    // Transport + BPM slider directly underneath Boucle 4 Temps + FL Drag & WAV Export
    auto transportRow = area.removeFromTop(68);
    auto leftGroup = transportRow.removeFromLeft(420);
    playButton.setBounds(leftGroup.removeFromLeft(165).removeFromTop(34));
    leftGroup.removeFromLeft(10);
    auto loopCol = leftGroup.removeFromLeft(220);
    loopButton.setBounds(loopCol.removeFromTop(34));
    loopCol.removeFromTop(6);
    auto bpmRow = loopCol.removeFromTop(24);
    loopBpmLabel.setBounds(bpmRow.removeFromLeft(76));
    loopBpmSlider.setBounds(bpmRow);

    auto rightGroup = transportRow;
    exportMp3Button.setBounds(rightGroup.removeFromRight(140).removeFromTop(34));
    rightGroup.removeFromRight(8);
    exportWavButton.setBounds(rightGroup.removeFromRight(145).removeFromTop(34));
    rightGroup.removeFromRight(8);
    dragToFlButton.setBounds(rightGroup.removeFromRight(220).removeFromTop(34));

    area.removeFromTop(8);

    // Session History (A/B Compare) + 5-star Human Feedback on the right
    auto historyRow = area.removeFromTop(28);
    historyLabel.setBounds(historyRow.removeFromLeft(106));
    prevHistoryButton.setBounds(historyRow.removeFromLeft(66).reduced(2, 1));
    nextHistoryButton.setBounds(historyRow.removeFromLeft(66).reduced(2, 1));
    historyRow.removeFromLeft(6);
    submitFeedbackButton.setBounds(historyRow.removeFromRight(104).reduced(2, 1));
    historyRow.removeFromRight(6);
    starRatingBar.setBounds(historyRow.removeFromRight(140).reduced(0, 1));
    historyRow.removeFromRight(8);
    historyBox.setBounds(historyRow.reduced(0, 1));

    area.removeFromTop(10);

    // Tail Shape + Reset AI button
    auto tailRow = area.removeFromTop(28);
    tailShapeLabel.setBounds(tailRow.removeFromLeft(88));
    tailShapeBox.setBounds(tailRow.removeFromLeft(130));
    resetAiButton.setBounds(tailRow.removeFromRight(145));

    area.removeFromTop(8);
    const int cols = 5;
    const int rows = 2;
    const int cellW = area.getWidth() / cols;
    const int cellH = area.getHeight() / rows;

    for (size_t i = 0; i < dspControls.size(); ++i)
    {
        const int r = static_cast<int>(i) / cols;
        const int c = static_cast<int>(i) % cols;
        auto cell = juce::Rectangle<int>(
            area.getX() + c * cellW,
            area.getY() + r * cellH,
            cellW,
            cellH).reduced(6, 4);

        dspControls[i].label.setBounds(cell.removeFromTop(20));
        dspControls[i].slider.setBounds(cell.removeFromTop(28));
    }
}
