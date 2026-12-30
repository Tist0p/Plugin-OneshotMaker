#include "PromptConditioner.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>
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
    auto nextRand = [&state]() -> uint64_t {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return state >> 32;
    };
    auto pick = [&nextRand](const std::vector<const char*>& options) -> juce::String {
        return juce::String(options[static_cast<size_t>(nextRand() % options.size())]);
    };
    auto pickArr = [&nextRand](std::initializer_list<const char*> options) -> juce::String {
        const size_t n = options.size();
        const size_t idx = static_cast<size_t>(nextRand() % n);
        return juce::String(*(options.begin() + idx));
    };

    const std::vector<const char*> sharedTextures = {
        "saturation analogique chaleureuse", "chaleur vintage tape", "grain lo-fi vinyl 12-bit",
        "compression studio punchy", "caractere 909 precis", "timbre raw industriel",
        "son organique naturel", "couleur sombre filtree", "presence mix ready moderne",
        "texture brillante cristalline", "patine cassette poussiereuse", "overdrive lampe chaud",
        "dynamique brute directe", "relief stereo panoramique", "caractere sec minimaliste",
        "harmoniques douces veloutees", "grain retro 8-bit subtil", "finesse acoustique de chambre",
        "poids cinema profond", "energie club percutante"
    };

    if (soundType == 1) // Snare
    {
        return pickArr({ "Snare", "Caisse claire", "Snare studio", "Rim snare", "Snare 808", "Snare 909", "Snare trap", "Snare acoustique", "Snare boom bap" })
             + " " + pickArr({ "sec et snappy", "court et nerveux", "compresse et tight", "acoustique nature", "bois et creux", "gated punchy", "epais et lourd", "claquant et brillant", "sombre et profond", "tendu et precis", "lo-fi feutre", "industriel sature" })
             + ", " + pickArr({ "click de baguette tres present", "attaque claquante nette", "frappe pointue et boisee", "snap transitoire marque", "attaque douce vintage", "rimshot tranchant", "impact de peau ferme", "transitoire explosive", "attaque seche immediate", "grain de timbre vif" })
             + ", " + pick(sharedTextures)
             + " et " + pickArr({ "timbre chaud maitrise", "caisse equilibree", "sans aigu agressif", "queue courte et propre", "frappe club", "reverb hall courte", "extinction immediate", "reverb gated 80s", "sustain de timbre subtil", "finition studio pro" }) + ".";
    }
    if (soundType == 2) // Hi-Hat
    {
        return pickArr({ "Hi-Hat ferme", "Hi-Hat", "Closed hat", "Hat studio", "Hat 808", "Hat 909", "Hat trap", "Hat jazz", "Hat minimal" })
             + " " + pickArr({ "ultra sec et court", "tight et precis", "snappy nerveux", "acoustique ferme", "micro minimal", "brillant metallique", "sombre filtre", "croustillant lo-fi", "tranchant et fin", "veloute discret", "sableux vintage" })
             + ", " + pickArr({ "click net de baguette", "attaque tranchante", "transitoire fine et propre", "frappe organique rapide", "olive boisee nette", "coup de pied serre", "impulsion seche", "attaque brillante cristalline", "grain fin de bronze" })
             + ", " + pick(sharedTextures)
             + " et " + pickArr({ "extinction immediate", "aigus propres", "grain lo-fi controle", "bronze subtil", "sans queue parasite", "room infime", "coupure razor tight", "eclat discret" }) + ".";
    }
    if (soundType == 6) // OpenHat
    {
        return pickArr({ "OpenHat", "Hi-Hat ouvert", "Cymbale OpenHat", "OpenHat acoustique", "OpenHat 909", "OpenHat house", "OpenHat disco", "OpenHat trap", "OpenHat vintage" })
             + " " + pickArr({ "organique et aere", "brillant et naturel", "fluide et vivant", "vintage chaleureux", "equilibre et large", "sombre bronze", "croustillant et long", "sec et rythme", "soyeux ouvert", "sature club" })
             + ", " + pickArr({ "attaque de baguette naturelle", "transitoire souple en bronze", "frappe ouverte expressive", "impact net et doux", "click brillant precis", "ouverture franche", "coup de baguette vif", "attaque veloutee" })
             + ", " + pick(sharedTextures)
             + " et " + pickArr({ "shimmer bronze naturel", "tenue aeree", "queue progressive sans durete", "souffle acoustique", "sizzle delicat", "extinction propre", "halo stereo fin", "cymbale ample" }) + ".";
    }
    if (soundType == 7) // Tom
    {
        return pickArr({ "Tom acoustique", "Rack tom", "Floor tom", "Tom de batterie", "Tom 808", "Tom 909", "Tom tribal", "Tom cinema", "Tom disco" })
             + " " + pickArr({ "bois et creux", "naturel et percutant", "rond et organique", "sec et frappe", "profond et tendu", "lourd resonant", "court staccato", "chaleureux erable", "sombre caverneux", "electronique punchy" })
             + ", " + pickArr({ "frappe de mailloche boisee", "attaque nette de peau", "click modere et chaud", "transitoire acoustique punchy", "beater ferme precis", "impact de baguette vif", "attaque douce feutree", "frappe franche" })
             + ", " + pick(sharedTextures)
             + " et " + pickArr({ "resonance naturelle du fut", "peau detendue chaude", "chute propre sans sub artificiel", "timbre live", "pitch drop subtil", "queue courte seche", "room studio naturelle", "corps plein" }) + ".";
    }
    if (soundType == 5) // Bass (V.2)
    {
        return pickArr({ "Bass", "Sub bass", "Basse reese", "Bass acid 303", "Bass pluck", "Bass FM", "Bass analogique", "Bass house", "Bass funk", "Bass wobble", "Bass moog", "Bass neuro" })
             + " " + pickArr({ "profonde et ronde", "grasse detuned", "nerveuse et punchy", "sombre et dense", "808 tenue longue", "growl agressif", "chaude veloutee", "claquante slappee", "massive saturee", "hypnotique propre", "metallique mordante", "seche minimaliste" })
             + ", " + pickArr({ "filtre resonant mordant", "lowpass chaud analogique", "ouverture dynamique", "mediums creuses propres", "harmoniques riches", "enveloppe de filtre rapide", "notch mouvant", "saturation lampe douce", "cutoff sombre ferme", "morsure FM aigue" })
             + ", " + pick(sharedTextures)
             + " et " + pickArr({ "sub verrouille stable", "glide leger a l'attaque", "extinction nette staccato", "sustain club puissant", "queue ronde naturelle", "poids infra massif", "tenue propre mono", "rebond rythmique" }) + ".";
    }
    if (soundType == 8) // Bell
    {
        return pickArr({ "Bell cristalline", "Cloche tubulaire", "Bell en bronze", "Carillon synthetique", "Glockenspiel", "Celesta brillante", "Cloche FM DX7", "Bell de temple", "Bell glass moderne", "Bell sombre gothique" })
             + " " + pickArr({ "brillante et celeste", "sombre cathedrale", "metallique pure", "vintage lo-fi", "chaleureuse en laiton", "glacee cristalline", "doree harmonique", "mystique etheree", "aigue etincelante", "grave majestueuse" })
             + ", " + pickArr({ "attaque de battant precise", "impact clair et net", "frappe feutree douce", "transitoire etincelante", "maillet dur brillant", "touche legere perlee", "marteau rond doux", "declic metallique" })
             + ", " + pickArr({ "resonance longue irisee", "partiels scintillants", "chute courte staccato", "halo harmonique ouvert", "reverb cathedrale ample", "extinction seche", "echo magique doux", "vibration pure" }) + ".";
    }
    if (soundType == 9) // Flute traversiere
    {
        return pickArr({ "Flute traversiere", "Flute de concert", "Flute en bois", "Flute traversiere solo", "Flute baroque", "Flute jazz", "Flute bamboo", "Flute alto grave", "Flute celeste" })
             + " " + pickArr({ "aerienne et douce", "chaude et boisee", "brillante et agile", "intime lo-fi", "lyrique expressive", "sombre nocturne", "melancolique pure", "etheree planante", "lumineuse vive", "feutree vintage" })
             + ", " + pickArr({ "souffle d'embouchure naturel", "chiff discret a l'attaque", "air veloute", "attaque douce legato", "staccato leger rapide", "souffle profond ample", "frappe de langue nette", "brise organique" })
             + " et " + pickArr({ "vibrato expressif leger", "tenue stable et pure", "fin de note souple", "couleur de chambre", "reverb hall douce", "echo subtil lointain", "finale respirante", "timbre boise chaud" }) + ".";
    }
    if (soundType == 10) // Harpe
    {
        return pickArr({ "Harpe celtique", "Harpe de concert", "Harpe acoustique", "Harpe pincee", "Harpe electrique", "Harpe baroque", "Harpe feerique", "Harpe lo-fi", "Harpe orchestre" })
             + " " + pickArr({ "cristalline et lumineuse", "douce et feutree", "boisee et chaleureuse", "etheree celeste", "intime vintage", "brillante irisee", "sombre mystique", "argentee pure", "romantique ronde", "poussiereuse tape" })
             + ", " + pickArr({ "pincement de doigt delicat", "attaque nette en nylon", "transitoire perlee", "jeu arpege doux", "onglet precis brillant", "corde pincee ample", "glissando subtil", "note detachee pure" })
             + " et " + pickArr({ "resonance de table longue", "extinction propre et ronde", "harmoniques aeriennes", "sustain soyeux", "reverb spatiale douce", "queue courte intime", "halo dore", "chaleur naturelle" }) + ".";
    }
    if (soundType == 11) // Violon
    {
        return pickArr({ "Violon solo", "Violon classique", "Violon acoustique", "Violon expressif", "Violon alto grave", "Violon folk fiddle", "Violon cinema", "Violon dramatique", "Violon intime" })
             + " " + pickArr({ "chaud et boise", "sombre melancolique", "brillant dramatique", "intime vintage", "lyrique et profond", "nerveux tendu", "doux romantique", "raw colophane", "ethere celeste", "austere nocturne" })
             + ", " + pickArr({ "coup d'archet doux", "attaque franche de colophane", "pizzicato sec et precis", "legato chantant", "spiccato sautillant", "tremolo tendu rapide", "gonflement lent expressif", "archet proche intime" })
             + " et " + pickArr({ "vibrato expressif naturel", "resonance de caisse equilibree", "tenue tendue cinema", "couleur de studio", "reverb salle de concert", "extinction seche", "queue melancolique", "chaleur boisee" }) + ".";
    }
    if (soundType == 12) // Piano
    {
        return pickArr({ "Piano a queue", "Piano droit feutre", "Piano studio", "Piano acoustique", "Piano electrique", "Piano prepare", "Piano honky-tonk", "Piano neo-classique", "Piano concert hall" })
             + " " + pickArr({ "chaud et intime", "brillant concert", "doux neo-classique", "vintage lo-fi tape", "sombre cinematique", "cristallin lumineux", "poussiereux nostalgique", "veloute profond", "sec moderne pop", "dramatique grave" })
             + ", " + pickArr({ "attaque de marteau franche", "feutre doux etouffe", "transitoire precise et claire", "frappe dynamique", "jeu delicat pianissimo", "impact fortissimo tendu", "touche legere perlee", "bruit de mecanique subtil" })
             + " et " + pickArr({ "resonance de table d'harmonie", "etouffoir court staccato", "sustain rond naturel", "cordes equilibrees", "pedale longue ample", "reverb salle chaude", "chute seche studio", "halo feutre" }) + ".";
    }
    if (soundType == 13) // Guitare
    {
        return pickArr({ "Guitare acoustique", "Guitare folk", "Guitare classique nylon", "Guitare studio", "Guitare electrique clean", "Guitare jazz hollow", "Guitare 12 cordes", "Guitare flamenco", "Guitare lo-fi tape" })
             + " " + pickArr({ "boisee et chaleureuse", "brillante et claquante", "douce et feutree", "vintage lo-fi", "intime fingerstyle", "sombre melancolique", "cristalline ouverte", "legerement saturee", "ronde naturelle", "ensoleillee vive" })
             + ", " + pickArr({ "attaque de mediator nette", "pincement aux doigts rond", "gratte precis", "transitoire de corde vive", "coup sec staccato", "jeu arpege doux", "palm mute serre", "slide leger naturel" })
             + " et " + pickArr({ "resonance de caisse naturelle", "extinction seche staccato", "chaleur des mediums", "tenue acoustique propre", "echo slapback leger", "room bois intime", "sustain brillant", "queue ronde" }) + ".";
    }
    if (soundType == 14) // Accordeon
    {
        return pickArr({ "Accordeon musette", "Accordeon parisien", "Accordeon acoustique", "Accordeon chromatique", "Bandoneon tango", "Accordeon folk celte", "Accordeon vintage 50s", "Accordeon orchestre", "Accordeon lo-fi" })
             + " " + pickArr({ "chaleureux et festif", "vintage retro", "melancolique doux", "riche et expressif", "large chorus musette", "sombre dramatique", "poussiereux intime", "brillant vif", "nostalgique rond", "organique sec" })
             + ", " + pickArr({ "attaque de soufflet nette", "mise en vibration souple", "jeu detache staccato", "pression reguliere", "gonflement expressif", "accent rythme", "note longue respirante", "tenue douce" })
             + " et " + pickArr({ "anches legerement desaccordees", "grain boise naturel", "souffle discret realiste", "tenue chaleureuse", "reverb rue parisienne", "queue courte seche", "chorus ample", "relief acoustique" }) + ".";
    }
    if (soundType == 15) // Riser (VFX)
    {
        return pickArr({ "Riser whoosh jet", "Riser shepard sirene", "Riser braam cinema", "Riser alien sci-fi FM", "Riser stutter chopper", "Riser shimmer cymbale inversee", "Riser corde orchestre tendue", "Riser sub montant profond", "Riser bruit blanc club", "Riser laser plasma ascendant", "Riser choeur ethere montant" })
             + " " + pickArr({ "tendu et filtre", "brillant et nerveux", "sombre industriel", "aerien large", "agressif sature", "metallique profond", "cristallin celeste", "chaud analogique", "raw brutal", "cyber futuriste" })
             + ", " + pickArr({ "montee de pitch exponentielle", "balayage resonant progressif", "acceleration rythmique trance", "modulation warp en spirale", "gonflement stereo immense", "tremolo qui accelere", "ascension douce longue", "montee eclair nerveuse" })
             + " et " + pickArr({ "coupure nette avant le drop", "tension progressive longue", "fin gated seche", "impact imminent", "echo suspendu", "aspiration finale", "explosion lumineuse", "arret brutal" }) + ".";
    }
    if (soundType == 16) // Trompette
    {
        return pickArr({ "Trompette solo", "Trompette jazz", "Trompette cuivree", "Trompette fanfare", "Bugle chaud", "Trompette sourdine harmon", "Trompette mariachi", "Trompette cinema", "Trompette funk stab" })
             + " " + pickArr({ "brillante et puissante", "feutree avec sourdine", "chaude vintage", "incisive et lumineuse", "expressive cinema", "sombre nocturne", "cuivree saturee", "veloutee intime", "heroique ouverte", "tranchante" })
             + ", " + pickArr({ "attaque franche de langue", "mise en levre douce", "accent staccato net", "souffle nerveux", "scoop jazz initial", "impact fortissimo", "jeu detache precis", "gonflement subtil" })
             + " et " + pickArr({ "vibrato naturel en fin de note", "projection pavillon ouverte", "grain cuivre leger", "tenue noble", "reverb club jazz", "chute courte nette", "echo salle ample", "finale souple" }) + ".";
    }
    if (soundType == 17) // Noise / Texture (VFX)
    {
        return pickArr({ "Nappe texture melodique majeure", "Atmosphere mineure sombre", "Drone profond analogique", "Texture etheree sus2 spatiale", "Lit sonore vinyle lumineux", "Nappe cristalline pluie fine", "Brume cosmique lente", "Vent polaire doux", "Sous-bois nocturne mystere", "Bourdonnement industriel bas", "Texture cassette nostalgique" })
             + " " + pickArr({ "chaleureuse en bande tape", "poussiereuse lo-fi", "aerienne filtree", "soyeuse harmonique", "organique cinema", "sombre souterraine", "brillante stellaire", "feutree intime", "froide metallique", "ronde veloutee" })
             + ", " + pickArr({ "accord tenu et respiration lente", "harmoniques douces et craquements discrets", "mouvement lent de formant", "gonflement progressif homogene", "ondulation stereo ample", "modulation fine vivante", "derive organique lente", "vagues douces regulieres" })
             + " et " + pickArr({ "sustain long et ample", "fondu doux naturel", "plateau volumineux equilibre", "espace immersif", "reverb cathedrale lointaine", "profondeur infinie", "queue soyeuse", "halo chaleureux" }) + ".";
    }
    if (soundType == 3) // Synth Lead
    {
        return pickArr({ "Lead supersaw trance", "Lead FM cyber metallique", "Lead square retro 8-bit", "Lead vocal chantant formant", "Lead hard sync industriel", "Lead analogique mono 70s", "Lead synthwave 80s", "Lead hyperpop brillant", "Lead flute hybride", "Lead acid nerveux" })
             + " " + pickArr({ "incisif et brillant", "epais et large", "agressif sature", "chaud retro 80s", "expressif aerien", "sombre mordant", "cristallin pur", "crade bitcrush", "massif stereo", "lyrique rond" })
             + ", " + pickArr({ "vibrato naturel en tenue", "glide rapide a l'attaque", "filtre resonant ouvert", "modulation dynamique", "portamento expressif", "unison large vivant", "pitch bend doux", "pulsation rythmique" })
             + " et " + pickArr({ "presence mix lead", "sustain puissant", "mediums tranchants", "queue propre", "echo delay stereo", "reverb hall ample", "coupure nette", "tenue heroique" }) + ".";
    }
    if (soundType == 18) // Synth Pad
    {
        return pickArr({ "Pad analogique chaud vintage", "Pad glass cristallin FM shimmer", "Pad dark drone sub profond", "Pad choir choeur vocal ethere", "Pad strings ensemble orchestral", "Pad ambient cosmique", "Pad tape nostalgique", "Pad synthwave lumineux", "Pad organ doux", "Pad souffle boreal" })
             + " " + pickArr({ "enveloppant et ample", "sombre et profond", "lumineux celeste", "vintage tape", "spatial planant", "chaud veloute", "brillant irise", "feutre lo-fi", "massif stereo", "mysterieux" })
             + ", " + pickArr({ "attaque lente respirante", "chorus large detuned", "balayage de filtre doux", "ondulation organique", "derive lente harmonique", "shimmer scintillant", "gonflement progressif", "mouvement lent vivant" })
             + " et " + pickArr({ "sustain long et ample", "fondu soyeux", "plateau dense equilibre", "profondeur immersive", "reverb cathedrale", "horizon infini", "nuage doux", "chaleur stable" }) + ".";
    }
    if (soundType == 19) // Synth Stab
    {
        return pickArr({ "Stab minor deep techno", "Stab major house lumineux", "Stab organ M1 garage FM", "Stab rave 90s hoover distordu", "Stab sus ethere spatial", "Stab brass analogique", "Stab chord neo-soul", "Stab dub techno echo", "Stab jungle raw", "Stab trance sec" })
             + " " + pickArr({ "punchy et brillant", "sombre et tendu", "sature nerveux", "sec et percussif", "chaleureux analogique", "profond filtre", "brutal raw", "vintage 90s", "large stereo", "cristallin" })
             + ", " + pickArr({ "enveloppe de filtre nerveuse", "attaque claquante", "accent resonant sec", "impact net", "frappe directe", "snap club massif", "coupe franche", "morsure immediate" })
             + " et " + pickArr({ "extinction rapide tight", "queue courte gated", "punch club immediat", "relief franc", "echo dub rebondissant", "reverb salle courte", "chute seche", "fin propre" }) + ".";
    }
    if (soundType == 20) // Synth Acid 303
    {
        return pickArr({ "Acid 303 saw squelch classique", "Acid 303 square hollow sub", "Acid 303 scream haute resonance", "Acid 303 drive fuzz industriel", "Acid 303 liquid psy bulle", "Acid 303 techno warehouse", "Acid 303 minimal sec", "Acid 303 rave 90s", "Acid 303 sombre electro", "Acid 303 sub profond" })
             + " " + pickArr({ "mordant et sature", "agressif tendu", "nerveux et sec", "overdrive analogique", "hypnotique sombre", "brutal fuzz", "liquide brillant", "creux profond", "raw crade", "metallique vif" })
             + ", " + pickArr({ "balayage de filtre tres resonant", "accent squelch marque", "slide subtil a l'attaque", "modulation vive", "cutoff ferme sombre", "ouverture explosive", "enveloppe acide seche", "resonance hurlante" })
             + " et " + pickArr({ "caractere TB-303 net", "queue courte tendue", "punch rave", "mediums grincants", "distortion chaude", "echo court club", "coupure seche", "grain analogique" }) + ".";
    }
    if (soundType == 21) // Synth Brass
    {
        return pickArr({ "Synth brass 80s Juno OB", "Synth brass FM DX7 metallique", "Synth brass cinema braam epique", "Synth brass warm doux sourdine", "Synth brass funk staccato punchy", "Synth brass CS-80 majestueux", "Synth brass synthwave large", "Synth brass trap lourd", "Synth brass analogique sec", "Synth brass retro fanfare" })
             + " " + pickArr({ "puissant et majestueux", "chaud et retro", "brillant cinema", "epais et large", "sombre synthwave", "cuivre sature", "feutre veloute", "incisif punchy", "noble profond", "vintage analogique" })
             + ", " + pickArr({ "gonflement de filtre progressif", "attaque franche cuivree", "leger pitch scoop initial", "bloom analogique", "accent staccato net", "frappe puissante", "ouverture vive", "mise en levre douce" })
             + " et " + pickArr({ "saturation douce", "sustain riche et plein", "relief large", "tenue noble", "reverb hall grande", "chute rapide funk", "echo 80s ample", "presence massive" }) + ".";
    }
    if (soundType == 22) // Keys Pluck
    {
        return pickArr({ "Pluck clavier moderne", "Pluck synthetique", "Pluck tropical lumineux", "Pluck house", "Pluck trance cristallin", "Pluck future bass", "Pluck kalimba hybride", "Pluck analogique court", "Pluck FM perle", "Pluck sombre techno" })
             + " " + pickArr({ "cristallin et nerveux", "doux et rond", "metallique precis", "vintage analogique", "sombre et feutre", "brillant et joyeux", "chaud boise", "sature mordant", "aerien pur", "cyber sec" })
             + ", " + pickArr({ "attaque tres claquante", "transitoire de filtre vive", "frappe staccato seche", "pincement perle", "snap immediat net", "declic lumineux", "impulsion courte", "attaque punchy" })
             + " et " + pickArr({ "chute rapide et propre", "resonance discrete", "harmoniques brillantes", "punch club leger", "echo ping-pong", "reverb spatiale douce", "extinction razor tight", "queue ronde" }) + ".";
    }
    if (soundType == 4) // Vocal EN
    {
        return pickArr({ "Deep male", "Soft female", "Warm choir", "Young child", "Mature baritone", "Bright soprano", "Android cyber", "Dark demon", "Vintage announcer", "Soulful gospel" })
             + " " + pickArr({ "robot vocoder voice", "airy whisper voice", "harmony chorus voice", "radio megaphone voice", "raspy gritty voice", "autotune pop vocal", "expressive sung voice", "monotone cyber voice", "intimate breathy voice", "dramatic narrator voice" })
             + ", " + pickArr({ "crisp articulation", "intimate breathy texture", "wide stereo unison", "lo-fi band-limited grit", "saturated aggressive edge", "clean modern clarity", "smooth natural vibrato", "fast energetic pace", "slow cinematic delivery", "subtle metallic ring" })
             + ", " + pickArr({ "dry close studio", "wide cathedral reverb", "slapback echo delay", "warm tape patina", "clean mix ready", "distant foggy hall" });
    }
    if (soundType == 23) // Vocal FR
    {
        return pickArr({ "Voix d'homme grave", "Voix de femme douce", "Choeur ethere large", "Voix d'enfant aigue", "Voix baryton profonde", "Voix soprano lumineuse", "Voix robotique android", "Voix de demon sombre", "Voix presentateur radio", "Voix soul chaleureuse" })
             + " " + pickArr({ "chuchotee aerienne", "vocoder metallique net", "chantee expressive", "autotune moderne calibree", "eraillee saturee agressive", "telephone megaphone lo-fi", "harmonie unison cinematique", "monotone cyber precise", "intime feutree", "dramatique grave" })
             + ", " + pickArr({ "souffle realiste", "vibrato doux naturel", "debit lent solennel", "rythme vif energique", "articulation cristalline", "timbre chaleureux rond", "formants graves tendus", "presence brillante nette" })
             + ", " + pickArr({ "sec proche studio", "grande reverb cathedrale", "echo ping-pong subtil", "grain bande vintage", "stereo large enveloppante", "salle intime bois" });
    }
    if (soundType >= 24 && soundType <= 59)
    {
        struct ExtSpec { std::array<const char*, 8> bases; std::array<const char*, 6> colors; };
        static const std::array<ExtSpec, 36> kExtSpecs {{
            // 24 Clap
            {{ "Clap 808 trap", "Clap stadium foule", "Clap 909 club", "Clap acoustique mains", "Clap flam decale", "Clap industriel metal", "Clap gospel groupe", "Clap boom bap vintage" },
             { "sec et serre", "large et resonnant", "chaud analogique", "sature agressif", "lo-fi vinyl", "brillant et claquant" }},
            // 25 Shaker
            {{ "Shaker oeuf", "Maracas latines", "Cabasa metallique", "Shaker double house", "Shaker bois graines", "Tambourin leger", "Shekere africain", "Shaker trap rapide" },
             { "sable fin brillant", "chaud organique", "precis metallique", "doux feutre lo-fi", "aerien et clair", "sombre filtre" }},
            // 26 Crash
            {{ "Crash bronze studio", "Crash dark jazz", "Crash china trash", "Splash court nerveux", "Crash 909 club", "Crash orchestre large", "Crash rock lourd", "Crash vintage sizzle" },
             { "brillant et eclatant", "sombre et chaleureux", "agressif sature", "cristallin aerien", "metallique raw", "feutre vintage" }},
            // 27 Ride
            {{ "Ride jazz dark", "Ride ping studio", "Ride cloche bell", "Ride sizzle rivets", "Ride 909 techno", "Ride rock lourde", "Ride vintage bronze", "Ride minimal house" },
             { "brillant cristallin", "sombre profond", "chaud boise", "metallique tranchant", "aerien soyeux", "vintage lo-fi" }},
            // 28 Cowbell
            {{ "Cowbell 808 trap", "Cowbell phonk memphis", "Cowbell latin salsa", "Cowbell mambo bois", "Cowbell industriel metal", "Cowbell retro 80s", "Cowbell drift rage", "Cowbell lourde grave" },
             { "distordue agressive", "seche classique", "chaude metallique", "sombre grave", "aigue brillante", "saturee raw" }},
            // 29 808 Sub
            {{ "808 sub pur sinus", "808 sub tape chaud", "808 sub glide drill", "808 sub rage distordu", "808 sub court punchy", "808 sub infra cinema", "808 sub trap melodique", "808 sub club rond" },
             { "tres profond 40Hz", "propre sans buzz", "sature harmoniques chaudes", "clippe agressif", "sombre etouffe", "rond analogique" }},
            // 30 808 Spinz
            {{ "808 spinz classique", "808 spinz drill UK", "808 spinz Atlanta", "808 spinz overdrive", "808 spinz sombre lo-fi", "808 spinz court tight", "808 spinz clipper rage", "808 spinz glide nerveux" },
             { "punchy et franc", "tres sature brutal", "chaud analogique", "sombre filtre", "mordant agressif", "propre et rond" }},
            // 31 Reese Bass
            {{ "Reese bass DnB", "Reese bass neurofunk", "Reese bass UK garage", "Reese bass cinema abyss", "Reese bass vocal formant", "Reese bass dubstep", "Reese bass techno sombre", "Reese bass liquid" },
             { "sombre et massive", "agressive distordue", "chaude et ronde", "stereo tres large", "metallique notch", "profonde infra" }},
            // 32 Contrebasse
            {{ "Contrebasse pizzicato jazz", "Contrebasse slap rockabilly", "Contrebasse archet arco", "Contrebasse boom bap", "Contrebasse studio", "Contrebasse orchestre sombre", "Contrebasse funk nerveuse", "Contrebasse walking swing" },
             { "chaude et boisee", "sombre profonde", "feutree lo-fi", "claquante seche", "vintage vinyl", "ronde naturelle" }},
            // 33 FM Growl Bass
            {{ "FM growl dubstep yoi", "FM growl bass house", "FM growl neuro wobble", "FM growl alien liquide", "FM growl industriel", "FM growl riddim metal", "FM growl cyber glitch", "FM growl trap brutal" },
             { "monstrueux sature", "metallique mordant", "agressif distordu", "sombre ecrase", "liquide resonant", "brillant cyber" }},
            // 34 Koto
            {{ "Koto japonais traditionnel", "Koto sombre trap", "Koto brillant cristallin", "Koto lo-fi vintage", "Koto tremolo samurai", "Koto pentatonique zen", "Koto cinema epique", "Koto electrique sature" },
             { "boise chaleureux", "cristallin lumineux", "sombre melancolique", "feutre poussiereux", "brillant pur", "vintage tape" }},
            // 35 Banjo
            {{ "Banjo bluegrass vif", "Banjo outlaw sombre", "Banjo lo-fi folk", "Banjo electric bright", "Banjo percussif staccato", "Banjo country classique", "Banjo desert western", "Banjo irish rapide" },
             { "twangy brillant", "sombre metallique", "poussiereux vintage", "chaud boise", "sature crunch", "sec et claquant" }},
            // 36 Violoncelle
            {{ "Violoncelle archet arco", "Violoncelle pizzicato", "Violoncelle spiccato", "Violoncelle solo intime", "Violoncelle drone massif", "Violoncelle cinema drame", "Violoncelle baroque chaud", "Violoncelle sombre horreur" },
             { "sombre melancolique", "chaud et boise", "grave puissant", "dramatique tendu", "doux et feutre", "brillant expressif" }},
            // 37 Saxophone
            {{ "Saxophone tenor jazz", "Saxophone alto funk", "Saxophone baryton growl", "Saxophone soprano aerien", "Saxophone house club", "Saxophone lo-fi nocturne", "Saxophone brass soul", "Saxophone cinema noir" },
             { "veloute chaud", "brillant incisif", "rauque sature growl", "doux aerien", "sombre nocturne", "vintage vinyl" }},
            // 38 Flute de pan
            {{ "Flute de pan andine", "Flute de pan mystique", "Flute de pan lo-fi", "Flute de pan staccato", "Flute de pan grave boisee", "Flute de pan cinema", "Flute de pan zen douce", "Flute de pan etheree" },
             { "aerienne chaude", "etheree cristalline", "feutree melancolique", "sombre profonde", "lumineuse pure", "boisee naturelle" }},
            // 39 Ocarina
            {{ "Ocarina terre cuite", "Ocarina medievale", "Ocarina cristalline", "Ocarina lo-fi feutree", "Ocarina grave ronde", "Ocarina foret magique", "Ocarina retro jeu video", "Ocarina nocturne" },
             { "pure et magique", "sombre mysterieuse", "brillante et claire", "chaude vintage", "ronde veloutee", "aerienne douce" }},
            // 40 Rhodes
            {{ "Rhodes Mk1 neo-soul", "Rhodes gospel bell", "Rhodes overdrive funk", "Rhodes lo-fi tape", "Rhodes phaser large", "Rhodes jazz ballad", "Rhodes accord m7 chaud", "Rhodes tremolo stereo" },
             { "chaud et veloute", "brillant cristallin", "mordant sature tube", "feutre vinyl vintage", "sombre nocturne", "soyeux analogique" }},
            // 41 Marimba
            {{ "Marimba bois tropical", "Marimba xylophone dur", "Marimba grave africain", "Marimba glass moderne", "Marimba lo-fi feutre", "Marimba orchestre", "Marimba house percussif", "Marimba bamboo chaud" },
             { "chaleureux boise", "brillant sec", "sombre profond", "clair cristallin", "feutre vintage", "rond naturel" }},
            // 42 Vibraphone
            {{ "Vibraphone jazz chaud", "Vibraphone cristallin celeste", "Vibraphone archet ethere", "Vibraphone percussif court", "Vibraphone lo-fi nocturne", "Vibraphone cinema mystere", "Vibraphone soul doux", "Vibraphone fusion brillant" },
             { "lumineux irise", "chaud et doux", "sombre mysterieux", "cristallin pur", "vintage tape", "ethere celeste" }},
            // 43 Vocal Chop / Choir
            {{ "Choeur angelique aah femme", "Vocal chop trap ooh homme glide", "Choeur cathedrale sombre uuh grave", "Vocal chop stutter eeh pop", "Voix soul chaleureuse oh femme", "Vocal chop whisper souffle intime", "Choeur ethere celeste aah large", "Vocal chop sliced house eh ah" },
             { "aerien et humain", "sombre et profond", "brillant cristallin", "chaud et veloute", "intime souffle", "lo-fi vinyl feutre" }},
            // 44 Downlifter
            {{ "Downlifter whoosh air", "Downlifter sub glide", "Downlifter laser sci-fi", "Downlifter cymbale wash", "Downlifter industriel freinage", "Downlifter cinema gravite", "Downlifter siren fall", "Downlifter abyssal" },
             { "profond cinematique", "sombre massif", "brillant metallique", "sature agressif", "aerien large", "propre moderne" }},
            // 45 Impact
            {{ "Impact boom cinematique", "Impact enclume anvil metal", "Impact explosion feu debris", "Impact club slam court", "Impact verre glass hybride", "Impact tambour taiko geant", "Impact tonnerre sub", "Impact trailer brasier" },
             { "massif et profond", "metallique industriel", "sombre catastrophique", "brillant cristallin", "sature brutal", "sec compresse" }},
            // 46 Sub Drop
            {{ "Sub drop 808 pur", "Sub drop cinema infra", "Sub drop sature gritty", "Sub drop rapide trap", "Sub drop earthquake seisme", "Sub drop dubstep lourd", "Sub drop horreur", "Sub drop abyssal" },
             { "ultra grave profond", "propre sinus pur", "sature harmoniques", "sombre etouffe", "monstrueux distordu", "rond chaleureux" }},
            // 47 Whoosh
            {{ "Whoosh vent rapide", "Whoosh feu flame chaud", "Whoosh metal sci-fi swish", "Whoosh sub air massif", "Whoosh papier sec snap", "Whoosh epee lame vive", "Whoosh jet passage", "Whoosh plasma electrique" },
             { "aerien stereo large", "chaud profond", "aigu futuriste", "sombre massif", "sec ultra rapide", "sature agressif" }},
            // 48 Braam
            {{ "Braam cuivre cinema", "Braam horreur dissonant", "Braam analogique quinte", "Braam industriel brutal", "Braam synthwave 80s", "Braam cor de brume", "Braam robot geant", "Braam trailer apocalyptique" },
             { "massif tres grave", "sature rugissant", "sombre tendu", "brillant epique", "propre noble", "metallique dissonant" }},
            // 49 Glitch
            {{ "Glitch stutter bitcrush", "Glitch granulaire sci-fi", "Glitch vinyle skip casse", "Glitch alien FM morph", "Glitch dubstep micro-boucle", "Glitch erreur numerique", "Glitch modem retro", "Glitch IDM rapide" },
             { "sec numerique", "agressif distordu", "aigu cristallin", "crade lo-fi 8-bit", "metallique alien", "chaud vinyl" }},
            // 50 Laser
            {{ "Laser zap sci-fi", "Laser retro arcade 8-bit", "Laser FM cyberpunk", "Laser plasma montant", "Laser triple rafale", "Laser pistolet futuriste", "Laser canon lourd", "Laser neon synthwave" },
             { "propre brillant", "square retro", "metallique agressif", "electrique sature", "cristallin aigu", "grave puissant" }},
            // 51 Tape Stop
            {{ "Tape stop vinyle DJ", "Tape stop rapide trap", "Tape stop cassette lo-fi", "Tape stop synthwave epais", "Tape stop brutal glitch", "Tape stop reel-to-reel", "Tape stop sombre club", "Tape stop radio coupee" },
             { "chaud analogique", "use poussiereux", "sombre lourd", "brillant retro", "sature crade", "propre net" }},
            // 52 Vinyl Crackle
            {{ "Vinyl crackle poussiereux", "Vinyl crackle vieux disque", "Vinyl crackle studio subtil", "Vinyl crackle cassette tape", "Vinyl crackle feu cheminee", "Vinyl crackle platine 33T", "Vinyl crackle 78T antique", "Vinyl crackle boom bap" },
             { "chaud vintage", "gros pops organiques", "subtil et propre", "sombre feutre", "croustillant sec", "nostalgique analogique" }},
            // 53 Ambience
            {{ "Ambience drone spatial", "Ambience foret nocturne", "Ambience usine industrielle", "Ambience cathedrale celeste", "Ambience ocean lointain", "Ambience grotte souterraine", "Ambience vaisseau spatial", "Ambience temple zen" },
             { "sombre profonde", "lumineuse etheree", "chaude organique", "metallique industrielle", "mysterieuse brumeuse", "apaisante soyeuse" }},
            // 54 Alarm
            {{ "Alarm sirene drill", "Alarm rave horn techno", "Alarm sci-fi double ton", "Alarm klaxon brouillard", "Alarm bip numerique cyber", "Alarm alerte sous-marin", "Alarm sirene lointaine", "Alarm sonar echo" },
             { "tendue sombre", "agressive saturee", "metallique nette", "grave lointaine", "brillante percante", "distordue raw" }},
            // 55 Radio Static
            {{ "Radio static sweep AM", "Radio talkie-walkie sec", "Radio signal morse lointain", "Radio tempete electro", "Radio FM hors frequence", "Radio transmission spatiale", "Radio court-circuit blanc", "Radio TV neige vintage" },
             { "gresillant lo-fi", "sec medium", "metallique cyber", "brut sature", "sombre lointain", "aigu sifflant" }},
            // 56 Camera Shutter
            {{ "Camera shutter reflex", "Camera vintage argentique", "Camera polaroid electrique", "Camera rafale triple", "Camera smartphone minimal", "Camera obturateur leica", "Camera appareil jetable", "Camera micro-clic macro" },
             { "mecanique net", "lourd metallique", "sec et propre", "vintage ressort", "brillant precis", "doux discret" }},
            // 57 Heartbeat
            {{ "Heartbeat lent grave", "Heartbeat rapide panique", "Heartbeat sous l eau", "Heartbeat stethoscope sec", "Heartbeat massif trailer", "Heartbeat tension horreur", "Heartbeat double pulse club", "Heartbeat cinema final" },
             { "sourd profond", "etouffe sombre", "organique proche", "infra massif", "tendu nerveux", "chaud intime" }},
            // 58 Thunder
            {{ "Thunder foudre proche", "Thunder orage lointain", "Thunder tempete epique", "Thunder eclair sec rapide", "Thunder apocalyptique infra", "Thunder orage montagne", "Thunder roulement nuit", "Thunder impact celeste" },
             { "sombre massif", "profond infra", "violent sature", "doux lointain", "epique stereo", "sec electrique" }},
            // 59 Rain
            {{ "Rain pluie fine douce", "Rain averse lourde orage", "Rain gouttes cave resonnante", "Rain pluie fenetre vitree", "Rain pluie lo-fi filtree", "Rain foret tropicale", "Rain toit tole metallique", "Rain grotte cristalline" },
             { "douce apaisante", "dense riche", "cristalline brillante", "chaude lo-fi", "intime feutree", "sombre orageuse" }}
        }};
        const auto& spec = kExtSpecs[static_cast<size_t>(soundType - 24)];
        const juce::String base = juce::String(spec.bases[static_cast<size_t>(nextRand() % spec.bases.size())]);
        const juce::String color = (nextRand() % 10 < 7)
            ? juce::String(spec.colors[static_cast<size_t>(nextRand() % spec.colors.size())])
            : pickArr({ "sombre et feutre", "brillant et cristallin", "chaud analogique", "tres sature agressif", "propre et soyeux", "vintage poussiereux", "grave et profond", "aigu et aerien", "raw industriel brutal", "doux et intime" });
        const juce::String motion = pickArr({ "queue courte staccato", "longue tenue sustain", "attaque nette snappy", "gonflement reverse aspire", "modulation stutter hachee", "relief dynamique naturel", "compression punchy club", "balayage vivant organique" });
        const juce::String space = pickArr({ "sec studio mono", "sans reverb direct", "room bois intime", "reverb hall large", "reverb cathedrale immense", "echo ping-pong stereo", "delay dub lointain", "slapback court vintage", "stereo panoramique large", "grain lo-fi vinyl tape", "bitcrush retro 12-bit", "propre mix ready moderne" });
        return base + ", " + color + ", " + motion + ", " + space;
    }

    // Kick (0)
    return pickArr({ "Kick", "Kick studio", "Gros kick", "Kick club", "Kick 808", "Kick 909", "Kick techno", "Kick hardstyle", "Kick boom bap", "Kick acoustique", "Kick trap", "Kick house" })
         + " " + pickArr({ "tres sec et percutant", "lourd et rond", "court et propre", "boomy 808", "gated puissant", "warehouse rumble", "profond et tendu", "sature agressif", "compact et snappy", "chaud analogique", "sec minimal", "massif epais" })
         + ", " + pickArr({ "sub profond", "sub propre 50Hz", "grave tendu", "coffre punchy", "basse ronde", "infra controle", "fondation lourde", "queue courte serree", "chute rapide nette", "poids massif" })
         + ", " + pickArr({ "attaque claquante", "click precis medium-aigu", "attaque douce feutree", "beater pointu", "attaque laser haute", "impact de bois sec", "frappe directe nette", "snap vif moderne", "transitoire propre", "morsure agressive" })
         + " et " + pick(sharedTextures) + ".";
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
