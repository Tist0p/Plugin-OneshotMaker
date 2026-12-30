#include "PromptConditioner.h"
#include <algorithm>
#include <cctype>
#include <cmath>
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

// Slots [11..34] : 24 groupes historiques préservés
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

// Slots [41..63] : 23 groupes FR/EN enrichis (alignés avec prompt_conditioning.py)
const std::array<std::vector<const char*>, 23> kExtendedKeywordGroups = {{
    { "909", "tr909", "tr-909" },
    { "707", "606", "linn", "drum machine", "boite a rythme" },
    { "rumble", "warehouse", "berlin", "berliner", "reverb tail" },
    { "gabber", "uptempo", "piep", "terror", "hardcore" },
    { "acoustique", "acoustic", "live", "batterie", "real", "naturel" },
    { "creux", "hollow", "tubular", "tube" },
    { "bois", "woody", "wood", "boise" },
    { "metallique", "metallic", "metal", "clank" },
    { "vinyl", "vinyle", "dusty", "poussiere", "crackle" },
    { "compresse", "compressed", "squash", "limite", "brickwall", "slam" },
    { "snap", "claquant", "transient", "transitoire", "percussif" },
    { "acid", "acide", "303", "reso", "resonant" },
    { "glide", "pitch bend", "glissando", "slide" },
    { "octave", "sub-octave", "harmonie", "harmonique" },
    { "filtre", "filtered", "lowpass", "etouffe", "sombre", "dark" },
    { "brillant", "bright", "airy", "aere", "ouvert", "open" },
    { "psytrance", "rolling", "gallop", "trippy" },
    { "ukg", "garage", "2-step", "2step" },
    { "jungle", "breakbeat", "amen", "break" },
    { "minimal", "micro", "hypnotic", "hypnotique" },
    { "layered", "layer", "empile", "stack", "epais", "thick" },
    { "modern", "moderne", "edm", "festival", "stadium" },
    { "club ready", "studio", "mastered", "mix ready", "pro" }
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

bool isWordCharLocal(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

size_t findTokenBoundary(const std::string& text, const char* phrase)
{
    const std::string p(phrase);
    if (p.empty())
        return std::string::npos;

    size_t pos = 0;
    while ((pos = text.find(p, pos)) != std::string::npos)
    {
        const bool leftOk = (pos == 0) || !isWordCharLocal(text[pos - 1]);
        const size_t end = pos + p.size();
        const bool rightOk = (end >= text.size()) || !isWordCharLocal(text[end]);
        if (leftOk && rightOk)
            return pos;
        pos += 1;
    }
    return std::string::npos;
}

float getMatchIntensity(const std::string& text, std::initializer_list<const char*> words)
{
    size_t foundPos = std::string::npos;
    for (const auto* w : words)
    {
        const size_t p = findTokenBoundary(text, w);
        if (p != std::string::npos)
        {
            foundPos = p;
            break;
        }
    }
    if (foundPos == std::string::npos)
        return 0.0f;

    const size_t start = (foundPos > 32) ? (foundPos - 32) : 0;
    std::string cleaned;
    cleaned.reserve(foundPos - start);
    for (size_t i = start; i < foundPos; ++i)
    {
        const char ch = text[i];
        if (isWordCharLocal(ch))
            cleaned.push_back(ch);
        else if (!cleaned.empty() && cleaned.back() != ' ')
            cleaned.push_back(' ');
    }
    while (!cleaned.empty() && cleaned.back() == ' ')
        cleaned.pop_back();

    std::vector<std::string> toks;
    size_t cur = 0;
    while (cur < cleaned.size())
    {
        const size_t sp = cleaned.find(' ', cur);
        if (sp == std::string::npos)
        {
            toks.push_back(cleaned.substr(cur));
            break;
        }
        toks.push_back(cleaned.substr(cur, sp - cur));
        cur = sp + 1;
    }

    auto tail = [&toks](size_t n) -> std::string {
        if (toks.size() < n)
            return {};
        std::string out;
        for (size_t i = toks.size() - n; i < toks.size(); ++i)
        {
            if (!out.empty())
                out.push_back(' ');
            out += toks[i];
        }
        return out;
    };

    const std::string l1 = tail(1);
    const std::string l2 = tail(2);
    const std::string l3 = tail(3);
    const std::string l4 = tail(4);

    if (l4 == "un tout petit peu" || l2 == "pas trop" || l2 == "a peine" ||
        l1 == "legerement" || l1 == "subtilement" || l1 == "faiblement" ||
        l1 == "peu" || l1 == "softly")
        return 0.42f;

    if (l2 == "un peu" || l2 == "assez peu" || l1 == "plutot" ||
        l1 == "moyennement" || l1 == "slightly")
        return 0.58f;

    if (l3 == "pas du tout" || l2 == "pas de" || l2 == "pas d" ||
        l2 == "pas le" || l2 == "pas la" || l2 == "sans aucun" ||
        l2 == "sans aucune" || l1 == "sans" || l1 == "pas" ||
        l1 == "zero" || l1 == "aucun" || l1 == "aucune" || l1 == "no")
        return 0.0f;

    if (l2 == "a fond" || l2 == "vraiment tres" || l2 == "tres tres" ||
        l1 == "hyper" || l1 == "super" || l1 == "mega" || l1 == "ultra" ||
        l1 == "extremement" || l1 == "enormement" || l1 == "trop" ||
        l1 == "max" || l1 == "maximum" || l1 == "totalement" ||
        l1 == "completement" || l1 == "tellement" || l1 == "dingue" ||
        l1 == "monstrueux" || l1 == "monstrueuse")
        return 1.72f;

    if (l2 == "beaucoup de" || l2 == "beaucoup d" || l2 == "plein de" ||
        l2 == "bien plus" || l1 == "tres" || l1 == "beaucoup" || l1 == "bien" ||
        l1 == "fort" || l1 == "fortement" || l1 == "carrement" ||
        l1 == "franchement" || l1 == "vraiment" || l1 == "massivement" ||
        l1 == "plus" || l1 == "davantage" || l1 == "very" || l1 == "really" ||
        l1 == "extremely")
        return 1.42f;

    return 1.0f;
}

uint32_t fnv1a32(const std::string& text)
{
    uint32_t h = 2166136261u;
    for (char ch : text)
    {
        h ^= static_cast<uint32_t>(static_cast<unsigned char>(ch));
        h *= 16777619u;
    }
    return h;
}

std::vector<std::string> extractAlnumWords(const std::string& norm)
{
    std::vector<std::string> words;
    std::string cur;
    for (char ch : norm)
    {
        const auto c = static_cast<unsigned char>(ch);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
        {
            cur.push_back(ch);
        }
        else if (!cur.empty())
        {
            words.push_back(std::move(cur));
            cur.clear();
        }
    }
    if (!cur.empty())
        words.push_back(std::move(cur));
    return words;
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
                                                  int lockedKeyIndex,
                                                  int soundType)
{
    KickDspParams p;
    p.durationMs = juce::jlimit(150, 3500, durationMs);
    p.lockedKeyIndex = juce::jlimit(0, static_cast<int>(kKeys.size()) - 1, lockedKeyIndex);

    // Profil de base par genre
    const auto gNorm = normalizeAsciiLower(genre);
    double bodyRatio = 0.70;

    if (gNorm.contains("trap"))
    {
        p.startFreqHz = 170.0; p.endFreqHz = 41.20; p.pitchDecayMs = 56; bodyRatio = 0.86;
        p.transientClickGain = 0.22; p.transientToneHz = 1150.0; p.driveAmount = 0.22;
        p.subHarmonicBoost = 0.65; p.lowpassCutoffHz = 950.0; p.punchBoostDb = 2.5;
        p.tailShape = TailShape::Boomy;
    }
    else if (gNorm.contains("house"))
    {
        p.startFreqHz = 245.0; p.endFreqHz = 55.0; p.pitchDecayMs = 32; bodyRatio = 0.66;
        p.transientClickGain = 0.44; p.transientToneHz = 1750.0; p.driveAmount = 0.20;
        p.subHarmonicBoost = 0.28; p.lowpassCutoffHz = 1750.0; p.punchBoostDb = 4.5;
        p.tailShape = TailShape::Tight;
    }
    else if (gNorm.contains("hardstyle"))
    {
        p.startFreqHz = 330.0; p.endFreqHz = 49.0; p.pitchDecayMs = 72; bodyRatio = 0.82;
        p.transientClickGain = 0.62; p.transientToneHz = 2200.0; p.driveAmount = 0.78;
        p.subHarmonicBoost = 0.46; p.lowpassCutoffHz = 2600.0; p.punchBoostDb = 5.5;
        p.tailShape = TailShape::Gated;
    }
    else if (gNorm.contains("drum & bass"))
    {
        p.startFreqHz = 280.0; p.endFreqHz = 58.27; p.pitchDecayMs = 26; bodyRatio = 0.60;
        p.transientClickGain = 0.48; p.transientToneHz = 1900.0; p.driveAmount = 0.36;
        p.subHarmonicBoost = 0.34; p.lowpassCutoffHz = 1950.0; p.punchBoostDb = 5.0;
        p.tailShape = TailShape::Tight;
    }
    else if (gNorm.contains("afro"))
    {
        p.startFreqHz = 190.0; p.endFreqHz = 51.91; p.pitchDecayMs = 42; bodyRatio = 0.74;
        p.transientClickGain = 0.32; p.transientToneHz = 1400.0; p.driveAmount = 0.16;
        p.subHarmonicBoost = 0.46; p.lowpassCutoffHz = 1250.0; p.punchBoostDb = 3.5;
        p.tailShape = TailShape::Round;
    }
    else if (gNorm.contains("boom bap"))
    {
        p.startFreqHz = 160.0; p.endFreqHz = 61.74; p.pitchDecayMs = 36; bodyRatio = 0.68;
        p.transientClickGain = 0.20; p.transientToneHz = 1100.0; p.driveAmount = 0.30;
        p.subHarmonicBoost = 0.42; p.lowpassCutoffHz = 880.0; p.punchBoostDb = 4.0;
        p.tailShape = TailShape::Round;
    }
    else if (gNorm.contains("edm"))
    {
        p.startFreqHz = 290.0; p.endFreqHz = 49.0; p.pitchDecayMs = 48; bodyRatio = 0.78;
        p.transientClickGain = 0.50; p.transientToneHz = 1950.0; p.driveAmount = 0.42;
        p.subHarmonicBoost = 0.44; p.lowpassCutoffHz = 2050.0; p.punchBoostDb = 5.0;
        p.tailShape = TailShape::Round;
    }
    else if (gNorm.contains("rock"))
    {
        p.startFreqHz = 185.0; p.endFreqHz = 65.41; p.pitchDecayMs = 28; bodyRatio = 0.64;
        p.transientClickGain = 0.42; p.transientToneHz = 1650.0; p.driveAmount = 0.14;
        p.subHarmonicBoost = 0.22; p.lowpassCutoffHz = 1650.0; p.punchBoostDb = 3.0;
        p.tailShape = TailShape::Tight;
    }

    // Calibration spécifique V.1 par type de percussion (sans écraser les modificateurs de prompt)
    if (soundType == 1) // Snare : plus courte, moins aigue, click baguette renforce
    {
        p.startFreqHz = juce::jlimit(175.0, 290.0, p.startFreqHz);
        p.pitchDecayMs = 16;
        bodyRatio = 0.34;
        p.transientClickGain = juce::jmax(0.76, p.transientClickGain);
        p.transientToneHz = juce::jlimit(1750.0, 2900.0, p.transientToneHz + 450.0);
        p.subHarmonicBoost = 0.30;
        p.lowpassCutoffHz = juce::jlimit(3600.0, 5600.0, p.lowpassCutoffHz * 2.6);
    }
    else if (soundType == 2) // Hi-Hat ferme : tres court et precis
    {
        p.startFreqHz = 340.0;
        p.pitchDecayMs = 14;
        bodyRatio = 0.14;
        p.transientClickGain = 0.80;
        p.transientToneHz = 4200.0;
        p.driveAmount = juce::jmin(p.driveAmount, 0.28);
        p.subHarmonicBoost = 0.12;
        p.lowpassCutoffHz = 8600.0;
        p.punchBoostDb = 1.5;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 6) // OpenHat : cymbale organique aeree
    {
        p.startFreqHz = 310.0;
        p.pitchDecayMs = 18;
        bodyRatio = 0.60;
        p.transientClickGain = 0.62;
        p.transientToneHz = 3600.0;
        p.driveAmount = juce::jmin(p.driveAmount, 0.28);
        p.subHarmonicBoost = 0.24;
        p.lowpassCutoffHz = 8400.0;
        p.punchBoostDb = 1.5;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 7) // Tom : vrai fut acoustique (evite l'effet 808)
    {
        p.startFreqHz = juce::jlimit(185.0, 330.0, p.startFreqHz * 1.12);
        p.pitchDecayMs = 24;
        bodyRatio = 0.48;
        p.transientClickGain = 0.64;
        p.transientToneHz = 1350.0;
        p.subHarmonicBoost = 0.42;
        p.lowpassCutoffHz = juce::jlimit(2100.0, 3800.0, p.lowpassCutoffHz * 1.8);
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 5) // Bass (V.2) : sub / 808 / reese / acid / pluck / fm
    {
        p.startFreqHz = juce::jlimit(110.0, 220.0, p.startFreqHz * 0.68);
        p.endFreqHz = juce::jlimit(32.70, 65.41, p.endFreqHz);
        p.pitchDecayMs = 22;
        bodyRatio = 0.78;
        p.transientClickGain = 0.36;
        p.transientToneHz = 1550.0; // pilote la couleur harmonique (analog/reese/fm)
        p.driveAmount = juce::jlimit(0.14, 0.50, p.driveAmount);
        p.subHarmonicBoost = 0.62;
        p.lowpassCutoffHz = juce::jlimit(480.0, 2600.0, p.lowpassCutoffHz * 0.95);
        p.punchBoostDb = juce::jlimit(2.0, 6.0, p.punchBoostDb);
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 8) // Bell (hybrid drum/instrument: shorter + stronger strike)
    {
        p.startFreqHz = 340.0; p.endFreqHz = 55.0; p.pitchDecayMs = 14; bodyRatio = 0.56;
        p.transientClickGain = 0.88; p.transientToneHz = 4600.0; p.driveAmount = 0.14;
        p.subHarmonicBoost = 0.42; p.lowpassCutoffHz = 9600.0; p.punchBoostDb = 4.2;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 9) // Flute traversiere (open-open pipe aeroacoustic model)
    {
        p.startFreqHz = 195.0; p.endFreqHz = 55.0; p.pitchDecayMs = 42; bodyRatio = 0.88;
        p.transientClickGain = 0.46; p.transientToneHz = 2400.0; p.driveAmount = 0.02;
        p.subHarmonicBoost = 0.24; p.lowpassCutoffHz = 4600.0; p.punchBoostDb = 1.5;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 10) // Harpe (deep sympathetic concert harp)
    {
        p.startFreqHz = 225.0; p.endFreqHz = 49.0; p.pitchDecayMs = 18; bodyRatio = 0.92;
        p.transientClickGain = 0.58; p.transientToneHz = 2750.0; p.driveAmount = 0.04;
        p.subHarmonicBoost = 0.68; p.lowpassCutoffHz = 6800.0; p.punchBoostDb = 3.2;
        p.tailShape = TailShape::Boomy;
    }
    else if (soundType == 11) // Violon (expressive sustained bowed string)
    {
        p.startFreqHz = 190.0; p.endFreqHz = 55.0; p.pitchDecayMs = 68; bodyRatio = 0.94;
        p.transientClickGain = 0.48; p.transientToneHz = 2150.0; p.driveAmount = 0.11;
        p.subHarmonicBoost = 0.58; p.lowpassCutoffHz = 4500.0; p.punchBoostDb = 3.2;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 12) // Piano (grand: felt hammer + two-stage string decay)
    {
        p.startFreqHz = 245.0; p.endFreqHz = 49.0; p.pitchDecayMs = 15; bodyRatio = 0.82;
        p.transientClickGain = 0.72; p.transientToneHz = 1950.0; p.driveAmount = 0.06;
        p.subHarmonicBoost = 0.42; p.lowpassCutoffHz = 5400.0; p.punchBoostDb = 2.8;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 13) // Guitare (shorter, punchier acoustic plucked string)
    {
        p.startFreqHz = 250.0; p.endFreqHz = 41.20; p.pitchDecayMs = 16; bodyRatio = 0.62;
        p.transientClickGain = 0.82; p.transientToneHz = 2900.0; p.driveAmount = 0.08;
        p.subHarmonicBoost = 0.46; p.lowpassCutoffHz = 5200.0; p.punchBoostDb = 3.6;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 14) // Accordeon (warm musette free-reed bank, zero hiss)
    {
        p.startFreqHz = 185.0; p.endFreqHz = 55.0; p.pitchDecayMs = 30; bodyRatio = 0.86;
        p.transientClickGain = 0.24; p.transientToneHz = 1750.0; p.driveAmount = 0.10;
        p.subHarmonicBoost = 0.62; p.lowpassCutoffHz = 3600.0; p.punchBoostDb = 2.8;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 15) // Riser (VFX)
    {
        p.startFreqHz = 310.0; p.endFreqHz = 55.0; p.pitchDecayMs = 72; bodyRatio = 0.92;
        p.transientClickGain = 0.58; p.transientToneHz = 3800.0; p.driveAmount = 0.28;
        p.subHarmonicBoost = 0.64; p.lowpassCutoffHz = 9200.0; p.punchBoostDb = 4.2;
        p.tailShape = TailShape::Gated;
    }
    else if (soundType == 16) // Trompette
    {
        p.startFreqHz = 285.0; p.endFreqHz = 58.27; p.pitchDecayMs = 34; bodyRatio = 0.84;
        p.transientClickGain = 0.52; p.transientToneHz = 2600.0; p.driveAmount = 0.22;
        p.subHarmonicBoost = 0.48; p.lowpassCutoffHz = 6200.0; p.punchBoostDb = 3.8;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 17) // Noise / Texture (VFX)
    {
        p.startFreqHz = 180.0; p.endFreqHz = 49.0; p.pitchDecayMs = 56; bodyRatio = 0.90;
        p.transientClickGain = 0.36; p.transientToneHz = 2400.0; p.driveAmount = 0.18;
        p.subHarmonicBoost = 0.42; p.lowpassCutoffHz = 6400.0; p.punchBoostDb = 2.0;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 3) // Synth Lead (V3)
    {
        p.startFreqHz = 260.0; p.endFreqHz = 55.0; p.pitchDecayMs = 34; bodyRatio = 0.86;
        p.transientClickGain = 0.54; p.transientToneHz = 2800.0; p.driveAmount = 0.24;
        p.subHarmonicBoost = 0.56; p.lowpassCutoffHz = 6400.0; p.punchBoostDb = 3.6;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 18) // Synth Pad (V3)
    {
        p.startFreqHz = 175.0; p.endFreqHz = 49.0; p.pitchDecayMs = 74; bodyRatio = 0.92;
        p.transientClickGain = 0.20; p.transientToneHz = 1950.0; p.driveAmount = 0.12;
        p.subHarmonicBoost = 0.68; p.lowpassCutoffHz = 4600.0; p.punchBoostDb = 2.2;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 19) // Synth Stab (V3)
    {
        p.startFreqHz = 275.0; p.endFreqHz = 55.0; p.pitchDecayMs = 18; bodyRatio = 0.48;
        p.transientClickGain = 0.76; p.transientToneHz = 3100.0; p.driveAmount = 0.30;
        p.subHarmonicBoost = 0.52; p.lowpassCutoffHz = 6800.0; p.punchBoostDb = 4.6;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 20) // Synth Acid 303 (V3)
    {
        p.startFreqHz = 230.0; p.endFreqHz = 49.0; p.pitchDecayMs = 28; bodyRatio = 0.64;
        p.transientClickGain = 0.82; p.transientToneHz = 2500.0; p.driveAmount = 0.56;
        p.subHarmonicBoost = 0.48; p.lowpassCutoffHz = 5800.0; p.punchBoostDb = 6.2;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 21) // Synth Brass (V3)
    {
        p.startFreqHz = 220.0; p.endFreqHz = 49.0; p.pitchDecayMs = 42; bodyRatio = 0.84;
        p.transientClickGain = 0.42; p.transientToneHz = 2350.0; p.driveAmount = 0.26;
        p.subHarmonicBoost = 0.60; p.lowpassCutoffHz = 5400.0; p.punchBoostDb = 3.8;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 22) // Keys Pluck (V3)
    {
        p.startFreqHz = 280.0; p.endFreqHz = 55.0; p.pitchDecayMs = 16; bodyRatio = 0.52;
        p.transientClickGain = 0.72; p.transientToneHz = 3200.0; p.driveAmount = 0.08;
        p.subHarmonicBoost = 0.46; p.lowpassCutoffHz = 7200.0; p.punchBoostDb = 3.2;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 4 || soundType == 23) // Vocal EN / FR (V3)
    {
        p.startFreqHz = 190.0; p.endFreqHz = 49.0; p.pitchDecayMs = 36; bodyRatio = 0.68;
        p.transientClickGain = 0.38; p.transientToneHz = 2600.0; p.driveAmount = 0.10;
        p.subHarmonicBoost = 0.34; p.lowpassCutoffHz = 7800.0; p.punchBoostDb = 2.4;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 24) // Clap
    {
        p.startFreqHz = 220.0; p.endFreqHz = 55.0; p.pitchDecayMs = 24; bodyRatio = 0.56;
        p.transientClickGain = 0.84; p.transientToneHz = 1950.0; p.driveAmount = 0.24;
        p.subHarmonicBoost = 0.52; p.lowpassCutoffHz = 7800.0; p.punchBoostDb = 4.5;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 25) // Shaker
    {
        p.startFreqHz = 360.0; p.endFreqHz = 65.0; p.pitchDecayMs = 18; bodyRatio = 0.62;
        p.transientClickGain = 0.58; p.transientToneHz = 5200.0; p.driveAmount = 0.08;
        p.subHarmonicBoost = 0.18; p.lowpassCutoffHz = 9600.0; p.punchBoostDb = 1.5;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 26) // Crash
    {
        p.startFreqHz = 310.0; p.endFreqHz = 55.0; p.pitchDecayMs = 20; bodyRatio = 0.86;
        p.transientClickGain = 0.72; p.transientToneHz = 4400.0; p.driveAmount = 0.18;
        p.subHarmonicBoost = 0.42; p.lowpassCutoffHz = 9800.0; p.punchBoostDb = 3.2;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 27) // Ride
    {
        p.startFreqHz = 330.0; p.endFreqHz = 58.0; p.pitchDecayMs = 16; bodyRatio = 0.74;
        p.transientClickGain = 0.82; p.transientToneHz = 4100.0; p.driveAmount = 0.12;
        p.subHarmonicBoost = 0.36; p.lowpassCutoffHz = 9400.0; p.punchBoostDb = 2.8;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 28) // Cowbell
    {
        p.startFreqHz = 280.0; p.endFreqHz = 55.0; p.pitchDecayMs = 18; bodyRatio = 0.52;
        p.transientClickGain = 0.78; p.transientToneHz = 2400.0; p.driveAmount = 0.36;
        p.subHarmonicBoost = 0.38; p.lowpassCutoffHz = 6200.0; p.punchBoostDb = 4.6;
        p.tailShape = TailShape::Tight;
    }
    else if (soundType == 29 || soundType == 30) // 808 Sub / 808 Spinz
    {
        const bool spinz = (soundType == 30);
        p.startFreqHz = spinz ? 240.0 : 145.0; p.endFreqHz = 41.2; p.pitchDecayMs = spinz ? 42 : 58; bodyRatio = 0.88;
        p.transientClickGain = spinz ? 0.56 : 0.22; p.transientToneHz = spinz ? 1750.0 : 950.0;
        p.driveAmount = spinz ? 0.38 : 0.18; p.subHarmonicBoost = spinz ? 0.56 : 0.42;
        p.lowpassCutoffHz = spinz ? 1850.0 : 620.0; p.punchBoostDb = spinz ? 5.2 : 3.2;
        p.tailShape = TailShape::Boomy;
    }
    else if (soundType == 31 || soundType == 33) // Reese Bass / FM Growl Bass
    {
        const bool fm = (soundType == 33);
        p.startFreqHz = 185.0; p.endFreqHz = 41.2; p.pitchDecayMs = 54; bodyRatio = 0.90;
        p.transientClickGain = fm ? 0.62 : 0.38; p.transientToneHz = fm ? 2600.0 : 1850.0;
        p.driveAmount = fm ? 0.68 : 0.44; p.subHarmonicBoost = 0.66;
        p.lowpassCutoffHz = fm ? 3800.0 : 2400.0; p.punchBoostDb = fm ? 6.0 : 4.8;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 32) // Contrebasse
    {
        p.startFreqHz = 140.0; p.endFreqHz = 49.0; p.pitchDecayMs = 24; bodyRatio = 0.72;
        p.transientClickGain = 0.52; p.transientToneHz = 1450.0; p.driveAmount = 0.12;
        p.subHarmonicBoost = 0.58; p.lowpassCutoffHz = 2800.0; p.punchBoostDb = 3.8;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 34 || soundType == 35) // Koto / Banjo
    {
        const bool isKoto = (soundType == 34);
        p.startFreqHz = 260.0; p.endFreqHz = 55.0; p.pitchDecayMs = 20; bodyRatio = isKoto ? 0.78 : 0.60;
        p.transientClickGain = isKoto ? 0.74 : 0.82; p.transientToneHz = isKoto ? 3200.0 : 3800.0;
        p.driveAmount = 0.10; p.subHarmonicBoost = 0.44; p.lowpassCutoffHz = 7600.0; p.punchBoostDb = 3.0;
        p.tailShape = isKoto ? TailShape::Round : TailShape::Tight;
    }
    else if (soundType == 36) // Violoncelle
    {
        p.startFreqHz = 160.0; p.endFreqHz = 49.0; p.pitchDecayMs = 62; bodyRatio = 0.90;
        p.transientClickGain = 0.44; p.transientToneHz = 1650.0; p.driveAmount = 0.14;
        p.subHarmonicBoost = 0.62; p.lowpassCutoffHz = 3600.0; p.punchBoostDb = 3.6;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 37) // Saxophone
    {
        p.startFreqHz = 210.0; p.endFreqHz = 55.0; p.pitchDecayMs = 36; bodyRatio = 0.82;
        p.transientClickGain = 0.50; p.transientToneHz = 2300.0; p.driveAmount = 0.30;
        p.subHarmonicBoost = 0.46; p.lowpassCutoffHz = 5200.0; p.punchBoostDb = 3.8;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 38 || soundType == 39) // Flute de pan / Ocarina
    {
        p.startFreqHz = 200.0; p.endFreqHz = 55.0; p.pitchDecayMs = 42; bodyRatio = 0.86;
        p.transientClickGain = soundType == 38 ? 0.56 : 0.32; p.transientToneHz = 2600.0;
        p.driveAmount = 0.04; p.subHarmonicBoost = 0.28; p.lowpassCutoffHz = 5400.0; p.punchBoostDb = 2.0;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 40) // Rhodes
    {
        p.startFreqHz = 220.0; p.endFreqHz = 49.0; p.pitchDecayMs = 20; bodyRatio = 0.86;
        p.transientClickGain = 0.52; p.transientToneHz = 2400.0; p.driveAmount = 0.18;
        p.subHarmonicBoost = 0.56; p.lowpassCutoffHz = 6200.0; p.punchBoostDb = 3.2;
        p.tailShape = TailShape::Round;
    }
    else if (soundType == 41 || soundType == 42) // Marimba / Vibraphone
    {
        const bool isVib = (soundType == 42);
        p.startFreqHz = 240.0; p.endFreqHz = 55.0; p.pitchDecayMs = 16; bodyRatio = isVib ? 0.88 : 0.62;
        p.transientClickGain = isVib ? 0.50 : 0.68; p.transientToneHz = isVib ? 2800.0 : 1900.0;
        p.driveAmount = 0.06; p.subHarmonicBoost = 0.38; p.lowpassCutoffHz = 6800.0; p.punchBoostDb = 2.6;
        p.tailShape = isVib ? TailShape::Boomy : TailShape::Round;
    }
    else if (soundType == 43) // Vocal Chop / Choir
    {
        p.startFreqHz = 240.0; p.endFreqHz = 55.0; p.pitchDecayMs = 36; bodyRatio = 0.88;
        p.transientClickGain = 0.44; p.transientToneHz = 2450.0; p.driveAmount = 0.16;
        p.subHarmonicBoost = 0.58; p.lowpassCutoffHz = 6800.0; p.punchBoostDb = 3.6;
        p.tailShape = TailShape::Round;
    }
    else if (soundType >= 44 && soundType <= 59) // 16 Extended VFX / SFX
    {
        p.startFreqHz = 240.0; p.endFreqHz = 44.0; p.pitchDecayMs = 48; bodyRatio = 0.90;
        p.transientClickGain = 0.56; p.transientToneHz = 2600.0; p.driveAmount = 0.30;
        p.subHarmonicBoost = 0.54; p.lowpassCutoffHz = 8200.0; p.punchBoostDb = 4.2;
        p.tailShape = (soundType == 46 || soundType == 45 || soundType == 58) ? TailShape::Boomy : TailShape::Round;
    }

    p.bodyDecayMs = static_cast<int>(p.durationMs * bodyRatio);

    const bool isSnare = (soundType == 1 || soundType == 24);
    const bool isHiHatClosed = (soundType == 2 || soundType == 25);
    const bool isCymbal = (soundType == 2 || soundType == 6 || soundType == 25 || soundType == 26 || soundType == 27);
    const bool isTom = (soundType == 7 || soundType == 28);
    const bool isBass = (soundType == 5 || (soundType >= 29 && soundType <= 33));
    const bool isTonalV2 = (soundType == 3 || soundType == 4 || (soundType >= 8 && soundType <= 23)
                         || (soundType >= 34 && soundType <= 59));
    const std::string text = normalizeAsciiLower(prompt).toStdString();
    juce::StringArray cues;

    auto intensityTag = [](double w) -> juce::String {
        if (w >= 1.6) return " (tres fort)";
        if (w >= 1.3) return " (renforce)";
        if (w > 0.0 && w <= 0.65) return " (leger)";
        return {};
    };

    const double dryW = getMatchIntensity(text, { "sec", "tight", "court", "courte", "short", "snappy", "precis", "clean", "propre" });
    if (dryW > 0.0)
    {
        const double baseTightRatio = isHiHatClosed ? 0.14 : (isSnare ? 0.26 : (isTom ? 0.36 : 0.46));
        const double tightRatio = juce::jlimit(0.10, 0.72, baseTightRatio / std::pow(dryW, 0.35));
        p.bodyDecayMs = static_cast<int>(p.durationMs * tightRatio);
        p.pitchDecayMs = static_cast<int>(p.pitchDecayMs * juce::jlimit(0.35, 0.88, 1.0 - 0.32 * dryW));
        p.subHarmonicBoost = juce::jmin(p.subHarmonicBoost, juce::jlimit(0.08, isTom ? 0.38 : 0.30, 0.32 - 0.08 * dryW));
        p.driveAmount *= juce::jlimit(0.45, 0.90, 1.0 - 0.25 * dryW);
        p.tailShape = TailShape::Tight;
        cues.add("enveloppe seche" + intensityTag(dryW));
    }
    const double longW = getMatchIntensity(text, { "long", "longue", "ronde", "rond", "round", "boomy", "tenue", "sustain", "808", "lourd", "lourde", "gras", "grasse" });
    if (longW > 0.0)
    {
        p.bodyDecayMs = static_cast<int>(p.durationMs * juce::jlimit(0.72, 0.94, 0.76 + 0.12 * longW));
        p.subHarmonicBoost = juce::jlimit(0.0, 1.0, juce::jmax(p.subHarmonicBoost, 0.60 + 0.14 * longW));
        if (containsAny(text, { "808" }))
        {
            p.startFreqHz = juce::jmin(p.startFreqHz, 185.0);
            p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, 1050.0);
        }
        p.tailShape = containsAny(text, { "808", "boomy", "lourd", "lourde", "gras", "grasse" }) ? TailShape::Boomy : TailShape::Round;
        cues.add("corps rond/boomy" + intensityTag(longW));
    }
    if (getMatchIntensity(text, { "gated", "gate", "coupe", "coupee" }) > 0.0f)
    {
        p.tailShape = TailShape::Gated;
        p.bodyDecayMs = static_cast<int>(p.durationMs * 0.84);
        cues.add("queue gated");
    }
    const double subW = getMatchIntensity(text, { "sub", "profond", "profonde", "deep", "grave", "graves", "basse", "basses", "infra" });
    if (subW > 0.0)
    {
        p.endFreqHz = juce::jmin(p.endFreqHz, juce::jlimit(33.0, 45.0, 45.0 - 3.5 * subW));
        p.subHarmonicBoost = juce::jlimit(0.0, 1.0, p.subHarmonicBoost + 0.22 * subW);
        if (!isCymbal && !isSnare && !isTonalV2)
            p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, juce::jlimit(650.0, 1400.0, 1350.0 - 220.0 * subW));
        cues.add("sub profond" + intensityTag(subW));
    }
    const double punchW = getMatchIntensity(text, { "punchy", "punch", "percutant", "percutante", "club", "frappe", "coffre" });
    if (punchW > 0.0)
    {
        p.punchBoostDb = juce::jlimit(0.0, 9.0, p.punchBoostDb + 2.3 * punchW);
        p.startFreqHz = juce::jlimit(110.0, 460.0, p.startFreqHz + 30.0 * punchW);
        cues.add("punch 105 Hz" + intensityTag(punchW));
    }
    const double clickW = getMatchIntensity(text, { "cliquant", "claquante", "claque", "click", "clic", "attaque", "tranchant", "tranchante", "beater", "pointu", "pointue", "laser", "psy" });
    if (clickW > 0.0)
    {
        p.transientClickGain = juce::jlimit(0.0, 1.0, juce::jmax(p.transientClickGain + 0.24 * clickW, 0.56 + 0.14 * clickW));
        p.transientToneHz = juce::jlimit(650.0, 6500.0, p.transientToneHz + 380.0 * clickW);
        p.startFreqHz = juce::jlimit(110.0, 460.0, p.startFreqHz + 45.0 * clickW);
        if (containsAny(text, { "laser", "psy" }))
        {
            p.startFreqHz = juce::jlimit(110.0, 460.0, juce::jmax(p.startFreqHz + 60.0 * clickW, 380.0));
            p.pitchDecayMs = juce::jlimit(14, 160, p.pitchDecayMs + static_cast<int>(std::round(45.0 * clickW)));
            p.lowpassCutoffHz = juce::jmax(p.lowpassCutoffHz, 2100.0);
        }
        cues.add("attaque transitoire" + intensityTag(clickW));
    }
    const double softW = containsAny(text, { "sans click", "sans clic", "sans attaque" })
        ? 1.25
        : static_cast<double>(getMatchIntensity(text, { "doux", "douce", "feutre", "feutree", "muffled", "mou", "molle", "soft", "doucement" }));
    if (softW > 0.0)
    {
        const double k = juce::jlimit(0.4, 1.8, softW);
        const double baseClick = isCymbal ? 0.42 : (isSnare ? 0.34 : 0.12);
        p.transientClickGain = juce::jlimit(0.02, 0.55, baseClick / std::pow(k, 0.65));
        p.transientToneHz = juce::jmin(p.transientToneHz, isCymbal ? 3400.0 : (isSnare ? 2000.0 : 1050.0));
        p.driveAmount *= juce::jlimit(0.25, 0.85, 1.0 - 0.34 * k);
        const double baseLp = isCymbal ? 5600.0 : (isSnare ? 3900.0 : 960.0);
        p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, juce::jlimit(420.0, 7200.0, baseLp / std::pow(k, 0.35)));
        cues.add("attaque adoucie" + intensityTag(softW));
    }
    const double satW = getMatchIntensity(text, { "distordu", "distordue", "sature", "saturee", "saturation", "industriel", "industrielle", "indus", "raw", "hard", "agressif", "agressive", "mordant", "crunch", "overdrive", "disto" });
    if (satW > 0.0)
    {
        p.driveAmount = juce::jlimit(0.0, 1.0, juce::jmax(p.driveAmount + 0.34 * satW, 0.56 + 0.18 * satW));
        p.lowpassCutoffHz = juce::jlimit(280.0, 10000.0, juce::jmax(p.lowpassCutoffHz, 2100.0 + 350.0 * satW));
        cues.add("saturation forte" + intensityTag(satW));
    }
    const double warmW = getMatchIntensity(text, { "lo-fi", "lofi", "vintage", "chaud", "chaude", "warm", "analogique", "analog", "12-bit", "tape", "vinyl", "vinyle", "dusty" });
    if (warmW > 0.0)
    {
        p.driveAmount = juce::jlimit(0.0, isTonalV2 ? 0.38 : 0.60, juce::jmax(p.driveAmount, 0.18 * warmW));
        p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, isCymbal ? 4600.0 : (isSnare ? 3800.0 : (isTonalV2 ? 3200.0 : 920.0)));
        p.transientToneHz = juce::jmin(p.transientToneHz, isCymbal ? 3400.0 : (isSnare ? 2200.0 : (isTonalV2 ? 2600.0 : 1100.0)));
        cues.add("chaleur analogique" + intensityTag(warmW));
    }
    if (containsAny(text, { "909", "tr909", "tr-909" }))
    {
        p.startFreqHz = juce::jlimit(110.0, 460.0, juce::jmax(p.startFreqHz, 245.0));
        p.pitchDecayMs = juce::jlimit(14, 160, juce::jmin(p.pitchDecayMs, 38));
        p.punchBoostDb = juce::jlimit(0.0, 9.0, p.punchBoostDb + 1.8);
        cues.add("caractere 909");
    }
    const double rumbleW = getMatchIntensity(text, { "rumble", "warehouse", "berlin", "berliner" });
    if (rumbleW > 0.0)
    {
        p.bodyDecayMs = juce::jmax(p.bodyDecayMs, static_cast<int>(p.durationMs * 0.88));
        p.subHarmonicBoost = juce::jlimit(0.0, 1.0, p.subHarmonicBoost + 0.24 * rumbleW);
        p.driveAmount = juce::jlimit(0.0, 1.0, p.driveAmount + 0.18 * rumbleW);
        if (!isCymbal && !isSnare)
            p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, 1150.0);
        p.tailShape = TailShape::Boomy;
        cues.add("rumble warehouse" + intensityTag(rumbleW));
    }
    if (containsAny(text, { "gabber", "uptempo", "piep", "terror", "hardcore" }))
    {
        p.startFreqHz = juce::jlimit(110.0, 460.0, juce::jmax(p.startFreqHz, 370.0));
        p.driveAmount = juce::jlimit(0.0, 1.0, juce::jmax(p.driveAmount, 0.90));
        p.lowpassCutoffHz = juce::jmax(p.lowpassCutoffHz, 3200.0);
        p.tailShape = TailShape::Gated;
        cues.add("distorsion gabber");
    }
    const double woodW = getMatchIntensity(text, { "bois", "woody", "wood", "boise", "creux", "creuse", "hollow" });
    if (woodW > 0.0)
    {
        p.transientToneHz = juce::jlimit(650.0, 6500.0, juce::jmin(p.transientToneHz, 1050.0));
        p.transientClickGain = juce::jmax(p.transientClickGain, juce::jlimit(0.35, 0.78, 0.45 * woodW));
        p.punchBoostDb = juce::jlimit(0.0, 9.0, p.punchBoostDb + 1.6 * woodW);
        cues.add("resonance bois/creuse" + intensityTag(woodW));
    }
    const double compW = getMatchIntensity(text, { "compresse", "compressed", "squash", "slam", "brickwall", "snap" });
    if (compW > 0.0)
    {
        p.punchBoostDb = juce::jlimit(0.0, 9.0, p.punchBoostDb + 1.8 * compW);
        p.transientClickGain = juce::jlimit(0.0, 1.0, p.transientClickGain + 0.16 * compW);
        p.driveAmount = juce::jlimit(0.0, 1.0, p.driveAmount + 0.14 * compW);
        cues.add("compression punchy" + intensityTag(compW));
    }
    const double darkW = getMatchIntensity(text, { "filtre", "filtered", "etouffe", "etouffee", "sombre", "dark" });
    if (darkW > 0.0)
    {
        const double cap = isCymbal ? 3800.0 : (isSnare ? 2600.0 : (isTonalV2 ? 2100.0 : 780.0));
        p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, juce::jlimit(320.0, 4800.0, cap / std::pow(darkW, 0.38)));
        p.transientClickGain *= juce::jlimit(0.25, 0.85, 1.0 - 0.32 * darkW);
        cues.add("filtre sombre" + intensityTag(darkW));
    }
    const double brightW = getMatchIntensity(text, { "brillant", "brillante", "bright", "airy", "ouvert", "ouverte", "open", "cristallin", "cristalline", "celeste" });
    if (brightW > 0.0)
    {
        const double floorHz = isCymbal ? 8800.0 : (isSnare ? 5800.0 : (isTonalV2 ? 7800.0 : 2600.0));
        p.lowpassCutoffHz = juce::jlimit(280.0, 10000.0, juce::jmax(p.lowpassCutoffHz, floorHz + 700.0 * brightW));
        p.transientToneHz = juce::jlimit(650.0, 6500.0, p.transientToneHz + 420.0 * brightW);
        cues.add("brillance ouverte" + intensityTag(brightW));
    }

    // Expressions naives / debutants ("gros", "enorme", "petit", "qui tape", "sale", "sourdingue"...)
    const double bigW = getMatchIntensity(text, { "gros", "grosse", "enorme", "massif", "massive", "fat", "puissant", "puissante", "bourrin", "epais", "epaisse" });
    if (bigW > 0.0)
    {
        p.subHarmonicBoost = juce::jlimit(0.0, 1.0, p.subHarmonicBoost + 0.18 * bigW);
        p.punchBoostDb = juce::jlimit(0.0, 9.0, p.punchBoostDb + 1.8 * bigW);
        p.bodyDecayMs = juce::jmax(p.bodyDecayMs, static_cast<int>(p.durationMs * juce::jlimit(0.65, 0.92, 0.68 + 0.14 * bigW)));
        p.driveAmount = juce::jlimit(0.0, isTonalV2 ? 0.55 : 0.95, p.driveAmount + 0.10 * bigW);
        cues.add("presence massive" + intensityTag(bigW));
    }
    const double smallW = getMatchIntensity(text, { "petit", "petite", "mini", "fin", "fine", "discret", "discrete", "leger", "legere", "subtil", "subtile", "timide" });
    if (smallW > 0.0)
    {
        p.bodyDecayMs = static_cast<int>(p.bodyDecayMs * juce::jlimit(0.42, 0.85, 1.0 - 0.28 * smallW));
        p.punchBoostDb = juce::jlimit(0.0, 9.0, p.punchBoostDb - 1.5 * smallW);
        p.driveAmount *= juce::jlimit(0.20, 0.85, 1.0 - 0.30 * smallW);
        p.transientClickGain *= juce::jlimit(0.35, 0.92, 1.0 - 0.16 * smallW);
        cues.add("rendu fin/discret" + intensityTag(smallW));
    }
    const double hitW = getMatchIntensity(text, { "qui tape", "qui cogne", "qui pousse", "qui defonce", "qui pete", "qui frappe", "qui envoie", "violent", "violente", "enerve", "enervee", "brutal", "brutale", "fort", "forte" });
    if (hitW > 0.0)
    {
        p.punchBoostDb = juce::jlimit(0.0, 9.0, p.punchBoostDb + 2.2 * hitW);
        p.transientClickGain = juce::jlimit(0.0, 1.0, p.transientClickGain + 0.22 * hitW);
        p.driveAmount = juce::jlimit(0.0, 1.0, p.driveAmount + 0.22 * hitW);
        p.startFreqHz = juce::jlimit(110.0, 460.0, p.startFreqHz + 32.0 * hitW);
        cues.add("impact energique" + intensityTag(hitW));
    }
    const double snapNaiveW = getMatchIntensity(text, { "qui claque", "qui pique", "clac", "tic", "net", "nette", "aigu", "aigue", "percant", "percante", "cristal" });
    if (snapNaiveW > 0.0)
    {
        p.transientClickGain = juce::jlimit(0.0, 1.0, p.transientClickGain + 0.24 * snapNaiveW);
        p.transientToneHz = juce::jlimit(650.0, 6500.0, p.transientToneHz + 480.0 * snapNaiveW);
        p.lowpassCutoffHz = juce::jlimit(280.0, 10000.0, juce::jmax(p.lowpassCutoffHz, isCymbal ? 8800.0 : 4800.0));
        cues.add("attaque nette" + intensityTag(snapNaiveW));
    }
    const double muffledNaiveW = getMatchIntensity(text, { "bouchon", "sous l eau", "sous leau", "loin", "lointain", "ferme", "fermee", "sourdingue", "sourd", "sourde", "rondouillard" });
    if (muffledNaiveW > 0.0)
    {
        const double cap = isCymbal ? 3200.0 : (isSnare ? 2200.0 : (isTonalV2 ? 1750.0 : 680.0));
        p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, juce::jlimit(320.0, 4200.0, cap / std::pow(muffledNaiveW, 0.35)));
        p.transientClickGain *= juce::jlimit(0.18, 0.80, 1.0 - 0.35 * muffledNaiveW);
        cues.add("son feutre/etouffe" + intensityTag(muffledNaiveW));
    }
    const double dirtyNaiveW = getMatchIntensity(text, { "sale", "crade", "degueu", "casse", "cassee", "gresille", "bruit", "bruyant", "bruyante", "rapeux", "rapeuse" });
    if (dirtyNaiveW > 0.0)
    {
        p.driveAmount = juce::jlimit(0.0, 1.0, p.driveAmount + 0.32 * dirtyNaiveW);
        p.transientClickGain = juce::jlimit(0.0, 1.0, p.transientClickGain + 0.14 * dirtyNaiveW);
        cues.add("grain sale/texture" + intensityTag(dirtyNaiveW));
    }
    const double vibeNaiveW = getMatchIntensity(text, { "qui tremble", "qui vibre", "qui resonne", "qui dure", "infini", "interminable" });
    if (vibeNaiveW > 0.0)
    {
        p.bodyDecayMs = juce::jmax(p.bodyDecayMs, static_cast<int>(p.durationMs * juce::jlimit(0.80, 0.94, 0.84 + 0.08 * vibeNaiveW)));
        p.pitchDecayMs = juce::jlimit(14, 160, p.pitchDecayMs + static_cast<int>(std::round(18.0 * vibeNaiveW)));
        p.subHarmonicBoost = juce::jlimit(0.0, 1.0, p.subHarmonicBoost + 0.18 * vibeNaiveW);
        cues.add("resonance prolongee" + intensityTag(vibeNaiveW));
    }
    const double calmNaiveW = getMatchIntensity(text, { "calme", "tranquille", "zen", "reposant", "apaisant", "tout doux", "joli", "mignon" });
    if (calmNaiveW > 0.0)
    {
        p.driveAmount *= juce::jlimit(0.08, 0.65, 1.0 - 0.45 * calmNaiveW);
        p.transientClickGain *= juce::jlimit(0.15, 0.78, 1.0 - 0.25 * calmNaiveW);
        p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, isCymbal ? 6200.0 : (isSnare ? 4200.0 : 3800.0));
        cues.add("caractere doux/pose" + intensityTag(calmNaiveW));
    }
    if (isBass)
    {
        if (containsAny(text, { "reese", "detune", "unison", "wide", "epais" }))
        {
            p.transientToneHz = juce::jlimit(2800.0, 4200.0, 3400.0);
            p.subHarmonicBoost = juce::jmax(p.subHarmonicBoost, 0.72);
            p.driveAmount = juce::jlimit(0.28, 0.78, juce::jmax(p.driveAmount, 0.42));
            p.lowpassCutoffHz = juce::jlimit(750.0, 2200.0, p.lowpassCutoffHz);
            cues.add("basse reese detuned");
        }
        if (containsAny(text, { "acid", "acide", "303", "reso", "resonant", "squelch" }))
        {
            p.transientToneHz = juce::jlimit(1900.0, 2700.0, 2300.0);
            p.transientClickGain = juce::jmax(p.transientClickGain, 0.78);
            p.punchBoostDb = juce::jlimit(5.5, 9.0, p.punchBoostDb + 2.8);
            p.lowpassCutoffHz = juce::jlimit(900.0, 3600.0, juce::jmax(p.lowpassCutoffHz, 1750.0));
            p.driveAmount = juce::jlimit(0.32, 0.85, juce::jmax(p.driveAmount, 0.48));
            cues.add("filtre acid 303");
        }
        if (containsAny(text, { "fm", "growl", "gronde", "metallique", "metal", "wobble" }))
        {
            p.transientToneHz = juce::jlimit(4600.0, 6500.0, 5200.0);
            p.driveAmount = juce::jlimit(0.45, 0.92, juce::jmax(p.driveAmount, 0.62));
            p.transientClickGain = juce::jmax(p.transientClickGain, 0.62);
            p.lowpassCutoffHz = juce::jlimit(1400.0, 4800.0, juce::jmax(p.lowpassCutoffHz, 2200.0));
            cues.add("growl fm");
        }
        if (containsAny(text, { "pluck", "staccato", "slap", "funk", "rebond" }))
        {
            p.bodyDecayMs = static_cast<int>(p.durationMs * 0.34);
            p.transientClickGain = juce::jmax(p.transientClickGain, 0.74);
            p.tailShape = TailShape::Tight;
            cues.add("basse pluck nerveuse");
        }
        if (containsAny(text, { "moog", "analogique", "analog", "ronde", "rond", "warm", "chaud", "808" }))
        {
            p.transientToneHz = juce::jlimit(650.0, 1450.0, p.transientToneHz);
            p.subHarmonicBoost = juce::jmax(p.subHarmonicBoost, 0.70);
            cues.add("sub analogique rond");
        }
    }
    if (isTonalV2)
    {
        if (containsAny(text, { "vibrato", "expressif", "lyrique", "chante" }))
        {
            p.pitchDecayMs = juce::jlimit(30, 140, p.pitchDecayMs + 28);
            cues.add("vibrato expressif");
        }
        if (containsAny(text, { "musette", "chorus", "detune", "large", "parisien" }))
        {
            p.subHarmonicBoost = juce::jlimit(0.0, 1.0, juce::jmax(p.subHarmonicBoost, 0.82));
            cues.add("accordage musette/chorus");
        }
        if (containsAny(text, { "staccato", "pizz", "pizzicato", "sec", "short" }))
        {
            p.bodyDecayMs = static_cast<int>(p.durationMs * 0.36);
            p.transientClickGain = juce::jlimit(0.0, 1.0, juce::jmax(p.transientClickGain, 0.68));
            p.tailShape = TailShape::Tight;
            cues.add("jeu staccato");
        }
        if (containsAny(text, { "feutre", "intime", "doux", "soft", "nylon", "ballade" }))
        {
            p.lowpassCutoffHz = juce::jmin(p.lowpassCutoffHz, 2600.0);
            p.transientClickGain = juce::jmin(p.transientClickGain, 0.34);
            cues.add("timbre feutre");
        }
        if (containsAny(text, { "cathedrale", "bronze", "glockenspiel", "metal", "cloche", "tubulaire" }))
        {
            p.lowpassCutoffHz = juce::jmax(p.lowpassCutoffHz, 8600.0);
            p.subHarmonicBoost = juce::jmax(p.subHarmonicBoost, 0.64);
            cues.add("harmoniques cristallines");
        }
        if (soundType == 15)
        {
            if (containsAny(text, { "whoosh", "jet", "vent", "wind", "air", "souffle" })) cues.add("riser:whoosh");
            else if (containsAny(text, { "shepard", "siren", "sirene", "gliss", "octave", "unison" })) cues.add("riser:shepard");
            else if (containsAny(text, { "braam", "cinema", "cuivre", "horn", "brass", "sub" })) cues.add("riser:braam");
            else if (containsAny(text, { "alien", "scifi", "sci-fi", "laser", "fm", "warp", "espace" })) cues.add("riser:alien");
            else if (containsAny(text, { "stutter", "chopper", "gate", "pulse", "rythm", "trance" })) cues.add("riser:stutter");
            else if (containsAny(text, { "shimmer", "cymbal", "cymbale", "reverse", "invers", "metal" })) cues.add("riser:shimmer");
        }
        else if (soundType == 17)
        {
            if (containsAny(text, { "maj", "lumineu", "clair", "celeste", "crystal", "cristal" })) cues.add("tex:maj");
            else if (containsAny(text, { "min", "sombre", "dark", "melancol", "nocturne" })) cues.add("tex:min");
            else if (containsAny(text, { "drone", "profond", "deep", "sub", "nappe" })) cues.add("tex:drone");
            else if (containsAny(text, { "sus", "ether", "space", "espace", "dream", "reve" })) cues.add("tex:sus");
            if (containsAny(text, { "vinyle", "vinyl", "dust", "poussier", "pluie", "rain" })) cues.add("tex:crackle");
        }
        else if (soundType == 3)
        {
            if (containsAny(text, { "supersaw", "unison", "wide", "large", "epais", "trance" })) cues.add("lead:supersaw");
            else if (containsAny(text, { "fm", "cyber", "metal", "bell", "clang", "digital" })) cues.add("lead:fm");
            else if (containsAny(text, { "square", "chip", "8bit", "8-bit", "retro", "pwm", "carre", "hollow" })) cues.add("lead:square");
            else if (containsAny(text, { "vocal", "chant", "formant", "sing", "voix", "talk" })) cues.add("lead:vocal");
            else if (containsAny(text, { "hard", "sync", "screech", "raw", "indus", "agressif", "fold", "dist" })) cues.add("lead:hard");
        }
        else if (soundType == 18)
        {
            if (containsAny(text, { "glass", "cristal", "crystal", "shimmer", "fm", "bell", "glace", "lumineu" })) cues.add("pad:glass");
            else if (containsAny(text, { "dark", "sombre", "drone", "sub", "profond", "deep", "abyss" })) cues.add("pad:dark");
            else if (containsAny(text, { "choir", "choeur", "vocal", "voix", "aah", "ooh", "angel" })) cues.add("pad:choir");
            else if (containsAny(text, { "string", "corde", "ensemble", "orchestr", "symphon" })) cues.add("pad:strings");
            else if (containsAny(text, { "analog", "warm", "chaud", "vintage", "tape", "juno" })) cues.add("pad:analog");
        }
        else if (soundType == 19)
        {
            if (containsAny(text, { "organ", "orgue", "m1", "fm", "donk", "garage", "ukg" })) cues.add("stab:organ");
            else if (containsAny(text, { "rave", "hoover", "90s", "oldschool", "dist", "hard", "agressif" })) cues.add("stab:rave");
            else if (containsAny(text, { "sus", "ether", "space", "dream", "reve", "ambient", "quart" })) cues.add("stab:sus");
            else if (containsAny(text, { "maj", "happy", "bright", "lumineu", "uplift", "soleil", "house" })) cues.add("stab:major");
            else if (containsAny(text, { "min", "deep", "sombre", "dark", "techno", "dub" })) cues.add("stab:minor");
        }
        else if (soundType == 20)
        {
            if (containsAny(text, { "square", "carre", "hollow", "wood", "sub", "rubber" })) cues.add("acid:square");
            else if (containsAny(text, { "scream", "cri", "self", "hurl", "whistle", "high-q", "peak" })) cues.add("acid:scream");
            else if (containsAny(text, { "drive", "fuzz", "dist", "indus", "hard", "raw", "rave", "overdrive" })) cues.add("acid:drive");
            else if (containsAny(text, { "liquid", "psy", "bubble", "bulle", "band", "trance", "squish" })) cues.add("acid:liquid");
            else if (containsAny(text, { "saw", "classic", "tb", "303", "squelch" })) cues.add("acid:saw");
        }
        else if (soundType == 21)
        {
            if (containsAny(text, { "fm", "dx", "dx7", "metal", "glass", "digital", "sharp" })) cues.add("brass:fm");
            else if (containsAny(text, { "cinema", "braam", "epic", "horn", "sub", "fifth", "sombre", "dark" })) cues.add("brass:cinema");
            else if (containsAny(text, { "warm", "chaud", "soft", "doux", "muted", "sourd", "tri", "feutr" })) cues.add("brass:warm");
            else if (containsAny(text, { "funk", "stacc", "punch", "pop", "short", "court", "sec", "snappy" })) cues.add("brass:funk");
            else if (containsAny(text, { "80s", "juno", "ob", "synthwave", "retro", "analog", "poly" })) cues.add("brass:80s");
        }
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

    // Garde spectrale pour les cymbales (Hi-Hat / OpenHat)
    if (isCymbal)
        p.lowpassCutoffHz = juce::jmax(p.lowpassCutoffHz, 2600.0);

    p.bodyDecayMs = juce::jlimit(90, juce::jmin(3200, static_cast<int>(p.durationMs * 0.92)), p.bodyDecayMs);
    p.pitchDecayMs = juce::jlimit(14, 160, p.pitchDecayMs);

    juce::String instrumentPrefix = "kick";
    if (soundType == 1)      instrumentPrefix = "snare";
    else if (soundType == 2) instrumentPrefix = "hihat";
    else if (soundType == 5) instrumentPrefix = "bass";
    else if (soundType == 6) instrumentPrefix = "openhat";
    else if (soundType == 7) instrumentPrefix = "tom";
    else if (soundType == 8) instrumentPrefix = "bell";
    else if (soundType == 9) instrumentPrefix = "flute";
    else if (soundType == 10) instrumentPrefix = "harp";
    else if (soundType == 11) instrumentPrefix = "violin";
    else if (soundType == 12) instrumentPrefix = "piano";
    else if (soundType == 13) instrumentPrefix = "guitar";
    else if (soundType == 14) instrumentPrefix = "accordion";
    else if (soundType == 15) instrumentPrefix = "riser";
    else if (soundType == 16) instrumentPrefix = "trumpet";
    else if (soundType == 17) instrumentPrefix = "noise_texture";
    else if (soundType == 3)  instrumentPrefix = "synth_lead";
    else if (soundType == 4)  instrumentPrefix = "vocal_en";
    else if (soundType == 18) instrumentPrefix = "synth_pad";
    else if (soundType == 19) instrumentPrefix = "synth_stab";
    else if (soundType == 20) instrumentPrefix = "synth_acid";
    else if (soundType == 21) instrumentPrefix = "synth_brass";
    else if (soundType == 22) instrumentPrefix = "pluck";
    else if (soundType == 23) instrumentPrefix = "vocal_fr";
    else if (soundType == 24) instrumentPrefix = "clap";
    else if (soundType == 25) instrumentPrefix = "shaker";
    else if (soundType == 26) instrumentPrefix = "crash";
    else if (soundType == 27) instrumentPrefix = "ride";
    else if (soundType == 28) instrumentPrefix = "cowbell";
    else if (soundType == 29) instrumentPrefix = "sub_808";
    else if (soundType == 30) instrumentPrefix = "spinz_808";
    else if (soundType == 31) instrumentPrefix = "reese_bass";
    else if (soundType == 32) instrumentPrefix = "upright_bass";
    else if (soundType == 33) instrumentPrefix = "fm_growl";
    else if (soundType == 34) instrumentPrefix = "koto";
    else if (soundType == 35) instrumentPrefix = "banjo";
    else if (soundType == 36) instrumentPrefix = "cello";
    else if (soundType == 37) instrumentPrefix = "saxophone";
    else if (soundType == 38) instrumentPrefix = "pan_flute";
    else if (soundType == 39) instrumentPrefix = "ocarina";
    else if (soundType == 40) instrumentPrefix = "rhodes";
    else if (soundType == 41) instrumentPrefix = "marimba";
    else if (soundType == 42) instrumentPrefix = "vibraphone";
    else if (soundType == 43) instrumentPrefix = "vocal_chop";
    else if (soundType == 44) instrumentPrefix = "downlifter";
    else if (soundType == 45) instrumentPrefix = "impact";
    else if (soundType == 46) instrumentPrefix = "sub_drop";
    else if (soundType == 47) instrumentPrefix = "whoosh";
    else if (soundType == 48) instrumentPrefix = "braam";
    else if (soundType == 49) instrumentPrefix = "glitch";
    else if (soundType == 50) instrumentPrefix = "laser";
    else if (soundType == 51) instrumentPrefix = "tape_stop";
    else if (soundType == 52) instrumentPrefix = "vinyl_crackle";
    else if (soundType == 53) instrumentPrefix = "ambience";
    else if (soundType == 54) instrumentPrefix = "alarm";
    else if (soundType == 55) instrumentPrefix = "radio_static";
    else if (soundType == 56) instrumentPrefix = "camera_shutter";
    else if (soundType == 57) instrumentPrefix = "heartbeat";
    else if (soundType == 58) instrumentPrefix = "thunder";
    else if (soundType == 59) instrumentPrefix = "rain";

    juce::String slug = genre.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789");
    if (slug.isEmpty()) slug = "studio";
    const juce::String keyPart = (p.lockedKeyIndex > 0)
        ? juce::String(kKeys[static_cast<size_t>(p.lockedKeyIndex)].id).toLowerCase()
        : (isCymbal ? (juce::String(juce::roundToInt(p.lowpassCutoffHz)) + "hz")
                    : (juce::String(juce::roundToInt(p.endFreqHz)) + "hz"));
    p.suggestedFilename = instrumentPrefix + "_" + slug + "_" + keyPart;

    // Preserve raw voice descriptor cues inside notes for vocal synthesis
    if (soundType == 4 || soundType == 23)
    {
        p.notes = prompt.trim().isNotEmpty()
            ? prompt.trim()
            : ("Profil vocal " + juce::String(soundType == 23 ? "FR" : "EN") + " neutre");
    }
    else
    {
        p.notes = cues.isEmpty()
            ? ("Profil " + instrumentPrefix.toUpperCase() + " " + genre + " (" + juce::String(p.durationMs) + " ms)")
            : ("Analyse locale (" + instrumentPrefix.toUpperCase() + ") : " + cues.joinIntoString(" · "));
    }

    return p;
}

TextTokenBatch PromptConditioner::tokenizePromptForTextEncoder(const juce::String& prompt,
                                                               const juce::String& genre)
{
    TextTokenBatch batch;
    batch.tokenIds.fill(0);
    batch.attentionMask.fill(0.0f);

    const std::string combined = normalizeAsciiLower((genre + " " + prompt).trim()).toStdString();
    const auto words = extractAlnumWords(combined);

    std::vector<int64_t> tokens;
    tokens.reserve(kMaxTextTokens);
    tokens.push_back(1); // CLS

    const uint32_t span = static_cast<uint32_t>(kTextVocabSize - 2);
    for (const auto& w : words)
    {
        if (tokens.size() >= kMaxTextTokens)
            break;
        tokens.push_back(static_cast<int64_t>(2u + (fnv1a32("w:" + w) % span)));

        if (w.size() >= 3)
        {
            const size_t maxGrams = std::min<size_t>(w.size() - 2, 4);
            for (size_t i = 0; i < maxGrams; ++i)
            {
                if (tokens.size() >= kMaxTextTokens)
                    break;
                tokens.push_back(static_cast<int64_t>(2u + (fnv1a32("g:" + w.substr(i, 3)) % span)));
            }
        }
    }

    const size_t count = std::min(tokens.size(), kMaxTextTokens);
    for (size_t i = 0; i < count; ++i)
    {
        batch.tokenIds[i] = tokens[i];
        batch.attentionMask[i] = 1.0f;
    }
    return batch;
}

std::array<float, PromptConditioner::kTextEmbedDim> PromptConditioner::computeFallbackTextEmbedding(
    const std::array<int64_t, kMaxTextTokens>& tokenIds)
{
    std::array<float, kTextEmbedDim> emb {};
    emb.fill(0.0f);

    bool hasContent = false;
    for (int64_t rawTid : tokenIds)
    {
        if (rawTid <= 1)
            continue;
        hasContent = true;
        const uint32_t tid = static_cast<uint32_t>(rawTid);
        for (size_t d = 0; d < kTextEmbedDim; ++d)
        {
            uint32_t s = tid * 747796405u + static_cast<uint32_t>(d) * 2891336453u + 1u;
            s ^= (s >> 16);
            s *= 2246822519u;
            s ^= (s >> 13);
            const float proj = (static_cast<float>(s & 0xFFFFu) / 32767.5f) - 1.0f;
            emb[d] += proj;
        }
    }

    if (!hasContent)
    {
        emb[0] = 1.0f;
        return emb;
    }

    float sqSum = 0.0f;
    for (float v : emb)
        sqSum += v * v;
    const float norm = std::sqrt(sqSum);
    if (norm > 1e-6f)
    {
        for (float& v : emb)
            v /= norm;
    }
    return emb;
}

std::array<float, 128> PromptConditioner::encodeConditioningVector(
    const juce::String& prompt,
    const juce::String& genre,
    int durationMs,
    double lockedSubHz,
    const std::array<float, kTextEmbedDim>* textEmbeddingOverride,
    int soundType)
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

    // Slots [35..40] : encodage V.1/V.2 soundType (0.0f en V.0 Kick pour rétrocompatibilité)
    if (soundType == 1)       vec[35] = 1.0f;  // Snare
    else if (soundType == 2)  vec[36] = 1.0f;  // Hi-Hat
    else if (soundType == 6)  vec[37] = 1.0f;  // OpenHat
    else if (soundType == 7)  vec[38] = 1.0f;  // Tom
    else if (soundType == 5)  vec[39] = 1.0f;  // Bass (V.2)
    else if (soundType == 8)  vec[40] = 0.20f; // Bell (V.2)
    else if (soundType == 9)  vec[40] = 0.33f; // Flute traversiere (V.2)
    else if (soundType == 10) vec[40] = 0.46f; // Harpe (V.2)
    else if (soundType == 11) vec[40] = 0.59f; // Violon (V.2)
    else if (soundType == 12) vec[40] = 0.72f; // Piano (V.2)
    else if (soundType == 13) vec[40] = 0.86f; // Guitare (V.2)
    else if (soundType == 14) vec[40] = 0.78f; // Accordeon (V.2)
    else if (soundType == 15) vec[40] = 0.86f; // Riser (VFX)
    else if (soundType == 16) vec[40] = 0.93f; // Trompette (Vent)
    else if (soundType == 17) vec[40] = 1.00f; // Noise / Texture (VFX)
    else if (soundType == 3)  vec[40] = 0.28f; // Synth Lead (V3)
    else if (soundType == 4)  vec[40] = 0.36f; // Vocal EN (V3)
    else if (soundType == 18) vec[40] = 0.44f; // Synth Pad (V3)
    else if (soundType == 19) vec[40] = 0.52f; // Synth Stab (V3)
    else if (soundType == 20) vec[40] = 0.60f; // Synth Acid (V3)
    else if (soundType == 21) vec[40] = 0.68f; // Synth Brass (V3)
    else if (soundType == 22) vec[40] = 0.76f; // Keys Pluck (V3)
    else if (soundType == 23) vec[40] = 0.84f; // Vocal FR (V3)
    else if (soundType >= 24 && soundType <= 59)
        vec[40] = 0.02f + 0.96f * (static_cast<float>(soundType - 24) / 35.0f);

    for (size_t i = 0; i < kExtendedKeywordGroups.size(); ++i)
    {
        for (const char* kw : kExtendedKeywordGroups[i])
        {
            if (normPrompt.find(kw) != std::string::npos)
            {
                vec[41 + i] = 1.0f;
                break;
            }
        }
    }

    std::array<float, kTextEmbedDim> emb {};
    if (textEmbeddingOverride != nullptr)
    {
        emb = *textEmbeddingOverride;
        float sqSum = 0.0f;
        for (float v : emb)
            sqSum += v * v;
        const float norm = std::sqrt(sqSum);
        if (norm > 1e-6f)
        {
            for (float& v : emb)
                v /= norm;
        }
    }
    else
    {
        const auto tokens = tokenizePromptForTextEncoder(prompt, genre);
        emb = computeFallbackTextEmbedding(tokens.tokenIds);
    }

    for (size_t i = 0; i < kTextEmbedDim; ++i)
        vec[64 + i] = emb[i];

    return vec;
}

juce::String PromptConditioner::generateRandomPrompt(int soundType, uint64_t seed)
{
    uint64_t state = seed ^ (static_cast<uint64_t>(soundType + 1) * 0x9E3779B97F4A7C15ull) ^ 0xA5A55A5Au;
    auto pick = [&state](const std::vector<const char*>& options) -> juce::String {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        const size_t idx = static_cast<size_t>((state >> 32) % options.size());
        return juce::String(options[idx]);
    };

    const std::vector<const char*> sharedTextures = {
        "saturation analogique chaleureuse",
        "chaleur vintage tape",
        "grain lo-fi vinyl 12-bit",
        "compression studio punchy",
        "caractere 909 precis",
        "timbre raw industriel",
        "son organique naturel",
        "couleur sombre filtree",
        "presence mix ready moderne"
    };

    if (soundType == 1) // Snare
    {
        const std::vector<const char*> bases = { "Snare", "Caisse claire", "Snare studio", "Rim snare" };
        const std::vector<const char*> bodies = { "sec et snappy", "court et nerveux", "compresse et tight", "acoustique nature", "bois et creux", "gated punchy" };
        const std::vector<const char*> attacks = { "click de baguette tres present", "attaque claquante nette", "frappe pointue et boisee", "snap transitoire marque", "attaque douce vintage" };
        const std::vector<const char*> tails = { "timbre chaud maitrise", "caisse equilibree", "sans aigu agressif", "queue courte et propre", "frappe club" };
        return pick(bases) + " " + pick(bodies) + ", " + pick(attacks) + ", " + pick(sharedTextures) + " et " + pick(tails) + ".";
    }
    if (soundType == 2) // Hi-Hat
    {
        const std::vector<const char*> bases = { "Hi-Hat ferme", "Hi-Hat", "Closed hat", "Hat studio" };
        const std::vector<const char*> bodies = { "ultra sec et court", "tight et precis", "snappy nerveux", "acoustique ferme", "micro minimal" };
        const std::vector<const char*> attacks = { "click net de baguette", "attaque tranchante", "transitoire fine et propre", "frappe organique rapide" };
        const std::vector<const char*> tails = { "extinction immediate", "aigus propres", "grain lo-fi controle", "bronze subtil" };
        return pick(bases) + " " + pick(bodies) + ", " + pick(attacks) + ", " + pick(sharedTextures) + " et " + pick(tails) + ".";
    }
    if (soundType == 6) // OpenHat
    {
        const std::vector<const char*> bases = { "OpenHat", "Hi-Hat ouvert", "Cymbale OpenHat", "OpenHat acoustique" };
        const std::vector<const char*> bodies = { "organique et aere", "brillant et naturel", "fluide et vivant", "vintage chaleureux", "equilibre et large" };
        const std::vector<const char*> attacks = { "attaque de baguette naturelle", "transitoire souple en bronze", "frappe ouverte expressive", "impact net et doux" };
        const std::vector<const char*> tails = { "shimmer bronze naturel", "tenue aeree", "queue progressive sans durete", "souffle acoustique" };
        return pick(bases) + " " + pick(bodies) + ", " + pick(attacks) + ", " + pick(sharedTextures) + " et " + pick(tails) + ".";
    }
    if (soundType == 7) // Tom
    {
        const std::vector<const char*> bases = { "Tom acoustique", "Rack tom", "Floor tom", "Tom de batterie" };
        const std::vector<const char*> bodies = { "bois et creux", "naturel et percutant", "rond et organique", "sec et frappe", "profond et tendu" };
        const std::vector<const char*> attacks = { "frappe de mailloche boisee", "attaque nette de peau", "click modere et chaud", "transitoire acoustique punchy" };
        const std::vector<const char*> tails = { "resonance naturelle du fut", "peau detendue chaude", "chute propre sans sub artificiel", "timbre live" };
        return pick(bases) + " " + pick(bodies) + ", " + pick(attacks) + ", " + pick(sharedTextures) + " et " + pick(tails) + ".";
    }
    if (soundType == 5) // Bass (V.2)
    {
        const std::vector<const char*> bases = { "Bass", "Sub bass", "Basse reese", "Bass acid 303", "Bass pluck", "Bass FM" };
        const std::vector<const char*> bodies = { "profonde et ronde", "grasse detuned", "nerveuse et punchy", "sombre et dense", "808 tenue longue", "growl agressif" };
        const std::vector<const char*> filters = { "filtre resonant mordant", "lowpass chaud analogique", "ouverture dynamique", "mediums creuses propres", "harmoniques riches" };
        const std::vector<const char*> tails = { "sub verrouille stable", "glide leger a l'attaque", "extinction nette staccato", "sustain club puissant" };
        return pick(bases) + " " + pick(bodies) + ", " + pick(filters) + ", " + pick(sharedTextures) + " et " + pick(tails) + ".";
    }
    if (soundType == 8) // Bell
    {
        const std::vector<const char*> bases = { "Bell cristalline", "Cloche tubulaire", "Bell en bronze", "Carillon synthetique", "Glockenspiel" };
        const std::vector<const char*> colors = { "brillante et celeste", "sombre cathedrale", "metallique pure", "vintage lo-fi", "chaleureuse en laiton" };
        const std::vector<const char*> attacks = { "attaque de battant precise", "impact clair et net", "frappe feutree douce", "transitoire etincelante" };
        const std::vector<const char*> tails = { "resonance longue irisee", "partiels scintillants", "chute courte staccato", "halo harmonique ouvert" };
        return pick(bases) + " " + pick(colors) + ", " + pick(attacks) + ", " + pick(tails) + ".";
    }
    if (soundType == 9) // Flute traversiere
    {
        const std::vector<const char*> bases = { "Flute traversiere", "Flute de concert", "Flute en bois", "Flute traversiere solo" };
        const std::vector<const char*> colors = { "aerienne et douce", "chaude et boisee", "brillante et agile", "intime lo-fi", "lyrique expressive" };
        const std::vector<const char*> breath = { "souffle d'embouchure naturel", "chiff discret a l'attaque", "air veloute", "attaque douce legato" };
        const std::vector<const char*> vibrato = { "vibrato expressif leger", "tenue stable et pure", "fin de note souple", "couleur de chambre" };
        return pick(bases) + " " + pick(colors) + ", " + pick(breath) + " et " + pick(vibrato) + ".";
    }
    if (soundType == 10) // Harpe
    {
        const std::vector<const char*> bases = { "Harpe celtique", "Harpe de concert", "Harpe acoustique", "Harpe pincee" };
        const std::vector<const char*> colors = { "cristalline et lumineuse", "douce et feutree", "boisee et chaleureuse", "etheree celeste", "intime vintage" };
        const std::vector<const char*> pluck = { "pincement de doigt delicat", "attaque nette en nylon", "transitoire perlee", "jeu arpege doux" };
        const std::vector<const char*> tails = { "resonance de table longue", "extinction propre et ronde", "harmoniques aeriennes", "sustain soyeux" };
        return pick(bases) + " " + pick(colors) + ", " + pick(pluck) + " et " + pick(tails) + ".";
    }
    if (soundType == 11) // Violon
    {
        const std::vector<const char*> bases = { "Violon solo", "Violon classique", "Violon acoustique", "Violon expressif" };
        const std::vector<const char*> colors = { "chaud et boise", "sombre melancolique", "brillant dramatique", "intime vintage", "lyrique et profond" };
        const std::vector<const char*> bowing = { "coup d'archet doux", "attaque franche de colophane", "pizzicato sec et precis", "legato chantant" };
        const std::vector<const char*> tails = { "vibrato expressif naturel", "resonance de caisse equilibree", "tenue tendue cinema", "couleur de studio" };
        return pick(bases) + " " + pick(colors) + ", " + pick(bowing) + " et " + pick(tails) + ".";
    }
    if (soundType == 12) // Piano
    {
        const std::vector<const char*> bases = { "Piano a queue", "Piano droit feutre", "Piano studio", "Piano acoustique" };
        const std::vector<const char*> colors = { "chaud et intime", "brillant concert", "doux neo-classique", "vintage lo-fi tape", "sombre cinematique" };
        const std::vector<const char*> hammer = { "attaque de marteau franche", "feutre doux etouffe", "transitoire precise et claire", "frappe dynamique" };
        const std::vector<const char*> tails = { "resonance de table d'harmonie", "etouffoir court staccato", "sustain rond naturel", "cordes equilibrees" };
        return pick(bases) + " " + pick(colors) + ", " + pick(hammer) + " et " + pick(tails) + ".";
    }
    if (soundType == 13) // Guitare
    {
        const std::vector<const char*> bases = { "Guitare acoustique", "Guitare folk", "Guitare classique nylon", "Guitare studio" };
        const std::vector<const char*> colors = { "boisee et chaleureuse", "brillante et claquante", "douce et feutree", "vintage lo-fi", "intime fingerstyle" };
        const std::vector<const char*> pluck = { "attaque de mediator nette", "pincement aux doigts rond", "gratte precis", "transitoire de corde vive" };
        const std::vector<const char*> tails = { "resonance de caisse naturelle", "extinction seche staccato", "chaleur des mediums", "tenue acoustique propre" };
        return pick(bases) + " " + pick(colors) + ", " + pick(pluck) + " et " + pick(tails) + ".";
    }
    if (soundType == 14) // Accordeon
    {
        const std::vector<const char*> bases = { "Accordeon musette", "Accordeon parisien", "Accordeon acoustique", "Accordeon chromatique" };
        const std::vector<const char*> colors = { "chaleureux et festif", "vintage retro", "melancolique doux", "riche et expressif", "large chorus musette" };
        const std::vector<const char*> bellow = { "attaque de soufflet nette", "mise en vibration souple", "jeu detache staccato", "pression reguliere" };
        const std::vector<const char*> tails = { "anches legerement desaccordees", "grain boise naturel", "souffle discret realiste", "tenue chaleureuse" };
        return pick(bases) + " " + pick(colors) + ", " + pick(bellow) + " et " + pick(tails) + ".";
    }
    if (soundType == 15) // Riser (VFX)
    {
        const std::vector<const char*> bases = {
            "Riser whoosh jet",
            "Riser shepard sirene",
            "Riser braam cinema",
            "Riser alien sci-fi FM",
            "Riser stutter chopper",
            "Riser shimmer cymbale inversee"
        };
        const std::vector<const char*> colors = { "tendu et filtre", "brillant et nerveux", "sombre industriel", "aerien large", "agressif sature", "metallique profond" };
        const std::vector<const char*> motion = { "montee de pitch exponentielle", "balayage resonant progressif", "acceleration rythmique trance", "modulation warp en spirale" };
        const std::vector<const char*> tails = { "coupure nette avant le drop", "tension progressive longue", "fin gated seche", "impact imminent" };
        return pick(bases) + " " + pick(colors) + ", " + pick(motion) + " et " + pick(tails) + ".";
    }
    if (soundType == 16) // Trompette
    {
        const std::vector<const char*> bases = { "Trompette solo", "Trompette jazz", "Trompette cuivree", "Trompette fanfare" };
        const std::vector<const char*> colors = { "brillante et puissante", "feutree avec sourdine", "chaude vintage", "incisive et lumineuse", "expressive cinema" };
        const std::vector<const char*> atk = { "attaque franche de langue", "mise en levre douce", "accent staccato net", "souffle nerveux" };
        const std::vector<const char*> tails = { "vibrato naturel en fin de note", "projection pavillon ouverte", "grain cuivre leger", "tenue noble" };
        return pick(bases) + " " + pick(colors) + ", " + pick(atk) + " et " + pick(tails) + ".";
    }
    if (soundType == 17) // Noise / Texture (VFX)
    {
        const std::vector<const char*> bases = {
            "Nappe texture melodique majeure",
            "Atmosphere mineure sombre",
            "Drone profond analogique",
            "Texture etheree sus2 spatiale",
            "Lit sonore vinyle lumineux",
            "Nappe cristalline pluie fine"
        };
        const std::vector<const char*> colors = { "chaleureuse en bande tape", "poussiereuse lo-fi", "aerienne filtree", "soyeuse harmonique", "organique cinema" };
        const std::vector<const char*> motion = { "accord tenu et respiration lente", "harmoniques douces et craquements discrets", "mouvement lent de formant", "gonflement progressif homogene" };
        const std::vector<const char*> tails = { "sustain long et ample", "fondu doux naturel", "plateau volumineux equilibre", "espace immersif" };
        return pick(bases) + " " + pick(colors) + ", " + pick(motion) + " et " + pick(tails) + ".";
    }
    if (soundType == 3) // Synth Lead
    {
        const std::vector<const char*> bases = {
            "Lead supersaw trance",
            "Lead FM cyber metallique",
            "Lead square retro 8-bit",
            "Lead vocal chantant formant",
            "Lead hard sync industriel",
        };
        const std::vector<const char*> colors = { "incisif et brillant", "epais et large", "agressif sature", "chaud retro 80s", "expressif aerien" };
        const std::vector<const char*> motion = { "vibrato naturel en tenue", "glide rapide a l'attaque", "filtre resonant ouvert", "modulation dynamique" };
        const std::vector<const char*> tails = { "presence mix lead", "sustain puissant", "mediums tranchants", "queue propre" };
        return pick(bases) + " " + pick(colors) + ", " + pick(motion) + " et " + pick(tails) + ".";
    }
    if (soundType == 18) // Synth Pad
    {
        const std::vector<const char*> bases = {
            "Pad analogique chaud vintage",
            "Pad glass cristallin FM shimmer",
            "Pad dark drone sub profond",
            "Pad choir choeur vocal ethere",
            "Pad strings ensemble orchestral",
        };
        const std::vector<const char*> colors = { "enveloppant et ample", "sombre et profond", "lumineux celeste", "vintage tape", "spatial planant" };
        const std::vector<const char*> motion = { "attaque lente respirante", "chorus large detuned", "balayage de filtre doux", "ondulation organique" };
        const std::vector<const char*> tails = { "sustain long et ample", "fondu soyeux", "plateau dense equilibre", "profondeur immersive" };
        return pick(bases) + " " + pick(colors) + ", " + pick(motion) + " et " + pick(tails) + ".";
    }
    if (soundType == 19) // Synth Stab
    {
        const std::vector<const char*> bases = {
            "Stab minor deep techno",
            "Stab major house lumineux",
            "Stab organ M1 garage FM",
            "Stab rave 90s hoover distordu",
            "Stab sus ethere spatial",
        };
        const std::vector<const char*> colors = { "punchy et brillant", "sombre et tendu", "sature nerveux", "sec et percussif", "chaleureux analogique" };
        const std::vector<const char*> atk = { "enveloppe de filtre nerveuse", "attaque claquante", "accent resonant sec", "impact net" };
        const std::vector<const char*> tails = { "extinction rapide tight", "queue courte gated", "punch club immediat", "relief franc" };
        return pick(bases) + " " + pick(colors) + ", " + pick(atk) + " et " + pick(tails) + ".";
    }
    if (soundType == 20) // Synth Acid 303
    {
        const std::vector<const char*> bases = {
            "Acid 303 saw squelch classique",
            "Acid 303 square hollow sub",
            "Acid 303 scream haute resonance",
            "Acid 303 drive fuzz industriel",
            "Acid 303 liquid psy bulle",
        };
        const std::vector<const char*> colors = { "mordant et sature", "agressif tendu", "nerveux et sec", "overdrive analogique", "hypnotique sombre" };
        const std::vector<const char*> filt = { "balayage de filtre tres resonant", "accent squelch marque", "slide subtil a l'attaque", "modulation vive" };
        const std::vector<const char*> tails = { "caractere TB-303 net", "queue courte tendue", "punch rave", "mediums grincants" };
        return pick(bases) + " " + pick(colors) + ", " + pick(filt) + " et " + pick(tails) + ".";
    }
    if (soundType == 21) // Synth Brass
    {
        const std::vector<const char*> bases = {
            "Synth brass 80s Juno OB",
            "Synth brass FM DX7 metallique",
            "Synth brass cinema braam epique",
            "Synth brass warm doux sourdine",
            "Synth brass funk staccato punchy",
        };
        const std::vector<const char*> colors = { "puissant et majestueux", "chaud et retro", "brillant cinema", "epais et large", "sombre synthwave" };
        const std::vector<const char*> atk = { "gonflement de filtre progressif", "attaque franche cuivree", "leger pitch scoop initial", "bloom analogique" };
        const std::vector<const char*> tails = { "saturation douce", "sustain riche et plein", "relief large", "tenue noble" };
        return pick(bases) + " " + pick(colors) + ", " + pick(atk) + " et " + pick(tails) + ".";
    }
    if (soundType == 22) // Keys Pluck
    {
        const std::vector<const char*> bases = { "Pluck clavier moderne", "Pluck synthetique", "Pluck tropical lumineux", "Pluck house" };
        const std::vector<const char*> colors = { "cristallin et nerveux", "doux et rond", "metallique precis", "vintage analogique", "sombre et feutre" };
        const std::vector<const char*> atk = { "attaque tres claquante", "transitoire de filtre vive", "frappe staccato seche", "pincement perle" };
        const std::vector<const char*> tails = { "chute rapide et propre", "resonance discrete", "harmoniques brillantes", "punch club leger" };
        return pick(bases) + " " + pick(colors) + ", " + pick(atk) + " et " + pick(tails) + ".";
    }
    if (soundType == 4) // Vocal EN (voice description only)
    {
        const std::vector<const char*> profiles = {
            "Deep male robot vocoder voice, crisp articulation, slight metallic ring",
            "Soft airy female whisper voice, intimate breathy texture, gentle tone",
            "Warm choir harmony voice, wide chorus unison, slow cinematic delivery",
            "Vintage radio megaphone voice, lo-fi band-limited grit, energetic pace",
            "Gritty dark monster voice, low raspy formant, saturated aggressive edge",
            "Bright autotune pop vocal, clean tuned pitch, modern expressive clarity",
            "Expressive sung female voice, smooth vibrato, warm natural presence",
            "Android monotone cyber voice, fast robotic delivery, sharp clean highs"
        };
        return pick(profiles);
    }
    if (soundType == 23) // Vocal FR (voice description only)
    {
        const std::vector<const char*> profiles = {
            "Voix d'homme grave et robotique, vocoder net, timbre metallique subtil",
            "Voix de femme douce et chuchotee, souffle intime aerien, rendu feutre",
            "Choeur ethere large, chorus unison harmonique, debit lent cinematique",
            "Voix radio vintage lo-fi, grain telephone megaphone, rythme energique",
            "Voix de demon sombre et eraillee, formants graves satures agressifs",
            "Voix claire autotune moderne, justesse calibree, presence brillante",
            "Voix chantee feminine expressive, vibrato doux naturel et chaleureux",
            "Voix d'enfant aigue et rapide, timbre lumineux ludique, legere brillance"
        };
        return pick(profiles);
    }
    if (soundType >= 24 && soundType <= 59)
    {
        static const std::array<std::array<const char*, 4>, 36> kExtBanks {{
            { "Clap 808 trap tres sec et serre", "Clap crowd stadium foule large reverb", "Clap 909 club house punchy vintage", "Clap industriel metallique sature gated" },
            { "Shaker oeuf doux feutre lo-fi intime", "Maracas chaudes bois latin acoustique", "Cabasa metallique brillante precise", "Shaker double accent groove house rapide" },
            { "Crash bronze brillant studio large", "Crash dark jazz vintage chaud sombre", "Crash china trash agressif sale crunch", "Splash court sec percutant electronique" },
            { "Ride jazz dark vintage chaude ouverte", "Ride cloche heavy bell ping metallique", "Ride sizzle rivets scintillante brillante", "Ride 909 techno club aerienne" },
            { "Cowbell 808 trap seche classique", "Cowbell phonk memphis saturee agressive", "Cowbell latin salsa acoustique chaude", "Cowbell grave lourde industrielle sombre" },
            { "808 sub pur sinus profond propre", "808 sub tape chaud analogique vintage", "808 sub glide drill uk descendant", "808 sub rage distordu agressif clippe" },
            { "808 spinz trap moderne claquante", "808 spinz glide drill mordante", "808 spinz saturee distordue massive", "808 spinz courte seche tight punchy" },
            { "Reese bass sombre DnB stereo large", "Reese bass neuro notch phaser agressif", "Reese bass UKG garage chaude douce", "Reese bass vocal formant wobble dubstep" },
            { "Contrebasse jazz pizzicato chaude boisee", "Contrebasse rockabilly slap claquante", "Contrebasse archet arco sombre cinema", "Contrebasse lo-fi boom bap feutree" },
            { "FM growl dubstep yoi voyelle monstrueuse", "FM growl bass house court punchy", "FM growl neuro wobble rapide cyber", "FM growl industriel crush sombre raw" },
            { "Koto japonais traditionnel brillant bend", "Koto sombre trap melancolique reverb", "Koto lo-fi vintage feutre poussiereux", "Koto tremolo dramatique percussif court" },
            { "Banjo twang brillant acoustique bluegrass", "Banjo sombre outlaw folk reverb", "Banjo lo-fi vintage poussiereux doux", "Banjo staccato court percussif rapide" },
            { "Violoncelle arco expressif vibrato chaud", "Violoncelle pizzicato sec organique", "Violoncelle spiccato nerveux court", "Violoncelle drone massif sombre grave" },
            { "Saxophone tenor jazz veloute chaud", "Saxophone alto funk brillant punchy", "Saxophone baryton growl grave sature", "Saxophone soprano aerien nocturne doux" },
            { "Flute de pan etheree mystique reverb", "Flute de pan bois grave cinema profonde", "Flute de pan souffle doux lo-fi intime", "Flute de pan vive brillante staccato" },
            { "Ocarina cristalline mystique espace reverb", "Ocarina douce feutree lo-fi chaleureuse", "Ocarina jeu retro brillante staccato", "Ocarina grave bois sombre profonde" },
            { "Rhodes Mk1 chaud neo-soul accord m7", "Rhodes gospel cloche tine brillante", "Rhodes funk overdrive bark nerveux", "Rhodes phaser psychedelique stereo large" },
            { "Marimba bois chaud naturel studio", "Marimba xylophone dur brillant pop", "Marimba grave africain sombre lo-fi", "Marimba court sec percussif punchy" },
            { "Vibraphone jazz doux moteur vibrant", "Vibraphone cristal celeste lumineux", "Vibraphone archet ethere mystique reve", "Vibraphone nocturne sombre lo-fi lent" },
            { "Vocal chop choeur angelique AAH lumineux", "Vocal chop trap OOH glide pitch bend", "Vocal chop cathedrale sombre UUH cinema", "Vocal chop stutter glitch EEH rapide" },
            { "Downlifter air whoosh stereo descente", "Downlifter sub glide basse trap", "Downlifter sci-fi laser FM metallique", "Downlifter cymbale shimmer lumineux" },
            { "Impact boom cinematique hall geant", "Impact enclume anvil metal industriel", "Impact explosion feu debris action", "Impact club slam court compresse punchy" },
            { "Sub drop pur infra descente cinema", "Sub drop sature gritty dubstep lourd", "Sub drop rapide court sec trap", "Sub drop tremblement seisme earthquake" },
            { "Whoosh vent stereo gauche droite rapide", "Whoosh feu profond chaud puissant", "Whoosh metal sci-fi swish aigu futur", "Whoosh sub grave massif sombre lourd" },
            { "Braam cuivre cinema epique massif", "Braam horreur dissonant metal tendu", "Braam industriel brutal distordu enorme", "Braam synthwave retro 80s large brillant" },
            { "Glitch stutter bitcrush digital hache", "Glitch granulaire sci-fi bleeps aleatoires", "Glitch vinyle skip craquements casses", "Glitch alien FM morphing metallique" },
            { "Laser zap propre balayage rapide EDM", "Laser retro arcade 8-bit square pew", "Laser FM cyber metallique agressif", "Laser triple rafale plasma echo" },
            { "Tape stop bande magnetique vinyle lent", "Tape stop rapide court trap transition", "Tape stop cassette lo-fi flutter usee", "Tape stop brutal coupure glitch seche" },
            { "Vinyl crackle chaleureux lo-fi boom bap", "Vinyl crackle vieux disque gros pops", "Vinyl crackle subtil propre studio doux", "Vinyl crackle cassette souffle feu cheminee" },
            { "Ambience drone sombre profond spatial", "Ambience foret nuit mystere vent doux", "Ambience usine industrielle metal bourdon", "Ambience ocean vagues mer eau large" },
            { "Alarm sirene montante trap drill urgence", "Alarm rave horn techno club agressive", "Alarm sci-fi double urgence vaisseau", "Alarm klaxon brouillard foghorn lointain" },
            { "Radio static sweep recherche frequence", "Radio talkie walkie sec medium lo-fi", "Radio morse signal tonalite lointaine", "Radio tempete electro sauvage glitch" },
            { "Camera shutter declic numerique net", "Camera shutter argentique vintage ressort", "Camera shutter polaroid moteur electrique", "Camera shutter rafale burst triple net" },
            { "Heartbeat double battement tension lente", "Heartbeat rapide panique horreur suspense", "Heartbeat etouffe sous eau sombre profond", "Heartbeat massif trailer boom cinema" },
            { "Thunder tonnerre clair proche eclair", "Thunder roulement lointain doux sombre", "Thunder tempete epique stereo vallee", "Thunder apocalyptique massif infra boom" },
            { "Rain pluie douce reguliere stereo", "Rain averse lourde orage dense large", "Rain gouttes cave plink cristal resonance", "Rain lo-fi chaude fenetre intime sommeil" }
        }};
        const auto& row = kExtBanks[static_cast<size_t>(soundType - 24)];
        return juce::String::fromUTF8(pick(std::vector<const char*>(row.begin(), row.end())).toRawUTF8());
    }

    // Kick (0)
    const std::vector<const char*> bases = { "Kick", "Kick studio", "Gros kick", "Kick club" };
    const std::vector<const char*> bodies = { "tres sec et percutant", "lourd et rond", "court et propre", "boomy 808", "gated puissant", "warehouse rumble" };
    const std::vector<const char*> attacks = { "attaque claquante", "click precis medium-aigu", "attaque douce feutree", "beater pointu", "attaque laser haute" };
    const std::vector<const char*> subs = { "sub profond", "sub propre 50Hz", "grave tendu", "coffre punchy", "basse ronde" };
    return pick(bases) + " " + pick(bodies) + ", " + pick(subs) + ", " + pick(attacks) + " et " + pick(sharedTextures) + ".";
}

juce::String PromptConditioner::formatExportFilename(const juce::String& tmpl,
                                                     const juce::String& category,
                                                     const juce::String& soundType,
                                                     const juce::String& genre,
                                                     const juce::String& keyLabel,
                                                     int bpm,
                                                     uint64_t seed)
{
    auto cleanToken = [](const juce::String& raw) -> juce::String {
        const juce::String lower = normalizeAsciiLower(raw);
        juce::String out;
        bool lastUnderscore = false;
        for (int i = 0; i < lower.length(); ++i)
        {
            const juce::juce_wchar ch = lower[i];
            const bool isAlnum = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9');
            if (isAlnum || ch == '-')
            {
                out << ch;
                lastUnderscore = false;
            }
            else if (!lastUnderscore && out.isNotEmpty())
            {
                out << '_';
                lastUnderscore = true;
            }
        }
        while (out.endsWithChar('_'))
            out = out.dropLastCharacters(1);
        return out;
    };

    const auto now = juce::Time::getCurrentTime();
    const juce::String dateStr = juce::String::formatted("%04d%02d%02d",
                                                         now.getYear(),
                                                         now.getMonth() + 1,
                                                         now.getDayOfMonth());
    const juce::String keyClean = (keyLabel.trim().isNotEmpty() && !keyLabel.containsIgnoreCase("libre") && !keyLabel.containsIgnoreCase("free"))
        ? cleanToken(keyLabel)
        : juce::String("free");

    juce::String result = tmpl.trim().isNotEmpty() ? tmpl.trim() : juce::String("{sound}_{genre}_{key}_{bpm}_{date}");
    result = result.replace("{cat}", cleanToken(category), true);
    result = result.replace("{sound}", cleanToken(soundType), true);
    result = result.replace("{genre}", cleanToken(genre), true);
    result = result.replace("{key}", keyClean, true);
    result = result.replace("{bpm}", juce::String(juce::jlimit(40, 240, bpm)), true);
    result = result.replace("{date}", dateStr, true);
    result = result.replace("{seed}", juce::String(static_cast<int>(seed % 10000ULL)), true);

    const juce::String safe = cleanToken(result).substring(0, 80);
    return safe.isNotEmpty() ? safe : juce::String("oneshot_forge");
}
