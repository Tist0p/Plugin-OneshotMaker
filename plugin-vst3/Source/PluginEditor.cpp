#include "PluginEditor.h"

namespace
{
const juce::Colour kBgCanvas     { 0xff101318 };
const juce::Colour kChassisTop   { 0xff161a21 };
const juce::Colour kHeaderTop    { 0xff1c212a };
const juce::Colour kSubpanelBot  { 0xff101318 };
const juce::Colour kSurfaceDark  { 0xff0e1116 };
const juce::Colour kTextPrimary  { 0xffdce4ee };
const juce::Colour kTextMuted    { 0xff8592a3 };
const juce::Colour kBorderSeam   { 0xff2b3340 };
const juce::Colour kBorderStrong { 0xff3a4556 };
const juce::Colour kTopHighlight { 0x14dae8f5 };
const juce::Colour kOkGreen      { 0xff6bc9a0 };

struct CategoryAccentPalette
{
    juce::Colour accent;
    juce::Colour bright;
    juce::Colour dim;
};

const std::array<CategoryAccentPalette, 8> kCategoryAccents = {{
    { juce::Colour(0xff5cb8ff), juce::Colour(0xffb3ddff), juce::Colour(0xff2d6c99) }, // 0 Drums
    { juce::Colour(0xff4ed0f5), juce::Colour(0xffaeebff), juce::Colour(0xff277991) }, // 1 Basse
    { juce::Colour(0xff45dfdf), juce::Colour(0xffaef5f5), juce::Colour(0xff248080) }, // 2 Cordes
    { juce::Colour(0xff45e6c4), juce::Colour(0xffb0f7e8), juce::Colour(0xff248570) }, // 3 Vent
    { juce::Colour(0xff4ee6a3), juce::Colour(0xffb4f7da), juce::Colour(0xff27855c) }, // 4 Claviers
    { juce::Colour(0xff5ee384), juce::Colour(0xffbbf5cb), juce::Colour(0xff308048) }, // 5 Synth
    { juce::Colour(0xff74e067), juce::Colour(0xffc5f5bf), juce::Colour(0xff3d7f36) }, // 6 Vocals
    { juce::Colour(0xff8ce053), juce::Colour(0xffd0f5b8), juce::Colour(0xff4d822a) }  // 7 VFX
}};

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
        case 8: // Bell
            return { "Eclat", "Note", "Scintille", "Resonance", "Battant",
                     "Metal", "Chaleur", "Partiels", "Cristal", "Corps" };
        case 9: // Flute traversiere
            return { "Souffle", "Note", "Vibrato", "Tenue", "Chiff",
                     "Air", "Grain", "Chaleur", "Clarte", "Presence" };
        case 10: // Harpe
            return { "Tension", "Note", "Elan", "Resonance", "Pincement",
                     "Nylon", "Chaleur", "Table", "Brillance", "Corps" };
        case 11: // Violon
            return { "Archet", "Note", "Vibrato", "Tenue", "Colophane",
                     "Chevalet", "Grain", "Caisse", "Ouverture", "Presence" };
        case 12: // Piano
            return { "Attaque", "Note", "Vitesse", "Etouffoir", "Marteau",
                     "Feutre", "Vintage", "Cordes", "Brillance", "Coffre" };
        case 13: // Guitare
            return { "Tension", "Note", "Bend", "Resonance", "Mediator",
                     "Position", "Drive", "Caisse", "Brillance", "Corps" };
        case 14: // Accordeon
            return { "Soufflet", "Note", "Expression", "Tenue", "Air",
                     "Anche", "Chaleur", "Musette", "Ouverture", "Presence" };
        case 15: // Riser
            return { "Montee", "Depart", "Balayage", "Duree", "Impulsion",
                     "Souffle", "Tension", "Corps", "Ouverture", "Impact" };
        case 16: // Trompette
            return { "Attaque", "Note", "Vibrato", "Tenue", "Piston",
                     "Pavillon", "Cuivre", "Corps", "Brillance", "Presence" };
        case 3: // Synth Lead
            return { "Glissando", "Note", "Portamento", "Tenue", "Attaque",
                     "Harmonique", "Drive", "Sub", "Filtre", "Presence" };
        case 4: // Vocal (EN)
        case 23: // Vocal (FR)
            return { "Intonation", "Hauteur", "Vibrato", "Souffle", "Articul.",
                     "Formants", "Grain", "Poitrine", "Clarte", "Volume" };
        case 17: // Noise / Texture
            return { "Grain", "Assise", "Mouvement", "Nappe", "Frottement",
                     "Timbre", "Saturation", "Densite", "Air", "Volume" };
        case 18: // Synth Pad
            return { "Ouverture", "Note", "Attaque", "Nappe", "Shifting",
                     "Chaleur", "Drive", "Corps", "Air", "Largeur" };
        case 19: // Synth Stab
            return { "Clac", "Note", "Envelope", "Coupe", "Impact",
                     "Detune", "Saturation", "Epaisseur", "Brillance", "Punch" };
        case 20: // Synth Acid 303
            return { "Accent", "Note", "Env Mod", "Decay", "Resonance",
                     "Carre/Scie", "Overdrive", "Sub", "Cutoff", "Morsure" };
        case 21: // Synth Brass
            return { "Cuivre", "Note", "Gonfle", "Tenue", "Souffle",
                     "Detune", "Chaleur", "Corps", "Ouverture", "Presence" };
        case 22: // Pluck
            return { "Pincement", "Note", "Clac", "Decay", "Attaque",
                     "Brillance", "Chaleur", "Corps", "Filtre", "Presence" };
        case 24: // Clap
            return { "Ecart", "Corps", "Flange", "Salle", "Claque",
                     "Timbre", "Grain", "Couches", "Brillance", "Punch" };
        case 25: // Shaker
            return { "Cadence", "Timbre", "Attaque", "Trainee", "Grains",
                     "Bronze", "Chaleur", "Densite", "Air", "Presence" };
        case 26: // Crash
        case 27: // Ride
            return { "Frappe", "Hauteur", "Shimer", "Sustain", "Baguette",
                     "Bronze", "Trash", "Cloche", "Air", "Presence" };
        case 28: // Cowbell
            return { "Impact", "Note", "Chute", "Resonance", "Maillet",
                     "Metal", "Phonk", "Partiels", "Clarte", "Punch" };
        case 29: // 808 Sub
        case 30: // 808 Spinz
            return { "Glide", "Note", "Pitch", "Sustain", "Knock",
                     "Harmoniques", "Drive", "Sub", "Filtre", "Punch" };
        case 31: // Reese Bass
            return { "LFO", "Note", "Detune", "Nappe", "Morsure",
                     "Spread", "Drive", "Sub", "Cutoff", "Massif" };
        case 32: // Contrebasse
            return { "Attaque", "Note", "Vibrato", "Tenue", "Slap",
                     "Bois", "Grain", "Caisse", "Ouverture", "Coffre" };
        case 33: // FM Growl Bass
            return { "Wobble", "Note", "Ratio", "Sustain", "Bite",
                     "Formant", "Crush", "Sub", "Voyelle", "Agressif" };
        case 34: // Koto
        case 35: // Banjo
            return { "Bend", "Note", "Tremolo", "Resonance", "Plectre",
                     "Twang", "Chaleur", "Table", "Brillance", "Corps" };
        case 36: // Violoncelle
            return { "Archet", "Note", "Vibrato", "Tenue", "Colophane",
                     "Bois", "Grain", "Caisse", "Ouverture", "Profond" };
        case 37: // Saxophone
            return { "Scoop", "Note", "Vibrato", "Tenue", "Souffle",
                     "Anche", "Growl", "Corps", "Brillance", "Presence" };
        case 38: // Flute de pan
        case 39: // Ocarina
            return { "Souffle", "Note", "Vibrato", "Tenue", "Chiff",
                     "Air", "Chaleur", "Tube", "Clarte", "Espace" };
        case 40: // Rhodes
            return { "Tine", "Note", "Tremolo", "Tenue", "Cloche",
                     "Phaser", "Bark", "Accord", "Brillance", "Chaleur" };
        case 41: // Marimba
        case 42: // Vibraphone
            return { "Maillet", "Note", "Moteur", "Resonance", "Frappe",
                     "Bois/Metal", "Chaleur", "Partiels", "Clarte", "Espace" };
        case 43: // Vocal Chop / Choir
            return { "Glide", "Note", "Gate", "Tenue", "Souffle",
                     "Voyelle", "Grain", "Choeur", "Ouverture", "Largeur" };
        case 44: // Downlifter
        case 47: // Whoosh
        case 50: // Laser
        case 51: // Tape Stop
            return { "Vitesse", "Depart", "Balayage", "Duree", "Impulsion",
                     "Resonance", "Drive", "Sub", "Ouverture", "Largeur" };
        case 45: // Impact
        case 46: // Sub Drop
        case 48: // Braam
        case 57: // Heartbeat
        case 58: // Thunder
            return { "Impact", "Assise", "Chute", "Trainee", "Transitoire",
                     "Debris", "Drive", "Infra", "Filtre", "Puissance" };
        case 49: // Glitch
        case 52: // Vinyl Crackle
        case 53: // Ambience
        case 54: // Alarm
        case 55: // Radio Static
        case 56: // Camera Shutter
        case 59: // Rain
            return { "Cadence", "Assise", "Mouvement", "Duree", "Densite",
                     "Timbre", "Crush", "Nappe", "Air", "Espace" };
        default: // Kick
            return { "Attaque", "Sub", "Chute", "Tenue", "Clac",
                     "Grain", "Chaleur", "Rondeur", "Ouverture", "Frappe" };
    }
}

int getDefaultDurationForSound(int soundType) noexcept
{
    switch (soundType)
    {
        case 1:  return 240; // Snare
        case 2:  return 150; // Hi-Hat
        case 6:  return 420; // OpenHat
        case 7:  return 320; // Tom
        case 5:  return 520; // Bass
        case 8:  return 400; // Bell
        case 9:  return 780; // Flute traversiere
        case 10: return 760; // Harpe
        case 11: return 950; // Violon
        case 12: return 650; // Piano
        case 13: return 460; // Guitare
        case 14: return 680; // Accordeon
        case 3:  return 560;  // Synth Lead
        case 4:  return 1800; // Vocal (EN)
        case 15: return 1800; // Riser
        case 16: return 620;  // Trompette
        case 17: return 2400; // Noise / Texture
        case 18: return 2200; // Synth Pad
        case 19: return 380;  // Synth Stab
        case 20: return 420;  // Synth Acid 303
        case 21: return 720;  // Synth Brass
        case 22: return 360;  // Pluck
        case 23: return 1900; // Vocal (FR)
        case 24: return 340;  // Clap
        case 25: return 190;  // Shaker
        case 26: return 1700; // Crash
        case 27: return 1250; // Ride
        case 28: return 320;  // Cowbell
        case 29: return 1100; // 808 Sub
        case 30: return 980;  // 808 Spinz
        case 31: return 1450; // Reese Bass
        case 32: return 720;  // Contrebasse
        case 33: return 1150; // FM Growl Bass
        case 34: return 860;  // Koto
        case 35: return 540;  // Banjo
        case 36: return 1150; // Violoncelle
        case 37: return 920;  // Saxophone
        case 38: return 1050; // Flute de pan
        case 39: return 900;  // Ocarina
        case 40: return 1300; // Rhodes
        case 41: return 580;  // Marimba
        case 42: return 1400; // Vibraphone
        case 43: return 1100; // Vocal Chop / Choir
        case 44: return 1800; // Downlifter
        case 45: return 1600; // Impact / Boom
        case 46: return 1500; // Sub Drop
        case 47: return 950;  // Whoosh
        case 48: return 2100; // Braam
        case 49: return 1100; // Glitch
        case 50: return 650;  // Laser
        case 51: return 1250; // Tape Stop
        case 52: return 2800; // Vinyl Crackle
        case 53: return 3000; // Ambience / Drone
        case 54: return 1800; // Alarm / Siren
        case 55: return 1600; // Radio Static
        case 56: return 420;  // Camera Shutter
        case 57: return 980;  // Heartbeat
        case 58: return 2800; // Thunder / Storm
        case 59: return 2800; // Rain / Water Drop
        default: return 360;  // Kick
    }
}

juce::String getContextualLoopButtonText(int soundType)
{
    switch (soundType)
    {
        case 1:  return "Backbeat Snare";
        case 2:  return "Groove Hi-Hat";
        case 3:  return "Arpege Lead";
        case 4:  return "Phrase Vocale";
        case 6:  return "Off-Beat OpenHat";
        case 7:  return "Pattern Tom";
        case 5:  return "Ligne de Basse";
        case 8:  return "Arpege Bell";
        case 9:  return "Melodie Flute";
        case 10: return "Arpege Harpe";
        case 11: return "Melodie Violon";
        case 12: return "Arpege Piano";
        case 13: return "Arpege Guitare";
        case 14: return "Melodie Accordeon";
        case 15: return "Build-up Riser";
        case 16: return "Melodie Trompette";
        case 17: return "Nappe Texture";
        case 18: return "Nappe Pad";
        case 19: return "Stab Accord";
        case 20: return "Ligne Acid 303";
        case 21: return "Melodie Brass";
        case 22: return "Arpege Pluck";
        case 23: return "Phrase Vocale";
        case 24: return "Backbeat Clap";
        case 25: return "Groove Shaker";
        case 26: return "Drop Crash";
        case 27: return "Pattern Ride";
        case 28: return "Pattern Cowbell";
        case 29: return "Ligne 808 Sub";
        case 30: return "Ligne 808 Spinz";
        case 31: return "Ligne Reese";
        case 32: return "Walking Bass";
        case 33: return "Drop FM Growl";
        case 34: return "Arpege Koto";
        case 35: return "Riff Banjo";
        case 36: return "Melodie Cello";
        case 37: return "Riff Sax";
        case 38: return "Melodie Pan";
        case 39: return "Melodie Ocarina";
        case 40: return "Accord Rhodes";
        case 41: return "Arpege Marimba";
        case 42: return "Arpege Vibes";
        case 43: return "Chop Choir";
        case 44: return "Fall Downlifter";
        case 45: return "Impact Boom";
        case 46: return "Sub Drop";
        case 47: return "Transition Whoosh";
        case 48: return "Hit Braam";
        case 49: return "Break Glitch";
        case 50: return "Zap Laser";
        case 51: return "Stop Bande";
        case 52: return "Bed Vinyle";
        case 53: return "Nappe Drone";
        case 54: return "Siren Alarm";
        case 55: return "Sweep Radio";
        case 56: return "Click Shutter";
        case 57: return "Pouls Heartbeat";
        case 58: return "Coup Tonnerre";
        case 59: return "Nappe Pluie";
        default: return "Boucle Kick";
    }
}

static constexpr std::array<float, 3> kNormTargetsDb = { -0.1f, -3.0f, -6.0f };
static constexpr std::array<const char*, 3> kNormLabels = { "-0.1 dB", "-3 dB", "-6 dB" };

void drawChassisScrew(juce::Graphics& g, float cx, float cy, float r)
{
    juce::ColourGradient grad(juce::Colour(0xff4e596a), cx - r * 0.35f, cy - r * 0.35f,
                              juce::Colour(0xff101318), cx + r * 0.8f, cy + r * 0.8f, true);
    g.setGradientFill(grad);
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour(juce::Colour(0xff0e1116));
    g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 0.8f);

    const float slot = r * 0.62f;
    g.drawLine(cx - slot, cy - slot * 0.55f, cx + slot, cy + slot * 0.55f, 1.1f);
    g.drawLine(cx - slot * 0.55f, cy + slot, cx + slot * 0.55f, cy - slot, 1.1f);
}

void drawSubpanelPlate(juce::Graphics& g, const juce::Rectangle<int>& rect, const juce::String& bankTag = {})
{
    if (rect.isEmpty())
        return;
    const auto f = rect.toFloat();
    g.setColour(kSubpanelBot);
    g.fillRoundedRectangle(f, 2.0f);
    g.setColour(kBorderSeam);
    g.drawRoundedRectangle(f.reduced(0.5f), 2.0f, 1.0f);
    g.setColour(kTopHighlight);
    g.drawHorizontalLine(static_cast<int>(f.getY() + 1.0f), f.getX() + 2.0f, f.getRight() - 2.0f);

    if (bankTag.isNotEmpty())
    {
        g.setColour(kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
        g.drawText(bankTag, rect.reduced(12, 4).removeFromTop(16), juce::Justification::centredLeft);
        g.setColour(kTextMuted.withAlpha(0.65f));
        g.drawText("5 CH", rect.reduced(12, 4).removeFromTop(16), juce::Justification::centredRight);
        g.setColour(kBorderSeam);
        g.drawHorizontalLine(rect.getY() + 21, f.getX() + 8.0f, f.getRight() - 8.0f);
    }
}
} // namespace

OneShotForgeAudioProcessorEditor::OneShotForgeAudioProcessorEditor(OneShotForgeAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      manualToggleButton([this] { setManualLayerVisible(!manualLayerVisible); }),
      settingsToggleButton([this] { setModLayerVisible(!modLayerVisible); }),
      uiModeToggle([this](bool isStyle) {
          simpleStyleMode = isStyle;
          updateDspControlLabels();
      }),
      channelModeToggle(
          [this](bool isStereo) {
              audioProcessor.setStereoOutputEnabled(isStereo);
          },
          "MONO",
          "STEREO",
          "Sortie MONO (L=R centre) / STEREO (sub centre, elargissement > 180 Hz)"),
      dragToFlButton([this] { triggerExternalDragToFlStudio(); }),
      starRatingBar([this](int star) {
          audioProcessor.setActiveSampleRating(star);
          refreshFeedbackUi();
      }),
      tailRotaryKnob([this](int idx) {
          audioProcessor.pushUndoSnapshot();
          tailShapeBox.setSelectedId(idx + 1, juce::sendNotificationSync);
      }),
      tailLockButton([this](bool locked) {
          audioProcessor.setParamLocked(10, locked);
      }),
      macroXyPad(
          [this](float nx, float ny, bool isStart) {
              if (isStart)
              {
                  audioProcessor.pushUndoSnapshot();
                  xyBaseParams = audioProcessor.getActiveDspParams();
              }
              audioProcessor.applyXyMacro(xyBaseParams, nx, ny);
          },
          [this]() {
              audioProcessor.pushUndoSnapshot();
              audioProcessor.applyXyMacro(xyBaseParams, 0.5f, 0.5f);
          })
{
    setLookAndFeel(&studioLookAndFeel);
    setWantsKeyboardFocus(true);
    auto& apvts = audioProcessor.getApvts();
    xyBaseParams = audioProcessor.getActiveDspParams();

    contentRoot.paintCallback = [this](juce::Graphics& g) { paintCanvas(g); };
    addAndMakeVisible(contentRoot);

    contentRoot.addAndMakeVisible(uiModeToggle);

    brandLabel.setText("ONESHOT FORGE", juce::dontSendNotification);
    brandLabel.setJustificationType(juce::Justification::centredLeft);
    brandLabel.setFont(StudioTheme::makeDisplay(13.5f));
    brandLabel.setColour(juce::Label::textColourId, activeAccent);
    contentRoot.addAndMakeVisible(brandLabel);

    themeToggleButton.getProperties().set("hwIcon", "sun");
    themeToggleButton.setTooltip("Basculer theme : Sombre Mat / Clair Labo (T)");
    themeToggleButton.onClick = [this]() {
        applyTheme(activeTheme == StudioThemeId::DarkMatte ? StudioThemeId::LightLab : StudioThemeId::DarkMatte);
    };
    contentRoot.addAndMakeVisible(themeToggleButton);

    static constexpr std::array<const char*, 8> kCategoryLabels = {
        "Drums", "Basse", "Cordes", "Vent", "Claviers", "Synth", "Vocals", "VFX"
    };
    static constexpr std::array<int, 8> kCategoryDefaultSound = {
        0, 5, 10, 9, 12, 3, 4, 15
    };

    for (size_t i = 0; i < categoryTabButtons.size(); ++i)
    {
        auto& btn = categoryTabButtons[i];
        btn.setButtonText(kCategoryLabels[i]);
        btn.getProperties().set("tabAccentRgb", static_cast<juce::int64>(kCategoryAccents[i].accent.getARGB()));
        contentRoot.addAndMakeVisible(btn);
        btn.onClick = [this, &apvts, i]() {
            const int prevCat = juce::roundToInt(apvts.getRawParameterValue("category")->load());
            const int prevSound = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
            const int targetSound = kCategoryDefaultSound[i];
            if (prevCat != static_cast<int>(i) || prevSound != targetSound)
                clearPromptsForInstrumentSwitch();
            if (auto* st = apvts.getParameter("soundType"))
                st->setValueNotifyingHost(st->convertTo0to1(static_cast<float>(targetSound)));
            if (auto* cat = apvts.getParameter("category"))
                cat->setValueNotifyingHost(cat->convertTo0to1(static_cast<float>(i)));
            applyDefaultDurationForSound(targetSound);
            updateSoundTypeDropdown();
        };
    }

    soundTypeLabel.setColour(juce::Label::textColourId, kTextMuted);
    soundTypeLabel.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    soundTypeLabel.setJustificationType(juce::Justification::centredRight);
    contentRoot.addAndMakeVisible(soundTypeLabel);

    contentRoot.addAndMakeVisible(soundTypeBox);
    soundTypeBox.onChange = [this, &apvts]() {
        if (updatingSoundTypeUi)
            return;
        const int id = soundTypeBox.getSelectedId();
        const int stIdx = id - 1;
        if (id > 0)
        {
            const int prevSound = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
            if (stIdx != prevSound)
                clearPromptsForInstrumentSwitch();
            if (auto* param = apvts.getParameter("soundType"))
                param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(stIdx)));
            applyDefaultDurationForSound(stIdx);
        }
        v0NoticeLabel.setVisible(false);
        generateButton.setEnabled(true);
        randomPromptButton.setEnabled(true);
        updateDspControlLabels();
        layoutContent();
    };
    vocalGenderLabel.setColour(juce::Label::textColourId, kTextMuted);
    vocalGenderLabel.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
    vocalGenderLabel.setJustificationType(juce::Justification::centredRight);
    vocalGenderLabel.setVisible(false);
    contentRoot.addChildComponent(vocalGenderLabel);

    vocalGenderBox.addItem("Femme", 1);
    vocalGenderBox.addItem("Homme", 2);
    vocalGenderBox.setTooltip("Selection du timbre vocal (Femme / Homme) unifie sur les 4 categories EN/FR via Kokoro-82M.");
    vocalGenderBox.setVisible(false);
    contentRoot.addChildComponent(vocalGenderBox);
    vocalGenderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "vocalGender", vocalGenderBox);

    vocalFormantLabel.setColour(juce::Label::textColourId, kTextMuted);
    vocalFormantLabel.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
    vocalFormantLabel.setJustificationType(juce::Justification::centredRight);
    vocalFormantLabel.setVisible(false);
    contentRoot.addChildComponent(vocalFormantLabel);

    vocalFormantSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    vocalFormantSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 38, 18);
    vocalFormantSlider.setTooltip("Decalage de formants independant du pitch (voix uniquement) : epaissir (<0) ou eclaircir (>0).");
    vocalFormantSlider.setVisible(false);
    contentRoot.addChildComponent(vocalFormantSlider);
    vocalFormantAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "vocalFormantShift", vocalFormantSlider);

    vocalMelodyLabel.setColour(juce::Label::textColourId, kTextMuted);
    vocalMelodyLabel.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
    vocalMelodyLabel.setJustificationType(juce::Justification::centredRight);
    vocalMelodyLabel.setVisible(false);
    contentRoot.addChildComponent(vocalMelodyLabel);

    vocalMelodyBox.addItemList({ "Parle", "Montant", "Descendant", "Arche", "Trap Chop", "Ad-lib" }, 1);
    vocalMelodyBox.setTooltip("Contour melodique / prosodie (voix uniquement).");
    vocalMelodyBox.setVisible(false);
    contentRoot.addChildComponent(vocalMelodyBox);
    vocalMelodyAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "vocalMelodyMode", vocalMelodyBox);

    updateSoundTypeDropdown();

    const auto& genres = PromptConditioner::getGenres();
    for (int i = 0; i < static_cast<int>(genres.size()); ++i)
        genreBox.addItem(genres[static_cast<size_t>(i)], i + 1);
    contentRoot.addAndMakeVisible(genreBox);
    genreAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "genreIndex", genreBox);

    const auto& keys = PromptConditioner::getMusicalKeys();
    for (int i = 0; i < static_cast<int>(keys.size()); ++i)
        keyLockBox.addItem(keys[static_cast<size_t>(i)].label, i + 1);
    contentRoot.addAndMakeVisible(keyLockBox);
    keyLockAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "lockedKeyIndex", keyLockBox);

    channelModeToggle.setStyleMode(audioProcessor.isStereoOutputEnabled());
    contentRoot.addAndMakeVisible(channelModeToggle);

    durationLabel.setColour(juce::Label::textColourId, kTextMuted);
    durationLabel.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    durationLabel.setJustificationType(juce::Justification::centredRight);
    contentRoot.addAndMakeVisible(durationLabel);

    durationSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    durationSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 20);
    durationSlider.setTextBoxIsEditable(true);
    contentRoot.addAndMakeVisible(durationSlider);
    durationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "durationMs", durationSlider);

    v0NoticeLabel.setText({}, juce::dontSendNotification);
    v0NoticeLabel.setColour(juce::Label::textColourId, activeAccentBright);
    v0NoticeLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
    v0NoticeLabel.setVisible(false);
    contentRoot.addChildComponent(v0NoticeLabel);

    promptLabel.setColour(juce::Label::textColourId, kTextMuted);
    promptLabel.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
    promptLabel.setVisible(false);
    contentRoot.addChildComponent(promptLabel);

    promptEditor.setMultiLine(true);
    promptEditor.setReturnKeyStartsNewLine(false);
    promptEditor.setText(audioProcessor.getCurrentPrompt(), juce::dontSendNotification);
    promptEditor.onReturnKey = [this]() { generateButton.triggerClick(); };
    promptEditor.setColour(juce::TextEditor::backgroundColourId, kSurfaceDark);
    promptEditor.setColour(juce::TextEditor::textColourId, kTextPrimary);
    promptEditor.setColour(juce::TextEditor::outlineColourId, kBorderSeam);
    promptEditor.setColour(juce::TextEditor::focusedOutlineColourId, activeAccent);
    promptEditor.onTextChange = [this]() { audioProcessor.setCurrentPrompt(promptEditor.getText()); };
    contentRoot.addAndMakeVisible(promptEditor);

    vocalTextLabel.setColour(juce::Label::textColourId, kTextMuted);
    vocalTextLabel.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
    vocalTextLabel.setVisible(false);
    contentRoot.addChildComponent(vocalTextLabel);

    vocalTextEditor.setMultiLine(true);
    vocalTextEditor.setReturnKeyStartsNewLine(false);
    vocalTextEditor.setText(audioProcessor.getCurrentVocalText(), juce::dontSendNotification);
    vocalTextEditor.onReturnKey = [this]() { generateButton.triggerClick(); };
    vocalTextEditor.setColour(juce::TextEditor::backgroundColourId, kSurfaceDark);
    vocalTextEditor.setColour(juce::TextEditor::textColourId, kTextPrimary);
    vocalTextEditor.setColour(juce::TextEditor::outlineColourId, kBorderSeam);
    vocalTextEditor.setColour(juce::TextEditor::focusedOutlineColourId, activeAccent);
    vocalTextEditor.onTextChange = [this]() { audioProcessor.setCurrentVocalText(vocalTextEditor.getText()); };
    vocalTextEditor.setVisible(false);
    contentRoot.addChildComponent(vocalTextEditor);

    generateButton.getProperties().set("hwPrimary", true);
    contentRoot.addAndMakeVisible(generateButton);
    generateButton.onClick = [this, &apvts]() {
        const int gIdx = juce::roundToInt(apvts.getRawParameterValue("genreIndex")->load());
        const auto& gList = PromptConditioner::getGenres();
        const juce::String genre = gList[static_cast<size_t>(juce::jlimit(0, static_cast<int>(gList.size()) - 1, gIdx))];
        const int dur = juce::roundToInt(apvts.getRawParameterValue("durationMs")->load());
        const int keyIdx = juce::roundToInt(apvts.getRawParameterValue("lockedKeyIndex")->load());
        const int soundType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
        audioProcessor.setCurrentVocalText(vocalTextEditor.getText());
        audioProcessor.requestGenerateFromPrompt(promptEditor.getText(), genre, dur, keyIdx, soundType);
    };

    loadOnnxButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    contentRoot.addAndMakeVisible(loadOnnxButton);
    loadOnnxButton.onClick = [this]() { chooseAndLoadOnnxModel(); };

    batchButton.getProperties().set("hwIcon", "batch");
    batchButton.setTooltip("Generer 4 variantes A/B/C/D et memoriser la meilleure prise pour l'IA");
    batchButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    contentRoot.addAndMakeVisible(batchButton);
    batchButton.onClick = [this, &apvts]() {
        const int gIdx = juce::roundToInt(apvts.getRawParameterValue("genreIndex")->load());
        const auto& gList = PromptConditioner::getGenres();
        const juce::String genre = gList[static_cast<size_t>(juce::jlimit(0, static_cast<int>(gList.size()) - 1, gIdx))];
        const int dur = juce::roundToInt(apvts.getRawParameterValue("durationMs")->load());
        const int keyIdx = juce::roundToInt(apvts.getRawParameterValue("lockedKeyIndex")->load());
        const int soundType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());
        audioProcessor.setCurrentVocalText(vocalTextEditor.getText());
        audioProcessor.requestBatchGenerate(promptEditor.getText(), genre, dur, keyIdx, soundType);
    };

    static constexpr std::array<const char*, 4> kBatchLabels = { "A", "B", "C", "D" };
    for (size_t i = 0; i < batchTakeButtons.size(); ++i)
    {
        auto& b = batchTakeButtons[i];
        b.setButtonText(kBatchLabels[i]);
        b.setTooltip("Ecouter et memoriser la prise " + juce::String(kBatchLabels[i]) + " (batch_preferences.jsonl)");
        b.onClick = [this, i]() {
            audioProcessor.selectBatchTake(static_cast<int>(i));
            refreshBatchButtons();
        };
        b.setVisible(false);
        contentRoot.addChildComponent(b);
    }

    randomPromptButton.getProperties().set("hwIcon", "dice");
    randomPromptButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    randomPromptButton.setTooltip("Generer un prompt aleatoire (R)");
    randomPromptButton.onClick = [this]() { applyRandomPrompt(); };
    contentRoot.addAndMakeVisible(randomPromptButton);

    statusLabel.setText(audioProcessor.getLastEngineStatus(), juce::dontSendNotification);
    statusLabel.setColour(juce::Label::textColourId, kTextMuted);
    statusLabel.setFont(StudioTheme::makeMono(10.0f));
    statusLabel.setVisible(false); // Replaced by sleek Engineer Info View footer
    contentRoot.addChildComponent(statusLabel);

    waveformView.setOnClickAudition([this]() { audioProcessor.triggerSingleAudition(); });
    waveformView.onHoverInfo = [this](const juce::String& t) { setInfoHover(t); };
    waveformView.onPostChainChanged = [this](const PostChainParams& pc, bool commit) {
        audioProcessor.setPostChainParams(pc, commit);
        if (commit)
            refreshPostChainUi();
    };
    contentRoot.addAndMakeVisible(waveformView);

    meterBridge.onHoverInfo = [this](const juce::String& t) { setInfoHover(t); };
    contentRoot.addAndMakeVisible(meterBridge);

    autoTrimButton.getProperties().set("hwIcon", "scissors");
    autoTrimButton.setTooltip("Auto-trim silences + recalage zero-crossing (-52 dB)");
    autoTrimButton.onClick = [this]() {
        audioProcessor.applyAutoTrimZeroCross();
        refreshPostChainUi();
    };
    contentRoot.addAndMakeVisible(autoTrimButton);

    adsrToggleButton.setClickingTogglesState(true);
    adsrToggleButton.setTooltip("Activer l'editeur d'enveloppe ADSR graphique sur la forme d'onde");
    adsrToggleButton.onClick = [this]() {
        auto pc = audioProcessor.getPostChainParams();
        pc.adsrEnabled = adsrToggleButton.getToggleState();
        audioProcessor.setPostChainParams(pc, true);
        refreshPostChainUi();
    };
    contentRoot.addAndMakeVisible(adsrToggleButton);

    reverseButton.getProperties().set("hwIcon", "reverse");
    reverseButton.setClickingTogglesState(true);
    reverseButton.setToggleState(audioProcessor.isReverseEnabled(), juce::dontSendNotification);
    reverseButton.onClick = [this]() {
        audioProcessor.setReverseEnabled(reverseButton.getToggleState());
        refreshPostTransformButtons();
    };
    contentRoot.addAndMakeVisible(reverseButton);

    normLabel.setColour(juce::Label::textColourId, kTextMuted);
    normLabel.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
    normLabel.setJustificationType(juce::Justification::centredRight);
    contentRoot.addAndMakeVisible(normLabel);

    for (size_t i = 0; i < normButtons.size(); ++i)
    {
        auto& btn = normButtons[i];
        btn.setButtonText(kNormLabels[i]);
        btn.onClick = [this, i]() {
            audioProcessor.setNormTargetDb(kNormTargetsDb[i]);
            refreshPostTransformButtons();
        };
        contentRoot.addAndMakeVisible(btn);
    }
    refreshPostTransformButtons();

    filenameLabel.setColour(juce::Label::textColourId, kTextMuted);
    filenameLabel.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
    filenameLabel.setJustificationType(juce::Justification::centredRight);
    contentRoot.addAndMakeVisible(filenameLabel);

    filenameTemplateEditor.setMultiLine(false);
    filenameTemplateEditor.setText(audioProcessor.getFilenameTemplate(), juce::dontSendNotification);
    filenameTemplateEditor.setTooltip("Tokens : {cat}, {sound}, {genre}, {key}, {bpm}, {date}, {seed}");
    filenameTemplateEditor.setColour(juce::TextEditor::backgroundColourId, kSurfaceDark);
    filenameTemplateEditor.setColour(juce::TextEditor::textColourId, kTextPrimary);
    filenameTemplateEditor.setColour(juce::TextEditor::outlineColourId, kBorderSeam);
    filenameTemplateEditor.setColour(juce::TextEditor::focusedOutlineColourId, activeAccent);
    filenameTemplateEditor.onTextChange = [this]() {
        audioProcessor.setFilenameTemplate(filenameTemplateEditor.getText());
    };
    contentRoot.addAndMakeVisible(filenameTemplateEditor);

    dragFormatBox.addItem("Drag WAV", 1);
    dragFormatBox.addItem("Drag MP3", 2);
    dragFormatBox.setSelectedId(audioProcessor.isDragExportFormatMp3() ? 2 : 1, juce::dontSendNotification);
    dragFormatBox.onChange = [this]() {
        audioProcessor.setDragExportFormatMp3(dragFormatBox.getSelectedId() == 2);
    };
    contentRoot.addAndMakeVisible(dragFormatBox);

    playButton.getProperties().set("hwPlayIcon", true);
    playButton.setTooltip("Ecouter One-Shot");
    playButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    contentRoot.addAndMakeVisible(playButton);
    playButton.onClick = [this]() { audioProcessor.triggerSingleAudition(); };

    loopButton.getProperties().set("hwIcon", "loop");
    loopButton.setClickingTogglesState(true);
    loopButton.setToggleState(apvts.getRawParameterValue("loopEnabled")->load() >= 0.5f, juce::dontSendNotification);
    loopButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    loopButton.setColour(juce::TextButton::textColourOnId, activeAccentBright);
    contentRoot.addAndMakeVisible(loopButton);
    loopButton.onClick = [this, &apvts]() {
        if (auto* param = apvts.getParameter("loopEnabled"))
            param->setValueNotifyingHost(loopButton.getToggleState() ? 1.0f : 0.0f);
    };

    loopBpmLabel.setColour(juce::Label::textColourId, kTextMuted);
    loopBpmLabel.setFont(StudioTheme::makeMono(9.5f, true));
    contentRoot.addAndMakeVisible(loopBpmLabel);

    loopBpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    loopBpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
    loopBpmSlider.setTextBoxIsEditable(true);
    loopBpmSlider.setDoubleClickReturnValue(true, 128.0);
    contentRoot.addAndMakeVisible(loopBpmSlider);
    loopBpmAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "loopBpm", loopBpmSlider);

    dragToFlButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    contentRoot.addAndMakeVisible(dragToFlButton);

    exportWavButton.getProperties().set("hwIcon", "export");
    exportWavButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    contentRoot.addAndMakeVisible(exportWavButton);
    exportWavButton.onClick = [this]() { chooseAndExportWav(); };

    exportMp3Button.getProperties().set("hwIcon", "export");
    exportMp3Button.getProperties().set("hwPrimary", true);
    contentRoot.addAndMakeVisible(exportMp3Button);
    exportMp3Button.onClick = [this]() { chooseAndExportMp3(); };

    historyLabel.setColour(juce::Label::textColourId, kTextMuted);
    historyLabel.setFont(StudioTheme::makeDisplay(11.0f));
    contentRoot.addAndMakeVisible(historyLabel);

    prevHistoryButton.setButtonText("");
    prevHistoryButton.getProperties().set("hwIcon", "prev");
    prevHistoryButton.setTooltip("Prise precedente (A/B)");
    prevHistoryButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    contentRoot.addAndMakeVisible(prevHistoryButton);
    prevHistoryButton.onClick = [this]() { audioProcessor.stepHistory(-1); };

    nextHistoryButton.setButtonText("");
    nextHistoryButton.getProperties().set("hwIcon", "next");
    nextHistoryButton.setTooltip("Prise suivante (A/B)");
    nextHistoryButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    contentRoot.addAndMakeVisible(nextHistoryButton);
    nextHistoryButton.onClick = [this]() { audioProcessor.stepHistory(1); };

    contentRoot.addAndMakeVisible(historyBox);
    historyBox.onChange = [this]() {
        if (updatingHistoryBox)
            return;
        const int selectedId = historyBox.getSelectedId();
        if (selectedId > 0)
            audioProcessor.recallHistoryEntry(static_cast<uint64_t>(selectedId));
    };

    contentRoot.addAndMakeVisible(starRatingBar);
    submitFeedbackButton.setColour(juce::TextButton::textColourOffId, kTextMuted);
    submitFeedbackButton.onClick = [this]() {
        const int rating = starRatingBar.getRating();
        audioProcessor.submitActiveSampleFeedback(rating);
        refreshFeedbackUi();
        statusLabel.setText(audioProcessor.getLastEngineStatus(), juce::dontSendNotification);
    };
    contentRoot.addAndMakeVisible(submitFeedbackButton);

    // Collapsible overlay layer for "Modification audio" (rendered above the compact body)
    modLayerRoot.paintCallback = [this](juce::Graphics& g) { paintModLayer(g); };
    modLayerRoot.setInterceptsMouseClicks(true, true);
    contentRoot.addChildComponent(modLayerRoot);

    // 10 vertical hardware sliders (laid out in 2 banks of 5 inside overlay layer)
    for (size_t i = 0; i < dspControls.size(); ++i)
    {
        auto& ctrl = dspControls[i];
        ctrl.paramId = kDspIds[i];
        ctrl.title = kDspTitles[i];

        ctrl.label.setText(ctrl.title, juce::dontSendNotification);
        ctrl.label.setColour(juce::Label::textColourId, kTextPrimary.withAlpha(0.88f));
        ctrl.label.setFont(StudioTheme::makeDisplay(10.5f));
        ctrl.label.setJustificationType(juce::Justification::centred);
        modLayerRoot.addAndMakeVisible(ctrl.label);

        ctrl.slider.setSliderStyle(juce::Slider::LinearVertical);
        ctrl.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 17);
        ctrl.slider.setTextBoxIsEditable(true);
        ctrl.slider.setVelocityBasedMode(false);
        ctrl.slider.setMouseDragSensitivity(160);
        if (auto* p = apvts.getParameter(ctrl.paramId))
        {
            const float defVal = p->convertFrom0to1(p->getDefaultValue());
            ctrl.slider.setDoubleClickReturnValue(true, static_cast<double>(defVal));
        }
        ctrl.slider.onDragStart = [this]() { audioProcessor.pushUndoSnapshot(); };
        ctrl.slider.onValueChange = [this, i]() {
            auto& c = dspControls[i];
            setInfoHover(c.label.getText() + ": " + juce::String(c.slider.getValue(), 2)
                         + "  (Shift+drag fin, double-clic reset)");
        };
        modLayerRoot.addAndMakeVisible(ctrl.slider);

        ctrl.lockButton = std::make_unique<LockPadlockButton>([this, i](bool locked) {
            audioProcessor.setParamLocked(static_cast<int>(i), locked);
            dspControls[i].slider.getProperties().set("knobLocked", locked);
            dspControls[i].slider.repaint();
        });
        const bool isLocked = audioProcessor.isParamLocked(static_cast<int>(i));
        ctrl.lockButton->setLocked(isLocked);
        ctrl.slider.getProperties().set("knobLocked", isLocked);
        modLayerRoot.addAndMakeVisible(*ctrl.lockButton);

        ctrl.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, ctrl.paramId, ctrl.slider);
    }

    // Hidden ComboBox retains exact native APVTS ComboBoxAttachment sync with TailRotaryKnob
    tailShapeBox.addItemList({ "Tight", "Round", "Boomy", "Gated" }, 1);
    modLayerRoot.addChildComponent(tailShapeBox);
    tailShapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "tailShape", tailShapeBox);

    tailRotaryKnob.setShapeIndex(juce::roundToInt(apvts.getRawParameterValue("tailShape")->load()));
    modLayerRoot.addAndMakeVisible(tailRotaryKnob);

    tailLockButton.setLocked(audioProcessor.isParamLocked(10));
    modLayerRoot.addAndMakeVisible(tailLockButton);

    modLayerRoot.addAndMakeVisible(macroXyPad);

    // Master Post-Chain controls inside Modification overlay
    transferCurve.onHoverInfo = [this](const juce::String& t) { setInfoHover(t); };
    modLayerRoot.addAndMakeVisible(transferCurve);

    masterSectionLabel.setFont(StudioTheme::makeDisplay(10.5f));
    masterSectionLabel.setColour(juce::Label::textColourId, kTextMuted);
    modLayerRoot.addAndMakeVisible(masterSectionLabel);

    static constexpr std::array<const char*, 3> kOsLabels = { "1x", "2x", "4x" };
    static constexpr std::array<int, 3> kOsVals = { 1, 2, 4 };
    for (size_t i = 0; i < osButtons.size(); ++i)
    {
        auto& b = osButtons[i];
        b.setButtonText(kOsLabels[i]);
        b.setTooltip("Oversampling anti-aliasing (" + juce::String(kOsLabels[i]) + ")");
        b.onClick = [this, i]() {
            auto pc = audioProcessor.getPostChainParams();
            pc.oversamplingFactor = kOsVals[i];
            audioProcessor.setPostChainParams(pc, true);
            refreshPostChainUi();
        };
        modLayerRoot.addAndMakeVisible(b);
    }

    static constexpr std::array<const char*, 3> kCeilLabels = { "-0.1", "-0.3", "-1.0" };
    static constexpr std::array<float, 3> kCeilVals = { -0.1f, -0.3f, -1.0f };
    for (size_t i = 0; i < limiterCeilButtons.size(); ++i)
    {
        auto& b = limiterCeilButtons[i];
        b.setButtonText(kCeilLabels[i]);
        b.setTooltip("Plafond limiteur master (" + juce::String(kCeilLabels[i]) + " dBTP)");
        b.onClick = [this, i]() {
            auto pc = audioProcessor.getPostChainParams();
            pc.limiterCeilingDb = kCeilVals[i];
            audioProcessor.setPostChainParams(pc, true);
            refreshPostChainUi();
        };
        modLayerRoot.addAndMakeVisible(b);
    }

    limiterModeButton.setClickingTogglesState(true);
    limiterModeButton.setTooltip("Mode clipper/limiteur : Soft (tanh) ou Hard");
    limiterModeButton.onClick = [this]() {
        auto pc = audioProcessor.getPostChainParams();
        pc.limiterHardClip = limiterModeButton.getToggleState();
        audioProcessor.setPostChainParams(pc, true);
        refreshPostChainUi();
    };
    modLayerRoot.addAndMakeVisible(limiterModeButton);

    clipDriveLabel.setFont(StudioTheme::makeMono(9.0f, true));
    clipDriveLabel.setColour(juce::Label::textColourId, kTextMuted);
    modLayerRoot.addAndMakeVisible(clipDriveLabel);

    clipDriveSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    clipDriveSlider.setRange(0.0, 1.0, 0.01);
    clipDriveSlider.setDoubleClickReturnValue(true, 0.0);
    clipDriveSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 38, 18);
    clipDriveSlider.onValueChange = [this]() {
        auto pc = audioProcessor.getPostChainParams();
        pc.clipperDrive = static_cast<float>(clipDriveSlider.getValue());
        audioProcessor.setPostChainParams(pc, true);
        transferCurve.setCurveParams(pc.clipperDrive, pc.limiterCeilingDb, pc.limiterHardClip,
                                     audioProcessor.getPostChainMetrics().gainReductionDb);
    };
    modLayerRoot.addAndMakeVisible(clipDriveSlider);

    adsrCurveBox.addItemList({ "Exp", "Lin", "Log" }, 1);
    adsrCurveBox.setTooltip("Courbe d'enveloppe ADSR graphique");
    adsrCurveBox.onChange = [this]() {
        auto pc = audioProcessor.getPostChainParams();
        pc.adsrCurveMode = juce::jlimit(0, 2, adsrCurveBox.getSelectedId() - 1);
        audioProcessor.setPostChainParams(pc, true);
        refreshPostChainUi();
    };
    modLayerRoot.addAndMakeVisible(adsrCurveBox);

    tempoSyncBox.addItemList({ "FREE", "1/16", "1/8", "1/4", "1/2", "1B" }, 1);
    tempoSyncBox.setTooltip("Synchronisation tempo DAW (FL Studio PlayHead ou BPM boucle)");
    tempoSyncBox.onChange = [this]() {
        auto pc = audioProcessor.getPostChainParams();
        pc.tempoSyncDiv = juce::jlimit(0, 5, tempoSyncBox.getSelectedId() - 1);
        audioProcessor.setPostChainParams(pc, false);
        refreshPostChainUi();
    };
    modLayerRoot.addAndMakeVisible(tempoSyncBox);

    resetTrimButton.getProperties().set("hwIcon", "reset");
    resetTrimButton.setTooltip("Reinitialiser cuts, fades, ADSR, clipper, sync et reverse");
    resetTrimButton.onClick = [this]() {
        audioProcessor.resetTrimAndFades();
        refreshPostChainUi();
        setInfoHover("Edition reinitialisee (cuts, fades, ADSR, clipper, sync, reverse).");
    };
    modLayerRoot.addAndMakeVisible(resetTrimButton);

    dspTitleLabel.setText("DSP & MASTERING", juce::dontSendNotification);
    dspTitleLabel.setColour(juce::Label::textColourId, kTextPrimary);
    dspTitleLabel.setFont(StudioTheme::makeDisplay(14.0f));
    modLayerRoot.addAndMakeVisible(dspTitleLabel);

    dspSubtitleLabel.setText("Shift+drag fin  |  Double-clic reset  |  Clic valeur pour saisie", juce::dontSendNotification);
    dspSubtitleLabel.setColour(juce::Label::textColourId, kTextMuted);
    dspSubtitleLabel.setFont(StudioTheme::makeMono(9.2f));
    modLayerRoot.addAndMakeVisible(dspSubtitleLabel);

    tailShapeLabel.setColour(juce::Label::textColourId, kTextMuted);
    tailShapeLabel.setFont(StudioTheme::makeDisplay(10.0f));
    modLayerRoot.addAndMakeVisible(tailShapeLabel);

    resetAiButton.getProperties().set("hwIcon", "reset");
    resetAiButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    modLayerRoot.addAndMakeVisible(resetAiButton);
    resetAiButton.onClick = [this]() { audioProcessor.resetDspToAiBaseline(); };

    undoButton.setButtonText("");
    undoButton.getProperties().set("hwIcon", "undo");
    undoButton.setTooltip("Annuler (Ctrl+Z)");
    undoButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    undoButton.onClick = [this]() { audioProcessor.undo(); };
    undoButton.setEnabled(audioProcessor.canUndo());
    modLayerRoot.addAndMakeVisible(undoButton);

    redoButton.setButtonText("");
    redoButton.getProperties().set("hwIcon", "redo");
    redoButton.setTooltip("Retablir (Ctrl+Y)");
    redoButton.setColour(juce::TextButton::textColourOffId, kTextPrimary);
    redoButton.onClick = [this]() { audioProcessor.redo(); };
    redoButton.setEnabled(audioProcessor.canRedo());
    modLayerRoot.addAndMakeVisible(redoButton);

    infoFooterLabel.setFont(StudioTheme::makeMono(9.5f));
    infoFooterLabel.setJustificationType(juce::Justification::centredLeft);
    contentRoot.addAndMakeVisible(infoFooterLabel);

    // Manual overlay layer (mutually exclusive with Modification audio)
    manualLayerRoot.paintCallback = [this](juce::Graphics& g) { paintManualLayer(g); };
    manualLayerRoot.setInterceptsMouseClicks(true, true);
    contentRoot.addChildComponent(manualLayerRoot);

    // Bottom-right corner buttons pinned ABOVE overlay layers (Manual left, Settings Gear right)
    contentRoot.addAndMakeVisible(manualToggleButton);
    contentRoot.addAndMakeVisible(settingsToggleButton);
    modLayerRoot.toFront(false);
    manualLayerRoot.toFront(false);
    manualToggleButton.toFront(false);
    settingsToggleButton.toFront(false);

    for (const char* id : kDspIds)
        apvts.addParameterListener(id, this);
    apvts.addParameterListener("durationMs", this);
    apvts.addParameterListener("tailShape", this);
    apvts.addParameterListener("lockedKeyIndex", this);
    apvts.addParameterListener("category", this);
    apvts.addParameterListener("soundType", this);

    refreshHistoryComboBox();
    lastSyncedHistoryRevision = audioProcessor.getHistoryRevision();
    lastSyncedUndoRevision = audioProcessor.getUndoRevision();
    activeTheme = audioProcessor.getThemeMode() == 1 ? StudioThemeId::LightLab : StudioThemeId::DarkMatte;
    applyTheme(activeTheme);
    applyCategoryAccent(juce::roundToInt(apvts.getRawParameterValue("category")->load()));
    updateDspControlLabels();
    refreshPostChainUi();
    refreshOscilloscope();
    lastTimerSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    startTimerHz(60);
    layoutContent();

    int initW = kBaseWidth;
    int initH = kBaseHeight;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto userArea = display->userArea;
        const double maxFitW = static_cast<double>(userArea.getWidth()) * 0.86;
        const double maxFitH = static_cast<double>(userArea.getHeight()) * 0.84;
        const double fitScale = juce::jmin(1.0, maxFitW / static_cast<double>(kBaseWidth),
                                                maxFitH / static_cast<double>(kBaseHeight));
        initW = juce::jmax(672, juce::roundToInt(static_cast<double>(kBaseWidth) * fitScale));
        initH = juce::jmax(376, juce::roundToInt(static_cast<double>(kBaseHeight) * fitScale));
    }

    setResizable(true, true);
    setResizeLimits(672, 376, 1680, 939);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio(static_cast<double>(kBaseWidth) / static_cast<double>(kBaseHeight));

    setSize(initW, initH);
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

void OneShotForgeAudioProcessorEditor::clearPromptsForInstrumentSwitch()
{
    promptEditor.setText({}, juce::dontSendNotification);
    audioProcessor.setCurrentPrompt({});
    vocalTextEditor.setText({}, juce::dontSendNotification);
    audioProcessor.setCurrentVocalText({});
}

void OneShotForgeAudioProcessorEditor::applyRandomPrompt()
{
    auto& apvts = audioProcessor.getApvts();
    const int curType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());

    const uint64_t seed = static_cast<uint64_t>(juce::Time::getHighResolutionTicks())
                        ^ (++randomPromptCounter * 2654435761ull);
    const auto newPrompt = PromptConditioner::generateRandomPrompt(curType, seed);
    promptEditor.setText(newPrompt, juce::dontSendNotification);
    audioProcessor.setCurrentPrompt(newPrompt);

    if ((curType == 4 || curType == 23) && vocalTextEditor.getText().trim().isEmpty())
    {
        const juce::String defaultText = (curType == 23)
            ? juce::String::fromUTF8("le g\xc3\xa2teau est un mensonge")
            : juce::String("the cake is a lie");
        vocalTextEditor.setText(defaultText, juce::dontSendNotification);
        audioProcessor.setCurrentVocalText(defaultText);
    }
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
            simpleStyleMode ? activeAccent : kTextPrimary.withAlpha(0.84f));
    }

    dspTitleLabel.setText(
        simpleStyleMode ? "Modification Audio - Style & Controles" : "Modification Audio - DSP & Faders",
        juce::dontSendNotification);
    dspSubtitleLabel.setText(
        simpleStyleMode
            ? "Mode simplifie contextuel adapte a l'instrument actif : chaque fader agit en temps reel."
            : "Faders physiques 2x5 et selecteur rotatif Tail : chaque reglage recalcule le one-shot instantanement.",
        juce::dontSendNotification);
    tailShapeLabel.setText(simpleStyleMode ? "STYLE QUEUE" : "COURBE TAIL", juce::dontSendNotification);
    tailShapeLabel.setColour(juce::Label::textColourId, simpleStyleMode ? activeAccent : kTextMuted);
    loopButton.setButtonText(getContextualLoopButtonText(curType));
    contentRoot.repaint();
    modLayerRoot.repaint();
}

void OneShotForgeAudioProcessorEditor::refreshPostTransformButtons()
{
    const bool rev = audioProcessor.isReverseEnabled();
    reverseButton.setToggleState(rev, juce::dontSendNotification);
    reverseButton.getProperties().set("ledActive", rev);
    reverseButton.setColour(juce::TextButton::textColourOffId, rev ? activeAccentBright : kTextPrimary);
    reverseButton.setColour(juce::TextButton::textColourOnId, activeAccentBright);
    reverseButton.repaint();

    const float curDb = audioProcessor.getNormTargetDb();
    for (size_t i = 0; i < normButtons.size(); ++i)
    {
        const bool active = std::abs(curDb - kNormTargetsDb[i]) < 0.2f;
        normButtons[i].getProperties().set("ledActive", active);
        normButtons[i].setColour(juce::TextButton::textColourOffId, active ? activeAccentBright : kTextMuted);
        normButtons[i].repaint();
    }
}

void OneShotForgeAudioProcessorEditor::applyDefaultDurationForSound(int soundType)
{
    if (auto* durParam = audioProcessor.getApvts().getParameter("durationMs"))
    {
        const int targetMs = getDefaultDurationForSound(soundType);
        durParam->setValueNotifyingHost(durParam->convertTo0to1(static_cast<float>(targetMs)));
    }
}

bool OneShotForgeAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    if (key.isKeyCode(juce::KeyPress::escapeKey))
    {
        if (manualLayerVisible) { setManualLayerVisible(false); return true; }
        if (modLayerVisible) { setModLayerVisible(false); return true; }
    }

    if (promptEditor.hasKeyboardFocus(true)
        || vocalTextEditor.hasKeyboardFocus(true)
        || filenameTemplateEditor.hasKeyboardFocus(true))
    {
        return false;
    }

    if (key.getModifiers().isCommandDown())
    {
        if (key.isKeyCode('Z') || key.isKeyCode('z'))
            return key.getModifiers().isShiftDown() ? audioProcessor.redo() : audioProcessor.undo();
        if (key.isKeyCode('Y') || key.isKeyCode('y'))
            return audioProcessor.redo();
        return false;
    }

    if (key.isKeyCode(juce::KeyPress::spaceKey))
    {
        audioProcessor.triggerSingleAudition();
        return true;
    }
    if (key.isKeyCode('G') || key.isKeyCode('g'))
    {
        generateButton.triggerClick();
        return true;
    }
    if (key.isKeyCode('R') || key.isKeyCode('r'))
    {
        applyRandomPrompt();
        return true;
    }
    if (key.isKeyCode('M') || key.isKeyCode('m'))
    {
        setModLayerVisible(!modLayerVisible);
        return true;
    }
    if (key.isKeyCode('T') || key.isKeyCode('t'))
    {
        applyTheme(activeTheme == StudioThemeId::DarkMatte ? StudioThemeId::LightLab : StudioThemeId::DarkMatte);
        return true;
    }
    return false;
}

void OneShotForgeAudioProcessorEditor::setInfoHover(const juce::String& text)
{
    infoHoverText = text;
}

void OneShotForgeAudioProcessorEditor::applyTheme(StudioThemeId id)
{
    activeTheme = id;
    audioProcessor.setThemeMode(id == StudioThemeId::LightLab ? 1 : 0);
    studioLookAndFeel.setTheme(id);
    waveformView.setTheme(id);
    meterBridge.setTheme(id);
    transferCurve.setTheme(id);
    themeToggleButton.getProperties().set("hwIcon", id == StudioThemeId::LightLab ? "moon" : "sun");

    const auto p = StudioTheme::getPalette(id);
    for (auto* lbl : { &soundTypeLabel, &vocalGenderLabel, &vocalFormantLabel, &vocalMelodyLabel,
                       &durationLabel, &promptLabel, &vocalTextLabel, &normLabel, &filenameLabel,
                       &loopBpmLabel, &historyLabel, &tailShapeLabel, &dspSubtitleLabel,
                       &masterSectionLabel, &clipDriveLabel, &infoFooterLabel })
    {
        lbl->setColour(juce::Label::textColourId, p.textMuted);
    }
    dspTitleLabel.setColour(juce::Label::textColourId, p.textPrimary);
    for (auto& ctrl : dspControls)
        ctrl.label.setColour(juce::Label::textColourId, simpleStyleMode ? activeAccent : p.textPrimary);

    promptEditor.applyColourToAllText(p.textPrimary);
    vocalTextEditor.applyColourToAllText(p.textPrimary);
    filenameTemplateEditor.applyColourToAllText(p.textPrimary);

    refreshPostChainUi();
    contentRoot.repaint();
    modLayerRoot.repaint();
    manualLayerRoot.repaint();
    repaint();
}

void OneShotForgeAudioProcessorEditor::refreshPostChainUi()
{
    const auto pc = audioProcessor.getPostChainParams();
    const auto m = audioProcessor.getPostChainMetrics();
    waveformView.setPostChainParams(pc);
    transferCurve.setCurveParams(pc.clipperDrive, pc.limiterCeilingDb, pc.limiterHardClip, m.gainReductionDb);

    adsrToggleButton.setToggleState(pc.adsrEnabled, juce::dontSendNotification);
    adsrToggleButton.getProperties().set("ledActive", pc.adsrEnabled);
    adsrCurveBox.setSelectedId(pc.adsrCurveMode + 1, juce::dontSendNotification);
    tempoSyncBox.setSelectedId(pc.tempoSyncDiv + 1, juce::dontSendNotification);
    clipDriveSlider.setValue(pc.clipperDrive, juce::dontSendNotification);
    limiterModeButton.setToggleState(pc.limiterHardClip, juce::dontSendNotification);
    limiterModeButton.setButtonText(pc.limiterHardClip ? "Hard" : "Soft");
    limiterModeButton.getProperties().set("ledActive", pc.limiterHardClip);

    static constexpr std::array<int, 3> kOsVals = { 1, 2, 4 };
    for (size_t i = 0; i < osButtons.size(); ++i)
        osButtons[i].getProperties().set("ledActive", pc.oversamplingFactor == kOsVals[i]);

    static constexpr std::array<float, 3> kCeilVals = { -0.1f, -0.3f, -1.0f };
    for (size_t i = 0; i < limiterCeilButtons.size(); ++i)
        limiterCeilButtons[i].getProperties().set("ledActive", std::abs(pc.limiterCeilingDb - kCeilVals[i]) < 0.08f);

    for (auto& b : osButtons) b.repaint();
    for (auto& b : limiterCeilButtons) b.repaint();
    limiterModeButton.repaint();
    adsrToggleButton.repaint();
    const bool rev = audioProcessor.isReverseEnabled();
    reverseButton.setToggleState(rev, juce::dontSendNotification);
    reverseButton.getProperties().set("ledActive", rev);
    reverseButton.repaint();
}

void OneShotForgeAudioProcessorEditor::applyCategoryAccent(int catIdx)
{
    const int idx = juce::jlimit(0, static_cast<int>(kCategoryAccents.size()) - 1, catIdx);
    const auto& pal = kCategoryAccents[static_cast<size_t>(idx)];
    activeAccent       = pal.accent;
    activeAccentBright = pal.bright;
    activeAccentDim    = pal.dim;

    studioLookAndFeel.setAccentColour(activeAccent, activeAccentBright, activeAccentDim);
    waveformView.setAccentColour(activeAccent);
    meterBridge.setAccentColour(activeAccent);
    transferCurve.setAccentColour(activeAccent);
    uiModeToggle.setAccentColour(activeAccent, activeAccentBright);
    channelModeToggle.setAccentColour(activeAccent, activeAccentBright);
    tailRotaryKnob.setAccentColour(activeAccent, activeAccentBright);
    tailLockButton.setAccentColour(activeAccent, activeAccentBright);
    macroXyPad.setAccentColour(activeAccent, activeAccentBright);
    starRatingBar.setAccentColour(activeAccent, activeAccentBright);
    manualToggleButton.setAccentColour(activeAccent, activeAccentBright);
    settingsToggleButton.setAccentColour(activeAccent, activeAccentBright);

    for (auto& ctrl : dspControls)
    {
        if (ctrl.lockButton != nullptr)
            ctrl.lockButton->setAccentColour(activeAccent, activeAccentBright);
        ctrl.slider.repaint();
    }

    brandLabel.setColour(juce::Label::textColourId, activeAccent);
    v0NoticeLabel.setColour(juce::Label::textColourId, activeAccentBright);
    promptEditor.setColour(juce::TextEditor::focusedOutlineColourId, activeAccent);
    vocalTextEditor.setColour(juce::TextEditor::focusedOutlineColourId, activeAccent);
    loopButton.setColour(juce::TextButton::textColourOnId, activeAccentBright);

    refreshPostTransformButtons();
    refreshPostChainUi();
    refreshFeedbackUi();
    durationSlider.repaint();
    loopBpmSlider.repaint();
    contentRoot.repaint();
    modLayerRoot.repaint();
}

void OneShotForgeAudioProcessorEditor::updateSoundTypeDropdown()
{
    auto& apvts = audioProcessor.getApvts();
    const int catIdx = juce::jlimit(0, 7, juce::roundToInt(apvts.getRawParameterValue("category")->load()));
    const int currentSoundType = juce::roundToInt(apvts.getRawParameterValue("soundType")->load());

    applyCategoryAccent(catIdx);

    auto styleTab = [this](juce::TextButton& btn, bool active) {
        btn.getProperties().set("ledActive", active);
        btn.setColour(juce::TextButton::textColourOffId, active ? activeAccentBright : kTextMuted);
        btn.repaint();
    };
    for (size_t i = 0; i < categoryTabButtons.size(); ++i)
        styleTab(categoryTabButtons[i], static_cast<int>(i) == catIdx);

    updatingSoundTypeUi = true;
    soundTypeBox.clear(juce::dontSendNotification);

    const bool wasVocalUi = vocalTextEditor.isVisible();

    int defaultSound = 0;
    auto isValidForCategory = [catIdx](int st) -> bool {
        switch (catIdx)
        {
            case 0: return st == 0 || st == 1 || st == 2 || st == 6 || st == 7
                        || (st >= 24 && st <= 28);
            case 1: return st == 5 || (st >= 29 && st <= 33);
            case 2: return st == 10 || st == 11 || st == 13 || (st >= 34 && st <= 36);
            case 3: return st == 9 || st == 14 || st == 16 || (st >= 37 && st <= 39);
            case 4: return st == 12 || st == 8 || st == 22 || (st >= 40 && st <= 42);
            case 5: return st == 3 || st == 18 || st == 19 || st == 20 || st == 21;
            case 6: return st == 4 || st == 23 || st == 43;
            case 7: return st == 15 || st == 17 || (st >= 44 && st <= 59);
            default: return false;
        }
    };

    switch (catIdx)
    {
        case 0: // Drums
            soundTypeBox.addItem("Kick", 1);
            soundTypeBox.addItem("Snare", 2);
            soundTypeBox.addItem("Hi-Hat", 3);
            soundTypeBox.addItem("OpenHat", 7);
            soundTypeBox.addItem("Tom", 8);
            soundTypeBox.addItem("Clap", 25);
            soundTypeBox.addItem("Shaker", 26);
            soundTypeBox.addItem("Crash", 27);
            soundTypeBox.addItem("Ride", 28);
            soundTypeBox.addItem("Cowbell", 29);
            defaultSound = 0;
            break;
        case 1: // Basse
            soundTypeBox.addItem("Bass", 6);
            soundTypeBox.addItem("808 Sub", 30);
            soundTypeBox.addItem("808 Spinz", 31);
            soundTypeBox.addItem("Reese Bass", 32);
            soundTypeBox.addItem("Contrebasse", 33);
            soundTypeBox.addItem("FM Growl Bass", 34);
            defaultSound = 5;
            break;
        case 2: // Cordes
            soundTypeBox.addItem("Harpe", 11);
            soundTypeBox.addItem("Violon", 12);
            soundTypeBox.addItem("Guitare", 14);
            soundTypeBox.addItem("Koto", 35);
            soundTypeBox.addItem("Banjo", 36);
            soundTypeBox.addItem("Violoncelle", 37);
            defaultSound = 10;
            break;
        case 3: // Vent
            soundTypeBox.addItem("Flute traversiere", 10);
            soundTypeBox.addItem("Accordeon", 15);
            soundTypeBox.addItem("Trompette", 17);
            soundTypeBox.addItem("Saxophone", 38);
            soundTypeBox.addItem(juce::String::fromUTF8("Fl\xc3\xbb" "te de pan"), 39);
            soundTypeBox.addItem("Ocarina", 40);
            defaultSound = 9;
            break;
        case 4: // Claviers
            soundTypeBox.addItem("Piano", 13);
            soundTypeBox.addItem("Bell", 9);
            soundTypeBox.addItem("Pluck", 23);
            soundTypeBox.addItem("Rhodes", 41);
            soundTypeBox.addItem("Marimba", 42);
            soundTypeBox.addItem("Vibraphone", 43);
            defaultSound = 12;
            break;
        case 5: // Synth
            soundTypeBox.addItem("Lead", 4);
            soundTypeBox.addItem("Pad", 19);
            soundTypeBox.addItem("Stab", 20);
            soundTypeBox.addItem("Acid 303", 21);
            soundTypeBox.addItem("Brass", 22);
            defaultSound = 3;
            break;
        case 6: // Vocals
            soundTypeBox.addItem("English", 5);
            soundTypeBox.addItem(juce::String::fromUTF8("Fran\xc3\xa7" "ais"), 24);
            soundTypeBox.addItem("Vocal Chop / Choir", 44);
            defaultSound = 4;
            break;
        case 7: // VFX
        default:
            soundTypeBox.addItem("Riser", 16);
            soundTypeBox.addItem("Noise / Texture", 18);
            soundTypeBox.addItem("Downlifter / Fall", 45);
            soundTypeBox.addItem("Impact / Boom", 46);
            soundTypeBox.addItem("Sub Drop", 47);
            soundTypeBox.addItem("Whoosh", 48);
            soundTypeBox.addItem("Braam", 49);
            soundTypeBox.addItem("Glitch / Stutter", 50);
            soundTypeBox.addItem("Laser / Zap", 51);
            soundTypeBox.addItem("Tape Stop", 52);
            soundTypeBox.addItem("Vinyl Crackle", 53);
            soundTypeBox.addItem("Ambience / Drone", 54);
            soundTypeBox.addItem("Alarm / Siren", 55);
            soundTypeBox.addItem("Radio Static", 56);
            soundTypeBox.addItem("Camera Shutter", 57);
            soundTypeBox.addItem("Heartbeat", 58);
            soundTypeBox.addItem("Thunder / Storm", 59);
            soundTypeBox.addItem("Rain / Water Drop", 60);
            defaultSound = 15;
            break;
    }

    const int targetSound = isValidForCategory(currentSoundType) ? currentSoundType : defaultSound;
    const bool isSpeechVocal = (targetSound == 4 || targetSound == 23);
    soundTypeLabel.setText(isSpeechVocal ? "LANGUE" : "SON", juce::dontSendNotification);
    soundTypeBox.setSelectedId(targetSound + 1, juce::dontSendNotification);
    if (!isValidForCategory(currentSoundType))
    {
        if (auto* st = apvts.getParameter("soundType"))
            st->setValueNotifyingHost(st->convertTo0to1(static_cast<float>(defaultSound)));
    }

    v0NoticeLabel.setVisible(false);
    generateButton.setEnabled(true);
    randomPromptButton.setEnabled(true);

    promptLabel.setVisible(isSpeechVocal);
    vocalGenderLabel.setVisible(isSpeechVocal);
    vocalGenderBox.setVisible(isSpeechVocal);
    vocalFormantLabel.setVisible(isSpeechVocal);
    vocalFormantSlider.setVisible(isSpeechVocal);
    vocalMelodyLabel.setVisible(isSpeechVocal);
    vocalMelodyBox.setVisible(isSpeechVocal);
    vocalTextLabel.setVisible(isSpeechVocal);
    vocalTextEditor.setVisible(isSpeechVocal);
    if (isSpeechVocal)
    {
        vocalGenderBox.changeItemText(1, "Femme");
        vocalGenderBox.changeItemText(2, "Homme");
        promptEditor.setTextToShowWhenEmpty(
            targetSound == 23
                ? juce::String::fromUTF8("Voix grave, robotique, femme douce...")
                : juce::String("Deep voice, soft female, robot, whisper..."),
            kTextMuted.withAlpha(0.55f));
        vocalTextEditor.setTextToShowWhenEmpty(
            targetSound == 23
                ? juce::String::fromUTF8("le g\xc3\xa2teau est un mensonge")
                : juce::String("the cake is a lie"),
            kTextMuted.withAlpha(0.55f));
    }
    else
    {
        promptEditor.setTextToShowWhenEmpty(
            "Decrivez le son souhaite (ex: attaque seche, sub propre, saturation)...",
            kTextMuted.withAlpha(0.55f));
    }

    updatingSoundTypeUi = false;
    updateDspControlLabels();

    if (wasVocalUi != isSpeechVocal)
        layoutContent();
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

    const auto procVocalText = audioProcessor.getCurrentVocalText();
    if (!vocalTextEditor.hasKeyboardFocus(true) && vocalTextEditor.getText() != procVocalText)
        vocalTextEditor.setText(procVocalText, juce::dontSendNotification);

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
        submitFeedbackButton.setButtonText("Envoye OK");
        submitFeedbackButton.setColour(juce::TextButton::textColourOffId, kOkGreen);
    }
    else if (rating >= 1)
    {
        submitFeedbackButton.setButtonText("Submit (" + juce::String(rating) + "/5)");
        submitFeedbackButton.setColour(juce::TextButton::textColourOffId, activeAccentBright);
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
    const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = juce::jlimit(0.004f, 0.1f, static_cast<float>(nowSec - lastTimerSec));
    lastTimerSec = nowSec;

    const auto rev = audioProcessor.getHistoryRevision();
    if (rev != lastSyncedHistoryRevision)
    {
        lastSyncedHistoryRevision = rev;
        refreshHistoryComboBox();
        refreshPostChainUi();
    }

    const auto uRev = audioProcessor.getUndoRevision();
    if (uRev != lastSyncedUndoRevision)
    {
        lastSyncedUndoRevision = uRev;
        undoButton.setEnabled(audioProcessor.canUndo());
        redoButton.setEnabled(audioProcessor.canRedo());
        channelModeToggle.setStyleMode(audioProcessor.isStereoOutputEnabled());
        refreshPostTransformButtons();
    }

    const auto bRev = audioProcessor.getBatchRevision();
    if (bRev != lastSyncedBatchRevision)
    {
        lastSyncedBatchRevision = bRev;
        refreshBatchButtons();
    }

    const bool loopState = audioProcessor.getApvts().getRawParameterValue("loopEnabled")->load() >= 0.5f;
    if (loopButton.getToggleState() != loopState)
        loopButton.setToggleState(loopState, juce::dontSendNotification);

    const int tailIdx = juce::roundToInt(audioProcessor.getApvts().getRawParameterValue("tailShape")->load());
    tailRotaryKnob.setShapeIndex(tailIdx);

    const bool genActive = audioProcessor.isGeneratingAsync();
    if (genActive)
        genAnimPhase += dt * 1.15f;
    else
        genAnimPhase = 0.0f;

    waveformView.setGenerating(genActive, genAnimPhase);
    waveformView.setPlayhead(audioProcessor.isCurrentlyPlaying(), audioProcessor.getPlayheadProgress());

    const auto pm = audioProcessor.getPostChainMetrics();
    meterBridge.updateLevels(audioProcessor.getLivePeakL(), audioProcessor.getLivePeakR(),
                             audioProcessor.getLiveRmsL(), audioProcessor.getLiveRmsR(),
                             audioProcessor.consumeLiveClipFlag(), pm.gainReductionDb, dt);

    refreshOscilloscope();

    const juce::String line = genActive ? juce::String("Generation locale en cours...")
        : (infoHoverText.isNotEmpty() ? infoHoverText : audioProcessor.getLastEngineStatus());
    infoFooterLabel.setText(line, juce::dontSendNotification);
}

void OneShotForgeAudioProcessorEditor::refreshBatchButtons()
{
    const int count = audioProcessor.getBatchTakeCount();
    const int activeIdx = audioProcessor.getActiveBatchIndex();
    for (size_t i = 0; i < batchTakeButtons.size(); ++i)
    {
        const bool show = static_cast<int>(i) < count;
        batchTakeButtons[i].setVisible(show);
        const bool active = show && (static_cast<int>(i) == activeIdx);
        batchTakeButtons[i].getProperties().set("ledActive", active);
        batchTakeButtons[i].setColour(juce::TextButton::textColourOffId, active ? activeAccentBright : kTextMuted);
        batchTakeButtons[i].repaint();
    }
}

void OneShotForgeAudioProcessorEditor::refreshOscilloscope()
{
    const auto& apvts = audioProcessor.getApvts();
    const int dur = juce::roundToInt(apvts.getRawParameterValue("durationMs")->load());
    const int pitchDecay = juce::roundToInt(apvts.getRawParameterValue("pitchDecayMs")->load());
    const int bodyDecay = juce::roundToInt(apvts.getRawParameterValue("bodyDecayMs")->load());
    const float subHz = apvts.getRawParameterValue("endFreqHz")->load();
    const int bpm = juce::roundToInt(audioProcessor.getEffectiveBpm());
    const bool looping = apvts.getRawParameterValue("loopEnabled")->load() >= 0.5f;
    waveformView.setWaveformData(
        audioProcessor.getWaveformBins(180),
        dur,
        audioProcessor.getLastPeakDb(),
        audioProcessor.getLastRmsDb());
    waveformView.setSpectrumBins(audioProcessor.getSpectrumBins());
    waveformView.setStructureMarkers(
        pitchDecay, bodyDecay, subHz,
        loopButton.getButtonText() + "  " + juce::String(bpm) + " BPM",
        looping);
}

void OneShotForgeAudioProcessorEditor::triggerExternalDragToFlStudio()
{
    const auto dragFile = audioProcessor.exportCurrentTempDragFile();
    if (dragFile.existsAsFile())
    {
        statusLabel.setText("Glisser-deposer actif : " + dragFile.getFileName(), juce::dontSendNotification);
        performExternalDragDropOfFiles(juce::StringArray(dragFile.getFullPathName()), false, &dragToFlButton);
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
    const auto defaultName = audioProcessor.getFormattedExportBaseName() + ".wav";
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
    const auto defaultName = audioProcessor.getFormattedExportBaseName() + ".mp3";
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
    g.fillAll(StudioTheme::getPalette(activeTheme).canvas);
}

void OneShotForgeAudioProcessorEditor::setModLayerVisible(bool visible)
{
    if (visible && manualLayerVisible)
        setManualLayerVisible(false);
    modLayerVisible = visible;
    modLayerRoot.setVisible(visible);
    settingsToggleButton.setOpen(visible);
    if (visible)
    {
        refreshPostChainUi();
        modLayerRoot.toFront(false);
        manualToggleButton.toFront(false);
        settingsToggleButton.toFront(false);
        modLayerRoot.repaint();
    }
    repaint();
}

void OneShotForgeAudioProcessorEditor::setManualLayerVisible(bool visible)
{
    if (visible && modLayerVisible)
        setModLayerVisible(false);
    manualLayerVisible = visible;
    manualLayerRoot.setVisible(visible);
    manualToggleButton.setOpen(visible);
    if (visible)
    {
        manualLayerRoot.toFront(false);
        manualToggleButton.toFront(false);
        settingsToggleButton.toFront(false);
        manualLayerRoot.repaint();
    }
    repaint();
}

void OneShotForgeAudioProcessorEditor::paintCanvas(juce::Graphics& g)
{
    const auto p = StudioTheme::getPalette(activeTheme);
    g.fillAll(p.canvas);

    // 3-plane raised anodized/powdercoat main chassis with subtle micro-grain
    auto chassis = juce::Rectangle<int>(0, 0, kBaseWidth, kBaseHeight).reduced(8).toFloat();
    g.setColour(p.chassis);
    g.fillRoundedRectangle(chassis, 2.0f);
    StudioTheme::paintSurfaceGrain(g, chassis.toNearestInt(), activeTheme);
    g.setColour(p.bevelLight);
    g.drawHorizontalLine(static_cast<int>(chassis.getY() + 1.0f), chassis.getX() + 2.0f, chassis.getRight() - 2.0f);
    g.setColour(p.borderStrong);
    g.drawRoundedRectangle(chassis.reduced(0.5f), 2.0f, 1.0f);

    // Top control header plate + alignment ticks
    if (!headerPlateBounds.isEmpty())
    {
        StudioTheme::paintModulePlate(g, headerPlateBounds.toFloat(), p, true);
        // Minimalist engraved geometric brand mark beside ONESHOT FORGE wordmark
        const juce::Rectangle<float> markRect(static_cast<float>(headerPlateBounds.getX() + 76),
                                              static_cast<float>(headerPlateBounds.getY() + 13),
                                              20.0f, 20.0f);
        VectorIcons::drawBrandMark(g, markRect, p.textPrimary, activeAccent);
    }

    // Silkscreened prompt plate
    if (!promptPlateBounds.isEmpty())
        StudioTheme::paintModulePlate(g, promptPlateBounds.toFloat(), p, false);

    // Subtle chassis corner screws
    drawChassisScrew(g, chassis.getX() + 10.0f, chassis.getY() + 10.0f, 3.8f);
    drawChassisScrew(g, chassis.getRight() - 10.0f, chassis.getY() + 10.0f, 3.8f);
    drawChassisScrew(g, chassis.getX() + 10.0f, chassis.getBottom() - 10.0f, 3.8f);
    drawChassisScrew(g, chassis.getRight() - 10.0f, chassis.getBottom() - 10.0f, 3.8f);

    // Engineer Footer Bar (24 px): left Info View label, right compact DSP telemetry
    if (!footerBounds.isEmpty())
    {
        const auto fb = footerBounds.toFloat();
        g.setColour(p.wellAlt.interpolatedWith(p.chassis, activeTheme == StudioThemeId::LightLab ? 0.55f : 0.35f));
        g.fillRect(fb);
        g.setColour(p.border);
        g.drawHorizontalLine(static_cast<int>(fb.getY()), fb.getX(), fb.getRight());

        const auto pc = audioProcessor.getPostChainParams();
        const auto pm = audioProcessor.getPostChainMetrics();
        const float dcPct = pm.dcOffsetAfter * 100.0f;
        const float cpu = audioProcessor.getCpuLoadPercent();
        const juce::String modelTag = audioProcessor.isOnnxModelLoaded()
            ? audioProcessor.getLoadedOnnxModelName()
            : juce::String("DSP LOCAL");
        const juce::String rightMeta = "44.1 kHz   OS " + juce::String(pc.oversamplingFactor) + "x   DC "
            + juce::String(dcPct, 2) + "%   GR -" + juce::String(pm.gainReductionDb, 1)
            + " dB   CPU " + juce::String(cpu, 0) + "%   " + modelTag;

        g.setColour(p.textMuted);
        g.setFont(StudioTheme::makeMono(9.2f));
        g.drawText(rightMeta, footerBounds.reduced(10, 0), juce::Justification::centredRight, false);
    }
}

void OneShotForgeAudioProcessorEditor::paintModLayer(juce::Graphics& g)
{
    const auto p = StudioTheme::getPalette(activeTheme);
    const auto f = modLayerRoot.getLocalBounds().toFloat();
    g.setColour(p.chassis.withAlpha(0.98f));
    g.fillRect(f);
    StudioTheme::paintSurfaceGrain(g, modLayerRoot.getLocalBounds(), activeTheme);
    g.setColour(p.borderStrong);
    g.drawRect(f.reduced(0.5f), 1.0f);
    g.setColour(p.bevelLight);
    g.drawHorizontalLine(static_cast<int>(f.getY() + 1.0f), f.getX() + 1.0f, f.getRight() - 1.0f);

    if (!masterBarBounds.isEmpty())
        StudioTheme::paintModulePlate(g, masterBarBounds.toFloat(), p, false);

    auto drawSilkBank = [&](const juce::Rectangle<int>& r, const juce::String& title)
    {
        if (r.isEmpty()) return;
        StudioTheme::paintModulePlate(g, r.toFloat(), p, true);
        g.setColour(p.textMuted);
        g.setFont(StudioTheme::makeDisplay(10.0f));
        g.drawText(title, r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 14, juce::Justification::centredLeft, false);
        g.setColour(p.border);
        g.drawHorizontalLine(r.getY() + 20, static_cast<float>(r.getX() + 10), static_cast<float>(r.getRight() - 10));
    };

    drawSilkBank(bankABounds, simpleStyleMode ? "CORPS & ENVELOPPE" : "OSCILLATEUR & ENVELOPPE");
    drawSilkBank(bankBBounds, simpleStyleMode ? "TIMBRE & CARACTERE" : "SATURATION & FILTRE");
}

void OneShotForgeAudioProcessorEditor::paintManualLayer(juce::Graphics& g)
{
    const auto p = StudioTheme::getPalette(activeTheme);
    const auto f = manualLayerRoot.getLocalBounds().toFloat();
    g.setColour(p.chassis.withAlpha(0.98f));
    g.fillRect(f);
    StudioTheme::paintSurfaceGrain(g, manualLayerRoot.getLocalBounds(), activeTheme);
    g.setColour(p.borderStrong);
    g.drawRect(f.reduced(0.5f), 1.0f);

    auto body = manualLayerRoot.getLocalBounds().reduced(24, 18);
    g.setColour(activeAccent);
    g.setFont(StudioTheme::makeDisplay(11.0f));
    g.drawText("DOCUMENTATION EMBARQUEE - 100 % HORS-LIGNE", body.removeFromTop(16), juce::Justification::centredLeft);
    g.setColour(p.textPrimary);
    g.setFont(StudioTheme::makeDisplay(18.0f));
    g.drawText("Manuel OneShot Forge", body.removeFromTop(26), juce::Justification::centredLeft);
    body.removeFromTop(10);

    const int gap = 16;
    const int colW = (body.getWidth() - gap) / 2;
    const int rowH = (body.getHeight() - gap - 36) / 2;

    auto drawCard = [&](const juce::Rectangle<int>& r, const juce::String& title, const juce::String& text) {
        StudioTheme::paintModulePlate(g, r.toFloat(), p, false);
        auto inner = r.reduced(14, 12);
        g.setColour(activeAccent);
        g.setFont(StudioTheme::makeDisplay(11.5f));
        g.drawText(title, inner.removeFromTop(20), juce::Justification::centredLeft);
        g.setColour(p.textSecondary);
        g.setFont(StudioTheme::makeSans(11.0f));
        g.drawFittedText(text, inner, juce::Justification::topLeft, 9);
    };

    const juce::Rectangle<int> c1(body.getX(), body.getY(), colW, rowH);
    const juce::Rectangle<int> c2(body.getX() + colW + gap, body.getY(), colW, rowH);
    const juce::Rectangle<int> c3(body.getX(), body.getY() + rowH + gap, colW, rowH);
    const juce::Rectangle<int> c4(body.getX() + colW + gap, body.getY() + rowH + gap, colW, rowH);

    drawCard(c1, "1. GENERATION (60 SONS) & BATCH A/B/C/D",
             "Choisissez une categorie, le son, le genre et la tonalite Sub. "
             "Changer d'instrument vide automatiquement le prompt.\n"
             "Random (R) cree un prompt combinatoire unique. "
             "Batch x4 genere 4 prises (A/B/C/D) et sauvegarde votre preference dans batch_preferences.jsonl.");
    drawCard(c2, "2. SLIDERS DSP, ADSR & TRIM ZERO-CROSS",
             "Ouvrez DSP & Master (M) : 10 sliders verticaux avec cadenas, "
             "Shift+drag fin, double-clic reset et saisie numerique directe.\n"
             "Sur l'onde : poignees Trim/Fades, bouton Trim (auto-trim -52 dB + snap zero-crossing) "
             "et mode ADSR graphique (Exp / Lin / Log).");
    drawCard(c3, "3. MASTER, SYNC TEMPO & VOIX",
             "Master & Sync : oversampling 1x/2x/4x, limiteur/clipper SOFT/HARD (-0.1, -0.3, -1.0 dBTP, GR live) "
             "et suppression DC offset auto. Sync cale la duree sur le BPM DAW (1/16 a 1B).\n"
             "Mode Vocals : description a gauche, phrase a droite (Formant & Prosodie). "
             "Vocal Chop / Choir reste instrumental.");
    drawCard(c4, "4. RACCOURCIS, THEMES & EXPORT",
             "Espace: Ecouter | G: Generer | R: Random | M: Sliders DSP | T: Theme (Sombre/Clair)\n"
             "Ctrl+Z / Ctrl+Y: Annuler/Retablir (20 etapes) | Echap: Fermer le panneau\n"
             "Drag WAV (24-bit) ou MP3 (320k) vers FL Studio.\n"
             "Nommage: {cat} {sound} {genre} {key} {bpm} {date} {seed}");
}

void OneShotForgeAudioProcessorEditor::resized()
{
    const float w = static_cast<float>(juce::jmax(1, getWidth()));
    const float h = static_cast<float>(juce::jmax(1, getHeight()));
    const float scale = juce::jmin(w / static_cast<float>(kBaseWidth),
                                   h / static_cast<float>(kBaseHeight));
    const float offsetX = (w - static_cast<float>(kBaseWidth) * scale) * 0.5f;
    const float offsetY = (h - static_cast<float>(kBaseHeight) * scale) * 0.5f;

    contentRoot.setBounds(0, 0, kBaseWidth, kBaseHeight);
    contentRoot.setTransform(juce::AffineTransform::scale(scale).translated(offsetX, offsetY));
    layoutContent();
}

void OneShotForgeAudioProcessorEditor::layoutContent()
{
    auto area = juce::Rectangle<int>(0, 0, kBaseWidth, kBaseHeight).reduced(24, 16);

    // Reserve crisp 24 px Engineer Footer Bar at bottom
    footerBounds = juce::Rectangle<int>(8, kBaseHeight - 32, kBaseWidth - 16, 24);
    infoFooterLabel.setBounds(footerBounds.getX() + 10, footerBounds.getY(), 520, 24);
    area.removeFromBottom(24);

    // Top Control Plate (strict 8 px rhythm)
    headerPlateBounds = area.removeFromTop(104).expanded(4, 0);
    auto topBar = headerPlateBounds.reduced(12, 8);

    uiModeToggle.setBounds(topBar.removeFromLeft(50).withSizeKeepingCentre(50, 60));
    topBar.removeFromLeft(12);

    auto row1 = topBar.removeFromTop(30);
    row1.removeFromLeft(26); // space for engraved geometric brand mark
    brandLabel.setBounds(row1.removeFromLeft(120));
    row1.removeFromLeft(8);
    themeToggleButton.setBounds(row1.removeFromRight(30).reduced(1, 2));
    row1.removeFromRight(6);
    const int tabCount = static_cast<int>(categoryTabButtons.size());
    const int tabGap = 4;
    const int tabW = (row1.getWidth() - tabGap * (tabCount - 1)) / tabCount;
    for (int i = 0; i < tabCount; ++i)
    {
        categoryTabButtons[static_cast<size_t>(i)].setBounds(row1.removeFromLeft(tabW));
        if (i < tabCount - 1)
            row1.removeFromLeft(tabGap);
    }

    topBar.removeFromTop(6);
    auto row2 = topBar.removeFromTop(48);
    soundTypeLabel.setBounds(row2.removeFromLeft(46).withSizeKeepingCentre(46, 28));
    row2.removeFromLeft(4);
    if (vocalGenderBox.isVisible())
    {
        soundTypeBox.setBounds(row2.removeFromLeft(88).withSizeKeepingCentre(88, 26));
        row2.removeFromLeft(4);
        vocalGenderLabel.setBounds(row2.removeFromLeft(28).withSizeKeepingCentre(28, 26));
        row2.removeFromLeft(2);
        vocalGenderBox.setBounds(row2.removeFromLeft(90).withSizeKeepingCentre(90, 26));
        row2.removeFromLeft(4);
        vocalMelodyLabel.setBounds(row2.removeFromLeft(48).withSizeKeepingCentre(48, 26));
        row2.removeFromLeft(2);
        vocalMelodyBox.setBounds(row2.removeFromLeft(88).withSizeKeepingCentre(88, 26));
        row2.removeFromLeft(4);
        vocalFormantLabel.setBounds(row2.removeFromLeft(48).withSizeKeepingCentre(48, 26));
        row2.removeFromLeft(2);
        vocalFormantSlider.setBounds(row2.removeFromLeft(112).withSizeKeepingCentre(112, 24));
        row2.removeFromLeft(4);
        genreBox.setBounds(row2.removeFromLeft(110).withSizeKeepingCentre(110, 26));
        row2.removeFromLeft(4);
        keyLockBox.setBounds(row2.removeFromLeft(102).withSizeKeepingCentre(102, 26));
        row2.removeFromLeft(4);
        channelModeToggle.setBounds(row2.removeFromLeft(54).withSizeKeepingCentre(54, 44));
        row2.removeFromLeft(4);
        durationLabel.setBounds(row2.removeFromLeft(36).withSizeKeepingCentre(36, 26));
        row2.removeFromLeft(2);
        durationSlider.setBounds(row2.withSizeKeepingCentre(row2.getWidth(), 26));
    }
    else
    {
        soundTypeBox.setBounds(row2.removeFromLeft(160).withSizeKeepingCentre(160, 28));
        row2.removeFromLeft(8);
        genreBox.setBounds(row2.removeFromLeft(168).withSizeKeepingCentre(168, 28));
        row2.removeFromLeft(8);
        keyLockBox.setBounds(row2.removeFromLeft(168).withSizeKeepingCentre(168, 28));
        row2.removeFromLeft(8);
        channelModeToggle.setBounds(row2.removeFromLeft(56).withSizeKeepingCentre(56, 44));
        row2.removeFromLeft(8);
        durationLabel.setBounds(row2.removeFromLeft(44).withSizeKeepingCentre(44, 28));
        row2.removeFromLeft(4);
        durationSlider.setBounds(row2.withSizeKeepingCentre(row2.getWidth(), 28));
    }

    area.removeFromTop(10);

    if (v0NoticeLabel.isVisible())
        v0NoticeLabel.setBounds(area.removeFromTop(20));

    // Prompt Plate + Action Deck
    promptPlateBounds = area.removeFromTop(76);
    auto promptRow = promptPlateBounds.reduced(10, 8);
    auto rightActions = promptRow.removeFromRight(308);
    auto topActionRow = rightActions.removeFromTop(30);
    generateButton.setBounds(topActionRow.removeFromLeft(182).reduced(2, 0));
    loadOnnxButton.setBounds(topActionRow.reduced(2, 0));
    rightActions.removeFromTop(4);
    auto botActionRow = rightActions;
    batchButton.setBounds(botActionRow.removeFromLeft(90).reduced(2, 0));
    randomPromptButton.setBounds(botActionRow.removeFromLeft(94).reduced(2, 0));
    for (size_t i = 0; i < batchTakeButtons.size(); ++i)
        batchTakeButtons[i].setBounds(botActionRow.removeFromLeft(30).reduced(1, 0));
    promptRow.removeFromRight(10);
    if (vocalTextEditor.isVisible())
    {
        const int halfW = (promptRow.getWidth() - 8) / 2;
        auto voiceCol = promptRow.removeFromLeft(halfW);
        promptRow.removeFromLeft(8);
        auto textCol = promptRow;
        promptLabel.setBounds(voiceCol.removeFromTop(14));
        promptEditor.setBounds(voiceCol);
        vocalTextLabel.setBounds(textCol.removeFromTop(14));
        vocalTextEditor.setBounds(textCol);
    }
    else
    {
        promptEditor.setBounds(promptRow);
    }

    area.removeFromTop(10);

    // Recessed OLED Waveform + Stereo LED Peak/RMS/GR Meter Bridge
    auto waveRow = area.removeFromTop(212);
    meterBridge.setBounds(waveRow.removeFromRight(60));
    waveRow.removeFromRight(8);
    waveformView.setBounds(waveRow);

    area.removeFromTop(6);
    auto waveUtilRow = area.removeFromTop(24);
    reverseButton.setBounds(waveUtilRow.removeFromLeft(82));
    waveUtilRow.removeFromLeft(4);
    autoTrimButton.setBounds(waveUtilRow.removeFromLeft(66));
    waveUtilRow.removeFromLeft(4);
    adsrToggleButton.setBounds(waveUtilRow.removeFromLeft(56));
    waveUtilRow.removeFromLeft(12);
    normLabel.setBounds(waveUtilRow.removeFromLeft(40));
    waveUtilRow.removeFromLeft(4);
    for (size_t i = 0; i < normButtons.size(); ++i)
    {
        normButtons[i].setBounds(waveUtilRow.removeFromLeft(62).reduced(1, 0));
        if (i + 1 < normButtons.size())
            waveUtilRow.removeFromLeft(3);
    }
    dragFormatBox.setBounds(waveUtilRow.removeFromRight(92));
    waveUtilRow.removeFromRight(6);
    filenameTemplateEditor.setBounds(waveUtilRow.removeFromRight(232));
    waveUtilRow.removeFromRight(4);
    filenameLabel.setBounds(waveUtilRow.removeFromRight(36));

    area.removeFromTop(10);

    // Transport Row + Export Deck
    auto transportRow = area.removeFromTop(60);
    auto leftGroup = transportRow.removeFromLeft(316);
    playButton.setBounds(leftGroup.removeFromLeft(48).removeFromTop(34));
    leftGroup.removeFromLeft(8);
    auto loopCol = leftGroup.removeFromLeft(252);
    loopButton.setBounds(loopCol.removeFromTop(34));
    loopCol.removeFromTop(4);
    auto bpmRow = loopCol.removeFromTop(22);
    loopBpmLabel.setBounds(bpmRow.removeFromLeft(48));
    loopBpmSlider.setBounds(bpmRow);

    auto rightGroup = transportRow.removeFromRight(558);
    exportMp3Button.setBounds(rightGroup.removeFromRight(155).removeFromTop(34));
    rightGroup.removeFromRight(8);
    exportWavButton.setBounds(rightGroup.removeFromRight(155).removeFromTop(34));
    rightGroup.removeFromRight(8);
    dragToFlButton.setBounds(rightGroup.removeFromRight(232).removeFromTop(34));

    area.removeFromTop(8);

    // Session History (A/B) + 5-star Human Feedback
    auto historyRow = area.removeFromTop(28);
    historyLabel.setBounds(historyRow.removeFromLeft(110));
    prevHistoryButton.setBounds(historyRow.removeFromLeft(30).reduced(1, 1));
    nextHistoryButton.setBounds(historyRow.removeFromLeft(30).reduced(1, 1));
    historyRow.removeFromLeft(6);
    submitFeedbackButton.setBounds(historyRow.removeFromRight(104).reduced(2, 0));
    historyRow.removeFromRight(6);
    starRatingBar.setBounds(historyRow.removeFromRight(136).reduced(0, 1));
    historyRow.removeFromRight(8);
    historyBox.setBounds(historyRow.reduced(0, 1));

    // Bottom-right corner slots (above footer bar) for Manual (left) & Gear/DSP (right)
    settingsToggleButton.setBounds(kBaseWidth - 54, kBaseHeight - 72, 34, 34);
    manualToggleButton.setBounds(kBaseWidth - 94, kBaseHeight - 72, 34, 34);

    // Overlay layers (cover deck cleanly between header and engineer footer)
    modLayerRoot.setBounds(16, 126, kBaseWidth - 32, kBaseHeight - 162);
    manualLayerRoot.setBounds(16, 126, kBaseWidth - 32, kBaseHeight - 162);
    auto modArea = modLayerRoot.getLocalBounds().reduced(16, 12);

    // Top deck inside overlay: Tail Knob + Macro XY + Transfer Curve + Title/Actions
    auto tailRow = modArea.removeFromTop(100);
    tailRotaryKnob.setBounds(tailRow.removeFromLeft(224));
    tailRow.removeFromLeft(12);
    macroXyPad.setBounds(tailRow.removeFromLeft(256));
    tailRow.removeFromLeft(12);
    transferCurve.setBounds(tailRow.removeFromLeft(112).reduced(0, 2));
    tailRow.removeFromLeft(16);
    auto titleCol = tailRow.reduced(0, 2);
    auto tailHeaderRow = titleCol.removeFromTop(16);
    tailLockButton.setBounds(tailHeaderRow.removeFromLeft(16));
    tailHeaderRow.removeFromLeft(6);
    tailShapeLabel.setBounds(tailHeaderRow);
    dspTitleLabel.setBounds(titleCol.removeFromTop(20));
    dspSubtitleLabel.setBounds(titleCol.removeFromTop(16));
    titleCol.removeFromTop(4);
    auto actionBtnRow = titleCol.removeFromTop(26);
    resetAiButton.setBounds(actionBtnRow.removeFromLeft(156));
    actionBtnRow.removeFromLeft(6);
    undoButton.setBounds(actionBtnRow.removeFromLeft(34));
    actionBtnRow.removeFromLeft(4);
    redoButton.setBounds(actionBtnRow.removeFromLeft(34));

    modArea.removeFromTop(6);

    // Master Post-Chain strip: Oversampling (1x/2x/4x) | Limiter (-0.1/-0.3/-1.0, Soft/Hard, Clip) | ADSR Curve | Tempo Sync | Single Reset Edit
    masterBarBounds = modArea.removeFromTop(34);
    auto mRow = masterBarBounds.reduced(10, 5);
    masterSectionLabel.setBounds(mRow.removeFromLeft(94));
    for (size_t i = 0; i < osButtons.size(); ++i)
        osButtons[i].setBounds(mRow.removeFromLeft(34).reduced(1, 0));
    mRow.removeFromLeft(10);
    for (size_t i = 0; i < limiterCeilButtons.size(); ++i)
        limiterCeilButtons[i].setBounds(mRow.removeFromLeft(42).reduced(1, 0));
    mRow.removeFromLeft(4);
    limiterModeButton.setBounds(mRow.removeFromLeft(50));
    mRow.removeFromLeft(10);
    clipDriveLabel.setBounds(mRow.removeFromLeft(34));
    clipDriveSlider.setBounds(mRow.removeFromLeft(136));
    mRow.removeFromLeft(12);
    adsrCurveBox.setBounds(mRow.removeFromLeft(68));
    mRow.removeFromLeft(8);
    tempoSyncBox.setBounds(mRow.removeFromLeft(74));
    mRow.removeFromLeft(8);
    resetTrimButton.setBounds(mRow.removeFromLeft(100));

    modArea.removeFromTop(6);
    // Reserve bottom-right margin so corner gear/manual icons never overlap sliders
    modArea.removeFromBottom(36);

    // 2 banks of 5 full-height vertical studio sliders (5 | gap | 5)
    const int bankGap = 16;
    const int bankW = (modArea.getWidth() - bankGap) / 2;
    bankABounds = modArea.removeFromLeft(bankW);
    modArea.removeFromLeft(bankGap);
    bankBBounds = modArea;

    auto layoutBank = [this](const juce::Rectangle<int>& bankRect, size_t startIndex) {
        auto inner = bankRect.reduced(10, 6);
        inner.removeFromTop(18);
        const int colW = inner.getWidth() / 5;
        for (size_t i = 0; i < 5; ++i)
        {
            auto cell = juce::Rectangle<int>(
                inner.getX() + static_cast<int>(i) * colW,
                inner.getY(),
                colW,
                inner.getHeight()).reduced(2, 1);

            auto& ctrl = dspControls[startIndex + i];
            auto labelRow = cell.removeFromTop(18);
            if (ctrl.lockButton != nullptr)
            {
                ctrl.lockButton->setBounds(labelRow.removeFromRight(14).withSizeKeepingCentre(14, 14));
                labelRow.removeFromRight(2);
            }
            ctrl.label.setBounds(labelRow);
            cell.removeFromTop(2);
            ctrl.slider.setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 88),
                                                             cell.getHeight()));
        }
    };

    layoutBank(bankABounds, 0);
    layoutBank(bankBBounds, 5);

    modLayerRoot.toFront(false);
    manualLayerRoot.toFront(false);
    manualToggleButton.toFront(false);
    settingsToggleButton.toFront(false);
}
