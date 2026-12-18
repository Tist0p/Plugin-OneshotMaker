#include "PluginEditor.h"

namespace
{
const juce::Colour kBgCanvas     { 0xff080a0d };
const juce::Colour kChassisTop   { 0xff181c23 };
const juce::Colour kChassisBot   { 0xff0e1116 };
const juce::Colour kHeaderTop    { 0xff1f252f };
const juce::Colour kHeaderBot    { 0xff141820 };
const juce::Colour kSubpanelTop  { 0xff0d1015 };
const juce::Colour kSubpanelBot  { 0xff090c10 };
const juce::Colour kSurfaceDark  { 0xff070a0f };
const juce::Colour kNeonBlue     { 0xff7ee8ff };
const juce::Colour kNeonBright   { 0xffb8f5ff };
const juce::Colour kTextPrimary  { 0xffe2e9f2 };
const juce::Colour kTextMuted    { 0xff7f8c9f };
const juce::Colour kBorderSeam   { 0xff262f3c };

const std::array<const char*, 10> kDspIds = {
    "startFreqHz", "endFreqHz", "pitchDecayMs", "bodyDecayMs", "transientClickGain",
    "transientToneHz", "driveAmount", "subHarmonicBoost", "lowpassCutoffHz", "punchBoostDb"
};

const std::array<const char*, 10> kDspTitles = {
    "Attaque (Hz)", "Sub (Hz)", "P. Decay (ms)", "B. Decay (ms)",
    "Click", "Timbre (Hz)", "Drive", "Sub Harm.",
    "Lowpass (Hz)", "Punch (dB)"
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

void drawChassisScrew(juce::Graphics& g, float cx, float cy, float r)
{
    juce::ColourGradient grad(juce::Colour(0xff667285), cx - r * 0.35f, cy - r * 0.35f,
                              juce::Colour(0xff12151b), cx + r * 0.8f, cy + r * 0.8f, true);
    g.setGradientFill(grad);
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour(juce::Colour(0xff090b0f));
    g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 0.8f);

    const float slot = r * 0.62f;
    g.drawLine(cx - slot, cy - slot * 0.55f, cx + slot, cy + slot * 0.55f, 1.2f);
    g.drawLine(cx - slot * 0.55f, cy + slot, cx + slot * 0.55f, cy - slot, 1.2f);
}

void drawSubpanelPlate(juce::Graphics& g, const juce::Rectangle<int>& rect, const juce::String& bankTag = {})
{
    if (rect.isEmpty())
        return;
    const auto f = rect.toFloat();
    juce::ColourGradient grad(kSubpanelTop, f.getX(), f.getY(),
                              kSubpanelBot, f.getX(), f.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(f, 3.0f);
    g.setColour(kBorderSeam);
    g.drawRoundedRectangle(f.reduced(0.5f), 3.0f, 1.0f);
    g.setColour(juce::Colours::white.withAlpha(0.035f));
    g.drawHorizontalLine(static_cast<int>(f.getY() + 1.0f), f.getX() + 4.0f, f.getRight() - 4.0f);

    if (bankTag.isNotEmpty())
    {
        g.setColour(kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
        g.drawText(bankTag, rect.reduced(12, 4).removeFromTop(16), juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff4c5664));
        g.drawText("5 CH", rect.reduced(12, 4).removeFromTop(16), juce::Justification::centredRight);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.drawHorizontalLine(rect.getY() + 21, f.getX() + 8.0f, f.getRight() - 8.0f);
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
      }),
      tailRotaryKnob([this](int idx) {
          tailShapeBox.setSelectedId(idx + 1, juce::sendNotificationSync);
      })
{
    setLookAndFeel(&studioLookAndFeel);
    auto& apvts = audioProcessor.getApvts();

    addAndMakeVisible(uiModeToggle);

    brandLabel.setText("ONESHOT FORGE", juce::dontSendNotification);
    brandLabel.setJustificationType(juce::Justification::centredLeft);
    brandLabel.setFont(juce::Font(juce::FontOptions(13.0f).withStyle("Bold")));
    brandLabel.setColour(juce::Label::textColourId, kNeonBlue);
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
    durationLabel.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    durationLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(durationLabel);

    durationSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    durationSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 20);
    durationSlider.setTextBoxIsEditable(true);
    addAndMakeVisible(durationSlider);
    durationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "durationMs", durationSlider);

    v0NoticeLabel.setText(
        "Synth et Vocal sont reportes a la V.2. Utilisez Bass (Melodies) ou Drums (Kick, Snare, Hi-Hat, OpenHat, Tom).",
        juce::dontSendNotification);
    v0NoticeLabel.setColour(juce::Label::textColourId, kNeonBright);
    v0NoticeLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    v0NoticeLabel.setVisible(false);
    addChildComponent(v0NoticeLabel);

    promptEditor.setMultiLine(true);
    promptEditor.setReturnKeyStartsNewLine(false);
    promptEditor.setText(audioProcessor.getCurrentPrompt(), juce::dontSendNotification);
    promptEditor.onReturnKey = [this]() { generateButton.triggerClick(); };
    promptEditor.setColour(juce::TextEditor::backgroundColourId, kSurfaceDark);
    promptEditor.setColour(juce::TextEditor::textColourId, kTextPrimary);
    promptEditor.setColour(juce::TextEditor::outlineColourId, kBorderSeam);
    promptEditor.setColour(juce::TextEditor::focusedOutlineColourId, kNeonBlue);
    promptEditor.onTextChange = [this]() { audioProcessor.setCurrentPrompt(promptEditor.getText()); };
    addAndMakeVisible(promptEditor);

    generateButton.getProperties().set("hwPrimary", true);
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

    loadOnnxButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(loadOnnxButton);
    loadOnnxButton.onClick = [this]() { chooseAndLoadOnnxModel(); };

    randomPromptButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    randomPromptButton.onClick = [this]() { applyRandomPrompt(); };
    addAndMakeVisible(randomPromptButton);

    statusLabel.setText(audioProcessor.getLastEngineStatus(), juce::dontSendNotification);
    statusLabel.setColour(juce::Label::textColourId, kTextMuted);
    statusLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
    addAndMakeVisible(statusLabel);

    waveformView.setOnClickAudition([this]() { audioProcessor.triggerSingleAudition(); });
    addAndMakeVisible(waveformView);

    playButton.getProperties().set("hwPlayIcon", true);
    playButton.setTooltip("Ecouter One-Shot");
    playButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(playButton);
    playButton.onClick = [this]() { audioProcessor.triggerSingleAudition(); };

    loopButton.setClickingTogglesState(true);
    loopButton.setToggleState(apvts.getRawParameterValue("loopEnabled")->load() >= 0.5f, juce::dontSendNotification);
    loopButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    loopButton.setColour(juce::TextButton::textColourOnId, kNeonBright);
    addAndMakeVisible(loopButton);
    loopButton.onClick = [this, &apvts]() {
        if (auto* param = apvts.getParameter("loopEnabled"))
            param->setValueNotifyingHost(loopButton.getToggleState() ? 1.0f : 0.0f);
    };

    loopBpmLabel.setColour(juce::Label::textColourId, kTextMuted);
    loopBpmLabel.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    addAndMakeVisible(loopBpmLabel);

    loopBpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    loopBpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
    loopBpmSlider.setTextBoxIsEditable(true);
    addAndMakeVisible(loopBpmSlider);
    loopBpmAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "loopBpm", loopBpmSlider);

    dragToFlButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(dragToFlButton);

    exportWavButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(exportWavButton);
    exportWavButton.onClick = [this]() { chooseAndExportWav(); };

    exportMp3Button.getProperties().set("hwPrimary", true);
    addAndMakeVisible(exportMp3Button);
    exportMp3Button.onClick = [this]() { chooseAndExportMp3(); };

    historyLabel.setColour(juce::Label::textColourId, kTextMuted);
    historyLabel.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    addAndMakeVisible(historyLabel);

    prevHistoryButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    addAndMakeVisible(prevHistoryButton);
    prevHistoryButton.onClick = [this]() { audioProcessor.stepHistory(-1); };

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
    submitFeedbackButton.setColour(juce::TextButton::textColourOffId, kTextMuted);
    submitFeedbackButton.onClick = [this]() {
        const int rating = starRatingBar.getRating();
        audioProcessor.submitActiveSampleFeedback(rating);
        refreshFeedbackUi();
        statusLabel.setText(audioProcessor.getLastEngineStatus(), juce::dontSendNotification);
    };
    addAndMakeVisible(submitFeedbackButton);

    // 10 physical vertical synth faders (laid out in 2 banks of 5)
    for (size_t i = 0; i < dspControls.size(); ++i)
    {
        auto& ctrl = dspControls[i];
        ctrl.paramId = kDspIds[i];
        ctrl.title = kDspTitles[i];

        ctrl.label.setText(ctrl.title, juce::dontSendNotification);
        ctrl.label.setColour(juce::Label::textColourId, kTextPrimary.withAlpha(0.84f));
        ctrl.label.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
        ctrl.label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(ctrl.label);

        ctrl.slider.setSliderStyle(juce::Slider::LinearVertical);
        ctrl.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 18);
        ctrl.slider.setTextBoxIsEditable(true);
        addAndMakeVisible(ctrl.slider);

        ctrl.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, ctrl.paramId, ctrl.slider);
    }

    // Hidden ComboBox retains exact native APVTS ComboBoxAttachment sync with TailRotaryKnob
    tailShapeBox.addItemList({ "Tight", "Round", "Boomy", "Gated" }, 1);
    addChildComponent(tailShapeBox);
    tailShapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "tailShape", tailShapeBox);

    tailRotaryKnob.setShapeIndex(juce::roundToInt(apvts.getRawParameterValue("tailShape")->load()));
    addAndMakeVisible(tailRotaryKnob);

    dspTitleLabel.setText("Synthese DSP & Faders Analogiques", juce::dontSendNotification);
    dspTitleLabel.setColour(juce::Label::textColourId, kTextPrimary);
    dspTitleLabel.setFont(juce::Font(juce::FontOptions(15.0f).withStyle("Bold")));
    addAndMakeVisible(dspTitleLabel);

    dspSubtitleLabel.setText(
        "Cliquez sous un fader pour editer la valeur. Butee mecanique sur Tail entre Tight et Gated.",
        juce::dontSendNotification);
    dspSubtitleLabel.setColour(juce::Label::textColourId, kTextMuted);
    dspSubtitleLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
    addAndMakeVisible(dspSubtitleLabel);

    tailShapeLabel.setColour(juce::Label::textColourId, kTextMuted);
    tailShapeLabel.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
    addAndMakeVisible(tailShapeLabel);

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
    setSize(1120, 880);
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
        dspControls[i].label.setColour(
            juce::Label::textColourId,
            simpleStyleMode ? kNeonBlue : kTextPrimary.withAlpha(0.84f));
    }

    dspTitleLabel.setText(
        simpleStyleMode ? "Style de Jeu & Micro-Controles" : "Synthese DSP & Faders Analogiques",
        juce::dontSendNotification);
    dspSubtitleLabel.setText(
        simpleStyleMode
            ? "Mode simplifie contextuel adapte a l'instrument actif : chaque fader agit en temps reel."
            : "Faders physiques 2x5 et selecteur rotatif Tail : chaque reglage recalcule le one-shot instantanement.",
        juce::dontSendNotification);
    tailShapeLabel.setText(simpleStyleMode ? "STYLE QUEUE" : "COURBE TAIL", juce::dontSendNotification);
    tailShapeLabel.setColour(juce::Label::textColourId, simpleStyleMode ? kNeonBlue : kTextMuted);
    repaint();
}

void OneShotForgeAudioProcessorEditor::updateSoundTypeDropdown()
{
    auto& apvts = audioProcessor.getApvts();
    const bool isDrums = juce::roundToInt(apvts.getRawParameterValue("category")->load()) == 0;
    const int currentSoundType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());

    auto styleTab = [](juce::TextButton& btn, bool active) {
        btn.getProperties().set("ledActive", active);
        btn.setColour(juce::TextButton::textColourOffId, active ? kNeonBright : kTextMuted);
        btn.repaint();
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

    if (parameterID == "tailShape")
    {
        const int idx = juce::roundToInt(newValue);
        juce::Component::SafePointer<OneShotForgeAudioProcessorEditor> safeThis(this);
        juce::MessageManager::callAsync([safeThis, idx]() {
            if (safeThis != nullptr)
                safeThis->tailRotaryKnob.setShapeIndex(idx);
        });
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
    submitFeedbackButton.getProperties().set("hwOk", submitted);
    submitFeedbackButton.getProperties().set("hwPrimary", !submitted && rating >= 1);

    if (submitted)
    {
        submitFeedbackButton.setButtonText("Envoye ✓");
        submitFeedbackButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffa7f3d0));
    }
    else if (rating >= 1)
    {
        submitFeedbackButton.setButtonText("Submit (" + juce::String(rating) + "/5)");
        submitFeedbackButton.setColour(juce::TextButton::textColourOffId, kNeonBright);
    }
    else
    {
        submitFeedbackButton.setButtonText("Submit");
        submitFeedbackButton.setColour(juce::TextButton::textColourOffId, kTextMuted);
    }
    submitFeedbackButton.repaint();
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

    const int tailIdx = juce::roundToInt(audioProcessor.getApvts().getRawParameterValue("tailShape")->load());
    tailRotaryKnob.setShapeIndex(tailIdx);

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

    // Boxy powder-coated matte black hardware rack chassis
    auto chassis = getLocalBounds().reduced(12).toFloat();
    juce::ColourGradient chassisGrad(kChassisTop, chassis.getX(), chassis.getY(),
                                     kChassisBot, chassis.getX(), chassis.getBottom(), false);
    g.setGradientFill(chassisGrad);
    g.fillRoundedRectangle(chassis, 4.0f);

    // Subtle hairline anodized texture
    g.setColour(juce::Colours::white.withAlpha(0.010f));
    for (float gy = chassis.getY() + 2.0f; gy < chassis.getBottom() - 2.0f; gy += 3.0f)
        g.drawHorizontalLine(static_cast<int>(gy), chassis.getX() + 4.0f, chassis.getRight() - 4.0f);

    g.setColour(juce::Colour(0xff303742));
    g.drawRoundedRectangle(chassis.reduced(0.5f), 4.0f, 1.3f);

    // Top control header plate
    if (!headerPlateBounds.isEmpty())
    {
        auto hf = headerPlateBounds.toFloat();
        juce::ColourGradient hGrad(kHeaderTop, hf.getX(), hf.getY(),
                                   kHeaderBot, hf.getX(), hf.getBottom(), false);
        g.setGradientFill(hGrad);
        g.fillRoundedRectangle(hf, 3.0f);
        g.setColour(juce::Colour(0xff2e3540));
        g.drawRoundedRectangle(hf.reduced(0.5f), 3.0f, 1.0f);
    }

    // Engraved sub-panel plates (solid flat matte chassis fills between sections)
    drawSubpanelPlate(g, promptPlateBounds);
    drawSubpanelPlate(g, bankABounds, simpleStyleMode ? "CORPS & ENVELOPPE" : "OSCILLATEUR & ENVELOPPE");
    drawSubpanelPlate(g, bankBBounds, simpleStyleMode ? "TIMBRE & CARACTERE" : "SATURATION & FILTRE");

    // Four machined Phillips corner mounting screws on chassis
    drawChassisScrew(g, chassis.getX() + 12.0f, chassis.getY() + 12.0f, 4.8f);
    drawChassisScrew(g, chassis.getRight() - 12.0f, chassis.getY() + 12.0f, 4.8f);
    drawChassisScrew(g, chassis.getX() + 12.0f, chassis.getBottom() - 12.0f, 4.8f);
    drawChassisScrew(g, chassis.getRight() - 12.0f, chassis.getBottom() - 12.0f, 4.8f);
}

void OneShotForgeAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(26, 22);

    // Top Control Plate: Fixed-width vertical slide switch (Pro/Style) -> Drums/Melodies -> dropdowns + Durée fader
    headerPlateBounds = area.removeFromTop(72).expanded(4, 2);
    auto topBar = headerPlateBounds.reduced(16, 6);

    uiModeToggle.setBounds(topBar.removeFromLeft(50).reduced(0, 1));
    topBar.removeFromLeft(12);

    auto catCol = topBar.removeFromLeft(182);
    brandLabel.setBounds(catCol.removeFromTop(18));
    catCol.removeFromTop(4);
    auto tabsRow = catCol.removeFromTop(34);
    drumsTabButton.setBounds(tabsRow.removeFromLeft(84).reduced(2, 0));
    tabsRow.removeFromLeft(6);
    melodicTabButton.setBounds(tabsRow.removeFromLeft(90).reduced(2, 0));

    topBar.removeFromLeft(18);
    auto rightStack = topBar;
    auto dropRow = rightStack.removeFromTop(28);
    soundTypeBox.setBounds(dropRow.removeFromLeft(175).reduced(2, 0));
    dropRow.removeFromLeft(10);
    genreBox.setBounds(dropRow.removeFromLeft(210).reduced(2, 0));
    dropRow.removeFromLeft(10);
    keyLockBox.setBounds(dropRow.reduced(2, 0));

    rightStack.removeFromTop(6);
    auto durRow = rightStack.removeFromTop(24);
    durRow.removeFromLeft(juce::jmax(0, durRow.getWidth() - 320));
    durationLabel.setBounds(durRow.removeFromLeft(56));
    durRow.removeFromLeft(6);
    durationSlider.setBounds(durRow);

    area.removeFromTop(12);

    if (v0NoticeLabel.isVisible())
        v0NoticeLabel.setBounds(area.removeFromTop(22));

    // Prompt panel + analog buttons (Generer, Charger .onnx, Random directly under Generer)
    promptPlateBounds = area.removeFromTop(78);
    auto promptRow = promptPlateBounds.reduced(10, 8);
    auto rightActions = promptRow.removeFromRight(306);
    auto topActionRow = rightActions.removeFromTop(34);
    generateButton.setBounds(topActionRow.removeFromLeft(184).reduced(2, 0));
    rightActions.removeFromTop(4);
    loadOnnxButton.setBounds(topActionRow.reduced(2, 0));
    randomPromptButton.setBounds(rightActions.removeFromLeft(184).reduced(2, 0));
    promptRow.removeFromRight(10);
    promptEditor.setBounds(promptRow);

    area.removeFromTop(5);
    statusLabel.setBounds(area.removeFromTop(18));
    area.removeFromTop(6);

    // CRT Oscilloscope
    waveformView.setBounds(area.removeFromTop(184));
    area.removeFromTop(10);

    // Transport row: Arrow-only Play button + 4-Beat Loop (+ Tempo fader) + slim glass window + FL Drag & Exports
    auto transportRow = area.removeFromTop(64);
    auto leftGroup = transportRow.removeFromLeft(296);
    playButton.setBounds(leftGroup.removeFromLeft(48).removeFromTop(34));
    leftGroup.removeFromLeft(10);
    auto loopCol = leftGroup.removeFromLeft(230);
    loopButton.setBounds(loopCol.removeFromTop(34));
    loopCol.removeFromTop(6);
    auto bpmRow = loopCol.removeFromTop(24);
    loopBpmLabel.setBounds(bpmRow.removeFromLeft(50));
    loopBpmSlider.setBounds(bpmRow);

    auto rightGroup = transportRow.removeFromRight(558);
    exportMp3Button.setBounds(rightGroup.removeFromRight(155).removeFromTop(34));
    rightGroup.removeFromRight(8);
    exportWavButton.setBounds(rightGroup.removeFromRight(155).removeFromTop(34));
    rightGroup.removeFromRight(8);
    dragToFlButton.setBounds(rightGroup.removeFromRight(232).removeFromTop(34));

    area.removeFromTop(8);

    // Session History (A/B) + 5-star Human Feedback on the right
    auto historyRow = area.removeFromTop(28);
    historyLabel.setBounds(historyRow.removeFromLeft(118));
    prevHistoryButton.setBounds(historyRow.removeFromLeft(66).reduced(2, 0));
    nextHistoryButton.setBounds(historyRow.removeFromLeft(66).reduced(2, 0));
    historyRow.removeFromLeft(6);
    submitFeedbackButton.setBounds(historyRow.removeFromRight(108).reduced(2, 0));
    historyRow.removeFromRight(6);
    starRatingBar.setBounds(historyRow.removeFromRight(140).reduced(0, 1));
    historyRow.removeFromRight(8);
    historyBox.setBounds(historyRow.reduced(0, 1));

    area.removeFromTop(12);

    // Middle-left Tail Rotary Knob + compact title/reset (flat matte chassis background on right)
    auto tailRow = area.removeFromTop(108);
    tailRotaryKnob.setBounds(tailRow.removeFromLeft(238));
    tailRow.removeFromLeft(14);
    auto titleCol = tailRow.removeFromLeft(340).reduced(0, 6);
    tailShapeLabel.setBounds(titleCol.removeFromTop(14));
    dspTitleLabel.setBounds(titleCol.removeFromTop(22));
    dspSubtitleLabel.setBounds(titleCol.removeFromTop(32));
    titleCol.removeFromTop(2);
    resetAiButton.setBounds(titleCol.removeFromLeft(152).removeFromTop(28));

    area.removeFromTop(12);

    // 2 banks of 5 vertical physical synth faders (5 | gap | 5 — exact Image 1 arrangement!)
    const int bankGap = 16;
    const int bankW = (area.getWidth() - bankGap) / 2;
    bankABounds = area.removeFromLeft(bankW);
    area.removeFromLeft(bankGap);
    bankBBounds = area;

    auto layoutBank = [this](const juce::Rectangle<int>& bankRect, size_t startIndex) {
        auto inner = bankRect.reduced(10, 8);
        inner.removeFromTop(18); // Space for engraved bank title header
        const int colW = inner.getWidth() / 5;
        for (size_t i = 0; i < 5; ++i)
        {
            auto cell = juce::Rectangle<int>(
                inner.getX() + static_cast<int>(i) * colW,
                inner.getY(),
                colW,
                inner.getHeight()).reduced(2, 0);

            auto& ctrl = dspControls[startIndex + i];
            ctrl.label.setBounds(cell.removeFromTop(22));
            ctrl.slider.setBounds(cell);
        }
    };

    layoutBank(bankABounds, 0);
    layoutBank(bankBBounds, 5);
}
