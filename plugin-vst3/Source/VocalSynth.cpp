#include "VocalSynth.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
struct PhonemeDef
{
    double f1, f2, f3;
    double bw1, bw2, bw3;
    double f1End = -1.0, f2End = -1.0, f3End = -1.0;
    bool voiced = false;
    bool isVowel = false;
    bool isNasal = false;
    bool isPause = false;
    double noiseGain = 0.0;
    double noiseFreq = 3200.0;
    double noiseQ = 1.4;
    bool plosive = false;
    double durMs = 70.0;
    double amp = 0.8;
};

const PhonemeDef& lookupPhoneme(const std::string& key)
{
    static const std::unordered_map<std::string, PhonemeDef> kTable = {
        { "_",   { 500, 1500, 2500, 120, 150, 200, -1, -1, -1, false, false, false, true,  0.00, 3200, 1.4, false,  20, 0.00 } },
        { "__",  { 500, 1500, 2500, 120, 150, 200, -1, -1, -1, false, false, false, true,  0.00, 3200, 1.4, false, 115, 0.00 } },
        { "i",   { 280, 2280, 3000,  60,  95, 140, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  92, 0.92 } },
        { "I",   { 390, 1990, 2550,  65, 100, 145, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  78, 0.90 } },
        { "e",   { 390, 2140, 2680,  60,  95, 140, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  92, 0.96 } },
        { "E",   { 570, 1840, 2500,  72, 105, 150, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  95, 0.98 } },
        { "ae",  { 690, 1720, 2450,  82, 110, 150, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false, 105, 1.00 } },
        { "a",   { 760, 1260, 2480,  88, 105, 155, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false, 108, 1.04 } },
        { "A",   { 720, 1100, 2440,  85, 100, 155, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false, 112, 1.04 } },
        { "O",   { 590,  940, 2450,  78,  95, 155, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false, 102, 1.00 } },
        { "o",   { 420,  810, 2420,  68,  90, 150, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false, 104, 0.98 } },
        { "u",   { 310,  830, 2260,  60,  90, 145, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  98, 0.92 } },
        { "U",   { 430, 1020, 2290,  68,  95, 145, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  82, 0.90 } },
        { "y",   { 280, 1850, 2300,  60,  95, 140, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  94, 0.90 } },
        { "2",   { 430, 1520, 2380,  66,  95, 140, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  95, 0.92 } },
        { "@",   { 500, 1480, 2460,  75, 105, 150, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false,  66, 0.80 } },
        { "3r",  { 480, 1350, 1700,  75, 100, 120, -1, -1, -1, true,  true,  false, false, 0.00, 3200, 1.4, false, 108, 0.94 } },
        { "an~", { 660, 1120, 2480, 115, 135, 170, -1, -1, -1, true,  true,  true,  false, 0.00, 3200, 1.4, false, 112, 0.98 } },
        { "on~", { 460,  880, 2420, 110, 130, 170, -1, -1, -1, true,  true,  true,  false, 0.00, 3200, 1.4, false, 112, 0.96 } },
        { "in~", { 540, 1620, 2480, 115, 135, 170, -1, -1, -1, true,  true,  true,  false, 0.00, 3200, 1.4, false, 105, 0.94 } },
        { "eI",  { 500, 1920, 2560,  68,  98, 145, 310, 2260, 2880, true, true, false, false, 0.0, 3200, 1.4, false, 132, 1.00 } },
        { "aI",  { 740, 1220, 2480,  80, 102, 150, 320, 2220, 2860, true, true, false, false, 0.0, 3200, 1.4, false, 145, 1.02 } },
        { "oU",  { 490,  960, 2440,  72,  95, 150, 320,  790, 2290, true, true, false, false, 0.0, 3200, 1.4, false, 130, 0.98 } },
        { "aU",  { 730, 1260, 2460,  82, 102, 150, 330,  820, 2280, true, true, false, false, 0.0, 3200, 1.4, false, 138, 1.00 } },
        { "OI",  { 570,  910, 2440,  78, 100, 150, 320, 2150, 2800, true, true, false, false, 0.0, 3200, 1.4, false, 138, 0.98 } },
        { "m",   { 280, 1120, 2200,  95, 140, 180, -1, -1, -1, true,  false, true,  false, 0.00, 3200, 1.4, false,  68, 0.56 } },
        { "n",   { 290, 1620, 2560,  95, 140, 180, -1, -1, -1, true,  false, true,  false, 0.00, 3200, 1.4, false,  66, 0.56 } },
        { "N",   { 290, 1380, 2350,  95, 145, 185, -1, -1, -1, true,  false, true,  false, 0.00, 3200, 1.4, false,  68, 0.54 } },
        { "l",   { 350, 1180, 2620,  72, 115, 165, -1, -1, -1, true,  false, false, false, 0.00, 3200, 1.4, false,  64, 0.68 } },
        { "r",   { 420, 1280, 1680,  80, 115, 135, -1, -1, -1, true,  false, false, false, 0.00, 3200, 1.4, false,  62, 0.62 } },
        { "R",   { 480, 1180, 2350, 110, 150, 200, -1, -1, -1, true,  false, false, false, 0.16, 1150, 1.4, false,  56, 0.44 } },
        { "w",   { 300,  760, 2240,  68,  95, 150, -1, -1, -1, true,  false, false, false, 0.00, 3200, 1.4, false,  58, 0.72 } },
        { "j",   { 280, 2200, 2920,  66, 100, 150, -1, -1, -1, true,  false, false, false, 0.00, 3200, 1.4, false,  56, 0.72 } },
        { "s",   { 360, 1700, 2650, 100, 140, 200, -1, -1, -1, false, false, false, false, 0.52, 5600, 2.2, false,  78, 0.52 } },
        { "z",   { 320, 1680, 2620,  95, 135, 190, -1, -1, -1, true,  false, false, false, 0.36, 4800, 2.0, false,  74, 0.54 } },
        { "S",   { 360, 1900, 2600, 100, 140, 200, -1, -1, -1, false, false, false, false, 0.54, 2900, 1.8, false,  84, 0.56 } },
        { "Z",   { 340, 1880, 2580,  95, 135, 190, -1, -1, -1, true,  false, false, false, 0.36, 2600, 1.8, false,  80, 0.56 } },
        { "f",   { 380, 1380, 2450, 110, 150, 200, -1, -1, -1, false, false, false, false, 0.34, 3800, 1.1, false,  74, 0.42 } },
        { "v",   { 330, 1350, 2420,  95, 140, 190, -1, -1, -1, true,  false, false, false, 0.24, 3200, 1.2, false,  68, 0.48 } },
        { "T",   { 380, 1620, 2520, 105, 145, 200, -1, -1, -1, false, false, false, false, 0.28, 4200, 1.3, false,  66, 0.38 } },
        { "D",   { 340, 1600, 2480,  95, 135, 190, -1, -1, -1, true,  false, false, false, 0.20, 2900, 1.2, false,  56, 0.46 } },
        { "h",   { 520, 1480, 2480, 120, 150, 200, -1, -1, -1, false, false, false, false, 0.30, 1850, 0.9, false,  58, 0.38 } },
        { "p",   { 280, 1000, 2200, 100, 150, 200, -1, -1, -1, false, false, false, false, 0.42, 1600, 1.1, true,   74, 0.46 } },
        { "t",   { 280, 1750, 2650, 100, 150, 200, -1, -1, -1, false, false, false, false, 0.48, 3800, 1.5, true,   72, 0.50 } },
        { "k",   { 280, 1480, 2450, 100, 150, 200, -1, -1, -1, false, false, false, false, 0.46, 2250, 1.4, true,   76, 0.50 } },
        { "b",   { 240,  960, 2180,  95, 140, 190, -1, -1, -1, true,  false, false, false, 0.24, 1200, 1.1, true,   62, 0.44 } },
        { "d",   { 250, 1680, 2580,  95, 140, 190, -1, -1, -1, true,  false, false, false, 0.26, 3100, 1.4, true,   60, 0.46 } },
        { "g",   { 240, 1420, 2380,  95, 140, 190, -1, -1, -1, true,  false, false, false, 0.25, 1900, 1.3, true,   64, 0.46 } },
    };
    auto it = kTable.find(key);
    if (it != kTable.end()) return it->second;
    return kTable.at("@");
}

bool isVowelAscii(char c)
{
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y';
}

bool hasPhonemeKey(char c)
{
    switch (c)
    {
        case 'a': case 'e': case 'i': case 'o': case 'u':
        case 'm': case 'n': case 'l': case 'r': case 'w': case 'j':
        case 's': case 'z': case 'f': case 'v': case 'h':
        case 'p': case 't': case 'k': case 'b': case 'd': case 'g':
            return true;
        default: return false;
    }
}

std::vector<std::string> g2pFrenchWord(const std::string& w)
{
    static const std::unordered_map<std::string, std::vector<std::string>> kFrDict = {
        { "le", { "l", "@" } }, { "la", { "l", "a" } }, { "les", { "l", "e" } },
        { "un", { "in~" } }, { "une", { "y", "n" } }, { "des", { "d", "e" } },
        { "de", { "d", "@" } }, { "du", { "d", "y" } },
        { "gateau", { "g", "a", "t", "o" } },
        { "est", { "E" } }, { "et", { "e" } }, { "es", { "E" } },
        { "suis", { "s", "U", "i" } }, { "sont", { "s", "on~" } },
        { "mensonge", { "m", "an~", "s", "on~", "Z" } },
        { "bonjour", { "b", "on~", "Z", "u", "R" } }, { "salut", { "s", "a", "l", "y" } },
        { "merci", { "m", "E", "R", "s", "i" } }, { "oui", { "w", "i" } }, { "non", { "n", "on~" } },
        { "je", { "Z", "@" } }, { "tu", { "t", "y" } }, { "il", { "i", "l" } },
        { "elle", { "E", "l" } }, { "nous", { "n", "u" } }, { "vous", { "v", "u" } },
        { "mon", { "m", "on~" } }, { "ton", { "t", "on~" } }, { "son", { "s", "on~" } },
        { "ma", { "m", "a" } }, { "ta", { "t", "a" } }, { "sa", { "s", "a" } },
        { "pour", { "p", "u", "R" } }, { "dans", { "d", "an~" } }, { "avec", { "a", "v", "E", "k" } },
        { "sans", { "s", "an~" } }, { "sur", { "s", "y", "R" } }, { "sous", { "s", "u" } },
        { "plus", { "p", "l", "y" } }, { "tout", { "t", "u" } }, { "pas", { "p", "a" } },
        { "rien", { "R", "j", "in~" } }, { "jamais", { "Z", "a", "m", "E" } },
        { "toujours", { "t", "u", "Z", "u", "R" } }, { "encore", { "an~", "k", "O", "R" } },
        { "bien", { "b", "j", "in~" } }, { "mal", { "m", "a", "l" } },
        { "nuit", { "n", "U", "i" } }, { "jour", { "Z", "u", "R" } },
        { "monde", { "m", "on~", "d" } }, { "voix", { "v", "w", "a" } },
        { "basse", { "b", "a", "s" } }, { "temps", { "t", "an~" } },
        { "feu", { "f", "2" } }, { "ombre", { "on~", "b", "R" } },
        { "reve", { "R", "E", "v" } }, { "echo", { "e", "k", "o" } },
        { "libre", { "l", "i", "b", "R" } }, { "futur", { "f", "y", "t", "y", "R" } },
        { "robot", { "R", "o", "b", "o" } }, { "machine", { "m", "a", "S", "i", "n" } },
        { "qui", { "k", "i" } }, { "que", { "k", "@" } }, { "quoi", { "k", "w", "a" } },
        { "ou", { "u" } }, { "mais", { "m", "E" } }, { "donc", { "d", "on~", "k" } },
        { "viens", { "v", "j", "in~" } }, { "reste", { "R", "E", "s", "t" } },
        { "ecoute", { "e", "k", "u", "t" } }, { "vie", { "v", "i" } }, { "mort", { "m", "O", "R" } },
        { "coeur", { "k", "2", "R" } }, { "aime", { "E", "m" } }, { "fait", { "f", "E" } },
        { "ici", { "i", "s", "i" } }, { "tres", { "t", "R", "E" } }, { "trop", { "t", "R", "o" } },
    };
    auto it = kFrDict.find(w);
    if (it != kFrDict.end()) return it->second;

    std::vector<std::string> out;
    const size_t n = w.size();
    for (size_t i = 0; i < n;)
    {
        const char c = w[i];
        const char c1 = (i + 1 < n) ? w[i + 1] : '\0';
        const char c2 = (i + 2 < n) ? w[i + 2] : '\0';
        const bool nextIsVowel = c1 != '\0' && isVowelAscii(c1);
        const bool afterTwoConsOrEnd = c2 == '\0' || !isVowelAscii(c2);

        if (w.compare(i, 3, "eau") == 0) { out.push_back("o"); i += 3; continue; }
        if ((w.compare(i, 3, "ain") == 0 || w.compare(i, 3, "ein") == 0) && afterTwoConsOrEnd && c2 != 'n') { out.push_back("in~"); i += 3; continue; }
        if (w.compare(i, 3, "oin") == 0) { out.push_back("w"); out.push_back("in~"); i += 3; continue; }
        if (w.compare(i, 3, "ien") == 0 && (i + 3 == n || !isVowelAscii(w[i + 3]))) { out.push_back("j"); out.push_back("in~"); i += 3; continue; }
        if (w.compare(i, 3, "ill") == 0) { out.push_back("j"); i += 3; continue; }

        if (c == 'o' && c1 == 'u') { out.push_back("u"); i += 2; continue; }
        if (c == 'o' && c1 == 'i') { out.push_back("w"); out.push_back("a"); i += 2; continue; }
        if ((c == 'a' || c == 'e') && c1 == 'u') { out.push_back(c == 'a' ? "o" : "2"); i += 2; continue; }
        if ((c == 'a' || c == 'e') && c1 == 'i') { out.push_back("E"); i += 2; continue; }
        if (c == 'o' && c1 == 'e') { out.push_back("2"); i += 2; continue; }
        if (c == 'c' && c1 == 'h') { out.push_back("S"); i += 2; continue; }
        if (c == 'p' && c1 == 'h') { out.push_back("f"); i += 2; continue; }
        if (c == 'g' && c1 == 'n') { out.push_back("n"); out.push_back("j"); i += 2; continue; }
        if (c == 'q' && c1 == 'u') { out.push_back("k"); i += 2; continue; }
        if (c == 't' && c1 == 'h') { out.push_back("t"); i += 2; continue; }
        if (c == 'o' && (c1 == 'n' || c1 == 'm') && afterTwoConsOrEnd && c2 != c1) { out.push_back("on~"); i += 2; continue; }
        if ((c == 'a' || c == 'e') && (c1 == 'n' || c1 == 'm') && afterTwoConsOrEnd && c2 != c1) { out.push_back("an~"); i += 2; continue; }
        if ((c == 'i' || c == 'y') && (c1 == 'n' || c1 == 'm') && afterTwoConsOrEnd && c2 != c1) { out.push_back("in~"); i += 2; continue; }
        if (c == 'u' && (c1 == 'n' || c1 == 'm') && i + 2 == n) { out.push_back("in~"); i += 2; continue; }

        if (c == c1 && !isVowelAscii(c)) { ++i; continue; }
        if (i == n - 1 && n > 2 && (c == 'e' || c == 's' || c == 't' || c == 'd' || c == 'p' || c == 'x')) break;
        if (i == n - 1 && n > 1 && c == 'e') break;

        switch (c)
        {
            case 'a': out.push_back("a"); break;
            case 'e': out.push_back(nextIsVowel ? "@" : (c1 != '\0' && !isVowelAscii(c1) && c2 != '\0' && !isVowelAscii(c2) ? "E" : "e")); break;
            case 'i': case 'y': out.push_back(nextIsVowel && i + 1 < n ? "j" : "i"); break;
            case 'o': out.push_back("o"); break;
            case 'u': out.push_back("y"); break;
            case 'c': out.push_back((c1 == 'e' || c1 == 'i' || c1 == 'y') ? "s" : "k"); break;
            case 'g': out.push_back((c1 == 'e' || c1 == 'i' || c1 == 'y') ? "Z" : "g"); break;
            case 'j': out.push_back("Z"); break;
            case 'r': out.push_back("R"); break;
            case 's': out.push_back((i > 0 && isVowelAscii(w[i - 1]) && nextIsVowel) ? "z" : "s"); break;
            case 'x': out.push_back("k"); out.push_back("s"); break;
            case 'h': break;
            case 'q': out.push_back("k"); break;
            default:
                if (hasPhonemeKey(c)) out.push_back(std::string(1, c));
                break;
        }
        ++i;
    }
    return out.empty() ? std::vector<std::string> { "@" } : out;
}

std::vector<std::string> g2pEnglishWord(const std::string& w)
{
    static const std::unordered_map<std::string, std::vector<std::string>> kEnDict = {
        { "the", { "D", "@" } }, { "cake", { "k", "eI", "k" } }, { "is", { "I", "z" } },
        { "a", { "@" } }, { "an", { "ae", "n" } }, { "lie", { "l", "aI" } },
        { "i", { "aI" } }, { "my", { "m", "aI" } }, { "me", { "m", "i" } },
        { "we", { "w", "i" } }, { "you", { "j", "u" } }, { "your", { "j", "O", "r" } },
        { "are", { "A", "r" } }, { "be", { "b", "i" } }, { "to", { "t", "u" } },
        { "of", { "@", "v" } }, { "in", { "I", "n" } }, { "on", { "A", "n" } },
        { "no", { "n", "oU" } }, { "yes", { "j", "E", "s" } }, { "go", { "g", "oU" } },
        { "so", { "s", "oU" } }, { "now", { "n", "aU" } }, { "one", { "w", "@", "n" } },
        { "hello", { "h", "E", "l", "oU" } }, { "hey", { "h", "eI" } }, { "hi", { "h", "aI" } },
        { "yeah", { "j", "ae" } }, { "oh", { "oU" } }, { "world", { "w", "3r", "l", "d" } },
        { "alien", { "eI", "l", "i", "@", "n" } }, { "forge", { "f", "O", "r", "d", "Z" } },
        { "shot", { "S", "A", "t" } }, { "bass", { "b", "eI", "s" } }, { "drop", { "d", "r", "A", "p" } },
        { "beat", { "b", "i", "t" } }, { "sound", { "s", "aU", "n", "d" } },
        { "voice", { "v", "OI", "s" } }, { "music", { "m", "j", "u", "z", "I", "k" } },
        { "fire", { "f", "aI", "3r" } }, { "night", { "n", "aI", "t" } },
        { "light", { "l", "aI", "t" } }, { "dark", { "d", "A", "r", "k" } },
        { "love", { "l", "@", "v" } }, { "time", { "t", "aI", "m" } },
        { "dream", { "d", "r", "i", "m" } }, { "ghost", { "g", "oU", "s", "t" } },
        { "free", { "f", "r", "i" } }, { "never", { "n", "E", "v", "3r" } },
        { "always", { "O", "l", "w", "eI", "z" } }, { "system", { "s", "I", "s", "t", "@", "m" } },
        { "online", { "A", "n", "l", "aI", "n" } }, { "robot", { "r", "oU", "b", "A", "t" } },
        { "machine", { "m", "@", "S", "i", "n" } }, { "welcome", { "w", "E", "l", "k", "@", "m" } },
        { "this", { "D", "I", "s" } }, { "that", { "D", "ae", "t" } },
        { "what", { "w", "@", "t" } }, { "why", { "w", "aI" } }, { "who", { "h", "u" } },
        { "here", { "h", "I", "r" } }, { "there", { "D", "E", "r" } },
        { "not", { "n", "A", "t" } }, { "all", { "O", "l" } }, { "right", { "r", "aI", "t" } },
        { "feel", { "f", "i", "l" } }, { "real", { "r", "i", "l" } },
        { "run", { "r", "@", "n" } }, { "stop", { "s", "t", "A", "p" } },
        { "shadow", { "S", "ae", "d", "oU" } }, { "echo", { "E", "k", "oU" } },
        { "power", { "p", "aU", "3r" } }, { "future", { "f", "j", "u", "t", "S", "3r" } },
    };
    auto it = kEnDict.find(w);
    if (it != kEnDict.end()) return it->second;

    const size_t n = w.size();
    const bool hasSilentFinalE = n > 2 && w.back() == 'e' && !isVowelAscii(w[n - 2]);
    std::vector<std::string> out;

    for (size_t i = 0; i < n;)
    {
        if (hasSilentFinalE && i == n - 1) break;
        const char c = w[i];
        const char c1 = (i + 1 < n) ? w[i + 1] : '\0';
        const char c2 = (i + 2 < n) ? w[i + 2] : '\0';

        if (w.compare(i, 3, "igh") == 0) { out.push_back("aI"); i += 3; continue; }
        if (w.compare(i, 3, "tch") == 0) { out.push_back("t"); out.push_back("S"); i += 3; continue; }
        if (w.compare(i, 3, "ing") == 0 && i + 3 == n) { out.push_back("I"); out.push_back("N"); i += 3; continue; }
        if (w.compare(i, 4, "tion") == 0) { out.push_back("S"); out.push_back("@"); out.push_back("n"); i += 4; continue; }

        if (c == 's' && c1 == 'h') { out.push_back("S"); i += 2; continue; }
        if (c == 'c' && c1 == 'h') { out.push_back("t"); out.push_back("S"); i += 2; continue; }
        if (c == 't' && c1 == 'h') { out.push_back(i == 0 && n <= 4 ? "D" : "T"); i += 2; continue; }
        if (c == 'p' && c1 == 'h') { out.push_back("f"); i += 2; continue; }
        if (c == 'n' && c1 == 'g') { out.push_back("N"); i += 2; continue; }
        if (c == 'c' && c1 == 'k') { out.push_back("k"); i += 2; continue; }
        if (c == 'k' && c1 == 'n' && i == 0) { out.push_back("n"); i += 2; continue; }
        if (c == 'w' && c1 == 'h') { out.push_back("w"); i += 2; continue; }
        if (c == 'q' && c1 == 'u') { out.push_back("k"); out.push_back("w"); i += 2; continue; }
        if (c == 'e' && (c1 == 'e' || c1 == 'a')) { out.push_back("i"); i += 2; continue; }
        if (c == 'o' && c1 == 'o') { out.push_back("u"); i += 2; continue; }
        if (c == 'o' && c1 == 'u') { out.push_back("aU"); i += 2; continue; }
        if (c == 'o' && c1 == 'w') { out.push_back(i + 2 == n ? "oU" : "aU"); i += 2; continue; }
        if (c == 'o' && (c1 == 'i' || c1 == 'y')) { out.push_back("OI"); i += 2; continue; }
        if (c == 'a' && (c1 == 'i' || c1 == 'y')) { out.push_back("eI"); i += 2; continue; }
        if (c == 'o' && c1 == 'a') { out.push_back("oU"); i += 2; continue; }
        if ((c == 'e' || c == 'i' || c == 'u') && c1 == 'r' && (c2 == '\0' || !isVowelAscii(c2))) { out.push_back("3r"); i += 2; continue; }
        if (c == 'a' && c1 == 'r' && (c2 == '\0' || !isVowelAscii(c2))) { out.push_back("A"); out.push_back("r"); i += 2; continue; }
        if (c == 'o' && c1 == 'r' && (c2 == '\0' || !isVowelAscii(c2))) { out.push_back("O"); out.push_back("r"); i += 2; continue; }

        if (c == c1 && !isVowelAscii(c)) { ++i; continue; }
        const bool magicE = hasSilentFinalE && i + 3 == n && !isVowelAscii(c1);
        switch (c)
        {
            case 'a': out.push_back(magicE ? "eI" : "ae"); break;
            case 'e': out.push_back(magicE ? "i" : "E"); break;
            case 'i': out.push_back(magicE ? "aI" : "I"); break;
            case 'o': out.push_back(magicE ? "oU" : "A"); break;
            case 'u': out.push_back(magicE ? "u" : "@"); break;
            case 'y': out.push_back(i == 0 ? "j" : (n <= 3 ? "aI" : "i")); break;
            case 'c': out.push_back((c1 == 'e' || c1 == 'i' || c1 == 'y') ? "s" : "k"); break;
            case 'g': out.push_back((c1 == 'e' || c1 == 'i' || c1 == 'y') ? "Z" : "g"); break;
            case 'j': out.push_back("d"); out.push_back("Z"); break;
            case 'q': out.push_back("k"); break;
            case 'x': out.push_back("k"); out.push_back("s"); break;
            default:
                if (hasPhonemeKey(c)) out.push_back(std::string(1, c));
                break;
        }
        ++i;
    }
    return out.empty() ? std::vector<std::string> { "@" } : out;
}

std::vector<std::string> textToPhonemes(const juce::String& text, bool isFrench)
{
    const std::string norm = PromptConditioner::normalizeAsciiLower(text.trim()).toStdString();
    std::vector<std::string> seq;
    std::string word;

    auto flushWord = [&]() {
        if (word.empty()) return;
        const auto wp = isFrench ? g2pFrenchWord(word) : g2pEnglishWord(word);
        for (const auto& p : wp) seq.push_back(p);
        seq.push_back("_");
        word.clear();
    };

    for (char ch : norm)
    {
        if (ch >= 'a' && ch <= 'z')
        {
            word.push_back(ch);
        }
        else if (ch == ',' || ch == ';')
        {
            flushWord();
            seq.push_back("_");
        }
        else if (ch == '.' || ch == '!' || ch == '?' || ch == ':')
        {
            flushWord();
            seq.push_back("__");
        }
        else
        {
            flushWord();
        }
    }
    flushWord();
    while (!seq.empty() && (seq.back() == "_" || seq.back() == "__"))
        seq.pop_back();
    if (seq.empty()) seq.push_back("_");
    return seq;
}

struct BiquadBP
{
    double b0 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;

    void update(double fs, double freq, double bw)
    {
        const double f = juce::jlimit(80.0, fs * 0.44, freq);
        const double b = juce::jmax(30.0, bw);
        const double q = juce::jmax(0.5, f / b);
        const double w0 = (2.0 * juce::MathConstants<double>::pi * f) / fs;
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = alpha / a0;
        b2 = -alpha / a0;
        a1 = (-2.0 * std::cos(w0)) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    double tick(double x)
    {
        const double y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x;
        y2 = y1; y1 = y;
        return y;
    }
};
bool isExecutableCandidate(const juce::File& f)
{
    return f.existsAsFile() && f.getSize() > 1024;
}

bool isSafeWindowsPath(const juce::String& p)
{
    return !p.containsAnyOf("\"&|<>^%\r\n");
}

juce::File findLocalPiperBinary()
{
    const juce::String envBin = juce::SystemStats::getEnvironmentVariable("OSF_PIPER_BIN", {}).trim();
    if (envBin.isNotEmpty())
    {
        const juce::File f(envBin);
        if (isExecutableCandidate(f))
            return f;
    }

#if JUCE_WINDOWS
    const juce::String exeName = "piper.exe";
#else
    const juce::String exeName = "piper";
#endif

    const auto docsTts = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                             .getChildFile("OneShotForge/models/tts");
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    const auto homeDir = juce::File::getSpecialLocation(juce::File::userHomeDirectory);

    const std::array<juce::File, 7> candidates = {
        docsTts.getChildFile("piper").getChildFile(exeName),
        docsTts.getChildFile(exeName),
        exeDir.getChildFile("tts/piper").getChildFile(exeName),
        exeDir.getChildFile("tts").getChildFile(exeName),
        exeDir.getChildFile("Resources/tts").getChildFile(exeName),
        homeDir.getChildFile(".local/bin").getChildFile(exeName),
        juce::File("/usr/local/bin").getChildFile(exeName)
    };
    for (const auto& c : candidates)
    {
        if (isExecutableCandidate(c))
            return c;
    }

    const juce::String pathEnv = juce::SystemStats::getEnvironmentVariable("PATH", {});
#if JUCE_WINDOWS
    const juce::String sep = ";";
#else
    const juce::String sep = ":";
#endif
    juce::StringArray dirs;
    dirs.addTokens(pathEnv, sep, "\"");
    for (const auto& dirStr : dirs)
    {
        const auto trimmed = dirStr.trim();
        if (trimmed.isEmpty())
            continue;
        const juce::File cand = juce::File(trimmed).getChildFile(exeName);
        if (isExecutableCandidate(cand))
            return cand;
    }
    return {};
}

bool isMaleVoiceFile(const juce::File& f)
{
    const auto name = f.getFileNameWithoutExtension().toLowerCase();
    static const char* kMale[] = {
        "ryan", "joe", "tom", "gilles", "danny", "bryce", "norman",
        "alan", "john", "sam", "arthur", "northern_english_male", "male"
    };
    for (const char* hint : kMale)
        if (name.contains(hint)) return true;
    return false;
}

bool isFemaleVoiceFile(const juce::File& f)
{
    const auto name = f.getFileNameWithoutExtension().toLowerCase();
    static const char* kFemale[] = {
        "siwis", "lessac", "alba", "amy", "cori", "jenny", "kristin",
        "southern_english_female", "female"
    };
    for (const char* hint : kFemale)
        if (name.contains(hint)) return true;
    return false;
}

int readModelNumSpeakers(const juce::File& modelFile)
{
    const juce::File cfgFile(modelFile.getFullPathName() + ".json");
    if (!cfgFile.existsAsFile() || cfgFile.getSize() > 512 * 1024)
        return 1;
    const auto parsed = juce::JSON::parse(cfgFile);
    if (auto* obj = parsed.getDynamicObject())
    {
        const int n = static_cast<int>(obj->getProperty("num_speakers"));
        return juce::jlimit(1, 32, n > 0 ? n : 1);
    }
    return 1;
}

std::vector<juce::File> findAllLocalPiperModels(bool isFrench)
{
    std::vector<juce::File> results;
    auto pushUnique = [&results](const juce::File& f) {
        if (!f.existsAsFile() || !juce::File(f.getFullPathName() + ".json").existsAsFile())
            return;
        for (const auto& existing : results)
            if (existing.getFullPathName() == f.getFullPathName())
                return;
        results.push_back(f);
    };

    const juce::String envKey = isFrench ? "OSF_PIPER_FR_MODEL" : "OSF_PIPER_EN_MODEL";
    const juce::String envModel = juce::SystemStats::getEnvironmentVariable(envKey, {}).trim();
    if (envModel.isNotEmpty())
        pushUnique(juce::File(envModel));

    const juce::String sub = isFrench ? "fr" : "en";
    const auto docsTts = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                             .getChildFile("OneShotForge/models/tts/" + sub);
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();

    const std::array<juce::File, 3> dirs = {
        docsTts,
        exeDir.getChildFile("tts/" + sub),
        exeDir.getChildFile("Resources/tts/" + sub)
    };
    for (const auto& d : dirs)
    {
        if (!d.isDirectory()) continue;
        juce::Array<juce::File> files = d.findChildFiles(juce::File::findFiles, false, "*.onnx");
        files.sort();
        for (const auto& f : files)
            pushUnique(f);
    }

    if (results.empty())
    {
        const auto rootDir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                 .getChildFile("OneShotForge/models/tts");
        if (rootDir.isDirectory())
        {
            const juce::String prefix = isFrench ? "fr_" : "en_";
            juce::Array<juce::File> files = rootDir.findChildFiles(juce::File::findFiles, false, prefix + "*.onnx");
            files.sort();
            for (const auto& f : files)
                pushUnique(f);
        }
    }
    return results;
}

juce::File findLocalPiperModel(bool isFrench)
{
    const auto all = findAllLocalPiperModels(isFrench);
    return all.empty() ? juce::File() : all.front();
}

struct SelectedPiperVoice
{
    juce::File modelFile;
    int speakerId = 0;
    bool matchedGender = false;
};

SelectedPiperVoice selectBestPiperVoice(bool isFrench, bool wantMale, bool wantFemale, uint64_t variationSeed)
{
    const auto models = findAllLocalPiperModels(isFrench);
    if (models.empty())
        return {};

    std::vector<juce::File> preferred;
    if (wantMale)
    {
        for (const auto& m : models)
            if (isMaleVoiceFile(m)) preferred.push_back(m);
    }
    else if (wantFemale)
    {
        for (const auto& m : models)
            if (isFemaleVoiceFile(m)) preferred.push_back(m);
    }

    const bool matched = !preferred.empty();
    const auto& pool = matched ? preferred : models;
    const size_t idx = static_cast<size_t>(variationSeed % static_cast<uint64_t>(pool.size()));
    const juce::File chosen = pool[idx];
    const int numSpk = readModelNumSpeakers(chosen);
    const int spkId = (numSpk > 1) ? static_cast<int>((variationSeed / 7ull) % static_cast<uint64_t>(numSpk)) : 0;
    return { chosen, spkId, matched };
}

juce::String sanitizeSpokenForPiper(const juce::String& input)
{
    juce::String clean;
    clean.preallocateBytes(static_cast<size_t>(juce::jmin(280, input.length()) * 4));
    int count = 0;
    for (auto ptr = input.getCharPointer(); !ptr.isEmpty() && count < 280; ++ptr)
    {
        const juce::juce_wchar c = *ptr;
        if (c == '\r' || c == '\n' || c == '\t')
        {
            clean << ' ';
            ++count;
        }
        else if (c >= 0x20)
        {
            clean << c;
            ++count;
        }
    }
    return clean.trim();
}

std::vector<float> resampleMonoHermite(const std::vector<float>& src, double ratio)
{
    if (src.empty() || ratio <= 0.0)
        return {};
    if (src.size() < 4)
        return src;
    const size_t outLen = juce::jmax<size_t>(1, static_cast<size_t>(std::llround(static_cast<double>(src.size()) / ratio)));
    std::vector<float> dst(outLen, 0.0f);
    const size_t last = src.size() - 1;
    for (size_t i = 0; i < outLen; ++i)
    {
        const double pos = static_cast<double>(i) * ratio;
        const size_t idx = static_cast<size_t>(pos);
        const float t = static_cast<float>(pos - static_cast<double>(idx));
        const float p0 = src[idx > 0 ? idx - 1 : 0];
        const float p1 = src[idx <= last ? idx : last];
        const float p2 = src[idx + 1 <= last ? idx + 1 : last];
        const float p3 = src[idx + 2 <= last ? idx + 2 : last];
        const float a0 = -0.5f * p0 + 1.5f * p1 - 1.5f * p2 + 0.5f * p3;
        const float a1 = p0 - 2.5f * p1 + 2.0f * p2 - 0.5f * p3;
        const float a2 = -0.5f * p0 + 0.5f * p2;
        dst[i] = ((a0 * t + a1) * t + a2) * t + p1;
    }
    return dst;
}

void applyStudioVocalMastering(std::vector<float>& buf,
                               double sampleRate,
                               bool radio,
                               bool gritty,
                               bool darkTone)
{
    if (buf.empty())
        return;

    // 1) Gentle de-mud (~255 Hz) + presence (~3.4 kHz) + silky air (~9.5 kHz)
    BiquadBP mudFlt, airFlt, sheenFlt, sibFlt;
    mudFlt.update(sampleRate, 255.0, 210.0);
    airFlt.update(sampleRate, 3400.0, 2600.0);
    sheenFlt.update(sampleRate, juce::jmin(9500.0, sampleRate * 0.40), 4200.0);
    sibFlt.update(sampleRate, 6400.0, 2600.0); // De-esser detection & attenuation band

    const double mudCut = radio ? 0.10 : 0.16;
    const double airBoost = (radio || darkTone) ? 0.04 : (gritty ? 0.22 : 0.18);
    const double sheenBoost = (radio || darkTone) ? 0.0 : (gritty ? 0.10 : 0.14);

    // 2) Transparent optical-style compressor + dynamic de-esser
    double env = 0.0;
    double sibEnv = 0.0;
    const double att = 1.0 - std::exp(-1.0 / (sampleRate * 0.004));
    const double rel = 1.0 - std::exp(-1.0 / (sampleRate * 0.095));
    const double sibAtt = 1.0 - std::exp(-1.0 / (sampleRate * 0.0015));
    const double sibRel = 1.0 - std::exp(-1.0 / (sampleRate * 0.045));
    constexpr double thresh = 0.28;
    constexpr double sibThresh = 0.10;

    // 3) Subtle condenser micro-room early reflections (11.5 ms & 18.5 ms) for natural studio depth
    const size_t d1 = juce::jmax<size_t>(1, static_cast<size_t>(sampleRate * 0.0115));
    const size_t d2 = juce::jmax<size_t>(1, static_cast<size_t>(sampleRate * 0.0185));
    std::vector<double> erBuf(d2 + 1, 0.0);
    size_t erPos = 0;
    double erLp = 0.0;
    const double erWet = radio ? 0.0 : 0.065;

    for (size_t i = 0; i < buf.size(); ++i)
    {
        double s = buf[i];
        const double sibBand = sibFlt.tick(s);
        const double absSib = std::abs(sibBand);
        sibEnv += (absSib - sibEnv) * (absSib > sibEnv ? sibAtt : sibRel);
        if (sibEnv > sibThresh)
        {
            const double reduction = juce::jlimit(0.0, 0.58, (sibEnv - sibThresh) / (sibEnv + 1e-6));
            s -= sibBand * reduction;
        }

        s = s - mudFlt.tick(s) * mudCut + airFlt.tick(s) * airBoost + sheenFlt.tick(s) * sheenBoost;

        const double absS = std::abs(s);
        env += (absS - env) * (absS > env ? att : rel);
        double gain = 1.0;
        if (env > thresh)
        {
            const double over = env / thresh;
            gain = std::pow(over, -0.44); // ~2.2:1 soft optical ratio
        }
        s *= gain * 1.10;

        if (erWet > 0.0)
        {
            const size_t p1 = (erPos + erBuf.size() - d1) % erBuf.size();
            const size_t p2 = (erPos + erBuf.size() - d2) % erBuf.size();
            const double ref = 0.62 * erBuf[p1] + 0.38 * erBuf[p2];
            erLp += 0.28 * (ref - erLp);
            erBuf[erPos] = s;
            erPos = (erPos + 1) % erBuf.size();
            s += erLp * erWet;
        }

        buf[i] = static_cast<float>(s);
    }
}

// --- Piper In-Memory LRU + Disk Cache ---
constexpr size_t kMaxPiperMemCache = 24;
constexpr int kMaxPiperDiskCacheFiles = 40;

struct PiperCacheEntry
{
    std::string key;
    std::vector<float> mono;
};

std::mutex gPiperCacheMutex;
std::list<PiperCacheEntry> gPiperMemLru;
std::unordered_map<std::string, std::list<PiperCacheEntry>::iterator> gPiperMemMap;

uint64_t fnv1a64(const std::string& s)
{
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s)
    {
        h ^= static_cast<uint64_t>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

juce::File getPiperCacheDir()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("OneShotForge")
        .getChildFile("cache")
        .getChildFile("piper");
}

std::string buildPiperCacheKey(bool isFrench,
                               const SelectedPiperVoice& voice,
                               const juce::String& cleanText,
                               const juce::String& lsStr,
                               const juce::String& nsStr,
                               const juce::String& nwStr)
{
    std::string k;
    k.reserve(256);
    k += isFrench ? "fr|" : "en|";
    k += voice.modelFile.getFullPathName().toStdString();
    k += "|spk=" + std::to_string(voice.speakerId);
    k += "|ls=" + lsStr.toStdString();
    k += "|ns=" + nsStr.toStdString();
    k += "|nw=" + nwStr.toStdString();
    k += "|txt=" + cleanText.toStdString();
    return k;
}

bool lookupPiperMemCache(const std::string& key, std::vector<float>& outMono)
{
    std::lock_guard<std::mutex> lock(gPiperCacheMutex);
    auto it = gPiperMemMap.find(key);
    if (it == gPiperMemMap.end())
        return false;
    gPiperMemLru.splice(gPiperMemLru.begin(), gPiperMemLru, it->second);
    outMono = it->second->mono;
    return !outMono.empty();
}

void storePiperMemCache(const std::string& key, const std::vector<float>& mono)
{
    if (mono.empty())
        return;
    std::lock_guard<std::mutex> lock(gPiperCacheMutex);
    auto it = gPiperMemMap.find(key);
    if (it != gPiperMemMap.end())
    {
        it->second->mono = mono;
        gPiperMemLru.splice(gPiperMemLru.begin(), gPiperMemLru, it->second);
        return;
    }
    gPiperMemLru.push_front({ key, mono });
    gPiperMemMap[key] = gPiperMemLru.begin();
    while (gPiperMemLru.size() > kMaxPiperMemCache)
    {
        const auto& backKey = gPiperMemLru.back().key;
        gPiperMemMap.erase(backKey);
        gPiperMemLru.pop_back();
    }
}

bool loadWavMonoAtRate(const juce::File& wavFile, double targetSampleRate, std::vector<float>& outMono)
{
    if (!wavFile.existsAsFile() || wavFile.getSize() < 128)
        return false;
    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::FileInputStream> stream(wavFile.createInputStream());
    if (stream == nullptr)
        return false;
    std::unique_ptr<juce::AudioFormatReader> reader(wavFormat.createReaderFor(stream.release(), true));
    if (reader == nullptr || reader->sampleRate < 8000.0 || reader->lengthInSamples <= 0)
        return false;

    const int64_t maxSamples = static_cast<int64_t>(reader->sampleRate * 10.0);
    const int numSamples = static_cast<int>(juce::jmin<int64_t>(reader->lengthInSamples, maxSamples));
    const int numCh = juce::jmax(1, static_cast<int>(reader->numChannels));

    juce::AudioBuffer<float> buf(numCh, numSamples);
    if (!reader->read(&buf, 0, numSamples, 0, true, numCh > 1))
        return false;

    std::vector<float> rawMono(static_cast<size_t>(numSamples), 0.0f);
    const float chScale = 1.0f / static_cast<float>(numCh);
    for (int ch = 0; ch < numCh; ++ch)
    {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < numSamples; ++i)
            rawMono[static_cast<size_t>(i)] += p[i] * chScale;
    }

    const double srRatio = reader->sampleRate / targetSampleRate;
    outMono = (std::abs(srRatio - 1.0) < 0.001) ? std::move(rawMono) : resampleMonoHermite(rawMono, srRatio);
    return !outMono.empty();
}

void savePiperDiskCache(const juce::File& targetWav, const std::vector<float>& mono, double sampleRate)
{
    if (mono.empty())
        return;
    const auto dir = targetWav.getParentDirectory();
    if (!dir.createDirectory())
        return;

    juce::AudioBuffer<float> buf(1, static_cast<int>(mono.size()));
    buf.copyFrom(0, 0, mono.data(), static_cast<int>(mono.size()));

    targetWav.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream(targetWav.createOutputStream());
    if (!stream || !stream->openedOk())
        return;
    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::AudioFormatWriter> writer(
        wavFormat.createWriterFor(stream.get(), sampleRate, 1, 24, {}, 0));
    if (!writer)
        return;
    stream.release();
    writer->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());

    // Prune oldest cache entries above kMaxPiperDiskCacheFiles
    juce::Array<juce::File> files = dir.findChildFiles(juce::File::findFiles, false, "*.wav");
    if (files.size() > kMaxPiperDiskCacheFiles)
    {
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) {
            return a.getLastModificationTime() < b.getLastModificationTime();
        });
        const int toRemove = files.size() - kMaxPiperDiskCacheFiles;
        for (int i = 0; i < toRemove; ++i)
            files[i].deleteFile();
    }
}

// --- Zero-dependency radix-2 FFT pitch-preserving spectral-envelope formant shifter ---
void radix2FFT(std::vector<std::complex<double>>& a, bool inverse)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    constexpr double pi = 3.14159265358979323846;
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = (inverse ? 2.0 : -2.0) * pi / static_cast<double>(len);
        const std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j)
            {
                const auto u = a[i + j];
                const auto v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
    if (inverse)
    {
        const double invN = 1.0 / static_cast<double>(n);
        for (auto& x : a)
            x *= invN;
    }
}

void applyFormantShiftFFT(std::vector<float>& mono, double formantShift)
{
    if (mono.size() < 256 || std::abs(formantShift) < 0.01)
        return;

    const double ratio = std::pow(2.0, juce::jlimit(-1.0, 1.0, formantShift) * 0.45);
    constexpr size_t fftSize = 1024;
    constexpr size_t hop = fftSize / 4; // 75% overlap
    constexpr size_t half = fftSize / 2;
    constexpr double pi = 3.14159265358979323846;

    std::vector<double> win(fftSize, 0.0);
    for (size_t i = 0; i < fftSize; ++i)
        win[i] = 0.5 * (1.0 - std::cos((2.0 * pi * static_cast<double>(i)) / static_cast<double>(fftSize - 1)));

    const size_t origLen = mono.size();
    std::vector<double> outAcc(origLen + fftSize, 0.0);
    std::vector<double> winAcc(origLen + fftSize, 0.0);

    std::vector<std::complex<double>> spec(fftSize);
    std::vector<double> mag(half + 1, 0.0);
    std::vector<double> logEnv(half + 1, 0.0);
    std::vector<double> envSmooth(half + 1, 0.0);

    for (size_t pos = 0; pos < origLen; pos += hop)
    {
        for (size_t i = 0; i < fftSize; ++i)
        {
            const double s = (pos + i < origLen) ? static_cast<double>(mono[pos + i]) : 0.0;
            spec[i] = std::complex<double>(s * win[i], 0.0);
        }
        radix2FFT(spec, false);

        for (size_t k = 0; k <= half; ++k)
        {
            mag[k] = std::abs(spec[k]);
            logEnv[k] = std::log(mag[k] + 1e-6);
        }

        // Moving-average smoothing in log-magnitude domain extracts the vocal-tract spectral envelope
        constexpr int smoothRadius = 9;
        for (size_t k = 0; k <= half; ++k)
        {
            const int lo = juce::jmax(0, static_cast<int>(k) - smoothRadius);
            const int hi = juce::jmin(static_cast<int>(half), static_cast<int>(k) + smoothRadius);
            double sum = 0.0;
            for (int j = lo; j <= hi; ++j)
                sum += logEnv[static_cast<size_t>(j)];
            envSmooth[k] = sum / static_cast<double>(hi - lo + 1);
        }

        // Warp envelope by 1/ratio while keeping harmonic peaks & phases at original pitch
        for (size_t k = 1; k < half; ++k)
        {
            const double srcBin = static_cast<double>(k) / ratio;
            const double origE = std::exp(envSmooth[k]);
            double warpedE = origE;
            if (srcBin >= 0.0 && srcBin < static_cast<double>(half))
            {
                const size_t b0 = static_cast<size_t>(srcBin);
                const size_t b1 = juce::jmin(half, b0 + 1);
                const double frac = srcBin - static_cast<double>(b0);
                warpedE = std::exp(envSmooth[b0] * (1.0 - frac) + envSmooth[b1] * frac);
            }
            const double gain = juce::jlimit(0.18, 4.5, warpedE / juce::jmax(1e-6, origE));
            spec[k] *= gain;
            spec[fftSize - k] *= gain;
        }

        radix2FFT(spec, true);
        for (size_t i = 0; i < fftSize; ++i)
        {
            const double w = win[i];
            outAcc[pos + i] += spec[i].real() * w;
            winAcc[pos + i] += w * w;
        }
    }

    for (size_t i = 0; i < origLen; ++i)
    {
        const double denom = winAcc[i] > 1e-6 ? winAcc[i] : 1.0;
        mono[i] = static_cast<float>(outAcc[i] / denom);
    }
}

// --- 6-mode Melodic Pitch Contour / Prosody generator ---
double evaluateMelodySemitones(int mode, double u, double tSec)
{
    constexpr double pi = 3.14159265358979323846;
    switch (mode)
    {
        case 1: return -2.0 + 7.5 * std::pow(juce::jlimit(0.0, 1.0, u), 1.15); // Montant
        case 2: return 5.0 - 7.5 * std::pow(juce::jlimit(0.0, 1.0, u), 0.95);  // Descendant
        case 3: return std::sin(juce::jlimit(0.0, 1.0, u) * pi) * 5.0;         // Arche
        case 4: // Trap Chop (stepped pentatonic vocal chop contour)
        {
            static constexpr double kSteps[6] = { 0.0, 3.0, 5.0, 3.0, 7.0, 0.0 };
            const size_t idx = juce::jmin<size_t>(5, static_cast<size_t>(juce::jlimit(0.0, 0.999, u) * 6.0));
            return kSteps[idx];
        }
        case 5: // Ad-lib Vibrato
            return std::sin(juce::jlimit(0.0, 1.0, u) * pi) * 4.0 + std::sin(2.0 * pi * 5.8 * tSec) * 0.55;
        default:
            return 0.0;
    }
}

std::vector<float> applyMelodicContourToMono(const std::vector<float>& src, int mode, double sampleRate)
{
    if (mode <= 0 || src.size() < 64)
        return src;
    const size_t n = src.size();
    std::vector<float> out(n, 0.0f);
    double readPos = 0.0;
    const double totalSec = static_cast<double>(n) / sampleRate;
    for (size_t i = 0; i < n; ++i)
    {
        const double u = static_cast<double>(i) / static_cast<double>(n);
        const double tSec = u * totalSec;
        const double semi = evaluateMelodySemitones(mode, u, tSec);
        const double rate = std::pow(2.0, semi / 12.0);
        const size_t idx = static_cast<size_t>(readPos);
        if (idx + 1 >= n)
            break;
        const double f = readPos - static_cast<double>(idx);
        const double s0 = src[idx > 0 ? idx - 1 : idx];
        const double s1 = src[idx];
        const double s2 = src[idx + 1];
        const double s3 = src[idx + 2 < n ? idx + 2 : n - 1];
        const double a = -0.5 * s0 + 1.5 * s1 - 1.5 * s2 + 0.5 * s3;
        const double b = s0 - 2.5 * s1 + 2.0 * s2 - 0.5 * s3;
        const double c = -0.5 * s0 + 0.5 * s2;
        out[i] = static_cast<float>(((a * f + b) * f + c) * f + s1);
        readPos += rate;
    }
    return out;
}

bool trySynthesizeWithLocalPiper(bool isFrench,
                                  const juce::String& spoken,
                                  double lengthScale,
                                  double noiseScale,
                                  double noiseW,
                                  const SelectedPiperVoice& voice,
                                  double targetSampleRate,
                                  std::vector<float>& outMono)
{
    const auto piperBin = findLocalPiperBinary();
    const auto& modelFile = voice.modelFile;
    if (!piperBin.existsAsFile() || !modelFile.existsAsFile())
        return false;

    const juce::String cleanText = sanitizeSpokenForPiper(spoken);
    if (cleanText.isEmpty())
        return false;

    const juce::String lsStr(juce::jlimit(0.65, 1.55, lengthScale), 2);
    const juce::String nsStr(juce::jlimit(0.20, 0.95, noiseScale), 2);
    const juce::String nwStr(juce::jlimit(0.20, 1.05, noiseW), 2);

    // 1) Instant in-memory LRU cache lookup
    const std::string cacheKey = buildPiperCacheKey(isFrench, voice, cleanText, lsStr, nsStr, nwStr);
    if (lookupPiperMemCache(cacheKey, outMono))
        return true;

    // 2) Persistent disk cache lookup (~/Documents/OneShotForge/cache/piper/<hash>.wav)
    const uint64_t hash = fnv1a64(cacheKey);
    const juce::File diskCacheFile = getPiperCacheDir().getChildFile(
        "p_" + juce::String::toHexString(static_cast<juce::int64>(hash)) + ".wav");
    if (loadWavMonoAtRate(diskCacheFile, targetSampleRate, outMono))
    {
        storePiperMemCache(cacheKey, outMono);
        return true;
    }

    const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory);
    const juce::String tag = juce::Uuid().toDashedString();
    const auto txtFile = tempDir.getChildFile("osf_piper_" + tag + ".txt");
    const auto wavFile = tempDir.getChildFile("osf_piper_" + tag + ".wav");

    struct Cleanup
    {
        juce::File a, b;
        ~Cleanup() { a.deleteFile(); b.deleteFile(); }
    } cleanup { txtFile, wavFile };

    if (!txtFile.replaceWithText(cleanText + "\n", false, false, "\n"))
        return false;

    const bool useSpeaker = voice.speakerId > 0;
    const juce::String spkStr(voice.speakerId);
    juce::ChildProcess proc;
    bool started = false;

#if JUCE_WINDOWS
    const juce::String pBin = piperBin.getFullPathName();
    const juce::String pMod = modelFile.getFullPathName();
    const juce::String pWav = wavFile.getFullPathName();
    const juce::String pTxt = txtFile.getFullPathName();
    if (!isSafeWindowsPath(pBin) || !isSafeWindowsPath(pMod)
        || !isSafeWindowsPath(pWav) || !isSafeWindowsPath(pTxt))
        return false;
    const juce::String spkArg = useSpeaker ? (" --speaker " + spkStr) : juce::String();
    const juce::String cmd = "cmd.exe /d /s /c \"\""
        + pBin + "\" --model \"" + pMod + "\"" + spkArg
        + " --length_scale " + lsStr + " --noise_scale " + nsStr + " --noise_w " + nwStr
        + " --output_file \"" + pWav + "\" < \"" + pTxt + "\"\"";
    started = proc.start(cmd);
#else
    juce::StringArray args;
    args.add("/bin/sh");
    args.add("-c");
    if (useSpeaker)
        args.add("exec \"$1\" --model \"$2\" --speaker \"$3\" --length_scale \"$4\" --noise_scale \"$5\" --noise_w \"$6\" --output_file \"$7\" < \"$8\"");
    else
        args.add("exec \"$1\" --model \"$2\" --length_scale \"$3\" --noise_scale \"$4\" --noise_w \"$5\" --output_file \"$6\" < \"$7\"");
    args.add("_");
    args.add(piperBin.getFullPathName());
    args.add(modelFile.getFullPathName());
    if (useSpeaker)
        args.add(spkStr);
    args.add(lsStr);
    args.add(nsStr);
    args.add(nwStr);
    args.add(wavFile.getFullPathName());
    args.add(txtFile.getFullPathName());
    started = proc.start(args, 0);
#endif

    juce::ignoreUnused(isFrench);
    if (!started)
        return false;

    if (!proc.waitForProcessToFinish(8000))
    {
        proc.kill();
        return false;
    }

    if (proc.getExitCode() != 0 || !loadWavMonoAtRate(wavFile, targetSampleRate, outMono))
        return false;

    // Trim excess silence cleanly while keeping natural attack/tail breathing room
    size_t first = 0;
    while (first < outMono.size() && std::abs(outMono[first]) < 0.004f)
        ++first;
    if (first >= outMono.size())
        return false;

    size_t last = outMono.size() - 1;
    while (last > first && std::abs(outMono[last]) < 0.004f)
        --last;

    const size_t prePad = static_cast<size_t>(targetSampleRate * 0.012);
    const size_t postPad = static_cast<size_t>(targetSampleRate * 0.028);
    const size_t trimStart = (first > prePad) ? (first - prePad) : 0;
    const size_t trimEnd = juce::jmin(outMono.size(), last + 1 + postPad);
    outMono.assign(outMono.begin() + static_cast<std::ptrdiff_t>(trimStart),
                   outMono.begin() + static_cast<std::ptrdiff_t>(trimEnd));

    if (!outMono.empty())
    {
        storePiperMemCache(cacheKey, outMono);
        savePiperDiskCache(diskCacheFile, outMono, targetSampleRate);
    }
    return !outMono.empty();
}

// --- Priority #1 Local Neural TTS: Kokoro-82M ONNX (Apache 2.0) with style blending ---
struct KokoroInstall
{
    juce::File pythonBin;
    juce::File scriptFile;
    juce::File modelFile;
    juce::File voicesFile;
    bool valid() const noexcept
    {
        return pythonBin.existsAsFile() && scriptFile.existsAsFile()
            && modelFile.existsAsFile() && voicesFile.existsAsFile();
    }
};

juce::File getKokoroCacheDir()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("OneShotForge")
        .getChildFile("cache")
        .getChildFile("kokoro");
}

KokoroInstall findLocalKokoroInstall()
{
    KokoroInstall out;
    const auto userDocs = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                              .getChildFile("OneShotForge");
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto envDir = juce::SystemStats::getEnvironmentVariable("ONESHOT_KOKORO_DIR", "");

    juce::Array<juce::File> searchDirs;
    if (envDir.isNotEmpty())
        searchDirs.add(juce::File(envDir));
    searchDirs.add(userDocs.getChildFile("models").getChildFile("kokoro"));
    searchDirs.add(cwd.getChildFile("model").getChildFile("models").getChildFile("kokoro"));
    searchDirs.add(cwd.getChildFile("models").getChildFile("kokoro"));

    for (const auto& dir : searchDirs)
    {
        const auto voices = dir.getChildFile("voices-v1.0.bin");
        if (!voices.existsAsFile())
            continue;
        const auto fullModel = dir.getChildFile("kokoro-v1.0.onnx");
        const auto int8Model = dir.getChildFile("kokoro-v1.0.int8.onnx");
        const auto model = fullModel.existsAsFile() ? fullModel : int8Model;
        if (!model.existsAsFile())
            continue;
        out.modelFile = model;
        out.voicesFile = voices;

        const auto pyHint = dir.getChildFile("python_bin.txt");
        if (pyHint.existsAsFile())
        {
            const auto hintPath = pyHint.loadFileAsString().trim();
            if (hintPath.isNotEmpty() && juce::File(hintPath).existsAsFile())
                out.pythonBin = juce::File(hintPath);
        }
        break;
    }

    if (!out.pythonBin.existsAsFile())
    {
        const juce::Array<juce::File> pyCandidates = {
            cwd.getChildFile("model/.venv_kokoro/bin/python"),
            cwd.getChildFile("model/.venv_tts/bin/python"),
            cwd.getChildFile("model/.venv/bin/python"),
            juce::File("/usr/bin/python3"),
        };
        for (const auto& py : pyCandidates)
            if (py.existsAsFile()) { out.pythonBin = py; break; }
    }

    const juce::Array<juce::File> scriptCandidates = {
        userDocs.getChildFile("scripts").getChildFile("kokoro_synthesize.py"),
        cwd.getChildFile("model/scripts/kokoro_synthesize.py"),
        cwd.getParentDirectory().getChildFile("model/scripts/kokoro_synthesize.py"),
    };
    for (const auto& sc : scriptCandidates)
        if (sc.existsAsFile()) { out.scriptFile = sc; break; }

    return out;
}

bool trySynthesizeWithLocalKokoro(bool isFrench,
                                    bool wantMale,
                                    const juce::String& styleCue,
                                    const juce::String& spoken,
                                    double speed,
                                    uint64_t variationSeed,
                                    double targetSampleRate,
                                    std::vector<float>& outMono)
{
    const auto install = findLocalKokoroInstall();
    if (!install.valid())
        return false;

    const juce::String cleanText = sanitizeSpokenForPiper(spoken);
    if (cleanText.isEmpty())
        return false;

    const juce::String langArg = isFrench ? "fr-fr" : ((styleCue == "british" || styleCue == "cinematic") ? "en-gb" : "en-us");
    const juce::String genderArg = wantMale ? "male" : "female";
    const int seedBucket = static_cast<int>(variationSeed % 6ull);
    const juce::String speedStr(juce::jlimit(0.68, 1.42, speed), 2);

    std::string cacheKey = "kokoro|" + langArg.toStdString()
        + "|" + genderArg.toStdString()
        + "|" + styleCue.toStdString()
        + "|s=" + std::to_string(seedBucket)
        + "|spd=" + speedStr.toStdString()
        + "|txt=" + cleanText.toStdString();

    if (lookupPiperMemCache(cacheKey, outMono))
        return true;

    const uint64_t hash = fnv1a64(cacheKey);
    const juce::File diskCacheFile = getKokoroCacheDir().getChildFile(
        "k_" + juce::String::toHexString(static_cast<juce::int64>(hash)) + ".wav");
    if (loadWavMonoAtRate(diskCacheFile, targetSampleRate, outMono))
    {
        storePiperMemCache(cacheKey, outMono);
        return true;
    }

    const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory);
    const juce::String tag = juce::Uuid().toDashedString();
    const auto txtFile = tempDir.getChildFile("osf_kokoro_" + tag + ".txt");
    const auto wavFile = tempDir.getChildFile("osf_kokoro_" + tag + ".wav");

    struct Cleanup
    {
        juce::File a, b;
        ~Cleanup() { a.deleteFile(); b.deleteFile(); }
    } cleanup { txtFile, wavFile };

    if (!txtFile.replaceWithText(cleanText + "\n", false, false, "\n"))
        return false;

    juce::StringArray args;
    args.add(install.pythonBin.getFullPathName());
    args.add(install.scriptFile.getFullPathName());
    args.add("--model");       args.add(install.modelFile.getFullPathName());
    args.add("--voices");      args.add(install.voicesFile.getFullPathName());
    args.add("--text-file");   args.add(txtFile.getFullPathName());
    args.add("--output");      args.add(wavFile.getFullPathName());
    args.add("--lang");        args.add(langArg);
    args.add("--gender");      args.add(genderArg);
    args.add("--style");       args.add(styleCue);
    args.add("--seed");        args.add(juce::String(seedBucket));
    args.add("--speed");       args.add(speedStr);
    args.add("--sample-rate"); args.add(juce::String(static_cast<int>(std::llround(targetSampleRate))));

    juce::ChildProcess proc;
    if (!proc.start(args, 0))
        return false;
    if (!proc.waitForProcessToFinish(15000))
    {
        proc.kill();
        return false;
    }
    if (proc.getExitCode() != 0 || !loadWavMonoAtRate(wavFile, targetSampleRate, outMono))
        return false;

    if (!outMono.empty())
    {
        storePiperMemCache(cacheKey, outMono);
        savePiperDiskCache(diskCacheFile, outMono, targetSampleRate);
    }
    return !outMono.empty();
}
} // namespace

bool isLocalPiperAvailable(bool isFrench)
{
    return findLocalPiperBinary().existsAsFile() && findLocalPiperModel(isFrench).existsAsFile();
}

void synthesizePhysicalVocal(bool isFrench,
                             const KickDspParams& params,
                             std::vector<float>& out,
                             uint64_t variationSeed,
                             double sampleRate,
                             bool* usedPiperOut)
{
    if (usedPiperOut != nullptr)
        *usedPiperOut = false;

    const juce::String defaultPhrase = isFrench
        ? juce::String::fromUTF8("le g\xc3\xa2teau est un mensonge")
        : juce::String("the cake is a lie");
    const juce::String spoken = params.vocalText.trim().isNotEmpty()
        ? params.vocalText.trim()
        : defaultPhrase;
    const bool isQuestion = spoken.containsChar('?');
    const std::string vp = PromptConditioner::normalizeAsciiLower(params.notes).toStdString();
    auto hasCue = [&vp](const std::vector<const char*>& kws) {
        for (const char* k : kws)
            if (vp.find(k) != std::string::npos) return true;
        return false;
    };

    const bool selectedMale = (params.vocalGender == 1);
    const bool selectedFemale = !selectedMale;
    double baseF0 = selectedFemale ? 228.0 : 108.0;
    double formantScale = selectedFemale ? 1.17 : 0.93;
    double speedMul = 1.0;
    double breathAmt = 0.08 + juce::jlimit(0.0, 1.0, params.transientClickGain) * 0.14;
    double satBoost = 0.0;

    if (hasCue({ "enfant", "child", "kid", "chipmunk", "helium" }))
    {
        baseF0 = 315.0; formantScale = 1.32;
    }
    else if (hasCue({ "demon", "monstre", "monster", "evil", "ogre", "abyss" }))
    {
        baseF0 = 78.0; formantScale = 0.84; satBoost += 0.35;
    }
    else if (hasCue({ "aigu", "high", "sharp", "bright", "clair" }))
    {
        baseF0 = selectedFemale ? 255.0 : 148.0;
        formantScale = selectedFemale ? 1.22 : 1.02;
    }
    else if (hasCue({ "grave", "deep", "baryton", "baritone" }))
    {
        baseF0 = selectedFemale ? 192.0 : 94.0;
        formantScale = selectedFemale ? 1.09 : 0.89;
    }

    // Dedicated pitch-independent formant shifter (vocals only)
    const double userFormantShift = juce::jlimit(-1.0, 1.0, params.vocalFormantShift);
    formantScale *= std::pow(2.0, userFormantShift * 0.45);
    const int melodyMode = juce::jlimit(0, 5, params.vocalMelodyMode);

    if (params.lockedKeyIndex > 0 && params.endFreqHz > 25.0)
    {
        double target = params.endFreqHz;
        const double minHz = (baseF0 > 180.0) ? 185.0 : 90.0;
        while (target < minHz) target *= 2.0;
        while (target > minHz * 2.2) target *= 0.5;
        baseF0 = target;
    }

    const bool robot    = hasCue({ "robot", "vocoder", "cyborg", "android", "mech" });
    const bool whisper  = hasCue({ "whisper", "chuchot", "murmur", "souffl", "breath", "airy", "intime" });
    const bool gritty   = hasCue({ "gritt", "eraill", "rasp", "dirty", "disto", "satur", "harsh", "scream", "shout", "cri", "agressif", "growl" });
    const bool choir    = hasCue({ "choeur", "choir", "chorus", "unison", "harmon", "ethereal", "angel" });
    const bool radio    = hasCue({ "radio", "telephone", "phone", "lofi", "lo-fi", "megaphone", "vintage" });
    const bool autotune = hasCue({ "autotune", "auto-tune", "hyperpop", "trap vocal" });

    if (hasCue({ "lent", "slow", "cinemat", "epic", "dramat", "majest" })) speedMul *= 0.78;
    if (hasCue({ "rapide", "fast", "quick", "speed", "rap", "urgent", "energi" })) speedMul *= 1.28;
    if (whisper) breathAmt = 0.34;
    if (gritty) satBoost += 0.45;
    const double vibratoDepth = hasCue({ "vibrato", "opera", "chante", "sung", "melod", "express", "soul", "diva" })
        ? 0.022 : (robot ? 0.0 : 0.006);

    const double decayPace = 0.85 + juce::jlimit(0.0, 1.0, (2400.0 - params.bodyDecayMs) / 2200.0) * 0.34;
    const double speed = juce::jlimit(0.58, 1.65, speedMul * decayPace);
    const double twoPi = juce::MathConstants<double>::twoPi;

    // 1) Preferred path: 100% local offline Piper ONNX TTS with smart multi-voice selection & studio mastering
    const bool wantFemale = selectedFemale;
    const bool wantMale = selectedMale;
    const bool darkTone = hasCue({ "sombre", "dark", "muffled", "warm", "chaud", "feutr" });
    const bool expressive = hasCue({ "express", "dramat", "epic", "energi", "soul", "opera", "chant", "emo" });

    const auto selectedVoice = selectBestPiperVoice(isFrench, wantMale, wantFemale, variationSeed);
    const double piperLengthScale = juce::jlimit(0.66, 1.38, 0.92 / speed);
    const double piperNoiseScale = robot ? 0.34 : (expressive ? 0.78 : (whisper ? 0.70 : 0.64));
    const double piperNoiseW = robot ? 0.42 : (expressive ? 0.90 : 0.78);

    // Resolve prompt-driven style cue for Kokoro-82M voice blending (all 4 voice categories)
    juce::String kokoroStyle = "default";
    if (whisper)
        kokoroStyle = "whisper";
    else if (hasCue({ "deep", "grave", "baryton", "baritone", "demon", "monstre", "monster", "sub" }))
        kokoroStyle = "deep";
    else if (hasCue({ "british", "uk", "london", "bbc", "royal", "posh" }))
        kokoroStyle = "british";
    else if (hasCue({ "cinemat", "epic", "dramat", "majest", "dark", "sombre", "myst" }))
        kokoroStyle = "cinematic";
    else if (hasCue({ "warm", "chaud", "doux", "soft", "feutr", "soul", "calm" }))
        kokoroStyle = "warm";
    else if (hasCue({ "bright", "clair", "sharp", "aigu", "pop", "sunny" }))
        kokoroStyle = "bright";
    else if (hasCue({ "energi", "punch", "fast", "rap", "hype", "urgent" }))
        kokoroStyle = "energetic";

    // 1) Priority #1: Kokoro-82M ONNX (studio neural voice + style blending + LRU/disk cache)
    //    Priority #2: Local Piper ONNX TTS
    std::vector<float> piperMono;
    bool usedKokoro = false;
    if (trySynthesizeWithLocalKokoro(isFrench, wantMale, kokoroStyle, spoken, speed, variationSeed, sampleRate, piperMono))
    {
        usedKokoro = true;
    }
    if (usedKokoro
        || (selectedVoice.modelFile.existsAsFile()
            && trySynthesizeWithLocalPiper(isFrench, spoken, piperLengthScale, piperNoiseScale, piperNoiseW, selectedVoice, sampleRate, piperMono)))
    {
        // Only apply strong pitch-shift if explicit character cue OR no matching male/female model installed
        double pitchRatio = 1.0;
        if (hasCue({ "demon", "monstre", "monster", "evil", "ogre", "abyss" }))
            pitchRatio = (usedKokoro || selectedVoice.matchedGender) ? 0.78 : 0.68;
        else if (hasCue({ "enfant", "child", "kid", "chipmunk", "helium" }))
            pitchRatio = 1.22;
        else if (!usedKokoro && wantMale && !selectedVoice.matchedGender)
            pitchRatio = 0.86;
        else if (!usedKokoro && wantFemale && !selectedVoice.matchedGender)
            pitchRatio = 1.12;
        else if (hasCue({ "aigu", "high", "sharp", "bright" }) && !wantFemale)
            pitchRatio = 1.09;

        if (std::abs(pitchRatio - 1.0) > 0.01)
            piperMono = resampleMonoHermite(piperMono, pitchRatio);

        // Apply melodic pitch contour / prosody mode (if selected)
        if (melodyMode > 0)
            piperMono = applyMelodicContourToMono(piperMono, melodyMode, sampleRate);

        // Compact overly long internal silence pauses between words for tighter legato flow (Piper only; Kokoro cadence is already natural)
        if (!usedKokoro && piperMono.size() > static_cast<size_t>(sampleRate * 0.25))
        {
            const size_t maxGap = static_cast<size_t>(sampleRate * 0.042);
            const size_t keepEdge = static_cast<size_t>(sampleRate * 0.018);
            const size_t xfade = static_cast<size_t>(sampleRate * 0.010);
            constexpr float silThr = 0.014f;
            std::vector<float> tightened;
            tightened.reserve(piperMono.size());
            size_t idx = 0;
            while (idx < piperMono.size())
            {
                if (std::abs(piperMono[idx]) < silThr)
                {
                    size_t end = idx;
                    while (end < piperMono.size() && std::abs(piperMono[end]) < silThr)
                        ++end;
                    const size_t runLen = end - idx;
                    if (runLen > maxGap && idx > 0 && end < piperMono.size())
                    {
                        for (size_t k = 0; k < keepEdge; ++k)
                            tightened.push_back(piperMono[idx + k]);
                        const size_t startTail = end - keepEdge;
                        for (size_t k = 0; k < keepEdge; ++k)
                        {
                            float v = piperMono[startTail + k];
                            if (k < xfade && tightened.size() >= xfade)
                            {
                                const float a = static_cast<float>(k) / static_cast<float>(xfade);
                                const size_t ti = tightened.size() - xfade + k;
                                tightened[ti] = tightened[ti] * (1.0f - a) + v * a;
                            }
                            else
                            {
                                tightened.push_back(v);
                            }
                        }
                        idx = end;
                        continue;
                    }
                    for (size_t k = idx; k < end; ++k)
                        tightened.push_back(piperMono[k]);
                    idx = end;
                }
                else
                {
                    tightened.push_back(piperMono[idx]);
                    ++idx;
                }
            }
            if (tightened.size() >= static_cast<size_t>(sampleRate * 0.12))
                piperMono.swap(tightened);
        }

        // Apply dedicated pitch-preserving FFT formant shifter (vocals only)
        if (std::abs(userFormantShift) > 0.01)
            applyFormantShiftFFT(piperMono, userFormantShift);

        const double targetDur = juce::jlimit(0.35, 3.6, params.durationMs / 1000.0);
        const size_t targetN = static_cast<size_t>(targetDur * sampleRate);
        const size_t maxN = static_cast<size_t>(3.6 * sampleRate);
        const size_t n = juce::jlimit(targetN, maxN, juce::jmax(targetN, piperMono.size()));
        out.assign(n, 0.0f);

        const size_t srcLen = juce::jmin(n, piperMono.size());
        uint32_t seed = static_cast<uint32_t>(variationSeed * 2654435761u ^ 0x9e3779b9u);
        auto nextRand = [&seed]() -> double {
            seed = seed * 1664525u + 1013904223u;
            return (static_cast<double>(seed) / 2147483648.0) - 1.0;
        };

        if (choir)
        {
            const std::array<double, 3> ratios = { 0.991, 1.0, 1.010 };
            const std::array<float, 3> gains = { 0.36f, 0.58f, 0.36f };
            const std::array<size_t, 3> offsets = { static_cast<size_t>(sampleRate * 0.012), 0, static_cast<size_t>(sampleRate * 0.020) };
            for (size_t v = 0; v < 3; ++v)
            {
                const auto voiceBuf = (v == 1) ? piperMono : resampleMonoHermite(piperMono, ratios[v]);
                const size_t off = offsets[v];
                for (size_t i = 0; i < voiceBuf.size() && i + off < n; ++i)
                    out[i + off] += voiceBuf[i] * gains[v];
            }
        }
        else
        {
            for (size_t i = 0; i < srcLen; ++i)
                out[i] = piperMono[i];
        }

        // Studio vocal de-mud + presence EQ + transparent leveling compressor
        applyStudioVocalMastering(out, sampleRate, radio, gritty, darkTone);

        // Apply voice-character effects (whisper, robot, radio, LP/HP, drive, fades, normalize)
        const double lpCutoff = radio
            ? juce::jlimit(2200.0, 3400.0, params.lowpassCutoffHz)
            : juce::jlimit(1100.0, 16000.0, params.lowpassCutoffHz);
        const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 2.4 + satBoost * 2.1;
        const double normDrive = std::tanh(drive);
        const double lpAlpha = 1.0 - std::exp((-twoPi * lpCutoff) / sampleRate);
        const double hpAlpha = std::exp((-twoPi * (radio ? 380.0 : 55.0)) / sampleRate);
        const size_t combDelay = juce::jmax<size_t>(1, static_cast<size_t>(sampleRate * 0.0045));
        double lpState = 0.0, hpState = 0.0, prevRaw = 0.0, envFollow = 0.0;
        std::vector<double> robotLine(combDelay, 0.0);
        size_t robotPos = 0;
        BiquadBP whisperFlt;
        whisperFlt.update(sampleRate, 2600.0, 1800.0);

        const size_t fadeInN = juce::jmax<size_t>(1, static_cast<size_t>(sampleRate * 0.008));
        const size_t fadeOutN = juce::jmax<size_t>(1, static_cast<size_t>(sampleRate * 0.04));
        float peak = 0.0f;

        for (size_t i = 0; i < n; ++i)
        {
            double s = out[i];
            const double absS = std::abs(s);
            envFollow += (absS - envFollow) * (absS > envFollow ? 0.025 : 0.0025);

            if (whisper)
            {
                // Kokoro already blends soft af_nicole for natural breath; keep overlay ultra-subtle
                const double wBlend = usedKokoro ? 0.14 : 0.30;
                const double vKeep = usedKokoro ? 0.92 : 0.78;
                const double breathGain = juce::jlimit(0.0, 0.38, envFollow * (usedKokoro ? 0.72 : 1.15));
                const double wNoise = whisperFlt.tick(nextRand()) * breathGain;
                s = s * vKeep + wNoise * wBlend;
            }
            if (robot)
            {
                const double t = static_cast<double>(i) / sampleRate;
                const double ring = s * std::sin(twoPi * 112.0 * t);
                const double delayed = robotLine[robotPos];
                robotLine[robotPos] = s + delayed * 0.38;
                robotPos = (robotPos + 1) % combDelay;
                s = s * 0.48 + ring * 0.44 + delayed * 0.28;
            }

            hpState = hpAlpha * (hpState + s - prevRaw);
            prevRaw = s;
            s = hpState;
            lpState += lpAlpha * (s - lpState);
            s = lpState;
            if (drive > 1.05)
                s = std::tanh(s * drive) / normDrive;

            const double fadeIn = juce::jmin(1.0, static_cast<double>(i) / static_cast<double>(fadeInN));
            const double fadeOut = juce::jmin(1.0, static_cast<double>(n - 1 - i) / static_cast<double>(fadeOutN));
            s *= fadeIn * fadeOut;
            out[i] = static_cast<float>(s);
            peak = juce::jmax(peak, std::abs(out[i]));
        }

        if (peak > 1e-5f)
        {
            const float g = 0.90f / peak;
            for (auto& v : out) v *= g;
        }
        if (usedPiperOut != nullptr)
            *usedPiperOut = true;
        return;
    }

    // 2) Seamless offline fallback: built-in G2P + 3-formant glottal engine
    const auto seq = textToPhonemes(spoken, isFrench);

    struct Seg { const PhonemeDef* def; double startSec; double endSec; };
    std::vector<Seg> segs;
    segs.reserve(seq.size());
    double cursor = 0.035;
    for (size_t i = 0; i < seq.size(); ++i)
    {
        const auto& def = lookupPhoneme(seq[i]);
        const bool isLastVowel = def.isVowel && i + 2 >= seq.size();
        const double dur = (def.durMs / 1000.0) * (isLastVowel ? 1.28 : 1.0) / speed;
        segs.push_back({ &def, cursor, cursor + dur });
        cursor += dur;
    }

    const double targetDur = juce::jlimit(0.35, 3.6, params.durationMs / 1000.0);
    const double naturalLen = cursor + 0.14;
    const double timeFit = (naturalLen > targetDur) ? (targetDur / naturalLen) : 1.0;
    if (timeFit < 1.0)
    {
        for (auto& s : segs) { s.startSec *= timeFit; s.endSec *= timeFit; }
    }

    const double totalSec = juce::jlimit(0.35, 3.6, juce::jmax(naturalLen * timeFit, targetDur));
    const size_t n = static_cast<size_t>(totalSec * sampleRate);
    out.assign(n, 0.0f);

    const std::vector<double> voices = choir ? std::vector<double>{ -0.011, 0.0, 0.012 } : std::vector<double>{ 0.0 };
    uint32_t seed = static_cast<uint32_t>(variationSeed * 2654435761u ^ 0x9e3779b9u);
    auto nextRand = [&seed]() -> double {
        seed = seed * 1664525u + 1013904223u;
        return (static_cast<double>(seed) / 2147483648.0) - 1.0;
    };

    const double pi = juce::MathConstants<double>::pi;

    for (size_t vIdx = 0; vIdx < voices.size(); ++vIdx)
    {
        const double detune = 1.0 + voices[vIdx];
        const double voiceGain = choir ? (vIdx == 1 ? 0.56 : 0.38) : 1.0;
        const double fScale = formantScale * (1.0 + voices[vIdx] * 0.25);

        BiquadBP flt1, flt2, flt3, noiseFlt, chestFlt;
        flt1.update(sampleRate, 500.0, 80.0);
        flt2.update(sampleRate, 1500.0, 110.0);
        flt3.update(sampleRate, 2500.0, 150.0);
        noiseFlt.update(sampleRate, 3200.0, 1400.0);
        chestFlt.update(sampleRate, juce::jmax(90.0, baseF0 * 1.1), 130.0);

        double phase = static_cast<double>(vIdx) * 0.31;
        double curF1 = 500.0, curF2 = 1500.0, curF3 = 2500.0;
        double curBw1 = 80.0, curBw2 = 110.0, curBw3 = 150.0;
        double curVoiced = 0.0, curNoise = 0.0, curAmp = 0.0;
        size_t segIdx = 0;

        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / sampleRate;
            while (segIdx + 1 < segs.size() && t > segs[segIdx].endSec)
                ++segIdx;

            const auto& seg = segs[segIdx];
            const auto& d = *seg.def;
            const bool inSpeech = t >= seg.startSec && t <= seg.endSec && !d.isPause;
            const double segLen = juce::jmax(0.008, seg.endSec - seg.startSec);
            const double localU = juce::jlimit(0.0, 1.0, (t - seg.startSec) / segLen);

            double tF1 = d.f1 * fScale, tF2 = d.f2 * fScale, tF3 = d.f3 * fScale;
            if (d.f1End > 0.0 && d.f2End > 0.0)
            {
                const double g = juce::jlimit(0.0, 1.0, (localU - 0.16) / 0.72);
                const double gs = g * g * (3.0 - 2.0 * g);
                tF1 = (d.f1 + (d.f1End - d.f1) * gs) * fScale;
                tF2 = (d.f2 + (d.f2End - d.f2) * gs) * fScale;
                tF3 = (d.f3 + ((d.f3End > 0.0 ? d.f3End : d.f3) - d.f3) * gs) * fScale;
            }

            const PhonemeDef* prevDef = (segIdx > 0) ? segs[segIdx - 1].def : nullptr;
            const PhonemeDef* nextDef = (segIdx + 1 < segs.size()) ? segs[segIdx + 1].def : nullptr;
            const bool prevIsBreak = !prevDef || prevDef->isPause || (prevDef->plosive && !prevDef->voiced);
            const bool nextIsBreak = !nextDef || nextDef->isPause || (nextDef->plosive && !nextDef->voiced);
            const double inFloor  = prevIsBreak ? 0.08 : ((d.voiced && prevDef->voiced) ? 0.80 : 0.46);
            const double outFloor = nextIsBreak ? 0.08 : ((d.voiced && nextDef->voiced) ? 0.80 : 0.46);

            constexpr double smooth = 0.0031;
            curF1 += (tF1 - curF1) * smooth;
            curF2 += (tF2 - curF2) * smooth;
            curF3 += (tF3 - curF3) * smooth;
            curBw1 += (d.bw1 - curBw1) * smooth;
            curBw2 += (d.bw2 - curBw2) * smooth;
            curBw3 += (d.bw3 - curBw3) * smooth;

            double tAmp = 0.0, tVoiced = 0.0, tNoise = 0.0;
            if (inSpeech)
            {
                if (d.plosive)
                {
                    if (localU < 0.24)
                    {
                        tAmp = d.voiced ? 0.28 : 0.08;
                        tVoiced = d.voiced ? 0.45 : 0.0;
                    }
                    else
                    {
                        const double burstU = (localU - 0.24) / 0.76;
                        const double burstEnv = std::exp(-burstU * 6.0);
                        tAmp = d.amp * (0.58 + 0.78 * burstEnv);
                        tVoiced = d.voiced ? 0.65 : 0.0;
                        tNoise = d.noiseGain * (0.28 + 1.1 * burstEnv);
                    }
                }
                else
                {
                    const double envIn = inFloor + (1.0 - inFloor) * juce::jmin(1.0, localU / 0.16);
                    const double envOut = outFloor + (1.0 - outFloor) * juce::jmin(1.0, (1.0 - localU) / 0.18);
                    tAmp = d.amp * juce::jmin(envIn, envOut);
                    // Retain soft tonal core in whisper mode so speech stays intimate and intelligible
                    tVoiced = d.voiced ? (whisper ? 0.42 : 1.0) : 0.0;
                    tNoise = d.noiseGain + (d.voiced ? breathAmt * (d.isVowel ? 0.20 : 0.10) : 0.0);
                    if (whisper && d.isVowel)
                        tNoise = juce::jmax(tNoise, 0.26);
                }
            }
            else if (d.isPause && d.durMs <= 30.0 && prevDef && nextDef && !prevDef->isPause && !nextDef->isPause)
            {
                // Gentle micro-liaison across short inter-word boundary instead of dead silence drop
                tAmp = (prevDef->voiced && nextDef->voiced) ? 0.22 : 0.04;
                tVoiced = (prevDef->voiced && nextDef->voiced) ? (whisper ? 0.25 : 0.55) : 0.0;
            }

            const double envSmooth = d.plosive ? 0.028 : 0.0062;
            curAmp += (tAmp - curAmp) * envSmooth;
            curVoiced += (tVoiced - curVoiced) * 0.010;
            curNoise += (tNoise - curNoise) * 0.014;

            if ((i & 31u) == 0u)
            {
                flt1.update(sampleRate, curF1, curBw1);
                flt2.update(sampleRate, curF2, curBw2);
                flt3.update(sampleRate, curF3, curBw3);
                const double nf = (d.noiseGain > 0.0) ? d.noiseFreq : (d.isVowel ? curF2 : 3400.0);
                noiseFlt.update(sampleRate, nf, juce::jmax(120.0, nf / d.noiseQ));
            }

            const double sentU = juce::jlimit(0.0, 1.0, t / juce::jmax(0.2, naturalLen * timeFit));
            const double wn = nextRand();
            double f0 = baseF0 * detune;
            if (!robot)
            {
                const double decl = 1.08 - 0.18 * sentU;
                const double arch = std::sin(sentU * pi) * 0.07;
                const double qLift = (isQuestion && sentU > 0.72) ? (sentU - 0.72) * 0.95 : 0.0;
                const double stress = d.isVowel ? std::sin(localU * pi) * 0.045 : 0.0;
                const double vib = std::sin(twoPi * 5.4 * t) * vibratoDepth;
                const double jitter = 1.0 + wn * 0.0028;
                const double melodyMul = melodyMode > 0 ? std::pow(2.0, evaluateMelodySemitones(melodyMode, sentU, t) / 12.0) : 1.0;
                f0 *= (decl + arch + qLift + stress + vib) * jitter * melodyMul;
            }
            if (autotune || melodyMode == 4)
            {
                const double midi = 69.0 + 12.0 * std::log2(juce::jmax(40.0, f0) / 440.0);
                f0 = 440.0 * std::pow(2.0, (std::round(midi) - 69.0) / 12.0);
            }

            phase += f0 / sampleRate;
            if (phase >= 1.0) phase -= 1.0;

            double glottal = 0.0;
            if (robot)
            {
                glottal = (phase < 0.35 ? 1.0 - phase * 2.4 : -0.35 + (phase - 0.35) * 0.45) * 0.95;
            }
            else
            {
                constexpr double openEnd = 0.62;
                if (phase < openEnd)
                {
                    const double u = phase / openEnd;
                    glottal = std::sin(u * pi) * (0.65 + 0.35 * u);
                }
                else
                {
                    const double u = (phase - openEnd) / (1.0 - openEnd);
                    glottal = -0.38 * std::exp(-u * 6.5);
                }
                // Subtle natural shimmer prevents static buzzing in fallback vowels
                glottal *= (1.0 + wn * 0.025);
                if (gritty) glottal = std::tanh(glottal * 2.4);
            }

            const double exc = glottal * curVoiced + wn * (whisper ? 0.22 * (0.35 + curVoiced) : breathAmt * 0.30 * curVoiced);
            const double voicedOut = flt1.tick(exc) * 1.08 + flt2.tick(exc) * 0.78 + flt3.tick(exc) * 0.46
                + (d.isNasal ? chestFlt.tick(exc) * 0.38 : 0.0);
            const double consOut = noiseFlt.tick(wn) * curNoise * 0.92;

            double s = (voicedOut + consOut) * curAmp * voiceGain;
            if (robot)
                s = s * 0.78 + s * std::sin(twoPi * (f0 * 0.5) * t) * 0.34;
            out[i] += static_cast<float>(s);
        }
    }

    // Apply the same de-mud / presence EQ + soft vocal compressor to the fallback voice
    applyStudioVocalMastering(out, sampleRate, radio, gritty, darkTone);

    const double lpCutoff = radio
        ? juce::jlimit(2200.0, 3400.0, params.lowpassCutoffHz)
        : juce::jlimit(950.0, 12500.0, params.lowpassCutoffHz);
    const double drive = 1.0 + juce::jlimit(0.0, 1.0, params.driveAmount) * 2.8 + satBoost * 2.2;
    const double normDrive = std::tanh(drive);
    const double subWarmth = juce::jlimit(0.0, 1.0, params.subHarmonicBoost) * 0.25;
    const double lpAlpha = 1.0 - std::exp((-twoPi * lpCutoff) / sampleRate);
    const double hpAlpha = std::exp((-twoPi * (radio ? 380.0 : 65.0)) / sampleRate);
    double lpState = 0.0, hpState = 0.0, prevRaw = 0.0;
    float peak = 0.0f;

    const size_t fadeInN = juce::jmax<size_t>(1, static_cast<size_t>(sampleRate * 0.008));
    const size_t fadeOutN = juce::jmax<size_t>(1, static_cast<size_t>(sampleRate * 0.04));

    for (size_t i = 0; i < n; ++i)
    {
        double s = out[i] * (1.0 + subWarmth * 0.22);
        hpState = hpAlpha * (hpState + s - prevRaw);
        prevRaw = s;
        s = hpState;
        lpState += lpAlpha * (s - lpState);
        s = lpState;
        if (drive > 1.05) s = std::tanh(s * drive) / normDrive;

        const double fadeIn = juce::jmin(1.0, static_cast<double>(i) / static_cast<double>(fadeInN));
        const double fadeOut = juce::jmin(1.0, static_cast<double>(n - 1 - i) / static_cast<double>(fadeOutN));
        s *= fadeIn * fadeOut;
        out[i] = static_cast<float>(s);
        peak = juce::jmax(peak, std::abs(out[i]));
    }

    if (peak > 1e-5f)
    {
        const float g = 0.88f / peak;
        for (auto& v : out) v *= g;
    }
}
