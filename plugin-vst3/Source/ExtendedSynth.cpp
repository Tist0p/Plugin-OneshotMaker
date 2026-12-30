#include "ExtendedSynth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace ExtendedSynth
{
namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
constexpr double kPi    = 3.14159265358979323846;

inline double clampD(double v, double lo, double hi) noexcept
{
    return std::max(lo, std::min(hi, v));
}

inline float clampF(float v, float lo, float hi) noexcept
{
    return std::max(lo, std::min(hi, v));
}

juce::String normalizeAscii(const juce::String& input)
{
    juce::String s = input.toLowerCase();
    juce::String out;
    out.preallocateBytes(static_cast<size_t>(s.getNumBytesAsUTF8() + 4));
    for (int i = 0; i < s.length(); ++i)
    {
        const juce::juce_wchar c = s[i];
        switch (c)
        {
            case 0x00E0: case 0x00E1: case 0x00E2: case 0x00E3: case 0x00E4: case 0x00E5: out << 'a'; break;
            case 0x00E7: out << 'c'; break;
            case 0x00E8: case 0x00E9: case 0x00EA: case 0x00EB: out << 'e'; break;
            case 0x00EC: case 0x00ED: case 0x00EE: case 0x00EF: out << 'i'; break;
            case 0x00F1: out << 'n'; break;
            case 0x00F2: case 0x00F3: case 0x00F4: case 0x00F5: case 0x00F6: out << 'o'; break;
            case 0x00F9: case 0x00FA: case 0x00FB: case 0x00FC: out << 'u'; break;
            case 0x00FD: case 0x00FF: out << 'y'; break;
            default: out << c; break;
        }
    }
    return out;
}

uint32_t fnvHash(const juce::String& s) noexcept
{
    uint32_t h = 2166136261u;
    const auto* bytes = reinterpret_cast<const uint8_t*>(s.toRawUTF8());
    const size_t len = s.getNumBytesAsUTF8();
    for (size_t i = 0; i < len; ++i)
    {
        h ^= static_cast<uint32_t>(bytes[i]);
        h *= 16777619u;
    }
    return h;
}

struct Rng
{
    uint32_t s;
    explicit Rng(uint32_t seed) noexcept : s(seed != 0u ? seed : 1u) {}

    /** Uniform [-1, 1] */
    double bi() noexcept
    {
        s = s * 1664525u + 1013904223u;
        return (static_cast<double>(s) / 4294967295.0) * 2.0 - 1.0;
    }

    /** Uniform [0, 1] */
    double uni() noexcept
    {
        return (bi() + 1.0) * 0.5;
    }
};

struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    double sr = 44100.0;

    explicit Biquad(double sampleRate) noexcept : sr(sampleRate) {}

    void setBP(double fc, double q) noexcept
    {
        const double f = clampD(fc, 25.0, sr * 0.44);
        const double w0 = (kTwoPi * f) / sr;
        const double alpha = std::sin(w0) / (2.0 * std::max(0.25, q));
        const double a0 = 1.0 + alpha;
        b0 = alpha / a0; b1 = 0.0; b2 = -alpha / a0;
        a1 = (-2.0 * std::cos(w0)) / a0; a2 = (1.0 - alpha) / a0;
    }

    void setLP(double fc, double q = 0.707) noexcept
    {
        const double f = clampD(fc, 25.0, sr * 0.44);
        const double w0 = (kTwoPi * f) / sr;
        const double c = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * std::max(0.25, q));
        const double a0 = 1.0 + alpha;
        b0 = (1.0 - c) * 0.5 / a0; b1 = (1.0 - c) / a0; b2 = (1.0 - c) * 0.5 / a0;
        a1 = (-2.0 * c) / a0; a2 = (1.0 - alpha) / a0;
    }

    void setHP(double fc, double q = 0.707) noexcept
    {
        const double f = clampD(fc, 15.0, sr * 0.44);
        const double w0 = (kTwoPi * f) / sr;
        const double c = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * std::max(0.25, q));
        const double a0 = 1.0 + alpha;
        b0 = (1.0 + c) * 0.5 / a0; b1 = -(1.0 + c) / a0; b2 = (1.0 + c) * 0.5 / a0;
        a1 = (-2.0 * c) / a0; a2 = (1.0 - alpha) / a0;
    }

    void setNotch(double fc, double q = 2.0) noexcept
    {
        const double f = clampD(fc, 30.0, sr * 0.44);
        const double w0 = (kTwoPi * f) / sr;
        const double c = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * std::max(0.25, q));
        const double a0 = 1.0 + alpha;
        b0 = 1.0 / a0; b1 = (-2.0 * c) / a0; b2 = 1.0 / a0;
        a1 = (-2.0 * c) / a0; a2 = (1.0 - alpha) / a0;
    }

    double tick(double x) noexcept
    {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x;
        y2 = y1; y1 = std::isfinite(y) ? y : 0.0;
        return y1;
    }
};

inline double softClip(double x, double amt) noexcept
{
    if (amt <= 0.02)
        return x;
    const double k = 1.0 + amt * 6.5;
    return std::tanh(x * k) / std::max(0.15, std::tanh(k));
}

bool hasAny(const juce::String& haystack, std::initializer_list<const char*> needles)
{
    for (const char* w : needles)
    {
        if (haystack.contains(w))
            return true;
    }
    return false;
}

void applySimpleRoom(std::vector<float>& outL, std::vector<float>& outR, double sr, double wet, double size, Rng& rng)
{
    if (wet <= 0.005 || outL.empty())
        return;

    const size_t n = outL.size();
    const std::array<double, 6> baseMs { 11.3, 17.9, 25.1, 34.7, 47.3, 61.1 };
    std::array<std::vector<double>, 6> bufsL;
    std::array<std::vector<double>, 6> bufsR;
    std::array<size_t, 6> idxL { 0, 0, 0, 0, 0, 0 };
    std::array<size_t, 6> idxR { 0, 0, 0, 0, 0, 0 };

    const double clampedSize = clampD(size, 0.4, 2.2);
    for (size_t k = 0; k < 6; ++k)
    {
        const double ms = baseMs[k] * clampedSize * (0.94 + 0.12 * rng.uni());
        bufsL[k].assign(static_cast<size_t>(std::max(32.0, std::floor((ms * sr) / 1000.0))), 0.0);
        bufsR[k].assign(static_cast<size_t>(std::max(32.0, std::floor(((ms + 2.1) * sr) / 1000.0))), 0.0);
    }

    const double fb = clampD(0.28 + size * 0.24, 0.2, 0.72);
    double dampL = 0.0, dampR = 0.0;

    for (size_t i = 0; i < n; ++i)
    {
        const double inL = static_cast<double>(outL[i]);
        const double inR = static_cast<double>(outR[i]);
        double accL = 0.0, accR = 0.0;
        for (size_t k = 0; k < 6; ++k)
        {
            const double yL = bufsL[k][idxL[k]];
            const double yR = bufsR[k][idxR[k]];
            const double sgn = (k % 2 == 0) ? 1.0 : -1.0;
            accL += yL * sgn;
            accR += yR * sgn;
            bufsL[k][idxL[k]] = inL * 0.35 + yR * fb * 0.5 + yL * fb * 0.42;
            bufsR[k][idxR[k]] = inR * 0.35 + yL * fb * 0.5 + yR * fb * 0.42;
            idxL[k] = (idxL[k] + 1) % bufsL[k].size();
            idxR[k] = (idxR[k] + 1) % bufsR[k].size();
        }
        dampL = dampL * 0.45 + accL * 0.22;
        dampR = dampR * 0.45 + accR * 0.22;
        outL[i] = static_cast<float>(inL * (1.0 - wet * 0.35) + dampL * wet);
        outR[i] = static_cast<float>(inR * (1.0 - wet * 0.35) + dampR * wet);
    }
}

} // namespace

bool isExtendedSound(int soundType) noexcept
{
    return soundType >= 24 && soundType <= 59;
}

juce::String getStatusLabel(int soundType)
{
    switch (soundType)
    {
        case 24: return "Synthèse DSP stéréo Clap";
        case 25: return "Synthèse DSP stéréo Shaker";
        case 26: return "Synthèse DSP stéréo Crash";
        case 27: return "Synthèse DSP stéréo Ride";
        case 28: return "Synthèse DSP stéréo Cowbell";
        case 29: return "Synthèse DSP 808 Sub";
        case 30: return "Synthèse DSP 808 Spinz";
        case 31: return "Synthèse DSP stéréo Reese Bass";
        case 32: return "Synthèse DSP Contrebasse";
        case 33: return "Synthèse DSP stéréo FM Growl Bass";
        case 34: return "Synthèse DSP Koto";
        case 35: return "Synthèse DSP Banjo";
        case 36: return "Synthèse DSP Violoncelle";
        case 37: return "Synthèse DSP Saxophone";
        case 38: return "Synthèse DSP Flûte de pan";
        case 39: return "Synthèse DSP Ocarina";
        case 40: return "Synthèse DSP stéréo Rhodes";
        case 41: return "Synthèse DSP Marimba";
        case 42: return "Synthèse DSP stéréo Vibraphone";
        case 43: return "Synthèse DSP stéréo Vocal Chop / Choir";
        case 44: return "Synthèse VFX stéréo Downlifter / Fall";
        case 45: return "Synthèse VFX stéréo Impact / Boom";
        case 46: return "Synthèse VFX Sub Drop";
        case 47: return "Synthèse VFX stéréo Whoosh";
        case 48: return "Synthèse VFX stéréo Braam";
        case 49: return "Synthèse VFX stéréo Glitch / Stutter";
        case 50: return "Synthèse VFX Laser / Zap";
        case 51: return "Synthèse VFX Tape Stop";
        case 52: return "Synthèse VFX stéréo Vinyl Crackle";
        case 53: return "Synthèse VFX stéréo Ambience / Drone";
        case 54: return "Synthèse VFX stéréo Alarm / Siren";
        case 55: return "Synthèse VFX stéréo Radio Static";
        case 56: return "Synthèse VFX Camera Shutter";
        case 57: return "Synthèse VFX Heartbeat";
        case 58: return "Synthèse VFX stéréo Thunder / Storm";
        case 59: return "Synthèse VFX stéréo Rain / Water Drop";
        default: return "Synthèse DSP locale";
    }
}

bool renderStereo(int soundType,
                  const KickDspParams& params,
                  const juce::String& prompt,
                  uint64_t variationSeed,
                  double sampleRate,
                  std::vector<float>& outL,
                  std::vector<float>& outR)
{
    if (!isExtendedSound(soundType))
        return false;

    const double sr = std::max(8000.0, sampleRate);
    const juce::String q = normalizeAscii(prompt + " " + params.notes);
    const uint32_t promptHash = fnvHash(q + ":" + juce::String(soundType));
    const uint32_t seedMix = static_cast<uint32_t>((variationSeed * 2654435761ull) & 0xFFFFFFFFu)
                           ^ promptHash
                           ^ static_cast<uint32_t>(std::max(0, params.durationMs) * 37);
    Rng rng(seedMix);
    const double vA = rng.bi();
    const double vB = rng.bi();
    const double vC = rng.bi();

    const double durationSec = clampD(static_cast<double>(params.durationMs) / 1000.0, 0.15, 3.6);
    const size_t n = static_cast<size_t>(std::max(64.0, std::floor(durationSec * sr)));
    outL.assign(n, 0.0f);
    outR.assign(n, 0.0f);

    const double fSub = clampD(static_cast<double>(params.endFreqHz), 32.7, 78.0);
    const double click = clampD(static_cast<double>(params.transientClickGain), 0.0, 1.0);
    const double harm = clampD(static_cast<double>(params.subHarmonicBoost), 0.0, 1.0);
    const double drive = clampD(static_cast<double>(params.driveAmount), 0.0, 1.0);
    const double bodySec = clampD(static_cast<double>(params.bodyDecayMs) / 1000.0, 0.06, 3.2);
    const double toneHz = clampD(static_cast<double>(params.transientToneHz), 650.0, 6500.0);
    const double lpHz = clampD(static_cast<double>(params.lowpassCutoffHz), 280.0, 14000.0);
    const double punchNorm = clampD(static_cast<double>(params.punchBoostDb) / 9.0, 0.0, 1.0);

    auto pickArch = [&](int count) -> int {
        return static_cast<int>((static_cast<uint32_t>(variationSeed & 0xFFFFFFFFu) + (promptHash >> 4)) % static_cast<uint32_t>(count));
    };
    auto noteHz = [&](double oct) -> double {
        return fSub * std::pow(2.0, oct) * (1.0 + 0.0025 * vA);
    };

    double roomWet = 0.0;
    double roomSize = 1.0;

    switch (soundType)
    {
        case 24: // Clap
        {
            int arch = pickArch(5);
            if (hasAny(q, { "808", "trap", "sec", "serre", "tight" })) arch = 0;
            else if (hasAny(q, { "crowd", "foule", "stadium", "hall", "large", "reverb", "enorme" })) arch = 1;
            else if (hasAny(q, { "909", "club", "house", "punch", "vintage" })) arch = 2;
            else if (hasAny(q, { "acoustique", "naturel", "organique", "main", "bois", "studio", "room" })) arch = 3;
            else if (hasAny(q, { "indus", "metal", "disto", "agressif", "gate", "raw", "hard" })) arch = 4;

            const int layers = (arch == 1) ? 9 : (arch == 3) ? 5 : (arch == 4) ? 4 : (3 + static_cast<int>(std::round(harm * 3.0)));
            const double spreadMs = (arch == 1) ? 42.0 : (arch == 3) ? 24.0 : (arch == 0) ? (11.0 + params.pitchDecayMs * 0.08) : (14.0 + params.pitchDecayMs * 0.14);
            Biquad bpL(sr), bpR(sr);
            const double center = clampD(arch == 4 ? 1950.0 : arch == 0 ? 1350.0 : (1200.0 + (toneHz - 1800.0) * 0.45), 750.0, 3800.0);
            bpL.setBP(center * (1.0 + 0.06 * vA), arch == 4 ? 2.4 : arch == 3 ? 1.05 : 1.35);
            bpR.setBP(center * (1.0 - 0.06 * vB), arch == 4 ? 2.4 : arch == 3 ? 1.05 : 1.35);

            std::vector<double> offsets(static_cast<size_t>(layers), 0.0);
            for (int k = 0; k < layers; ++k)
                offsets[static_cast<size_t>(k)] = (k == 0 ? 0.0 : (k * spreadMs) / layers + rng.uni() * 4.5) / 1000.0;
            const double tailTau = clampD(bodySec * (arch == 1 ? 0.85 : arch == 0 ? 0.24 : arch == 4 ? 0.36 : 0.42), 0.035, 0.55);

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                double envL = 0.0, envR = 0.0;
                for (int k = 0; k < layers; ++k)
                {
                    const double dt = t - offsets[static_cast<size_t>(k)];
                    if (dt < 0.0) continue;
                    const bool isLast = (k == layers - 1);
                    const double tau = isLast ? tailTau : (arch == 1 ? 0.018 : 0.0085);
                    const double amp = isLast ? 0.95 : (0.62 + 0.32 * rng.uni());
                    const double pan = layers > 1 ? (static_cast<double>(k) / (layers - 1)) * 2.0 - 1.0 : 0.0;
                    const double width = arch == 1 ? 0.88 : arch == 0 ? 0.28 : 0.55;
                    const double e = std::exp(-dt / tau) * amp;
                    envL += e * (1.0 - pan * width * 0.45);
                    envR += e * (1.0 + pan * width * 0.45);
                }
                if (params.tailShape == TailShape::Gated && t > bodySec * 0.55)
                {
                    const double g = std::exp(-(t - bodySec * 0.55) / 0.006);
                    envL *= g; envR *= g;
                }
                const double sL = bpL.tick(rng.bi()) * envL;
                const double sR = bpR.tick(rng.bi()) * envR;
                const double snap = t < 0.012 ? std::sin(kTwoPi * (arch == 4 ? 420.0 : 185.0) * t) * std::exp(-t / 0.003) * (0.28 + click * 0.38) : 0.0;
                const double metal = arch == 4 ? std::sin(kTwoPi * 612.0 * t) * std::sin(kTwoPi * 947.0 * t) * std::exp(-t / 0.09) * 0.42 : 0.0;
                outL[i] = static_cast<float>(sL + snap + metal);
                outR[i] = static_cast<float>(sR + snap + metal);
            }
            roomWet = arch == 1 ? 0.56 : arch == 3 ? 0.28 : arch == 2 ? 0.16 : 0.08;
            roomSize = arch == 1 ? 1.85 : arch == 3 ? 0.85 : 1.0;
            break;
        }
        case 25: // Shaker
        {
            int arch = pickArch(5);
            if (hasAny(q, { "maraca", "latin", "chaud", "bois", "warm" })) arch = 1;
            else if (hasAny(q, { "cabasa", "metal", "metallique", "precis", "sharp" })) arch = 2;
            else if (hasAny(q, { "double", "house", "groove", "accent", "rapide", "trap" })) arch = 3;
            else if (hasAny(q, { "graine", "seed", "rattle", "organique", "tambourin" })) arch = 4;
            else if (hasAny(q, { "oeuf", "egg", "doux", "feutre", "intime", "lo-fi", "lofi" })) arch = 0;

            Biquad hpL(sr), hpR(sr), bpL(sr), bpR(sr);
            const double fBase = arch == 2 ? 6200.0 : arch == 1 ? 3800.0 : arch == 0 ? 4800.0 : 5200.0;
            hpL.setHP(arch == 1 ? 1900.0 : 3200.0); hpR.setHP(arch == 1 ? 1900.0 : 3200.0);
            bpL.setBP(clampD(fBase + (toneHz - 4000.0) * 0.5, 2200.0, 10500.0), arch == 2 ? 2.1 : 1.1);
            bpR.setBP(clampD(fBase * 1.06 + (toneHz - 4000.0) * 0.5, 2200.0, 10500.0), arch == 2 ? 2.1 : 1.1);

            std::vector<double> peaks;
            peaks.push_back(0.0);
            if (arch == 3) peaks.push_back(0.048 + 0.025 * rng.uni());

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                double env = 0.0;
                for (size_t p = 0; p < peaks.size(); ++p)
                {
                    const double dt = t - peaks[p];
                    if (dt < 0.0) continue;
                    const double atk = std::max(0.008, (arch == 2 ? 0.012 : arch == 3 ? 0.018 : 0.028) * (0.7 + (1.0 - click) * 0.7));
                    const double dec = std::max(0.022, bodySec * (arch == 3 ? 0.34 : 0.58));
                    const double e = dt < atk ? std::pow(dt / atk, 1.4) : std::exp(-(dt - atk) / dec);
                    env += e * (p == 0 ? 1.0 : 0.68);
                }
                const double beadDens = arch == 4 ? 0.09 : arch == 2 ? 0.16 : 0.03;
                const double beadL = rng.uni() < beadDens ? (0.4 + 0.9 * rng.uni()) : 0.25;
                const double beadR = rng.uni() < beadDens ? (0.4 + 0.9 * rng.uni()) : 0.25;
                const double wL = rng.bi() * (arch == 4 || arch == 2 ? beadL : 1.0);
                const double wR = rng.bi() * (arch == 4 || arch == 2 ? beadR : 1.0);
                outL[i] = static_cast<float>((bpL.tick(hpL.tick(wL)) * 0.85 + wL * 0.12 * click) * env);
                outR[i] = static_cast<float>((bpR.tick(hpR.tick(wR)) * 0.85 + wR * 0.12 * click) * env);
            }
            roomWet = (arch == 1 || arch == 4) ? 0.14 : 0.06;
            roomSize = 0.65;
            break;
        }
        case 26: // Crash
        case 27: // Ride
        {
            const bool isCrash = (soundType == 26);
            int arch = pickArch(5);
            if (hasAny(q, { "dark", "sombre", "jazz", "vintage", "chaud", "warm" })) arch = 1;
            else if (hasAny(q, { "china", "trash", "sizzle", "rivet", "agressif", "sale", "crunch" })) arch = 2;
            else if (hasAny(q, { "splash", "court", "sec", "bell", "cloche", "lourd", "heavy", "ping" })) arch = 3;
            else if (hasAny(q, { "909", "club", "techno", "electro", "electronique" })) arch = 4;
            else if (hasAny(q, { "brillant", "bright", "bronze", "acoustique", "studio" })) arch = 0;

            const std::array<double, 9> rTrash { 1.0, 1.29, 1.61, 1.97, 2.38, 2.86, 3.41, 4.19, 5.13 };
            const std::array<double, 9> rStd   { 1.0, 1.342, 1.618, 2.04, 2.66, 3.21, 3.89, 4.71, 5.83 };
            const auto& ratios = (arch == 2) ? rTrash : rStd;

            const double baseM = (isCrash ? 270.0 : 340.0) * (arch == 1 ? 0.82 : arch == 3 ? 1.18 : 1.0) * (1.0 + 0.04 * vA);
            std::array<double, 9> phL {}, phR {};
            for (size_t k = 0; k < 9; ++k) { phL[k] = rng.uni() * kTwoPi; phR[k] = rng.uni() * kTwoPi; }
            Biquad hp(sr);
            hp.setHP(isCrash ? (arch == 1 ? 1200.0 : 1850.0) : (arch == 1 ? 1400.0 : 2400.0));
            const double washTau = isCrash
                ? clampD(bodySec * (arch == 3 ? 0.34 : arch == 1 ? 0.72 : 0.92), 0.14, 2.6)
                : clampD(bodySec * (arch == 1 ? 0.86 : 0.62), 0.18, 1.9);
            double prevL = 0.0, prevR = 0.0;

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double fmD = (isCrash ? 0.85 : 0.45) * (arch == 2 ? 1.7 : 1.0) * std::exp(-t / (isCrash ? 0.32 : 0.12));
                double mL = 0.0, mR = 0.0;
                for (size_t k = 0; k < 9; ++k)
                {
                    const double dk = static_cast<double>(k);
                    phL[k] += (kTwoPi * baseM * ratios[k] * (1.0 + 0.008 * dk * (vB * 0.5))) / sr;
                    phR[k] += (kTwoPi * baseM * ratios[k] * (1.003 + 0.009 * dk * (vC * 0.5))) / sr;
                    const double w = 1.0 / (1.0 + 0.16 * dk);
                    mL += std::sin(phL[k] + fmD * prevL * (k % 2 == 0 ? 1.0 : -0.8)) * w;
                    mR += std::sin(phR[k] + fmD * prevR * (k % 2 == 0 ? -0.8 : 1.0)) * w;
                }
                prevL = mL / 4.2; prevR = mR / 4.2;
                const double shimmer = 1.0 + 0.08 * std::sin(kTwoPi * (isCrash ? 4.4 : 3.2) * t + vA);
                const double washEnv = std::exp(-t / washTau) * (t < 0.004 ? t / 0.004 : 1.0) * shimmer;
                const double sizzle = (!isCrash && arch == 2 && rng.uni() < 0.08) ? 1.65 : 1.0;
                const double stickPing = !isCrash
                    ? std::exp(-t / (arch == 3 ? 0.16 : 0.08)) * (std::sin(kTwoPi * (arch == 3 ? 1180.0 : 2860.0) * t) * 0.55 + std::sin(kTwoPi * (arch == 3 ? 2390.0 : 4120.0) * t) * 0.35) * (0.45 + click * 0.75)
                    : std::exp(-t / 0.015) * (rng.bi() * 0.55 + std::sin(kTwoPi * 3200.0 * t) * 0.25) * (0.4 + click * 0.6);
                const double airL = hp.tick(rng.bi()) * (arch == 4 ? 0.85 : 0.55) * sizzle;
                const double airR = rng.bi() * 0.38 * sizzle;
                const double cMix = arch == 4 ? 0.22 : (0.58 + harm * 0.24);
                outL[i] = static_cast<float>((prevL * cMix + airL) * washEnv + stickPing);
                outR[i] = static_cast<float>((prevR * cMix + airR) * washEnv + stickPing * 0.94);
            }
            roomWet = arch == 1 ? 0.32 : 0.18;
            roomSize = 1.45;
            break;
        }
        case 28: // Cowbell
        {
            int arch = pickArch(5);
            if (hasAny(q, { "phonk", "disto", "sature", "agressif", "drift", "memphis" })) arch = 1;
            else if (hasAny(q, { "latin", "salsa", "acoustique", "chaud", "mambo" })) arch = 2;
            else if (hasAny(q, { "grave", "lourd", "sombre", "indus", "low", "deep" })) arch = 3;
            else if (hasAny(q, { "aigu", "brillant", "bright", "claqu", "court", "high" })) arch = 4;
            else if (hasAny(q, { "808", "trap", "classic", "sec" })) arch = 0;

            const double pitchBase = arch == 3 ? 380.0 : arch == 4 ? 710.0 : arch == 2 ? 495.0 : 540.0;
            const double f1 = pitchBase * (1.0 + 0.04 * vA) * (fSub / 55.0);
            const double f2 = f1 * (arch == 2 ? 1.38 : 1.481);
            Biquad bp(sr); bp.setBP(f1 * 1.45, arch == 1 ? 1.6 : 1.25);
            double p1 = 0.0, p2 = 0.0, p3 = 0.0;
            const double tau = clampD(bodySec * (arch == 2 ? 0.72 : arch == 1 ? 0.56 : 0.42), 0.05, 0.55);

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double drop = 1.0 + (arch == 2 ? 0.035 : 0.012) * std::exp(-t / 0.018);
                p1 += (kTwoPi * f1 * drop) / sr;
                p2 += (kTwoPi * f2 * drop) / sr;
                p3 += (kTwoPi * f1 * 2.71 * drop) / sr;
                double osc = 0.0;
                if (arch == 2)
                    osc = std::sin(p1) * 0.55 + std::sin(p2) * 0.42 + std::sin(p3) * 0.25 * std::exp(-t / 0.08);
                else
                    osc = (std::sin(p1) >= 0.0 ? 1.0 : -1.0) * 0.52 + (std::sin(p2) >= 0.0 ? 1.0 : -1.0) * 0.48 + (arch == 1 ? std::sin(p3) * 0.28 : 0.0);
                const double mallet = t < 0.008 ? std::exp(-t / 0.0018) * rng.bi() * (0.35 + click * 0.55) : 0.0;
                const double env = (t < 0.001 ? t / 0.001 : 1.0) * (0.72 * std::exp(-t / tau) + 0.28 * std::exp(-t / 0.025));
                const double drv = arch == 1 ? std::max(0.68, drive) : drive;
                const double s = softClip(bp.tick(osc * 1.15) * env + mallet, drv * 0.9);
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * (1.0 - 0.06 * std::sin(kTwoPi * 3.1 * t)));
            }
            roomWet = arch == 2 ? 0.22 : 0.10;
            break;
        }
        case 29: // 808 Sub
        case 30: // 808 Spinz
        {
            const bool isSpinz = (soundType == 30);
            int arch = pickArch(5);
            if (hasAny(q, { "glide", "drill", "slide", "uk", "descend" })) arch = 2;
            else if (hasAny(q, { "disto", "rage", "clip", "agressif", "overdrive", "monstr" })) arch = 3;
            else if (hasAny(q, { "court", "short", "sec", "tight", "punch" })) arch = 4;
            else if (hasAny(q, { "tape", "chaud", "warm", "sature", "analog", "vintage" })) arch = 1;
            else if (hasAny(q, { "pur", "clean", "propre", "sinus", "profond" })) arch = 0;

            double phase = 0.0;
            Biquad lp(sr); lp.setLP(clampD(lpHz * (isSpinz ? 1.2 : 0.72), 140.0, 3800.0), 0.75);
            const double startHz = isSpinz ? std::max(fSub * 3.8, 175.0) : std::max(fSub * 2.2, 105.0);
            const double pitchTau = clampD((params.pitchDecayMs / 1000.0) * (isSpinz ? 0.62 : 0.95), 0.012, 0.14);
            const double decayTau = clampD(bodySec * (arch == 4 ? 0.42 : 1.05), 0.12, 2.2);

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double glideMul = arch == 2 ? (1.0 + 0.52 * std::exp(-t / 0.11) - 0.18 * u * u) : 1.0;
                const double hz = (fSub + (startHz - fSub) * std::exp(-t / pitchTau)) * glideMul;
                phase += (kTwoPi * std::max(24.0, hz)) / sr;
                double osc = std::sin(phase)
                           + std::sin(phase * 2.0 + 0.15) * (isSpinz ? 0.28 + harm * 0.22 : 0.14 + harm * 0.28)
                           + (isSpinz ? std::sin(phase * 3.0) * (0.14 + harm * 0.16) : 0.0);
                if (arch == 3) osc = std::tanh(osc * (3.2 + drive * 4.5)) * 0.92;
                else if (arch == 1) osc = std::tanh(osc * (1.55 + drive * 1.4));
                const double knock = t < 0.018
                    ? std::exp(-t / (isSpinz ? 0.0042 : 0.0028)) * (std::sin(kTwoPi * (isSpinz ? 280.0 : 155.0) * t) * 0.6 + rng.bi() * 0.4) * (isSpinz ? 0.42 + click * 0.42 : click * 0.28)
                    : 0.0;
                const double env = (t < 0.0012 ? t / 0.0012 : 1.0)
                                 * (params.tailShape == TailShape::Gated && u > 0.85 ? std::exp(-(u - 0.85) / 0.03) : std::exp(-t / decayTau));
                const float s = static_cast<float>(lp.tick(osc * env + knock));
                outL[i] = s; outR[i] = s;
            }
            break;
        }
        case 31: // Reese Bass
        {
            int arch = pickArch(5);
            if (hasAny(q, { "neuro", "agressif", "phaser", "notch", "disto", "mordant" })) arch = 1;
            else if (hasAny(q, { "ukg", "garage", "chaud", "warm", "doux", "soft" })) arch = 2;
            else if (hasAny(q, { "cinema", "abyss", "lent", "massif", "epique", "epic" })) arch = 3;
            else if (hasAny(q, { "vocal", "formant", "wobble", "dubstep", "talk" })) arch = 4;
            else if (hasAny(q, { "dnb", "sombre", "dark", "stereo", "large" })) arch = 0;

            constexpr size_t V = 7;
            std::array<double, V> phL {}, phR {};
            const std::array<double, V> dets { -0.022, -0.013, -0.006, 0.0, 0.006, 0.013, 0.022 };
            Biquad lpL(sr), lpR(sr), notch(sr);
            double subPh = 0.0;
            const double lfoRate = arch == 4 ? (3.8 + punchNorm * 4.5) : arch == 1 ? (1.8 + punchNorm * 2.4) : arch == 3 ? 0.45 : (1.05 + (params.pitchDecayMs / 160.0) * 1.8);

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double lfo = 0.5 + 0.5 * std::sin(kTwoPi * lfoRate * t + vA * kPi);
                const double drift = 1.0 + 0.004 * std::sin(kTwoPi * 0.65 * t);
                const double spread = (arch == 2 ? 0.55 : arch == 1 ? 1.35 : 0.95) * (0.65 + harm * 0.75);
                double sL = 0.0, sR = 0.0;
                for (size_t k = 0; k < V; ++k)
                {
                    phL[k] += (fSub * drift * (1.0 + dets[k] * spread * (k % 2 == 0 ? 1.0 : 0.7))) / sr;
                    phR[k] += (fSub * drift * (1.0 - dets[k] * spread * (k % 2 == 0 ? 0.85 : 1.05))) / sr;
                    if (phL[k] >= 1.0) phL[k] -= 1.0;
                    if (phR[k] >= 1.0) phR[k] -= 1.0;
                    const double wL = arch == 2 ? (phL[k] < 0.5 ? 0.7 : -0.7) * 0.35 + (2.0 * phL[k] - 1.0) * 0.65 : (2.0 * phL[k] - 1.0);
                    const double wR = arch == 2 ? (phR[k] < 0.5 ? 0.7 : -0.7) * 0.35 + (2.0 * phR[k] - 1.0) * 0.65 : (2.0 * phR[k] - 1.0);
                    sL += wL; sR += wR;
                }
                sL /= static_cast<double>(V);
                sR /= static_cast<double>(V);
                subPh += (kTwoPi * fSub * drift) / sr;
                const double sub = std::sin(subPh) * (0.48 + harm * 0.25);

                if (i % 16 == 0)
                {
                    const double fc = arch == 4 ? (260.0 + lfo * 1850.0) : arch == 2 ? (180.0 + lfo * std::min(1200.0, lpHz * 0.7)) : (220.0 + lfo * std::min(3400.0, lpHz * 1.15));
                    lpL.setLP(fc, arch == 1 || arch == 4 ? 3.8 : 1.4);
                    lpR.setLP(fc * 1.04, arch == 1 || arch == 4 ? 3.8 : 1.4);
                    if (arch == 1) notch.setNotch(380.0 + lfo * 1650.0, 2.8);
                }
                double oL = softClip(lpL.tick(sL), drive * 0.85);
                double oR = softClip(lpR.tick(sR), drive * 0.85);
                if (arch == 1) { oL = notch.tick(oL); oR = notch.tick(oR); }
                const double env = (t < 0.014 ? t / 0.014 : 1.0) * (u > 0.86 ? (1.0 - u) / 0.14 : 1.0);
                outL[i] = static_cast<float>((oL * 0.78 + sub) * env);
                outR[i] = static_cast<float>((oR * 0.78 + sub) * env);
            }
            break;
        }
        case 32: // Upright Bass (Contrebasse)
        {
            int arch = pickArch(5);
            if (hasAny(q, { "slap", "rockabilly", "claqu", "funk" })) arch = 1;
            else if (hasAny(q, { "archet", "arco", "bow", "cinema", "sombre", "dark" })) arch = 2;
            else if (hasAny(q, { "lofi", "lo-fi", "boom", "bap", "feutre", "vintage" })) arch = 3;
            else if (hasAny(q, { "sec", "tight", "court", "studio", "precis" })) arch = 4;
            else if (hasAny(q, { "jazz", "pizz", "chaud", "warm", "bois" })) arch = 0;

            const double f0 = noteHz(0.0);
            const size_t delayLen = static_cast<size_t>(clampD(std::round(sr / f0), 40.0, 2400.0));
            std::vector<double> ring(delayLen, 0.0);
            double lp0 = 0.0;
            for (size_t k = 0; k < delayLen; ++k)
            {
                lp0 = lp0 * (arch == 3 ? 0.78 : 0.60) + rng.bi() * (arch == 3 ? 0.22 : 0.40);
                ring[k] = lp0 * std::sin((kPi * static_cast<double>(k)) / static_cast<double>(delayLen));
            }
            size_t idx = 0;
            double lpLoop = 0.0, arcoPh = 0.0;
            const double fb = arch == 4 ? 0.985 : arch == 3 ? 0.991 : 0.995;

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                double core = 0.0;
                if (arch == 2)
                {
                    const double vib = 1.0 + (t > 0.14 ? 0.0045 : 0.0) * std::sin(kTwoPi * 4.8 * t);
                    arcoPh += (f0 * vib) / sr; if (arcoPh >= 1.0) arcoPh -= 1.0;
                    core = ((2.0 * arcoPh - 1.0) * 0.55 + std::sin(kTwoPi * arcoPh) * 0.45) * (t < 0.09 ? t / 0.09 : 1.0) * std::exp(-t / std::max(0.28, bodySec));
                }
                else
                {
                    const double cur = ring[idx];
                    const double nxt = ring[(idx + 1) % delayLen];
                    lpLoop = lpLoop * 0.52 + (cur * 0.65 + nxt * 0.35) * 0.48;
                    ring[idx] = lpLoop * fb;
                    idx = (idx + 1) % delayLen;
                    core = cur * 1.4;
                }
                const double body = std::sin(kTwoPi * f0 * 2.0 * t) * std::exp(-t / 0.18) * 0.22
                                  + std::sin(kTwoPi * 108.0 * t) * std::exp(-t / 0.14) * (0.28 + harm * 0.25);
                const double slap = (arch == 1 && t < 0.014)
                    ? std::exp(-t / 0.0028) * (rng.bi() * 0.72 + std::sin(kTwoPi * 1950.0 * t) * 0.45) * (0.65 + click * 0.5)
                    : (t < 0.016 ? std::exp(-t / 0.0045) * rng.bi() * (0.14 + click * 0.22) : 0.0);
                const double env = t < 0.002 ? t / 0.002 : 1.0;
                const double s = softClip((core + body + slap) * env, drive * 0.45);
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * 0.985);
            }
            roomWet = arch == 2 ? 0.26 : 0.14;
            roomSize = 1.1;
            break;
        }
        case 33: // FM Growl Bass
        {
            int arch = pickArch(5);
            if (hasAny(q, { "house", "court", "sec", "punch", "club" })) arch = 1;
            else if (hasAny(q, { "wobble", "neuro", "rapide", "cyber" })) arch = 2;
            else if (hasAny(q, { "alien", "liquide", "liquid", "psy", "scifi", "sci-fi" })) arch = 3;
            else if (hasAny(q, { "indus", "brickwall", "sombre", "crush", "ecrase", "raw" })) arch = 4;
            else if (hasAny(q, { "dubstep", "yoi", "voyelle", "monstr", "growl" })) arch = 0;

            double pC = 0.0, pM1 = 0.0, pM2 = 0.0, pSub = 0.0;
            Biquad f1(sr), f2(sr);
            const double wobRate = arch == 2 ? (5.2 + punchNorm * 4.5) : arch == 1 ? 1.8 : (2.3 + (params.pitchDecayMs / 160.0) * 3.0);
            const double mRatio = arch == 3 ? 2.718 : arch == 4 ? 1.414 : arch == 1 ? 3.0 : 2.0;

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double lfo = 0.5 - 0.5 * std::cos(kTwoPi * wobRate * t);
                const double pitchBend = arch == 1 ? (1.0 + 0.35 * std::exp(-t / 0.03)) : (1.0 + 0.08 * std::sin(kTwoPi * 1.4 * t));
                const double hz = fSub * pitchBend;
                pC += (kTwoPi * hz) / sr;
                pM1 += (kTwoPi * hz * mRatio) / sr;
                pM2 += (kTwoPi * hz * (mRatio * 2.0 + 0.03)) / sr;
                pSub += (kTwoPi * fSub) / sr;

                const double idx1 = (1.6 + harm * 3.8) * (arch == 1 ? std::exp(-t / 0.14) : (0.35 + 0.85 * lfo));
                const double idx2 = (0.6 + click * 2.2) * (0.25 + 0.75 * lfo);
                const double raw = std::sin(pC + std::sin(pM1 + std::sin(pM2) * idx2) * idx1) * 0.78 + std::sin(pSub) * 0.45;
                if (i % 16 == 0)
                {
                    f1.setBP(arch == 0 ? 320.0 + lfo * 620.0 : 240.0 + lfo * 950.0, 2.8 + punchNorm * 2.2);
                    f2.setBP(arch == 0 ? 950.0 + (1.0 - lfo) * 1650.0 : 1200.0 + lfo * 2400.0, 3.2 + punchNorm * 2.2);
                }
                const double vowel = f1.tick(raw) * 1.45 + f2.tick(raw) * 1.15;
                const double crushed = arch == 4 ? (std::round(vowel * 12.0) / 12.0) : vowel;
                const double env = (t < 0.002 ? t / 0.002 : 1.0) * (u > 0.88 ? (1.0 - u) / 0.12 : 1.0) * (arch == 1 ? std::exp(-t / std::max(0.12, bodySec * 0.58)) : 1.0);
                const double s = softClip((crushed * 0.82 + std::sin(pSub) * 0.32) * env, std::max(0.55, drive));
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * (1.0 - 0.12 * lfo) + ((arch == 2 || arch == 3) ? std::sin(pM1) * 0.09 * env : 0.0));
            }
            break;
        }
        case 34: // Koto
        case 35: // Banjo
        {
            const bool isKoto = (soundType == 34);
            int arch = pickArch(5);
            if (hasAny(q, { "sombre", "dark", "trap", "melancol", "outlaw" })) arch = 1;
            else if (hasAny(q, { "brillant", "bright", "cristal", "electric", "twang" })) arch = 2;
            else if (hasAny(q, { "lofi", "lo-fi", "vintage", "feutre", "poussiere" })) arch = 3;
            else if (hasAny(q, { "tremolo", "court", "staccato", "sec", "percussif", "drama" })) arch = 4;
            else arch = 0;

            const double f0 = noteHz(isKoto ? 2.0 : 3.0);
            const double delayBase = sr / f0;
            const size_t bufSz = static_cast<size_t>(clampD(std::ceil(delayBase) + 32.0, 64.0, 2048.0));
            std::vector<double> ring(bufSz, 0.0);
            const size_t initLen = std::min(bufSz - 1, static_cast<size_t>(std::max(8.0, std::floor(delayBase))));
            double lp0 = 0.0;
            for (size_t k = 0; k < initLen; ++k)
            {
                lp0 = lp0 * (arch == 3 ? 0.65 : 0.25) + rng.bi() * (arch == 3 ? 0.35 : 0.75);
                ring[k] = lp0;
            }
            const size_t pickPos = std::max<size_t>(2, static_cast<size_t>(initLen * (isKoto ? 0.14 : 0.10)));
            std::vector<double> cp = ring;
            for (size_t k = 0; k < initLen; ++k)
                ring[k] = cp[k] - 0.55 * cp[(k + pickPos) % initLen];

            size_t wIdx = 0;
            double lpL = 0.0;
            const double fb = isKoto ? (arch == 4 ? 0.992 : 0.9965) : (arch == 4 ? 0.980 : 0.989);
            const double damp = isKoto ? 0.24 : 0.32;
            Biquad bpBody(sr); bpBody.setBP(isKoto ? 420.0 : 780.0, isKoto ? 1.8 : 2.6);

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double bend = isKoto
                    ? ((arch == 0 || arch == 1) ? 1.0 + 0.055 * std::pow(clampD((t - 0.16) / 0.35, 0.0, 1.0), 1.6) * (vA >= 0.0 ? 1.0 : -0.6) : 1.0 + 0.02 * std::exp(-t / 0.04))
                    : (1.0 + 0.032 * std::exp(-t / 0.022));
                const double curDelay = clampD(delayBase / bend, 12.0, static_cast<double>(bufSz - 2));
                double rp = static_cast<double>(wIdx) - curDelay;
                while (rp < 0.0) rp += static_cast<double>(bufSz);
                const size_t i0 = static_cast<size_t>(rp) % bufSz;
                const double frac = rp - std::floor(rp);
                const double delayed = ring[i0] * (1.0 - frac) + ring[(i0 + 1) % bufSz] * frac;
                lpL = lpL * damp + delayed * (1.0 - damp);
                const double trem = (isKoto && arch == 4) ? (0.62 + 0.38 * std::abs(std::sin(kTwoPi * 11.5 * t))) : 1.0;
                ring[wIdx] = lpL * fb;
                wIdx = (wIdx + 1) % bufSz;
                const double plectrum = t < 0.011 ? std::exp(-t / 0.0022) * (rng.bi() * 0.65 + std::sin(kTwoPi * (isKoto ? 3600.0 : 4400.0) * t) * 0.55) * (0.55 + click * 0.55) : 0.0;
                const double head = !isKoto
                    ? std::sin(kTwoPi * 365.0 * t) * std::exp(-t / 0.045) * (0.28 + harm * 0.25)
                    : std::sin(kTwoPi * 240.0 * t) * std::exp(-t / 0.09) * (0.22 + harm * 0.25);
                const double s = softClip((delayed * 1.15 + bpBody.tick(delayed) * 0.55 + head + plectrum) * trem * std::exp(-t / std::max(0.14, bodySec * 1.1)), drive * 0.55);
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * (1.0 - 0.05 * std::sin(kTwoPi * 2.1 * t)));
            }
            roomWet = arch == 1 ? 0.34 : isKoto ? 0.22 : 0.14;
            roomSize = arch == 1 ? 1.55 : 0.95;
            break;
        }
        case 36: // Cello (Violoncelle)
        {
            int arch = pickArch(5);
            if (hasAny(q, { "pizz", "pizzicato", "sec", "doigt" })) arch = 1;
            else if (hasAny(q, { "spicc", "sautill", "nerveux", "court", "stacc" })) arch = 2;
            else if (hasAny(q, { "intime", "chaud", "warm", "doux", "solo", "melancol" })) arch = 3;
            else if (hasAny(q, { "drone", "massif", "grave", "sombre", "dark", "puissant" })) arch = 4;
            else arch = 0;

            const double f0 = noteHz(1.0);
            Biquad bp1(sr), bp2(sr);
            bp1.setBP(210.0, 2.2); bp2.setBP(580.0, 1.8);
            double p1 = 0.0, p2 = 0.0, p3 = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double vib = arch == 1 ? 1.0 : 1.0 + (t > 0.16 ? std::min(1.0, (t - 0.16) / 0.22) : 0.0) * (0.0065 + harm * 0.004) * std::sin(kTwoPi * (4.9 + 0.4 * vA) * t);
                p1 += (f0 * vib) / sr; if (p1 >= 1.0) p1 -= 1.0;
                p2 += (f0 * 1.003 * vib) / sr; if (p2 >= 1.0) p2 -= 1.0;
                p3 += (f0 * 0.5 * vib) / sr; if (p3 >= 1.0) p3 -= 1.0;
                const double saw = (2.0 * p1 - 1.0) * 0.52 + (2.0 * p2 - 1.0) * 0.36 + std::sin(kTwoPi * p3) * (arch == 4 ? 0.55 : 0.18);
                const double rosin = ((arch == 0 || arch == 2 || arch == 4) && t < 0.12) ? rng.bi() * std::exp(-t / 0.04) * (0.14 + click * 0.18) : 0.0;
                const double wood = bp1.tick(saw + rosin) * 0.95 + bp2.tick(saw) * 0.72;
                double env = 1.0;
                if (arch == 1) env = (t < 0.002 ? t / 0.002 : 1.0) * std::exp(-t / std::max(0.08, bodySec * 0.38));
                else if (arch == 2) env = (t < 0.012 ? t / 0.012 : 1.0) * std::exp(-t / std::max(0.06, bodySec * 0.24));
                else env = (t < 0.12 ? 0.5 - 0.5 * std::cos((kPi * t) / 0.12) : 1.0) * std::exp(-t / std::max(0.32, bodySec * 1.35));
                const double s = softClip((wood * 0.72 + saw * 0.28) * env, drive * 0.48);
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * 0.96 + wood * env * 0.08 * (vB >= 0.0 ? 1.0 : -1.0));
            }
            roomWet = arch == 4 ? 0.38 : 0.24;
            roomSize = 1.4;
            break;
        }
        case 37: // Saxophone
        {
            int arch = pickArch(5);
            if (hasAny(q, { "alto", "funk", "brillant", "bright", "punch" })) arch = 1;
            else if (hasAny(q, { "baryton", "baritone", "growl", "grave", "sombre", "rauque", "sature" })) arch = 2;
            else if (hasAny(q, { "soprano", "aerien", "doux", "soft", "lo-fi", "nocturne" })) arch = 3;
            else if (hasAny(q, { "club", "house", "sec", "stacc", "court", "riff" })) arch = 4;
            else arch = 0;

            const double f0 = noteHz(arch == 2 ? 1.0 : arch == 3 ? 3.0 : 2.0);
            double ph = 0.0, gPh = 0.0;
            Biquad lp(sr), bp(sr);
            bp.setBP(arch == 2 ? 620.0 : arch == 3 ? 1650.0 : 1050.0, 2.0);
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double scoop = 1.0 - (arch == 4 ? 0.04 : 0.025) * std::exp(-t / 0.032);
                const double vib = 1.0 + (t > 0.14 ? std::min(1.0, (t - 0.14) / 0.2) : 0.0) * 0.0055 * std::sin(kTwoPi * 5.2 * t);
                ph += (kTwoPi * f0 * scoop * vib) / sr;
                gPh += (kTwoPi * 72.0) / sr;
                const double growlMod = arch == 2 ? (1.0 + 0.42 * std::sin(gPh)) : 1.0;
                double reed = std::sin(ph) * 0.58 + std::sin(ph * 2.0) * 0.34 + std::sin(ph * 3.0) * 0.26 + std::sin(ph * 4.0) * 0.12 + std::sin(ph * 5.0) * 0.09;
                reed = std::tanh(reed * (1.25 + drive * 1.9 + (arch == 2 ? 1.1 : 0.0))) * growlMod;
                const double breath = rng.bi() * (0.045 + click * 0.09) * (t < 0.04 ? 1.6 : 0.7);
                if (i % 16 == 0) lp.setLP(clampD(lpHz * (0.45 + 0.5 * std::exp(-t / 0.32)), 700.0, 8200.0), 1.0);
                const double atkT = arch == 4 ? 0.01 : 0.036;
                const double env = (t < atkT ? t / atkT : 1.0) * std::exp(-t / std::max(0.12, bodySec * (arch == 4 ? 0.42 : 1.18)));
                const double s = (lp.tick(reed) * 0.7 + bp.tick(reed + breath) * 0.55) * env;
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * 0.96);
            }
            roomWet = arch == 3 ? 0.28 : 0.18;
            roomSize = 1.15;
            break;
        }
        case 38: // Pan Flute
        case 39: // Ocarina
        {
            const bool isPan = (soundType == 38);
            int arch = pickArch(5);
            if (hasAny(q, { "ethere", "mystique", "reverb", "espace", "space" })) arch = 1;
            else if (hasAny(q, { "lo-fi", "lofi", "feutre", "doux", "intime" })) arch = 2;
            else if (hasAny(q, { "vif", "stacc", "court", "rapide", "retro", "jeu", "brillant" })) arch = 3;
            else if (hasAny(q, { "grave", "bois", "profond", "sombre", "cinema" })) arch = 4;
            else arch = 0;

            const double f0 = noteHz(arch == 4 ? 2.0 : 3.0);
            Biquad bpAir(sr), bpChiff(sr);
            bpAir.setBP(f0 * (isPan ? 2.0 : 1.05), isPan ? 3.2 : 5.5);
            bpChiff.setBP(f0 * 2.9, 2.2);
            double ph = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double scoop = 1.0 - (isPan ? 0.022 : 0.014) * std::exp(-t / 0.038);
                const double vib = 1.0 + (t > 0.12 ? std::min(1.0, (t - 0.12) / 0.22) : 0.0) * (isPan ? 0.004 : 0.006) * std::sin(kTwoPi * 5.0 * t);
                ph += (kTwoPi * f0 * scoop * vib) / sr;
                const double w = rng.bi();
                const double air = bpAir.tick(w) * (isPan ? 0.22 + click * 0.28 : 0.08 + click * 0.1);
                const double chiff = t < 0.055 ? bpChiff.tick(w) * std::exp(-t / 0.018) * (isPan ? 0.72 : 0.28) * (0.5 + click * 0.6) : 0.0;
                const double tone = isPan
                    ? std::sin(ph) * 0.84 + std::sin(ph * 3.0) * (0.14 + harm * 0.14) + std::sin(ph * 2.0) * 0.05
                    : std::sin(ph) * 0.96 + std::sin(ph * 2.0) * (0.04 + harm * 0.08);
                const double atkT = arch == 3 ? 0.016 : 0.048;
                const double env = (t < atkT ? t / atkT : 1.0) * std::exp(-t / std::max(0.14, bodySec * (arch == 3 ? 0.45 : 1.2)));
                const double s = softClip(tone * env + air * env + chiff, drive * 0.22);
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * (1.0 - 0.04 * std::sin(kTwoPi * 2.2 * t)));
            }
            roomWet = arch == 1 ? 0.42 : 0.22;
            roomSize = arch == 1 ? 1.65 : 1.05;
            break;
        }
        case 40: // Rhodes
        {
            int arch = pickArch(5);
            if (hasAny(q, { "gospel", "bell", "cloche", "brillant", "cristal" })) arch = 1;
            else if (hasAny(q, { "funk", "overdrive", "disto", "bark", "mordant", "nerveux" })) arch = 2;
            else if (hasAny(q, { "lofi", "lo-fi", "tape", "vinyl", "feutre", "vintage" })) arch = 3;
            else if (hasAny(q, { "phaser", "psychedel", "large", "stereo", "spatial" })) arch = 4;
            else arch = 0;

            const double f0 = noteHz(2.0);
            const std::vector<double> notes = (arch == 0 || arch == 4) ? std::vector<double>{ 1.0, 1.189, 1.498, 1.782 } : std::vector<double>{ 1.0 };
            std::vector<double> phases(notes.size(), 0.0);
            Biquad phNotch(sr);
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double wow = arch == 3 ? (1.0 + 0.005 * std::sin(kTwoPi * 1.9 * t)) : 1.0;
                double sum = 0.0;
                for (size_t k = 0; k < notes.size(); ++k)
                {
                    phases[k] += (kTwoPi * f0 * notes[k] * wow) / sr;
                    const double p = phases[k];
                    const double tine = std::sin(p * 7.0 + std::sin(p) * 0.4) * std::exp(-t / (arch == 1 ? 0.28 : 0.11)) * (arch == 1 ? 0.55 : 0.28 + click * 0.35);
                    const double body = std::sin(p) * std::exp(-t / std::max(0.25, bodySec * 1.15)) + std::sin(p * 2.0) * (0.14 + harm * 0.18) * std::exp(-t / 0.32);
                    sum += (body + tine) / static_cast<double>(notes.size());
                }
                const double tremL = 0.72 + 0.28 * std::sin(kTwoPi * (arch == 4 ? 1.8 : 4.2) * t);
                const double tremR = 0.72 + 0.28 * std::sin(kTwoPi * (arch == 4 ? 1.8 : 4.2) * t + kPi);
                const double drv = arch == 2 ? std::max(0.52, drive) : drive * 0.55;
                double sL = softClip(sum * tremL, drv);
                double sR = softClip(sum * tremR, drv);
                if (arch == 4)
                {
                    if (i % 16 == 0) phNotch.setNotch(520.0 + 950.0 * (0.5 + 0.5 * std::sin(kTwoPi * 0.75 * t)), 1.8);
                    sL = phNotch.tick(sL);
                }
                const double atk = t < 0.002 ? t / 0.002 : 1.0;
                outL[i] = static_cast<float>(sL * atk);
                outR[i] = static_cast<float>(sR * atk);
            }
            roomWet = (arch == 1 || arch == 4) ? 0.28 : 0.16;
            roomSize = 1.15;
            break;
        }
        case 41: // Marimba
        case 42: // Vibraphone
        {
            const bool isVib = (soundType == 42);
            int arch = pickArch(5);
            if (hasAny(q, { "xylophone", "dur", "brillant", "cristal", "celeste", "pop" })) arch = 1;
            else if (hasAny(q, { "grave", "sombre", "africain", "dark", "lo-fi", "nocturne" })) arch = 2;
            else if (hasAny(q, { "archet", "bow", "ethere", "mystique", "reve" })) arch = 3;
            else if (hasAny(q, { "court", "sec", "percussif", "punch" })) arch = 4;
            else arch = 0;

            const double f0 = noteHz(isVib ? 3.0 : 2.0);
            const std::array<double, 3> partials = isVib ? std::array<double, 3>{ 1.0, 4.0, 9.86 } : std::array<double, 3>{ 1.0, 3.98, 9.2 };
            const std::array<double, 3> pAmps = isVib ? std::array<double, 3>{ 0.85, 0.28, 0.12 } : std::array<double, 3>{ 0.88, 0.32 + click * 0.22, 0.14 };
            const std::array<double, 3> pDecs = isVib ? std::array<double, 3>{ 1.25, 0.42, 0.18 } : std::array<double, 3>{ 0.46, 0.12, 0.04 };
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                double sum = 0.0;
                for (size_t k = 0; k < 3; ++k)
                    sum += std::sin(kTwoPi * f0 * partials[k] * t) * pAmps[k] * std::exp(-t / std::max(0.02, bodySec * pDecs[k] * (arch == 4 ? 0.55 : 1.0)));
                const double mallet = (t < 0.01 && arch != 3)
                    ? std::exp(-t / (arch == 1 ? 0.0014 : 0.0028)) * (rng.bi() * 0.45 + std::sin(kTwoPi * (isVib ? 1900.0 : 1200.0) * t) * 0.55) * (0.35 + click * 0.55)
                    : 0.0;
                const double motor = isVib ? (0.76 + 0.24 * std::sin(kTwoPi * (arch == 2 ? 2.6 : 5.4) * t)) : 1.0;
                const double atk = (isVib && arch == 3) ? (t < 0.18 ? 0.5 - 0.5 * std::cos((kPi * t) / 0.18) : 1.0) : (t < 0.001 ? t / 0.001 : 1.0);
                const double s = softClip((sum * motor + mallet) * atk, drive * 0.3);
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * (isVib ? (0.85 + 0.15 * std::cos(kTwoPi * 4.2 * t)) : 1.0));
            }
            roomWet = isVib ? 0.30 : 0.16;
            roomSize = isVib ? 1.40 : 0.85;
            break;
        }
        case 43: // Vocal Chop / Choir (playable formant/choir synth)
        {
            int arch = pickArch(6);
            if (hasAny(q, { "aah", "angel", "choeur", "choir", "lumineu", "celeste" })) arch = 0;
            else if (hasAny(q, { "trap", "ooh", "bend", "glide", "moderne", "pitch" })) arch = 1;
            else if (hasAny(q, { "cathedrale", "uuh", "sombre", "dark", "grave", "cinema" })) arch = 2;
            else if (hasAny(q, { "stutter", "glitch", "chop", "eeh", "edm", "rapide" })) arch = 3;
            else if (hasAny(q, { "soul", "warm", "chaud", "lofi", "lo-fi", "oh" })) arch = 4;
            else if (hasAny(q, { "robot", "vocoder", "cyber", "metal", "android" })) arch = 5;

            const std::array<std::array<double, 3>, 6> vowels {{
                { 780.0, 1260.0, 2600.0 },
                { 390.0, 820.0, 2400.0 },
                { 320.0, 740.0, 2250.0 },
                { 420.0, 2150.0, 2850.0 },
                { 540.0, 960.0, 2450.0 },
                { 610.0, 1650.0, 2550.0 }
            }};
            const auto& v = vowels[static_cast<size_t>(arch)];
            const double f0 = noteHz(arch == 2 ? 2.0 : 3.0);
            const std::array<double, 3> chord = (arch == 0 || arch == 2) ? std::array<double, 3>{ 1.0, 1.189, 1.498 } : std::array<double, 3>{ 1.0, 1.006, 0.994 };
            std::array<double, 3> phases {};
            Biquad b1L(sr), b2L(sr), b3L(sr), b1R(sr), b2R(sr), b3R(sr);
            b1L.setBP(v[0], 5.2); b2L.setBP(v[1], 5.8); b3L.setBP(v[2], 6.2);
            b1R.setBP(v[0] * 1.03, 5.2); b2R.setBP(v[1] * 0.97, 5.8); b3R.setBP(v[2] * 1.02, 6.2);

            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double glide = arch == 1 ? (1.0 + 0.32 * std::exp(-t / 0.08) - 0.14 * u) : 1.0;
                const double vib = 1.0 + (t > 0.08 ? 0.008 : 0.0) * std::sin(kTwoPi * 5.6 * t);
                double srcL = 0.0, srcR = 0.0;
                for (size_t k = 0; k < 3; ++k)
                {
                    phases[k] += (f0 * chord[k] * glide * vib) / sr;
                    if (phases[k] >= 1.0) phases[k] -= 1.0;
                    const double w = (2.0 * phases[k] - 1.0) * 0.72 + std::sin(kTwoPi * phases[k]) * 0.28;
                    if (k % 2 == 0) srcL += w; else srcR += w;
                }
                const double mL = srcL * 0.75 + srcR * 0.25 + rng.bi() * 0.03 * (1.0 + click);
                const double mR = srcR * 0.75 + srcL * 0.25 + rng.bi() * 0.03 * (1.0 + click);
                double gL = mL, gR = mR;
                if (arch == 5)
                {
                    const double rm = 0.65 + 0.55 * std::sin(kTwoPi * 120.0 * t);
                    gL *= rm; gR *= rm;
                }
                const double oL = b1L.tick(gL) * 1.1 + b2L.tick(gL) * 0.85 + b3L.tick(gL) * 0.45;
                const double oR = b1R.tick(gR) * 1.1 + b2R.tick(gR) * 0.85 + b3R.tick(gR) * 0.45;
                const double gate = arch == 3 ? (std::fmod(t * (8.0 + std::round(punchNorm * 8.0)), 1.0) < 0.58 ? 1.0 : 0.08) : 1.0;
                const double atkT = (arch == 0 || arch == 2) ? 0.075 : 0.015;
                const double env = (t < atkT ? t / atkT : 1.0) * gate * (u > 0.82 ? (1.0 - u) / 0.18 : 1.0);
                outL[i] = static_cast<float>(softClip(oL * env * 2.2, drive * 0.4));
                outR[i] = static_cast<float>(softClip(oR * env * 2.2, drive * 0.4));
            }
            roomWet = (arch == 0 || arch == 2) ? 0.46 : 0.26;
            roomSize = arch == 2 ? 1.9 : 1.25;
            break;
        }
        case 44: // Downlifter
        {
            int arch = pickArch(5);
            if (hasAny(q, { "sub", "glide", "basse", "trap" })) arch = 1;
            else if (hasAny(q, { "laser", "scifi", "sci-fi", "fm", "metal", "edm" })) arch = 2;
            else if (hasAny(q, { "cymbale", "shimmer", "lumineu", "wash", "brillant" })) arch = 3;
            else if (hasAny(q, { "indus", "sature", "sombre", "freinage", "lourd", "techno" })) arch = 4;
            else arch = 0;

            Biquad bpL(sr), bpR(sr);
            double ph = 0.0, phM = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double inv = 1.0 - u;
                const double hz = std::max(30.0, (arch == 1 ? 160.0 : arch == 2 ? 1400.0 : 480.0) * std::pow(0.06, std::pow(u, 0.72)));
                ph += (kTwoPi * hz) / sr;
                phM += (kTwoPi * hz * 1.618) / sr;
                if (i % 16 == 0)
                {
                    const double fc = clampD(180.0 + 7200.0 * std::pow(inv, 1.8), 110.0, sr * 0.42);
                    bpL.setBP(fc, 1.8 + punchNorm * 2.2);
                    bpR.setBP(fc * 1.07, 1.8 + punchNorm * 2.2);
                }
                double sL = 0.0, sR = 0.0;
                if (arch == 1) { sL = std::sin(ph) + 0.32 * std::sin(ph * 2.0); sR = sL; }
                else if (arch == 2)
                {
                    sL = std::sin(ph + std::sin(phM) * (3.2 * inv)) * 0.8 + rng.bi() * 0.12;
                    sR = std::sin(ph * 1.01 + std::sin(phM) * (3.2 * inv)) * 0.8 + rng.bi() * 0.12;
                }
                else if (arch == 3)
                {
                    sL = bpL.tick(rng.bi()) * 1.4 + std::sin(ph * 3.1) * 0.25;
                    sR = bpR.tick(rng.bi()) * 1.4 + std::sin(ph * 3.13) * 0.25;
                }
                else if (arch == 4)
                {
                    sL = softClip((std::sin(ph) + bpL.tick(rng.bi()) * 0.9) * 1.6, std::max(0.55, drive));
                    sR = softClip((std::sin(ph * 1.005) + bpR.tick(rng.bi()) * 0.9) * 1.6, std::max(0.55, drive));
                }
                else
                {
                    sL = bpL.tick(rng.bi()) * 1.6 + std::sin(ph * 0.5) * 0.32;
                    sR = bpR.tick(rng.bi()) * 1.6 + std::sin(ph * 0.5) * 0.32;
                }
                const double env = (t < 0.01 ? t / 0.01 : 1.0) * std::pow(inv, 0.85);
                outL[i] = static_cast<float>(sL * env);
                outR[i] = static_cast<float>(sR * env);
            }
            roomWet = 0.26; roomSize = 1.4;
            break;
        }
        case 45: // Impact / Boom
        {
            int arch = pickArch(5);
            if (hasAny(q, { "anvil", "metal", "metallique", "indus", "enclume" })) arch = 1;
            else if (hasAny(q, { "explosion", "feu", "fire", "debris", "action" })) arch = 2;
            else if (hasAny(q, { "punch", "slam", "court", "club", "compresse" })) arch = 3;
            else if (hasAny(q, { "glass", "verre", "cristal", "etincel", "hybrid" })) arch = 4;
            else arch = 0;

            double ph = 0.0;
            Biquad lp(sr); lp.setLP(arch == 2 ? 920.0 : 1850.0, 0.9);
            const std::array<double, 6> ratios { 1.0, 1.41, 1.89, 2.53, 3.21, 4.14 };
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                ph += (kTwoPi * std::max(28.0, 34.0 + 145.0 * std::exp(-t / 0.095))) / sr;
                const double boom = std::sin(ph) * std::exp(-t / (arch == 3 ? 0.24 : 0.78));
                const double debris = lp.tick(rng.bi()) * std::exp(-t / (arch == 2 ? 0.65 : 0.32)) * (arch == 2 ? 1.4 : 0.75);
                double clang = 0.0;
                if (arch == 1 || arch == 4)
                {
                    const double bm = arch == 4 ? 1240.0 : 410.0;
                    for (double r : ratios) clang += std::sin(kTwoPi * bm * r * t) * std::exp(-t / (arch == 4 ? 0.35 : 0.55));
                    clang *= (0.14 + click * 0.14);
                }
                const double s = softClip((boom * 0.95 + debris + clang) * (t < 0.001 ? t / 0.001 : 1.0), std::max(arch == 3 ? 0.65 : 0.35, drive));
                outL[i] = static_cast<float>(s);
                outR[i] = static_cast<float>(s * 0.98 + debris * 0.18 * (vA >= 0.0 ? 1.0 : -1.0) + clang * 0.18 * std::sin(kTwoPi * 3.1 * t));
            }
            roomWet = arch == 0 ? 0.55 : arch == 3 ? 0.14 : 0.36;
            roomSize = arch == 0 ? 2.1 : 1.4;
            break;
        }
        case 46: // Sub Drop
        {
            int arch = pickArch(4);
            if (hasAny(q, { "sature", "gritty", "disto", "dubstep" })) arch = 1;
            else if (hasAny(q, { "rapide", "court", "sec", "trap" })) arch = 2;
            else if (hasAny(q, { "trembl", "earthquake", "seisme", "infra" })) arch = 3;
            else arch = 0;

            double ph = 0.0;
            const double startF = arch == 2 ? 145.0 : 108.0;
            const double endF = std::min(36.0, fSub);
            const double tau = arch == 2 ? 0.24 : 0.62;
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double quake = arch == 3 ? (1.0 + 0.12 * std::sin(kTwoPi * 8.5 * t)) : 1.0;
                const double hz = (endF + (startF - endF) * std::exp(-t / tau)) * quake;
                ph += (kTwoPi * std::max(22.0, hz)) / sr;
                const double s = softClip(std::sin(ph) + std::sin(ph * 2.0) * (arch == 1 ? 0.45 : harm * 0.22), arch == 1 ? std::max(0.65, drive) : drive * 0.4);
                const double env = (t < 0.004 ? t / 0.004 : 1.0) * std::pow(1.0 - u, 0.55);
                outL[i] = static_cast<float>(s * env);
                outR[i] = outL[i];
            }
            break;
        }
        case 47: // Whoosh
        {
            int arch = pickArch(5);
            if (hasAny(q, { "feu", "fire", "chaud", "flame", "profond" })) arch = 1;
            else if (hasAny(q, { "metal", "scifi", "sci-fi", "futur", "swish", "aigu" })) arch = 2;
            else if (hasAny(q, { "sub", "grave", "massif", "sombre", "lourd" })) arch = 3;
            else if (hasAny(q, { "papier", "paper", "rapide", "court", "sec", "snap" })) arch = 4;
            else arch = 0;

            const bool dirRL = hasAny(q, { "droite gauche", "right to left", "r->l" }) || (!hasAny(q, { "gauche droite", "left to right", "l->r" }) && vA < 0.0);
            Biquad bpL(sr), bpR(sr);
            double ph = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double bell = std::sin(kPi * std::pow(u, arch == 4 ? 0.72 : 1.08));
                const double panU = dirRL ? (1.0 - u) : u;
                if (i % 16 == 0)
                {
                    const double fc = arch == 3 ? 90.0 + bell * 620.0 : arch == 1 ? 180.0 + bell * 1600.0 : arch == 2 ? 680.0 + bell * 6200.0 : 280.0 + bell * 4400.0;
                    const double qRes = arch == 2 ? 4.2 : (1.6 + punchNorm * 2.4);
                    bpL.setBP(fc, qRes);
                    bpR.setBP(fc * 1.12, qRes);
                }
                ph += (kTwoPi * (arch == 2 ? 240.0 + bell * 980.0 : 58.0 + bell * 120.0)) / sr;
                const double tone = std::sin(ph) * (arch == 3 ? 0.55 : arch == 2 ? 0.28 : 0.14);
                const double sL = (bpL.tick(rng.bi()) * 1.8 + tone) * bell * std::cos(panU * kPi * 0.48);
                const double sR = (bpR.tick(rng.bi()) * 1.8 + tone) * bell * std::sin(panU * kPi * 0.48 + 0.04);
                outL[i] = static_cast<float>(softClip(sL, drive * 0.55));
                outR[i] = static_cast<float>(softClip(sR, drive * 0.55));
            }
            roomWet = 0.22; roomSize = 1.25;
            break;
        }
        case 48: // Braam
        {
            int arch = pickArch(5);
            if (hasAny(q, { "horreur", "horror", "disson", "metal", "tendu", "effray" })) arch = 1;
            else if (hasAny(q, { "propre", "clean", "analog", "noble", "quinte" })) arch = 2;
            else if (hasAny(q, { "indus", "brutal", "disto", "rugis", "enorme", "agressif" })) arch = 3;
            else if (hasAny(q, { "synthwave", "retro", "80s", "brillant", "large" })) arch = 4;
            else arch = 0;

            const std::vector<double> ratios = arch == 1
                ? std::vector<double>{ 0.5, 0.531, 0.707, 1.0, 1.06 }
                : arch == 2
                ? std::vector<double>{ 0.5, 1.0, 1.498, 2.0 }
                : std::vector<double>{ 0.5, 0.504, 0.749, 1.003, 1.498 };
            std::vector<double> ph(ratios.size(), 0.0);
            Biquad lpL(sr), lpR(sr);
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double scoop = 1.0 - 0.055 * std::exp(-t / 0.14);
                double sL = 0.0, sR = 0.0;
                for (size_t k = 0; k < ratios.size(); ++k)
                {
                    ph[k] += (fSub * ratios[k] * scoop) / sr;
                    if (ph[k] >= 1.0) ph[k] -= 1.0;
                    const double saw = 2.0 * ph[k] - 1.0;
                    if (k % 2 == 0) sL += saw; else sR += saw;
                }
                const double swell = std::min(1.0, t / 0.085) * std::exp(-t / std::max(0.45, bodySec * 1.35));
                if (i % 16 == 0)
                {
                    const double fc = clampD(240.0 + swell * (arch == 4 ? 4200.0 : arch == 2 ? 1850.0 : 2800.0), 120.0, 9000.0);
                    lpL.setLP(fc, 1.6); lpR.setLP(fc * 1.05, 1.6);
                }
                const double drv = arch == 3 ? std::max(0.78, drive) : std::max(0.38, drive);
                const double tail = u > 0.9 ? (1.0 - u) / 0.1 : 1.0;
                outL[i] = static_cast<float>(softClip(lpL.tick(sL * 0.65 + sR * 0.35), drv) * swell * tail);
                outR[i] = static_cast<float>(softClip(lpR.tick(sR * 0.65 + sL * 0.35), drv) * swell * tail);
            }
            roomWet = 0.42; roomSize = 1.95;
            break;
        }
        case 49: // Glitch / Stutter
        {
            int arch = pickArch(5);
            if (hasAny(q, { "granul", "scifi", "sci-fi", "bip", "bleep", "aleat" })) arch = 1;
            else if (hasAny(q, { "vinyl", "vinyle", "skip", "craque", "casse" })) arch = 2;
            else if (hasAny(q, { "alien", "fm", "morph", "metal" })) arch = 3;
            else if (hasAny(q, { "basse", "dubstep", "boucle", "loop", "agressif" })) arch = 4;
            else arch = 0;

            double curFreq = 220.0, curPan = 0.0, hold = 0.0, ph = 0.0;
            int segRem = 0, holdCnt = 0, mode = 0;
            for (size_t i = 0; i < n; ++i)
            {
                if (segRem <= 0)
                {
                    segRem = static_cast<int>(sr * (0.012 + rng.uni() * (arch == 1 ? 0.048 : 0.085)));
                    curFreq = arch == 4 ? fSub * (1.0 + std::floor(rng.uni() * 4.0)) : (120.0 + rng.uni() * 2800.0);
                    curPan = rng.bi() * 0.88;
                    mode = static_cast<int>(std::floor(rng.uni() * 4.0));
                }
                --segRem;
                ph += (kTwoPi * curFreq) / sr;
                double raw = 0.0;
                if (arch == 2) raw = mode == 0 ? (rng.uni() < 0.05 ? rng.bi() : 0.0) : (std::sin(ph) * 0.35 + rng.bi() * 0.2);
                else if (arch == 3) raw = std::sin(ph + std::sin(ph * (1.7 + mode * 0.8)) * (2.5 + click * 3.0));
                else raw = mode == 0 ? std::sin(ph) : mode == 1 ? (std::sin(ph) >= 0.0 ? 0.9 : -0.9) : mode == 2 ? rng.bi() : 0.0;
                const int crushN = arch == 0 ? std::max(2, static_cast<int>(std::round(4.0 + (1.0 - click) * 14.0))) : arch == 1 ? 2 : 6;
                if (holdCnt <= 0) { hold = std::round(raw * 6.0) / 6.0; holdCnt = crushN; }
                --holdCnt;
                const double s = softClip(hold, std::max(0.25, drive));
                outL[i] = static_cast<float>(s * (1.0 - curPan * 0.5));
                outR[i] = static_cast<float>(s * (1.0 + curPan * 0.5));
            }
            break;
        }
        case 50: // Laser / Zap
        {
            int arch = pickArch(5);
            if (hasAny(q, { "retro", "arcade", "8bit", "8-bit", "pew", "square" })) arch = 1;
            else if (hasAny(q, { "fm", "cyber", "metal", "agressif" })) arch = 2;
            else if (hasAny(q, { "montant", "reverse", "plasma", "up" })) arch = 3;
            else if (hasAny(q, { "triple", "rafale", "burst", "eco", "echo" })) arch = 4;
            else arch = 0;

            double ph = 0.0, phM = 0.0;
            const std::vector<double> shots = arch == 4 ? std::vector<double>{ 0.0, 0.32, 0.64 } : std::vector<double>{ 0.0 };
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                double s = 0.0;
                for (double st : shots)
                {
                    const double lu = (u - st) / (arch == 4 ? 0.32 : 1.0);
                    if (lu < 0.0 || lu > 1.0) continue;
                    const double pCurve = arch == 3 ? std::pow(lu, 0.55) : (1.0 - std::pow(lu, 0.38));
                    const double hz = (arch == 1 ? 180.0 : 95.0) + pCurve * (arch == 2 ? 4200.0 : (2800.0 + click * 1400.0));
                    ph += (kTwoPi * hz) / sr;
                    phM += (kTwoPi * hz * 1.9) / sr;
                    const double w = arch == 1 ? (std::sin(ph) >= 0.0 ? 0.85 : -0.85) : arch == 2 ? std::sin(ph + std::sin(phM) * 2.8) : (std::sin(ph) * 0.72 + std::sin(ph * 2.0) * 0.28);
                    s += w * std::sin(kPi * std::min(1.0, lu));
                }
                outL[i] = static_cast<float>(softClip(s, drive * 0.6));
                outR[i] = static_cast<float>(softClip(s * 0.94, drive * 0.6));
            }
            roomWet = 0.16;
            break;
        }
        case 51: // Tape Stop
        {
            int arch = pickArch(4);
            if (hasAny(q, { "cassette", "lofi", "lo-fi", "flutter", "usure" })) arch = 2;
            else if (hasAny(q, { "brutal", "glitch", "coupure", "sec" })) arch = 3;
            else if (hasAny(q, { "rapide", "court", "trap" })) arch = 1;
            else arch = 0;

            const std::array<double, 4> chord { 1.0, 1.189, 1.498, 1.782 };
            std::array<double, 4> ph {};
            Biquad lp(sr);
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double speed = std::max(0.02, std::pow(1.0 - u, arch == 1 ? 2.4 : arch == 3 ? 3.5 : 1.55));
                const double flutter = arch == 2 ? (1.0 + 0.015 * std::sin(kTwoPi * 12.0 * t)) : 1.0;
                double sum = 0.0;
                for (size_t k = 0; k < 4; ++k)
                {
                    ph[k] += (fSub * 4.0 * chord[k] * speed * flutter) / sr;
                    if (ph[k] >= 1.0) ph[k] -= 1.0;
                    sum += (2.0 * ph[k] - 1.0) * 0.25;
                }
                if (i % 16 == 0) lp.setLP(clampD(160.0 + 5200.0 * speed, 100.0, 8000.0), 1.1);
                const double hiss = arch == 2 ? rng.bi() * 0.08 * speed : 0.0;
                const double s = softClip(lp.tick(sum) + hiss, std::max(0.2, drive));
                const double env = (arch == 3 && u > 0.92) ? 0.0 : std::pow(1.0 - u, 0.35);
                outL[i] = static_cast<float>(s * env);
                outR[i] = static_cast<float>(s * env * (1.0 - 0.05 * std::sin(kTwoPi * 3.0 * t)));
            }
            break;
        }
        case 52: // Vinyl Crackle
        {
            int arch = pickArch(4);
            if (hasAny(q, { "use", "gros", "pop", "vieux", "heavy" })) arch = 1;
            else if (hasAny(q, { "subtil", "propre", "doux", "studio" })) arch = 2;
            else if (hasAny(q, { "cassette", "tape", "souffle", "feu", "cheminee" })) arch = 3;
            else arch = 0;

            double pink = 0.0;
            Biquad lp(sr), hp(sr);
            lp.setLP(arch == 3 ? 2800.0 : 5200.0, 0.7);
            hp.setHP(1100.0, 0.7);
            const double prob = arch == 1 ? 0.0028 : arch == 2 ? 0.0005 : (0.0014 + click * 0.0018);
            for (size_t i = 0; i < n; ++i)
            {
                const double u = (static_cast<double>(i) / sr) / std::max(0.05, durationSec);
                pink = pink * 0.92 + rng.bi() * 0.08;
                const double hiss = lp.tick(pink) * (arch == 3 ? 0.48 : 0.16);
                const double popL = rng.uni() < prob ? (rng.bi() * (0.7 + rng.uni() * 0.5)) : 0.0;
                const double popR = rng.uni() < prob ? (rng.bi() * (0.7 + rng.uni() * 0.5)) : 0.0;
                const double fade = std::min(1.0, u / 0.06) * std::min(1.0, (1.0 - u) / 0.08);
                outL[i] = static_cast<float>((hiss + hp.tick(popL) * 0.95) * fade);
                outR[i] = static_cast<float>((hiss * 0.92 + popR * 0.85) * fade);
            }
            break;
        }
        case 53: // Ambience / Drone
        {
            int arch = pickArch(5);
            if (hasAny(q, { "foret", "forest", "nuit", "mystere", "vent", "wind" })) arch = 1;
            else if (hasAny(q, { "usine", "indus", "metal", "bourdon", "machine" })) arch = 2;
            else if (hasAny(q, { "cathedrale", "celeste", "lumineu", "choeur", "angel" })) arch = 3;
            else if (hasAny(q, { "ocean", "vague", "wave", "mer", "eau", "water" })) arch = 4;
            else arch = 0;

            const std::vector<double> ratios = arch == 3
                ? std::vector<double>{ 1.0, 1.498, 2.0, 2.52, 3.0 }
                : arch == 2
                ? std::vector<double>{ 0.5, 0.707, 1.0, 1.41 }
                : std::vector<double>{ 0.5, 1.0, 1.189, 1.498 };
            std::vector<double> ph(ratios.size(), 0.0);
            double pink = 0.0;
            Biquad lp(sr);
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double wave = 0.5 + 0.5 * std::sin(kTwoPi * (arch == 4 ? 0.35 : 0.65) * t);
                pink = pink * 0.97 + rng.bi() * 0.03;
                double padL = 0.0, padR = 0.0;
                for (size_t k = 0; k < ratios.size(); ++k)
                {
                    const double drift = 1.0 + 0.004 * std::sin(kTwoPi * (0.2 + static_cast<double>(k) * 0.11) * t + static_cast<double>(k));
                    ph[k] += (kTwoPi * fSub * 2.0 * ratios[k] * drift) / sr;
                    const double w = std::sin(ph[k]) * 0.28 + std::sin(ph[k] * 1.004) * 0.14;
                    if (k % 2 == 0) padL += w; else padR += w;
                }
                if (i % 32 == 0) lp.setLP(clampD(220.0 + wave * (arch == 3 ? 2800.0 : 1200.0), 120.0, 6000.0), 0.9);
                const double noiseBed = lp.tick(pink) * (arch == 4 ? 1.8 * wave : arch == 1 ? 1.2 : 0.45);
                const double fade = std::min(1.0, u / 0.15) * std::min(1.0, (1.0 - u) / 0.18);
                outL[i] = static_cast<float>((padL * 0.72 + padR * 0.28 + noiseBed) * fade);
                outR[i] = static_cast<float>((padR * 0.72 + padL * 0.28 + noiseBed * 0.9) * fade);
            }
            roomWet = 0.48; roomSize = 2.0;
            break;
        }
        case 54: // Alarm / Siren
        {
            int arch = pickArch(5);
            if (hasAny(q, { "rave", "horn", "techno", "club", "agressif" })) arch = 1;
            else if (hasAny(q, { "scifi", "sci-fi", "urgence", "double", "vaisseau" })) arch = 2;
            else if (hasAny(q, { "klaxon", "brouillard", "foghorn", "lointain", "grave" })) arch = 3;
            else if (hasAny(q, { "bip", "beep", "numerique", "cyber", "stacc" })) arch = 4;
            else arch = 0;

            double ph = 0.0;
            Biquad lp(sr); lp.setLP(arch == 3 ? 1200.0 : 5400.0, 1.3);
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                double hz = 440.0, gate = 1.0;
                if (arch == 0) hz = 520.0 + 480.0 * (0.5 + 0.5 * std::sin(kTwoPi * 1.1 * t - kPi * 0.5));
                else if (arch == 1) { hz = 620.0 * std::pow(1.5, std::fmod(t * 4.0, 1.0) < 0.5 ? 0.0 : 1.0); gate = std::fmod(t * 8.0, 1.0) < 0.65 ? 1.0 : 0.1; }
                else if (arch == 2) hz = std::fmod(t * 3.5, 1.0) < 0.5 ? 880.0 : 622.0;
                else if (arch == 3) hz = 110.0 + 18.0 * std::sin(kTwoPi * 0.4 * t);
                else { hz = 1480.0; gate = std::fmod(t * 7.5, 1.0) < 0.4 ? 1.0 : 0.0; }
                ph += (kTwoPi * hz) / sr;
                const double raw = (arch == 1 || arch == 3) ? (std::sin(ph) * 0.5 + (std::sin(ph) >= 0.0 ? 0.5 : -0.5)) : (std::sin(ph) * 0.72 + std::sin(ph * 2.0) * 0.28);
                const double s = softClip(lp.tick(raw) * gate, std::max(arch == 1 ? 0.55 : 0.25, drive));
                const double fade = std::min(1.0, u / 0.03) * std::min(1.0, (1.0 - u) / 0.08);
                outL[i] = static_cast<float>(s * fade);
                outR[i] = static_cast<float>(s * fade * (0.94 + 0.06 * std::sin(kTwoPi * 3.0 * t)));
            }
            roomWet = arch == 3 ? 0.48 : 0.28; roomSize = 1.6;
            break;
        }
        case 55: // Radio Static
        {
            int arch = pickArch(4);
            if (hasAny(q, { "talkie", "walkie", "sec", "medium" })) arch = 1;
            else if (hasAny(q, { "morse", "signal", "lointain", "tonalite" })) arch = 2;
            else if (hasAny(q, { "tempete", "electro", "sauvage", "glitch", "court-circuit" })) arch = 3;
            else arch = 0;

            Biquad bp(sr);
            double ph = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                if (i % 64 == 0)
                    bp.setBP(arch == 1 ? 1450.0 : (420.0 + 3800.0 * (0.5 + 0.5 * std::sin(kTwoPi * (arch == 3 ? 5.2 : 1.3) * t))), arch == 1 ? 2.4 : 4.2);
                const double stat = bp.tick(rng.bi()) * 1.4;
                ph += (kTwoPi * (arch == 2 ? 1050.0 : (650.0 + 1850.0 * std::sin(kTwoPi * 0.75 * t)))) / sr;
                const double whistle = std::sin(ph) * (arch == 2 ? (std::fmod(t * 6.0, 1.0) < 0.45 ? 0.42 : 0.0) : 0.16 * (0.5 + 0.5 * std::sin(kTwoPi * 2.1 * t)));
                const double s = softClip(stat + whistle + rng.bi() * 0.12, std::max(0.35, drive));
                const double fade = std::min(1.0, u / 0.02) * std::min(1.0, (1.0 - u) / 0.04);
                outL[i] = static_cast<float>(s * fade);
                outR[i] = static_cast<float>((stat * 0.7 - whistle * 0.3 + rng.bi() * 0.15) * fade);
            }
            break;
        }
        case 56: // Camera Shutter
        {
            int arch = pickArch(4);
            if (hasAny(q, { "argentique", "vintage", "lourd", "ressort" })) arch = 1;
            else if (hasAny(q, { "polaroid", "moteur", "electrique" })) arch = 2;
            else if (hasAny(q, { "rafale", "burst", "3", "triple" })) arch = 3;
            else arch = 0;

            const std::vector<double> clicks = arch == 3 ? std::vector<double>{ 0.0, 0.085, 0.17 } : std::vector<double>{ 0.0, 0.042 };
            Biquad hp(sr); hp.setHP(1650.0, 1.2);
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                double s = 0.0;
                for (size_t k = 0; k < clicks.size(); ++k)
                {
                    const double dt = t - clicks[k];
                    if (dt < 0.0) continue;
                    s += hp.tick(rng.bi()) * std::exp(-dt / (arch == 1 ? 0.0085 : 0.0042)) * (k == 0 ? 1.0 : 0.72);
                    s += std::sin(kTwoPi * (k == 0 ? 2250.0 : 1480.0) * dt) * std::exp(-dt / 0.0028) * 0.65;
                    if (arch == 1) s += std::sin(kTwoPi * 420.0 * dt) * std::exp(-dt / 0.016) * 0.45;
                }
                if (arch == 2 && t > 0.065)
                    s += std::sin(kTwoPi * 260.0 * t) * (0.22 + 0.14 * std::sin(kTwoPi * 32.0 * t)) * std::exp(-(t - 0.065) / 0.12);
                const float o = static_cast<float>(softClip(s, drive * 0.4));
                outL[i] = o; outR[i] = o * 0.96f;
            }
            roomWet = 0.08;
            break;
        }
        case 57: // Heartbeat
        {
            int arch = pickArch(4);
            if (hasAny(q, { "rapide", "panique", "horreur", "suspense" })) arch = 1;
            else if (hasAny(q, { "etouffe", "eau", "water", "sombre", "profond" })) arch = 2;
            else if (hasAny(q, { "massif", "trailer", "boom", "cinema" })) arch = 3;
            else arch = 0;

            const double gap = arch == 1 ? 0.175 : 0.27;
            Biquad lp(sr); lp.setLP(arch == 2 ? 145.0 : arch == 3 ? 280.0 : 210.0, 0.9);
            double ph1 = 0.0, ph2 = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                double s = 0.0;
                ph1 += (kTwoPi * (42.0 + 65.0 * std::exp(-t / 0.045))) / sr;
                s += std::sin(ph1) * std::exp(-t / (arch == 3 ? 0.18 : 0.10));
                if (t >= gap)
                {
                    const double dt = t - gap;
                    ph2 += (kTwoPi * (38.0 + 48.0 * std::exp(-dt / 0.038))) / sr;
                    s += std::sin(ph2) * std::exp(-dt / (arch == 3 ? 0.26 : 0.14)) * 0.78;
                }
                const float o = static_cast<float>(softClip(lp.tick(s * 1.45), std::max(arch == 3 ? 0.35 : 0.12, drive)));
                outL[i] = o; outR[i] = o;
            }
            roomWet = arch == 3 ? 0.34 : 0.12; roomSize = 1.4;
            break;
        }
        case 58: // Thunder / Storm
        {
            int arch = pickArch(4);
            if (hasAny(q, { "lointain", "distant", "doux", "sombre" })) arch = 1;
            else if (hasAny(q, { "tempete", "storm", "epique", "stereo", "vallee" })) arch = 2;
            else if (hasAny(q, { "apocalyp", "massif", "infra", "boom" })) arch = 3;
            else arch = 0;

            Biquad lpL(sr), lpR(sr);
            double ph = 0.0;
            const std::vector<double> strikes = arch == 2 ? std::vector<double>{ 0.02, 0.42, 0.98 } : std::vector<double>{ 0.02 };
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                double crack = 0.0, roll = 0.0;
                for (double st : strikes)
                {
                    const double dt = t - st;
                    if (dt < 0.0) continue;
                    if (arch != 1) crack += rng.bi() * std::exp(-dt / 0.055) * (arch == 0 ? 1.25 : 0.85);
                    roll += std::exp(-dt / (arch == 3 ? 1.8 : 1.15)) * (0.65 + 0.35 * std::sin(kTwoPi * (2.1 + st) * dt + vA));
                }
                if (i % 32 == 0)
                {
                    const double fc = clampD(140.0 + (1.0 - u) * (arch == 1 ? 260.0 : 620.0), 80.0, 1200.0);
                    lpL.setLP(fc, 1.1); lpR.setLP(fc * 1.12, 1.1);
                }
                ph += (kTwoPi * (36.0 + 18.0 * std::exp(-t / 0.3))) / sr;
                const double sub = std::sin(ph) * (arch == 3 ? 0.58 : 0.32) * roll;
                const double rL = lpL.tick(rng.bi() * roll * 2.2) + crack * 0.65 + sub;
                const double rR = lpR.tick(rng.bi() * roll * 2.2) + crack * 0.58 + sub;
                const double fade = std::min(1.0, (1.0 - u) / 0.14);
                outL[i] = static_cast<float>(softClip(rL, std::max(0.28, drive)) * fade);
                outR[i] = static_cast<float>(softClip(rR, std::max(0.28, drive)) * fade);
            }
            roomWet = 0.45; roomSize = 2.15;
            break;
        }
        case 59: // Rain / Water Drop
        {
            int arch = pickArch(5);
            if (hasAny(q, { "lourd", "averse", "heavy", "orage", "dense" })) arch = 1;
            else if (hasAny(q, { "goutte", "drop", "cave", "plink", "cristal", "eau" })) arch = 2;
            else if (hasAny(q, { "fenetre", "window", "vitre", "intime" })) arch = 3;
            else if (hasAny(q, { "lo-fi", "lofi", "chaud", "sommeil", "filtre" })) arch = 4;
            else arch = 0;

            Biquad lpL(sr), lpR(sr), hp(sr);
            hp.setHP(arch == 4 ? 320.0 : 620.0, 0.7);
            lpL.setLP(arch == 4 ? 2600.0 : arch == 1 ? 8200.0 : 5600.0, 0.7);
            lpR.setLP(arch == 4 ? 2400.0 : arch == 1 ? 7800.0 : 5200.0, 0.7);

            struct Drop { double t0, hz, pan, amp; };
            const size_t numDrops = arch == 2 ? 22 : arch == 3 ? 16 : 9;
            std::vector<Drop> drops;
            drops.reserve(numDrops);
            for (size_t d = 0; d < numDrops; ++d)
            {
                drops.push_back({
                    rng.uni() * std::max(0.2, durationSec - 0.12),
                    720.0 + rng.uni() * (arch == 2 ? 2200.0 : 1400.0),
                    rng.bi() * 0.85,
                    (arch == 2 ? 0.55 : 0.25) * (0.5 + 0.6 * rng.uni())
                });
            }
            for (size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / sr;
                const double u = t / std::max(0.05, durationSec);
                const double bedAmt = arch == 2 ? 0.18 : arch == 1 ? 0.78 : 0.45;
                double sL = lpL.tick(hp.tick(rng.bi())) * bedAmt;
                double sR = lpR.tick(rng.bi()) * bedAmt;
                for (const auto& dr : drops)
                {
                    const double dt = t - dr.t0;
                    if (dt >= 0.0 && dt < 0.085)
                    {
                        const double p = std::sin(kTwoPi * (dr.hz + 420.0 * dt * 8.0) * dt) * std::exp(-dt / 0.022) * dr.amp;
                        sL += p * (1.0 - dr.pan * 0.5);
                        sR += p * (1.0 + dr.pan * 0.5);
                    }
                }
                const double fade = std::min(1.0, u / 0.08) * std::min(1.0, (1.0 - u) / 0.12);
                outL[i] = static_cast<float>(sL * fade);
                outR[i] = static_cast<float>(sR * fade);
            }
            roomWet = arch == 2 ? 0.54 : 0.18; roomSize = arch == 2 ? 1.85 : 0.9;
            break;
        }
        default:
            return false;
    }

    if (roomWet > 0.01)
        applySimpleRoom(outL, outR, sr, roomWet, roomSize, rng);

    Biquad masterLpL(sr), masterLpR(sr), dcL(sr), dcR(sr);
    masterLpL.setLP(clampD(lpHz, 350.0, sr * 0.43), 0.707);
    masterLpR.setLP(clampD(lpHz, 350.0, sr * 0.43), 0.707);
    dcL.setHP(24.0, 0.707); dcR.setHP(24.0, 0.707);

    float maxAbs = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        outL[i] = static_cast<float>(masterLpL.tick(dcL.tick(static_cast<double>(outL[i]))));
        outR[i] = static_cast<float>(masterLpR.tick(dcR.tick(static_cast<double>(outR[i]))));
        maxAbs = std::max(maxAbs, std::max(std::abs(outL[i]), std::abs(outR[i])));
    }

    const float norm = maxAbs > 1e-5f ? (0.955f / maxAbs) : 1.0f;
    const size_t fadeN = std::min(n, static_cast<size_t>(std::floor(0.01 * sr)));
    for (size_t i = 0; i < n; ++i)
    {
        const size_t rem = n - 1 - i;
        const float f = (fadeN > 0 && rem < fadeN) ? (static_cast<float>(rem) / static_cast<float>(fadeN)) : 1.0f;
        outL[i] = clampF(outL[i] * norm * f, -1.0f, 1.0f);
        outR[i] = clampF(outR[i] * norm * f, -1.0f, 1.0f);
    }

    return true;
}

} // namespace ExtendedSynth
