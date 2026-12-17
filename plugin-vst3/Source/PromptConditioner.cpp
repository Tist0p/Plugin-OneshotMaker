#include "PromptConditioner.h"
#include <algorithm>
#include <cctype>
#include <regex>

namespace
{
const std::vector<MusicalKeyDef> kKeys = {
    { "free", "Libre (selon prompt)", 0.0 },
    { "C1",   "C1 - 32.70 Hz",        32.70 },
    { "C#1",  "C#1 - 34.65 Hz",       34.65 },
    { "D1",   "D1 - 36.71 Hz",        36.71 },
    { "D#1",  "D#1 - 38.89 Hz",       38.89 },
    { "E1",   "E1 - 41.20 Hz",        41.20 },
    { "F1",   "F1 - 43.65 Hz",        43.65 },
    { "F#1",  "F#1 - 46.25 Hz",       46.25 },
    { "G1",   "G1 - 49.00 Hz",        49.00 },
    { "G#1",  "G#1 - 51.91 Hz",       51.91 },
    { "A1",   "A1 - 55.00 Hz",        55.00 },
    { "A#1",  "A#1 - 58.27 Hz",       58.27 },
    { "B1",   "B1 - 61.74 Hz",        61.74 },
    { "C2",   "C2 - 65.41 Hz",        65.41 }
};

const std::vector<juce::String> kGenres = {
    "Techno",
    "Trap / Hip-Hop",
    "House",
    "Hardstyle / Raw",
    "Drum & Bass",
    "Afro / Dancehall",
    "Boom Bap / Lo-Fi",
    "EDM / Big Room",
    "Rock / Acoustique"
};

const std::array<std::vector<const char*>, 24> kKeywordGroups = {{
    { "sec", "tight", "dry" },
    { "court", "short", "snappy" },
    { "precis", "clean", "propre" },
    { "long", "sustain", "tenue" },
    { "rond", "ronde", "round" },
    { "boomy", "boom" },
    { "808" },
    { "lourd", "heavy", "gras" },
    { "gated", "gate", "coupe" },
    { "sub", "infra" },
    { "profond", "deep", "grave" },
    { "punchy", "punch", "percutant" },
    { "club", "coffre", "frappe" },
    { "cliquant", "claquante", "claque", "click" },
    { "attaque", "tranchant", "beater", "pointu" },
    { "laser", "psy" },
    { "doux", "douce", "feutre", "muffled", "soft" },
    { "distordu", "distortion" },
    { "sature", "saturation", "overdrive", "crunch" },
    { "industriel", "indus", "raw" },
    { "hard", "agressif", "mordant" },
    { "lo-fi", "lofi", "12-bit" },
    { "vintage", "analogique", "analog", "tape" },
    { "chaud", "warm" }
}};

bool containsAny(const std::string& text, std::initializer_list<const char*> words)
{
    for (const auto* w : words)
    {
        if (text.find(w) != std::string::npos)
            return true;
    }
    return false;
}
} // namespace

const std::vector<MusicalKeyDef>& PromptConditioner::getMusicalKeys()
{
    return kKeys;
}

const std::vector<juce::String>& PromptConditioner::getGenres()
{
    return kGenres;
}

juce::String PromptConditioner::normalizeAsciiLower(const juce::String& input)
{
    juce::String s = input.toLowerCase();
    s = s.replace("é", "e").replace("è", "e").replace("ê", "e").replace("ë", "e")
         .replace("à", "a").replace("â", "a").replace("ä", "a")
         .replace("î", "i").replace("ï", "i")
         .replace("ô", "o").replace("ö", "o")
         .replace("ù", "u").replace("û", "u").replace("ü", "u")
         .replace("ç", "c");
    return s;
}

KickDspParams PromptConditioner::parsePromptToDsp(const juce::String& prompt,
                                                  const juce::String& genre,
                                                  int durationMs,
                                                  int lockedKeyIndex)
{
    KickDspParams p;
    p.durationMs = juce::jlimit(150, 1200, durationMs);
    p.lockedKeyIndex = juce::jlimit(0, static_cast<int>(kKeys.size()) - 1, lockedKeyIndex);

    // Profil de base par genre
    const auto gNorm = normalizeAsciiLower(genre);
    double bodyRatio = 0.72;

    if (gNorm.contains("trap"))
    {
        p.startFreqHz = 175.0; p.endFreqHz = 41.20; p.pitchDecayMs = 58; bodyRatio = 0.85;
        p.transientClickGain = 0.30; p.transientToneHz = 2100.0; p.driveAmount = 0.24;
        p.subHarmonicBoost = 0.62; p.lowpassCutoffHz = 4200.0; p.punchBoostDb = 2.5;
        p.tailShape = TailShape::Boomy;
    }
    else if (gNorm.contains("house"))
    {
        p.startFreqHz = 255.0; p.endFreqHz = 55.0; p.pitchDecayMs = 32; bodyRatio = 0.68;
        p.transientClickGain = 0.58; p.transientToneHz = 3500.0; p.driveAmount = 0.22;
        p.subHarmonicBoost = 0.25; p.lowpassCutoffHz = 9200.0; p.punchBoostDb = 4.5;
        p.tailShape = TailShape::Tight;
    }
    else if (gNorm.contains("hardstyle"))
    {
        p.startFreqHz = 360.0; p.endFreqHz = 49.0; p.pitchDecayMs = 74; bodyRatio = 0.82;
        p.transientClickGain = 0.78; p.transientToneHz = 4200.0; p.driveAmount = 0.82;
        p.subHarmonicBoost = 0.45; p.lowpassCutoffHz = 12500.0; p.punchBoostDb = 5.5;
        p.tailShape = TailShape::Gated;
    }
    else if (gNorm.contains("drum & bass"))
    {
        p.startFreqHz = 295.0; p.endFreqHz = 58.27; p.pitchDecayMs = 26; bodyRatio = 0.62;
        p.transientClickGain = 0.64; p.transientToneHz = 3900.0; p.driveAmount = 0.40;
        p.subHarmonicBoost = 0.32; p.lowpassCutoffHz = 10500.0; p.punchBoostDb = 5.0;
        p.tailShape = TailShape::Tight;
    }
    else if (gNorm.contains("boom bap"))
    {
        p.startFreqHz = 165.0; p.endFreqHz = 61.74; p.pitchDecayMs = 36; bodyRatio = 0.70;
        p.transientClickGain = 0.26; p.transientToneHz = 1550.0; p.driveAmount = 0.32;
        p.subHarmonicBoost = 0.40; p.lowpassCutoffHz = 2100.0; p.punchBoostDb = 4.0;
        p.tailShape = TailShape::Round;
    }

    p.bodyDecayMs = static_cast<int>(p.durationMs * bodyRatio);

    const std::string text = normalizeAsciiLower(prompt).toStdString();
    juce::StringArray cues;

    if (containsAny(text, { "sec", "tight", "court", "short", "snappy", "precis", "clean", "propre" }))
    {
        p.bodyDecayMs = static_cast<int>(p.durationMs * 0.56);
        p.pitchDecayMs = static_cast<int>(p.pitchDecayMs * 0.72);
        p.tailShape = TailShape::Tight;
        cues.add("enveloppe seche");
    }
    if (containsAny(text, { "long", "ronde", "rond", "round", "boomy", "tenue", "sustain", "808", "lourd", "gras" }))
    {
        p.bodyDecayMs = static_cast<int>(p.durationMs * 0.84);
        p.subHarmonicBoost = juce::jmax(p.subHarmonicBoost, 0.58);
        p.tailShape = containsAny(text, { "808", "boomy", "lourd", "gras" }) ? TailShape::Boomy : TailShape::Round;
        cues.add("corps rond/boomy");
    }
    if (containsAny(text, { "gated", "gate", "coupe" }))
    {
        p.tailShape = TailShape::Gated;
        p.bodyDecayMs = static_cast<int>(p.durationMs * 0.82);
        cues.add("queue gated");
    }
    if (containsAny(text, { "sub", "profond", "deep", "grave", "basse", "infra" }))
    {
        p.endFreqHz = juce::jmin(p.endFreqHz, 44.0);
        p.subHarmonicBoost = juce::jlimit(0.0, 1.0, p.subHarmonicBoost + 0.18);
        cues.add("sub profond");
    }
    if (containsAny(text, { "punchy", "punch", "percutant", "club", "frappe", "coffre" }))
    {
        p.punchBoostDb = juce::jlimit(0.0, 9.0, p.punchBoostDb + 2.2);
        p.startFreqHz = juce::jlimit(110.0, 460.0, p.startFreqHz + 30.0);
        cues.add("punch 105 Hz");
    }
    if (containsAny(text, { "cliquant", "claquante", "claque", "click", "attaque", "tranchant", "beater", "pointu", "laser", "psy" }))
    {
        p.transientClickGain = juce::jlimit(0.0, 1.0, p.transientClickGain + 0.28);
        p.transientToneHz = juce::jlimit(900.0, 6500.0, p.transientToneHz + 1100.0);
        p.startFreqHz = juce::jlimit(110.0, 460.0, p.startFreqHz + 65.0);
        if (containsAny(text, { "laser", "psy" }))
            p.pitchDecayMs = juce::jlimit(14, 160, p.pitchDecayMs + 42);
        cues.add("attaque transitoire");
    }
    if (containsAny(text, { "doux", "douce", "feutre", "muffled", "mou", "sans click", "soft" }))
    {
        p.transientClickGain = juce::jlimit(0.05, 1.0, p.transientClickGain - 0.30);
        p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, 2600.0);
        cues.add("attaque adoucie");
    }
    if (containsAny(text, { "distordu", "sature", "saturation", "industriel", "indus", "raw", "hard", "agressif", "mordant", "crunch", "overdrive" }))
    {
        p.driveAmount = juce::jlimit(0.0, 1.0, p.driveAmount + 0.38);
        p.lowpassCutoffHz = juce::jmax(p.lowpassCutoffHz, 9500.0);
        cues.add("saturation forte");
    }
    if (containsAny(text, { "lo-fi", "lofi", "vintage", "chaud", "warm", "analogique", "analog", "12-bit", "tape" }))
    {
        p.driveAmount = juce::jlimit(0.0, 0.55, juce::jmax(p.driveAmount, 0.26));
        p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, 2400.0);
        p.transientToneHz = juce::jmin(p.transientToneHz, 1900.0);
        cues.add("chaleur analogique");
    }

    // Détection explicite d'une fréquence en Hz dans le prompt (ex: "48Hz")
    std::smatch match;
    const std::regex hzRegex("(\\d{2}(?:[\\.,]\\d{1,2})?)\\s*hz");
    if (std::regex_search(text, match, hzRegex))
    {
        juce::String numStr(match[1].str());
        numStr = numStr.replace(",", ".");
        const double parsedHz = numStr.getDoubleValue();
        if (parsedHz >= 30.0 && parsedHz <= 80.0)
        {
            p.endFreqHz = parsedHz;
            cues.add("sub " + juce::String(parsedHz, 2) + " Hz");
        }
    }

    // Verrouillage prioritaire de tonalité (Key / Note)
    if (p.lockedKeyIndex > 0 && p.lockedKeyIndex < static_cast<int>(kKeys.size()))
    {
        p.endFreqHz = kKeys[static_cast<size_t>(p.lockedKeyIndex)].freqHz;
        cues.insert(0, juce::String("tonalite verrouillee ") + kKeys[static_cast<size_t>(p.lockedKeyIndex)].id);
    }

    p.bodyDecayMs = juce::jlimit(90, juce::jmin(1150, static_cast<int>(p.durationMs * 0.92)), p.bodyDecayMs);
    p.pitchDecayMs = juce::jlimit(14, 160, p.pitchDecayMs);

    juce::String slug = genre.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789");
    if (slug.isEmpty()) slug = "kick";
    const juce::String keyPart = (p.lockedKeyIndex > 0)
        ? juce::String(kKeys[static_cast<size_t>(p.lockedKeyIndex)].id).toLowerCase()
        : juce::String(juce::roundToInt(p.endFreqHz)) + "hz";
    p.suggestedFilename = "kick_" + slug + "_" + keyPart;

    p.notes = cues.isEmpty()
        ? ("Profil " + genre + " (" + juce::String(p.durationMs) + " ms, sub " + juce::String(p.endFreqHz, 2) + " Hz)")
        : ("Analyse locale : " + cues.joinIntoString(" · "));

    return p;
}

std::array<float, 128> PromptConditioner::encodeConditioningVector(const juce::String& prompt,
                                                                   const juce::String& genre,
                                                                   int durationMs,
                                                                   double lockedSubHz)
{
    std::array<float, 128> vec {};
    vec.fill(0.0f);

    const float dur = juce::jlimit(150.0f, 1200.0f, static_cast<float>(durationMs));
    vec[0] = dur / 1200.0f;

    const float subHz = lockedSubHz > 20.0 ? static_cast<float>(lockedSubHz) : 50.0f;
    vec[1] = juce::jlimit(0.0f, 1.0f, (subHz - 30.0f) / 60.0f);

    const auto normGenre = normalizeAsciiLower(genre);
    for (size_t i = 0; i < kGenres.size(); ++i)
    {
        if (normalizeAsciiLower(kGenres[i]) == normGenre)
        {
            vec[2 + i] = 1.0f;
            break;
        }
    }

    const std::string normPrompt = normalizeAsciiLower(prompt).toStdString();
    for (size_t i = 0; i < kKeywordGroups.size(); ++i)
    {
        for (const char* kw : kKeywordGroups[i])
        {
            if (normPrompt.find(kw) != std::string::npos)
            {
                vec[11 + i] = 1.0f;
                break;
            }
        }
    }

    return vec;
}
