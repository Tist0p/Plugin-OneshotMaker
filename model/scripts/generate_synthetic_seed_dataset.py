"""
Générateur de dataset synthétique multi-instruments étiqueté (44.1 kHz PCM 24-bit, 52920 samples) :
- V.1 Drums : Kick (0), Snare (1), Hi-Hat (2), OpenHat (6), Tom (7)
- V.2 Basse & Mélodiques : Bass (5), Bell (8), Flute (9), Harpe (10), Violon (11), Piano (12), Guitare (13), Accordéon (14)
Permet d'entraîner un générateur ONNX INT8 complet couvrant les 13 instruments,
puis de le fine-tuner avec les notations ★ du VST3 et du Web.
"""

from __future__ import annotations

import argparse
import json
import math
from pathlib import Path
import numpy as np
import soundfile as sf
from tqdm import tqdm
from prompt_conditioning import GENRES

SAMPLE_RATE = 44100
FIXED_SAMPLES = int(1.20 * SAMPLE_RATE)

KEY_FREQS = [32.70, 34.65, 36.71, 38.89, 41.20, 43.65, 46.25, 49.00, 51.91, 55.00, 58.27, 61.74, 65.41]
DEFAULT_INSTRUMENTS = [
    "kick", "snare", "hihat", "openhat", "tom", "bass",
    "bell", "flute", "harp", "violin", "piano", "guitar", "accordion",
]
V3_INSTRUMENTS = [
    "synth_lead", "synth_pad", "synth_stab", "synth_acid",
    "synth_brass", "pluck", "vocal_en", "vocal_fr",
]
ALL_INSTRUMENTS = DEFAULT_INSTRUMENTS + V3_INSTRUMENTS

SYNTH_LEAD_RECIPES = [
    ("lead supersaw trance unison wide large brillant", "supersaw", 0.72, 0.24),
    ("lead fm cyber metallique incisif digital", "fm", 0.58, 0.30),
    ("lead square retro 8-bit pwm hollow", "square", 0.62, 0.22),
    ("lead vocal chantant formant vibrato expressif", "vocal", 0.78, 0.16),
    ("lead hard sync industriel screech agressif sature", "hard", 0.56, 0.62),
]
SYNTH_PAD_RECIPES = [
    ("pad analogique chaud vintage tape enveloppant", "analog", 0.92, 0.12),
    ("pad glass cristallin fm shimmer celeste", "glass", 0.95, 0.08),
    ("pad dark drone sub profond sombre", "dark", 1.05, 0.22),
    ("pad choir choeur vocal ethere aah ooh", "choir", 0.98, 0.10),
    ("pad strings ensemble orchestral chorus large", "strings", 0.96, 0.14),
]
SYNTH_STAB_RECIPES = [
    ("stab minor deep techno punchy sombre", "minor", 0.24, 0.32),
    ("stab major house lumineux brillant uplifting", "major", 0.26, 0.24),
    ("stab organ m1 garage fm percussif sec", "organ", 0.20, 0.18),
    ("stab rave 90s hoover distordu agressif", "rave", 0.28, 0.64),
    ("stab sus ethere spatial reve ambient", "sus", 0.38, 0.16),
]
SYNTH_ACID_RECIPES = [
    ("acid 303 saw squelch classique resonant", "saw", 0.32, 0.42),
    ("acid 303 square hollow sub woody", "square", 0.34, 0.36),
    ("acid 303 scream haute resonance self peak", "scream", 0.36, 0.52),
    ("acid 303 drive fuzz industriel overdrive raw", "drive", 0.30, 0.78),
    ("acid 303 liquid psy bulle bandpass slide", "liquid", 0.38, 0.32),
]
SYNTH_BRASS_RECIPES = [
    ("synth brass 80s juno ob synthwave retro", "80s", 0.68, 0.22),
    ("synth brass fm dx7 metallique glassy sharp", "fm", 0.56, 0.24),
    ("synth brass cinema braam epique sub horn", "cinema", 0.86, 0.48),
    ("synth brass warm doux sourdine feutre", "warm", 0.72, 0.10),
    ("synth brass funk staccato punchy court", "funk", 0.28, 0.26),
]
PLUCK_RECIPES = [
    ("pluck clavier moderne cristallin nerveux house", 0.22, 0.82, 0.14),
    ("pluck synthetique tropical doux rond", 0.26, 0.60, 0.10),
    ("pluck metallique precis fm attaque claquante", 0.18, 0.88, 0.20),
    ("pluck sombre feutre vintage analogique", 0.28, 0.42, 0.16),
]
VOCAL_EN_RECIPES = [
    ("deep male robot vocoder voice metallic crisp", 118.0, "a-e-o", 0.08, 0.26, True),
    ("soft airy female whisper voice breathy intimate", 242.0, "i-a-o", 0.52, 0.06, False),
    ("warm choir harmony voice wide unison cinematic", 185.0, "o-a-u", 0.14, 0.10, False),
    ("vintage radio megaphone voice lofi grit energetic", 156.0, "e-a-i", 0.22, 0.44, False),
    ("gritty dark monster voice low raspy aggressive", 86.0, "u-o-a", 0.26, 0.68, False),
    ("bright autotune pop vocal clean expressive", 268.0, "a-i-e", 0.06, 0.12, False),
    ("expressive sung female voice smooth vibrato warm", 295.0, "a-o-i", 0.12, 0.08, False),
]
VOCAL_FR_RECIPES = [
    ("voix homme grave robotique vocoder net metallique", 112.0, "o-a-e", 0.08, 0.28, True),
    ("voix femme douce chuchotee souffle intime aerien", 252.0, "i-e-a", 0.55, 0.06, False),
    ("choeur ethere large unison harmonique cinematique", 192.0, "a-o-u", 0.15, 0.10, False),
    ("voix radio vintage lofi telephone megaphone", 160.0, "e-o-a", 0.24, 0.46, False),
    ("voix demon sombre eraillee formants graves satures", 82.0, "o-u-a", 0.28, 0.72, False),
    ("voix claire autotune moderne brillante precise", 272.0, "e-a-i", 0.06, 0.12, False),
    ("voix chantee feminine expressive vibrato naturel", 308.0, "a-u-i", 0.12, 0.08, False),
    ("voix enfant aigue rapide lumineuse ludique", 348.0, "i-a-e", 0.10, 0.06, False),
]

KICK_RECIPES = [
    ("kick sec et precis avec attaque claquante snap", 0.55, 0.30, 0.55, 250.0, 28.0),
    ("kick gras et profond style 808 boomy sub", 0.85, 0.22, 0.25, 170.0, 56.0),
    ("kick industriel sature et agressif raw compresse", 0.78, 0.82, 0.75, 360.0, 68.0),
    ("kick chaud lo-fi vintage analogique doux vinyl", 0.65, 0.32, 0.18, 165.0, 34.0),
    ("kick club punchy 909 attaque tranchante studio", 0.68, 0.35, 0.62, 275.0, 36.0),
    ("kick techno warehouse rumble profond et sombre", 0.84, 0.48, 0.42, 230.0, 48.0),
    ("kick gabber hardcore uptempo distordu brillant", 0.80, 0.92, 0.82, 410.0, 74.0),
    ("kick acoustique bois creux naturel et propre", 0.58, 0.12, 0.48, 195.0, 24.0),
]

SNARE_RECIPES = [
    ("snare acoustique sec snap click baguette bois", 185.0, 0.20, 0.75, 0.14),
    ("snare trap court claquante tight rimshot", 215.0, 0.14, 0.88, 0.10),
    ("snare boom bap vintage chaud dusty vinyl", 168.0, 0.28, 0.58, 0.18),
    ("snare studio punchy compresse attaque franche", 195.0, 0.22, 0.82, 0.15),
    ("snare metal industriel sature mordant", 230.0, 0.26, 0.90, 0.38),
    ("snare house propre court brillante", 205.0, 0.16, 0.72, 0.12),
]

HIHAT_RECIPES = [
    ("hihat ferme sec tres court tight crisp", 0.018, 0.82, 0.10),
    ("hihat trap metallique rapide sharp tick", 0.012, 0.88, 0.14),
    ("hihat vintage 909 analogique doux", 0.026, 0.70, 0.18),
    ("hihat lo-fi sombre feutre vinyl", 0.022, 0.50, 0.22),
    ("hihat acoustique bronze naturel baguette", 0.032, 0.76, 0.08),
]

OPENHAT_RECIPES = [
    ("openhat organique bronze b20 aere brillant", 0.24, 0.80, 0.10),
    ("openhat house 909 ouvert naturel club", 0.28, 0.76, 0.16),
    ("openhat jazz acoustique cymbale douce chaleureuse", 0.34, 0.68, 0.06),
    ("openhat court sec sizzle controle", 0.16, 0.82, 0.12),
    ("openhat indus metallique sature long", 0.32, 0.86, 0.34),
]

TOM_RECIPES = [
    ("tom acoustique bois fût rond naturel", 118.0, 0.19, 0.10, 0.45),
    ("tom bas floor grave profond peau tendue", 82.0, 0.26, 0.14, 0.38),
    ("tom medium punchy attaque mailloche studio", 142.0, 0.17, 0.12, 0.58),
    ("tom haut sec tight perkussif afro", 188.0, 0.14, 0.08, 0.66),
    ("tom rock live sature energique", 108.0, 0.24, 0.30, 0.62),
]

BASS_RECIPES = [
    ("bass sub 808 profond rond warm tenue longue", "808", 0.55, 0.16, 0.22, 0.32),
    ("bass reese detuned sombre gras dnb techno", "reese", 0.62, 0.42, 0.58, 0.46),
    ("bass acid 303 resonant filtre mordant glide", "acid", 0.38, 0.52, 0.84, 0.78),
    ("bass pluck court punchy percussif house", "pluck", 0.24, 0.28, 0.72, 0.68),
    ("bass fm growl metallique sature agresif", "fm", 0.48, 0.66, 0.76, 0.64),
    ("bass analogique chaude moog propre ronde", "analog", 0.46, 0.26, 0.54, 0.40),
]

BELL_RECIPES = [
    ("bell cloche courte percussive bronze impact net", 0.22, 0.72, 0.12),
    ("bell tubulaire metallique brillante attaque franche", 0.28, 0.82, 0.18),
    ("bell douce sombre feutree carillon studio", 0.26, 0.45, 0.08),
    ("bell trap percussive claquante courte cristalline", 0.17, 0.78, 0.22),
    ("bell industrielle metallique tendue saturee", 0.24, 0.88, 0.36),
]

FLUTE_RECIPES = [
    ("flute traversiere douce aeree souffle naturel vibrato", 0.62, 0.34, 0.06),
    ("flute traversiere acoustique pure ronde chaleureuse", 0.70, 0.22, 0.04),
    ("flute traversiere expressive chiff embouchure brillante", 0.58, 0.48, 0.08),
    ("flute traversiere sombre boisee cinema douce", 0.76, 0.26, 0.05),
]

HARP_RECIPES = [
    ("harpe celtique profonde nylon chaleureuse resonnante", 0.52, 0.42, 0.08),
    ("harpe acoustique concert table epicea brillante", 0.60, 0.62, 0.06),
    ("harpe douce feutree intime pincement doigt", 0.48, 0.30, 0.04),
    ("harpe cinematique ample mystique harmoniques", 0.68, 0.54, 0.10),
]

VIOLIN_RECIPES = [
    ("violon archet expressif long vibrato chaleureux", 0.88, 0.46, 0.12),
    ("violon solo acoustique colophane bois naturel", 0.82, 0.58, 0.16),
    ("violon legato doux sombre orchestre tenue longue", 0.96, 0.36, 0.08),
    ("violon baroque brillant mordant archet franc", 0.78, 0.64, 0.14),
]

PIANO_RECIPES = [
    ("piano acoustique queue feutre chaud table epicea", 0.52, 0.42, 0.08),
    ("piano droit intime vintage bois marteau doux", 0.44, 0.32, 0.12),
    ("piano studio brillant percussif attaque nette", 0.48, 0.66, 0.10),
    ("piano cinema profond sombre unisson naturel", 0.60, 0.38, 0.07),
]

GUITAR_RECIPES = [
    ("guitare acoustique folk court mediator impact naturel", 0.34, 0.62, 0.10),
    ("guitare nylon classique douce ronde boisee", 0.38, 0.40, 0.06),
    ("guitare electrique clean seche brillante funk", 0.30, 0.74, 0.14),
    ("guitare dreadnought chaude cordes acier attaque franche", 0.36, 0.56, 0.12),
]

ACCORDION_RECIPES = [
    ("accordeon musette chaud anche libre bois sans bruit", 0.56, 0.44, 0.10),
    ("accordeon francais expressif soufflet rond naturel", 0.64, 0.36, 0.08),
    ("accordeon jazz sombre chaleureux unisson leger", 0.58, 0.30, 0.09),
    ("accordeon folk brillant attaque vive sans souffle", 0.50, 0.56, 0.12),
]


def _normalize_and_pad(sig: np.ndarray, target_peak: float = 0.94, fade_ms: float = 8.0) -> np.ndarray:
    n = len(sig)
    fade = min(n, int((fade_ms / 1000.0) * SAMPLE_RATE))
    if fade > 0:
        sig[-fade:] *= np.linspace(1.0, 0.0, fade)
    peak = float(np.max(np.abs(sig)))
    if peak > 1e-5:
        sig = (sig / peak) * target_peak
    padded = np.zeros(FIXED_SAMPLES, dtype=np.float32)
    copy_n = min(FIXED_SAMPLES, n)
    padded[:copy_n] = sig[:copy_n].astype(np.float32)
    return padded


def _one_pole_lp(x: np.ndarray, cutoff_hz: float | np.ndarray) -> np.ndarray:
    if np.ndim(cutoff_hz) == 0:
        c = float(np.clip(float(cutoff_hz), 40.0, SAMPLE_RATE * 0.45))
        alpha = float(np.exp(-2.0 * np.pi * c / SAMPLE_RATE))
        out = np.empty_like(x)
        y = 0.0
        for i in range(len(x)):
            y = (1.0 - alpha) * x[i] + alpha * y
            out[i] = y
        return out
    c_arr = np.clip(np.asarray(cutoff_hz, dtype=np.float64), 40.0, SAMPLE_RATE * 0.45)
    alpha_arr = np.exp(-2.0 * np.pi * c_arr / SAMPLE_RATE)
    n = len(x)
    if len(alpha_arr) != n:
        alpha_arr = np.interp(np.linspace(0.0, 1.0, n), np.linspace(0.0, 1.0, len(alpha_arr)), alpha_arr)
    out = np.empty_like(x)
    y = 0.0
    for i in range(n):
        a = float(alpha_arr[i])
        y = (1.0 - a) * x[i] + a * y
        out[i] = y
    return out


def _one_pole_hp(x: np.ndarray, cutoff_hz: float) -> np.ndarray:
    return x - _one_pole_lp(x, cutoff_hz)


def _apply_drive(sig: np.ndarray, drive: float) -> np.ndarray:
    if drive <= 0.04:
        return sig
    gain = 1.0 + drive * 5.0
    return np.tanh(sig * gain) / np.tanh(gain)


def synthesize_kick(
    rng: np.random.Generator,
    duration_ms: int,
    sub_hz: float,
    body_ratio: float,
    drive: float,
    click_gain: float,
    start_hz: float,
    pitch_decay_ms: float,
) -> np.ndarray:
    dur_sec = duration_ms / 1000.0
    n = int(dur_sec * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE

    pitch_tau = max(0.004, (pitch_decay_ms / 1000.0) / 3.2)
    body_tau = max(0.025, (dur_sec * body_ratio) / 2.6)

    inst_hz = sub_hz + (start_hz - sub_hz) * np.exp(-t / pitch_tau)
    phase = np.cumsum((2.0 * np.pi * inst_hz) / SAMPLE_RATE)
    body = np.sin(phase) + 0.14 * np.sin(phase * 2.0 + 0.12)
    env = np.exp(-t / body_tau)

    click_len = min(n, int(0.014 * SAMPLE_RATE))
    click = np.zeros(n, dtype=np.float64)
    if click_len > 0:
        tc = t[:click_len]
        noise = rng.uniform(-1.0, 1.0, size=click_len)
        click[:click_len] = noise * np.exp(-tc / 0.0028) * click_gain * 0.55

    sig = _apply_drive(body * env + click, drive)
    return _normalize_and_pad(sig, 0.955, 8.0)


def synthesize_snare(
    rng: np.random.Generator,
    duration_ms: int,
    shell_hz: float,
    snappy_tau: float,
    click_gain: float,
    drive: float,
) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE

    # Corps court de caisse claire (membranes + harmonique bois)
    pitch_hz = shell_hz + (shell_hz * 1.15) * np.exp(-t / 0.008)
    phase = np.cumsum((2.0 * np.pi * pitch_hz) / SAMPLE_RATE)
    shell = (np.sin(phase) + 0.36 * np.sin(phase * 1.59 + 0.25)) * np.exp(-t / max(0.025, snappy_tau * 0.42))

    # Timbre métallique filtré (plus chaud, sans sifflement aigu excessif)
    raw_noise = rng.uniform(-1.0, 1.0, size=n)
    wires = _one_pole_lp(_one_pole_hp(raw_noise, 1150.0), 6200.0)
    wire_env = np.exp(-t / max(0.032, snappy_tau * 0.62)) * (1.0 - np.exp(-t / 0.0014))

    # Click baguette / rimshot (0..11 ms)
    click = np.zeros(n, dtype=np.float64)
    clen = min(n, int(0.011 * SAMPLE_RATE))
    if clen > 0:
        tc = t[:clen]
        stick_tone = np.sin(2.0 * np.pi * (1450.0 + rng.uniform(-180.0, 220.0)) * tc)
        stick_noise = _one_pole_lp(_one_pole_hp(rng.uniform(-1.0, 1.0, size=clen), 1800.0), 7500.0)
        click[:clen] = (0.55 * stick_tone + 0.85 * stick_noise) * np.exp(-tc / 0.0022) * click_gain * 0.95

    sig = _apply_drive(0.72 * shell + 0.78 * wires * wire_env + click, drive)
    return _normalize_and_pad(sig, 0.93, 6.0)


def synthesize_hihat(
    rng: np.random.Generator,
    duration_ms: int,
    decay_tau: float,
    brightness: float,
    drive: float,
) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE

    # 6 oscillateurs carrés inharmoniques façon TR-808/909 + bruit haute fréquence
    ratios = np.array([263.0, 400.0, 421.0, 474.0, 587.0, 845.0]) * rng.uniform(0.96, 1.06)
    metallic = np.zeros(n, dtype=np.float64)
    for f in ratios:
        ph = 2.0 * np.pi * f * t + rng.uniform(0.0, 2.0 * np.pi)
        metallic += np.sign(np.sin(ph))
    metallic /= float(len(ratios))

    air = rng.uniform(-1.0, 1.0, size=n)
    raw = 0.52 * metallic + 0.48 * air
    hp = _one_pole_hp(raw, 4800.0 + (1.0 - brightness) * 1800.0)
    bp = _one_pole_lp(hp, 8800.0 + brightness * 5600.0)

    # Enveloppe très serrée et nette (pas de traîne trop longue)
    env = np.exp(-t / max(0.009, min(0.056, decay_tau)))
    attack_tick = np.exp(-t / 0.0018) * 0.45
    sig = _apply_drive(bp * (env + attack_tick), drive)
    return _normalize_and_pad(sig, 0.88, 4.0)


def synthesize_openhat(
    rng: np.random.Generator,
    duration_ms: int,
    decay_tau: float,
    brightness: float,
    drive: float,
) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE

    # Cymbale bronze B20 organique : 8 partiels FM inharmoniques + léger flutter + bruit aéré
    base_hz = float(rng.uniform(310.0, 415.0))
    partials = [1.0, 1.49, 2.07, 2.74, 3.63, 4.81, 6.29, 8.12]
    shimmer = np.zeros(n, dtype=np.float64)
    for idx, mult in enumerate(partials):
        pf = base_hz * mult * (1.0 + rng.uniform(-0.015, 0.015))
        mod_hz = pf * (1.62 + 0.09 * idx)
        mod_idx = (1.15 / (1.0 + 0.18 * idx)) * np.exp(-t / (decay_tau * 0.65))
        p_phase = rng.uniform(0.0, 2.0 * np.pi)
        shimmer += np.sin(2.0 * np.pi * pf * t + p_phase + mod_idx * np.sin(2.0 * np.pi * mod_hz * t)) * (
            1.0 / (1.0 + 0.25 * idx)
        )
    shimmer /= 3.2

    # Bruit sizzle bronze filtré + flutter lent
    sizzle = _one_pole_lp(_one_pole_hp(rng.uniform(-1.0, 1.0, size=n), 3200.0), 9600.0 + brightness * 4200.0)
    flutter = 1.0 + 0.08 * np.sin(2.0 * np.pi * float(rng.uniform(5.2, 8.4)) * t + rng.uniform(0.0, 6.28))
    bloom = 1.0 - np.exp(-t / 0.0085)
    env = bloom * np.exp(-t / max(0.11, decay_tau)) * flutter

    # Impact initial de baguette
    stick = np.zeros(n, dtype=np.float64)
    slen = min(n, int(0.009 * SAMPLE_RATE))
    if slen > 0:
        stick[:slen] = _one_pole_hp(rng.uniform(-1.0, 1.0, size=slen), 4200.0) * np.exp(-t[:slen] / 0.0018) * 0.55

    sig = _apply_drive((0.56 * shimmer + 0.54 * sizzle) * env + stick, drive)
    return _normalize_and_pad(sig, 0.88, 18.0)


def synthesize_tom(
    rng: np.random.Generator,
    duration_ms: int,
    root_hz: float,
    decay_tau: float,
    drive: float,
    mallet_gain: float,
) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE

    # Modes propres de membrane circulaire (fonctions de Bessel) + fût bois
    bessel_ratios = [(1.00, 1.00, 1.00), (1.59, 0.42, 0.62), (2.14, 0.24, 0.42), (2.30, 0.16, 0.34), (2.92, 0.10, 0.22)]
    drop_hz = root_hz * rng.uniform(0.45, 0.82)
    inst_hz = root_hz + drop_hz * np.exp(-t / float(rng.uniform(0.014, 0.032)))
    base_phase = np.cumsum((2.0 * np.pi * inst_hz) / SAMPLE_RATE)

    body = np.zeros(n, dtype=np.float64)
    for mult, amp, tau_scale in bessel_ratios:
        body += amp * np.sin(base_phase * mult + rng.uniform(0.0, 0.5)) * np.exp(-t / max(0.025, decay_tau * tau_scale))

    # Résonance bois du fût
    wood = np.sin(2.0 * np.pi * (root_hz * 1.48) * t) * np.exp(-t / 0.045) * 0.16

    # Frappe mailloche / peau (évite le son 808 trop lisse)
    impact = np.zeros(n, dtype=np.float64)
    ilen = min(n, int(0.016 * SAMPLE_RATE))
    if ilen > 0:
        tc = t[:ilen]
        thump_noise = _one_pole_lp(_one_pole_hp(rng.uniform(-1.0, 1.0, size=ilen), 280.0), 3200.0)
        impact[:ilen] = thump_noise * np.exp(-tc / 0.0038) * mallet_gain * 0.72

    sig = _apply_drive(body * 0.78 + wood + impact, drive)
    return _normalize_and_pad(sig, 0.93, 12.0)


def synthesize_bass(
    rng: np.random.Generator,
    duration_ms: int,
    root_hz: float,
    style: str,
    decay_tau: float,
    drive: float,
    cutoff_norm: float,
    env_amt: float,
) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE

    # Légère attaque de pitch sur 808 / pluck pour l'impact
    glide_amt = root_hz * (1.8 if style in ("808", "pluck") else 0.35)
    inst_hz = root_hz + glide_amt * np.exp(-t / (0.018 if style == "808" else 0.009))
    phase = np.cumsum((2.0 * np.pi * inst_hz) / SAMPLE_RATE)

    sub = np.sin(phase)
    if style == "reese":
        detune = float(rng.uniform(0.008, 0.018))
        p1 = np.cumsum((2.0 * np.pi * inst_hz * (1.0 - detune)) / SAMPLE_RATE)
        p2 = np.cumsum((2.0 * np.pi * inst_hz * (1.0 + detune)) / SAMPLE_RATE)
        saw1 = 2.0 * ((p1 / (2.0 * np.pi)) % 1.0) - 1.0
        saw2 = 2.0 * ((p2 / (2.0 * np.pi)) % 1.0) - 1.0
        upper = 0.5 * (saw1 + saw2)
        raw = 0.52 * sub + 0.58 * upper
    elif style == "acid":
        saw = 2.0 * ((phase / (2.0 * np.pi)) % 1.0) - 1.0
        raw = 0.38 * sub + 0.72 * saw
    elif style == "fm":
        mod = np.sin(phase * 2.0) * (1.4 + 2.4 * np.exp(-t / 0.14))
        raw = 0.48 * sub + 0.65 * np.sin(phase + mod)
    elif style == "pluck":
        tri = 2.0 * np.abs(2.0 * ((phase / (2.0 * np.pi)) % 1.0) - 1.0) - 1.0
        saw = 2.0 * ((phase / (2.0 * np.pi)) % 1.0) - 1.0
        raw = 0.55 * sub + 0.32 * tri + 0.30 * saw
    else:  # 808 / analog
        sat_harm = np.sin(phase * 2.0 + 0.1) * 0.22 + np.sin(phase * 3.0) * 0.08
        raw = 0.85 * sub + sat_harm

    # Filtre passe-bas résonant modulé par enveloppe
    base_cut = 95.0 + cutoff_norm * 1450.0
    peak_cut = min(9000.0, base_cut + env_amt * 3400.0)
    f_tau = max(0.035, 0.065 + (0.18 if style in ("acid", "reese") else 0.09))
    reso = 0.55 if style == "acid" else (0.28 if style in ("pluck", "fm") else 0.12)

    lp1 = 0.0
    lp2 = 0.0
    filtered = np.empty(n, dtype=np.float64)
    for i in range(n):
        cut = base_cut + (peak_cut - base_cut) * math.exp(-t[i] / f_tau)
        f = min(0.65, 2.0 * math.sin(math.pi * min(cut, SAMPLE_RATE * 0.30) / SAMPLE_RATE))
        q = max(0.2, 1.0 - reso * 0.82)
        hp = raw[i] - lp2 - q * (lp1 - lp2)
        lp1 += f * hp
        lp2 += f * lp1
        filtered[i] = lp2

    amp_env = (1.0 - np.exp(-t / 0.004)) * np.exp(-t / max(0.10, decay_tau))
    sig = _apply_drive(filtered * amp_env, drive)
    return _normalize_and_pad(sig, 0.94, 14.0)


def _biquad_bandpass(x: np.ndarray, freq_hz: float, q: float) -> np.ndarray:
    f0 = float(np.clip(freq_hz, 40.0, SAMPLE_RATE * 0.42))
    w0 = 2.0 * math.pi * f0 / SAMPLE_RATE
    alpha = math.sin(w0) / (2.0 * max(0.3, q))
    b0 = alpha
    b2 = -alpha
    a0 = 1.0 + alpha
    a1 = -2.0 * math.cos(w0)
    a2 = 1.0 - alpha
    b0 /= a0; b2 /= a0; a1 /= a0; a2 /= a0
    out = np.empty_like(x)
    x1 = x2 = y1 = y2 = 0.0
    for i in range(len(x)):
        xn = float(x[i])
        yn = b0 * xn + b2 * x2 - a1 * y1 - a2 * y2
        x2 = x1; x1 = xn; y2 = y1; y1 = yn
        out[i] = yn
    return out


def _karplus_strong(rng: np.random.Generator, n: int, f0: float, damp: float, bright: float, decay_tau: float, bend_amt: float = 0.0) -> np.ndarray:
    base_delay = float(np.clip(SAMPLE_RATE / max(45.0, f0), 18.0, 1400.0))
    buf_size = int(math.ceil(base_delay)) + 16
    buf = np.zeros(buf_size, dtype=np.float64)
    init_len = min(buf_size, int(base_delay))
    noise = rng.uniform(-1.0, 1.0, size=init_len)
    # Excitateur filtre + encoche de pincement
    lp = _one_pole_lp(noise, 700.0 + bright * 4600.0)
    notch = max(2, int(init_len * rng.uniform(0.16, 0.30)))
    for i in range(init_len):
        comb = lp[i] - 0.55 * (lp[i - notch] if i >= notch else 0.0)
        buf[i] = comb

    out = np.empty(n, dtype=np.float64)
    w = 0
    prev = 0.0
    loss = float(np.exp(-1.0 / max(150.0, decay_tau * f0)))
    for i in range(n):
        t = i / SAMPLE_RATE
        pitch_mult = 1.0 + bend_amt * math.exp(-t / 0.018)
        cur_delay = max(10.0, min(float(buf_size - 2), base_delay / pitch_mult))
        rpos = w - cur_delay
        while rpos < 0.0:
            rpos += float(buf_size)
        i0 = int(rpos) % buf_size
        i1 = (i0 + 1) % buf_size
        frac = rpos - math.floor(rpos)
        s = buf[i0] * (1.0 - frac) + buf[i1] * frac
        out[i] = s
        lp_s = damp * prev + (1.0 - damp) * s
        prev = s
        buf[w] = lp_s * loss
        w = (w + 1) % buf_size
    return out


def synthesize_bell(rng: np.random.Generator, duration_ms: int, f0: float, decay_tau: float, brightness: float, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    # Hybride drum/instrument : splash FM bref + partiels bronze amortis + knock
    ratios = [(1.0, 0.85, 0.90), (2.0, 0.42, 0.62), (2.40, 0.34, 0.48), (3.0, 0.24, 0.36), (4.18, 0.16, 0.24), (5.43, 0.10, 0.16)]
    sig = np.zeros(n, dtype=np.float64)
    for mult, amp, tscale in ratios:
        pf = f0 * mult * (1.0 + rng.uniform(-0.004, 0.004))
        sig += amp * np.sin(2.0 * math.pi * pf * t + rng.uniform(0.0, 6.28)) * np.exp(-t / max(0.025, decay_tau * tscale))
    # Splash FM metallic + battant percussif
    mod = np.sin(2.0 * math.pi * f0 * 3.51 * t) * (1.6 + brightness * 2.2) * np.exp(-t / 0.022)
    fm_splash = np.sin(2.0 * math.pi * f0 * t + mod) * np.exp(-t / 0.035) * 0.45
    knock = np.sin(2.0 * math.pi * (f0 * 0.52) * t) * np.exp(-t / 0.016) * 0.36
    clapper_len = min(n, int(0.009 * SAMPLE_RATE))
    clapper = np.zeros(n, dtype=np.float64)
    if clapper_len > 0:
        clapper[:clapper_len] = _one_pole_hp(rng.uniform(-1.0, 1.0, size=clapper_len), 1800.0) * np.exp(-t[:clapper_len] / 0.0018) * 0.48
    total = _apply_drive((0.68 * sig + fm_splash + knock + clapper) * (1.0 - np.exp(-t / 0.0012)), drive)
    return _normalize_and_pad(total, 0.90, 12.0)


def synthesize_flute(rng: np.random.Generator, duration_ms: int, f0: float, decay_tau: float, breath: float, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    vib_rate = float(rng.uniform(4.7, 5.6))
    vib_onset = np.clip((t - 0.14) / 0.18, 0.0, 1.0)
    vib = np.sin(2.0 * math.pi * vib_rate * t) * vib_onset
    inst_hz = f0 * (1.0 + 0.007 * vib)
    phase = np.cumsum((2.0 * math.pi * inst_hz) / SAMPLE_RATE)
    # Tube cylindrique ouvert : fondamentale pure dominante + 2f0/3f0 progressifs
    bloom = 1.0 - np.exp(-t / 0.065)
    body = (np.sin(phase) + (0.28 * bloom) * np.sin(2.0 * phase + 0.15) + (0.07 * bloom) * np.sin(3.0 * phase)) * (1.0 + 0.07 * vib)
    # Turbulence d'air bandpass accordee sur f0 et 2f0 (pas de souffle large bande!)
    raw_air = rng.uniform(-1.0, 1.0, size=n)
    air_f0 = _biquad_bandpass(raw_air, f0, 7.0)
    air_2f0 = _biquad_bandpass(raw_air, f0 * 2.0, 5.5)
    chiff = _biquad_bandpass(raw_air, f0 * 3.1, 3.0) * np.exp(-t / 0.018) * 0.42
    air = (0.14 + 0.22 * breath) * (0.65 * air_f0 + 0.35 * air_2f0) + chiff * breath
    env = (1.0 - np.exp(-t / 0.042)) * np.exp(-t / max(0.28, decay_tau))
    total = _apply_drive((0.78 * body + air) * env, drive)
    return _normalize_and_pad(total, 0.88, 22.0)


def synthesize_harp(rng: np.random.Generator, duration_ms: int, f0: float, decay_tau: float, brightness: float, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    s1 = _karplus_strong(rng, n, f0, 0.42, brightness, decay_tau * 1.15, 0.008)
    s2 = _karplus_strong(rng, n, f0 * 2.0, 0.50, brightness * 0.7, decay_tau * 0.85, 0.0)
    # Table d'harmonie epicea chaude
    sb = 0.22 * np.sin(2.0 * math.pi * f0 * t) * np.exp(-t / max(0.18, decay_tau * 0.65))
    sb += 0.12 * np.sin(2.0 * math.pi * (f0 * 0.5) * t) * np.exp(-t / max(0.16, decay_tau * 0.55))
    total = _apply_drive((0.76 * s1 + 0.28 * s2 + sb) * (1.0 - np.exp(-t / 0.0028)), drive)
    return _normalize_and_pad(total, 0.90, 20.0)


def synthesize_violin(rng: np.random.Generator, duration_ms: int, f0: float, decay_tau: float, brightness: float, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    vib_rate = float(rng.uniform(5.2, 6.2))
    vib_onset = np.clip((t - 0.16) / 0.20, 0.0, 1.0)
    inst_hz = f0 * (1.0 + 0.011 * np.sin(2.0 * math.pi * vib_rate * t) * vib_onset)
    phase = np.cumsum((2.0 * math.pi * inst_hz) / SAMPLE_RATE)
    # Onde archet Helmholtz en dents de scie adoucie + formants de caisse bois
    bowed = 2.0 * ((phase / (2.0 * math.pi)) % 1.0) - 1.0
    rosin = _one_pole_lp(_one_pole_hp(rng.uniform(-1.0, 1.0, size=n), 1200.0), 4800.0) * 0.06
    sig = _one_pole_lp(bowed + rosin, 1800.0 + brightness * 3400.0)
    f1 = _biquad_bandpass(sig, 460.0, 2.2) * 0.60
    f2 = _biquad_bandpass(sig, 1180.0, 2.6) * 0.38
    f3 = _biquad_bandpass(sig, 2750.0, 3.0) * 0.22
    env = (1.0 - np.exp(-t / 0.095)) * np.exp(-t / max(0.45, decay_tau))
    total = _apply_drive((0.36 * sig + f1 + f2 + f3) * env, drive)
    return _normalize_and_pad(total, 0.88, 28.0)


def synthesize_piano(rng: np.random.Generator, duration_ms: int, f0: float, decay_tau: float, brightness: float, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    b_inharm = float(np.clip(0.00018 * (f0 / 261.63) ** 1.35, 0.00008, 0.0018))
    sig = np.zeros(n, dtype=np.float64)
    # 10 partiels etires (unisson triple + decroissance double etage)
    for k in range(1, 11):
        fk = f0 * k * math.sqrt(1.0 + b_inharm * k * k)
        if fk >= SAMPLE_RATE * 0.42:
            break
        amp = (1.0 / (k ** (1.15 - brightness * 0.38)))
        fast_tau = max(0.03, (decay_tau * 0.28) / (1.0 + 0.32 * k))
        slow_tau = max(0.08, decay_tau / (1.0 + 0.24 * k))
        p_env = 0.55 * np.exp(-t / fast_tau) + 0.45 * np.exp(-t / slow_tau)
        for det in (-0.0014, 0.0, 0.0014):
            sig += (amp / 3.0) * np.sin(2.0 * math.pi * fk * (1.0 + det) * t + rng.uniform(0.0, 0.4)) * p_env
    # Marteau feutre non lineaire + bruit sourd de touche
    hammer_len = min(n, int(0.015 * SAMPLE_RATE))
    hammer = np.zeros(n, dtype=np.float64)
    if hammer_len > 0:
        th = t[:hammer_len]
        felt = _one_pole_lp(rng.uniform(-1.0, 1.0, size=hammer_len), 900.0 + brightness * 1800.0)
        hammer[:hammer_len] = felt * np.exp(-th / 0.0032) * 0.45 + np.sin(2.0 * math.pi * 115.0 * th) * np.exp(-th / 0.006) * 0.22
    total = _apply_drive((0.76 * sig + hammer) * (1.0 - np.exp(-t / 0.0020)), drive)
    return _normalize_and_pad(total, 0.92, 18.0)


def synthesize_guitar(rng: np.random.Generator, duration_ms: int, f0: float, decay_tau: float, brightness: float, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    ks = _karplus_strong(rng, n, f0, 0.34, brightness, decay_tau, bend_amt=0.024)
    # Caisse dreadnought + attaque mediator franche
    body = 0.28 * _biquad_bandpass(ks, 195.0, 2.5) + 0.18 * _biquad_bandpass(ks, 420.0, 2.8)
    plen = min(n, int(0.009 * SAMPLE_RATE))
    pick = np.zeros(n, dtype=np.float64)
    if plen > 0:
        pick[:plen] = _one_pole_lp(_one_pole_hp(rng.uniform(-1.0, 1.0, size=plen), 900.0), 5800.0) * np.exp(-t[:plen] / 0.0018) * 0.62
    total = _apply_drive((0.78 * ks + body + pick) * (1.0 - np.exp(-t / 0.0014)), drive)
    return _normalize_and_pad(total, 0.92, 12.0)


def synthesize_accordion(rng: np.random.Generator, duration_ms: int, f0: float, decay_tau: float, brightness: float, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    # Triple anche libre musette + basse douce, ZERO bruit blanc continu de fond!
    sig = np.zeros(n, dtype=np.float64)
    for det, w in ((-0.0065, 0.32), (0.0, 0.44), (0.0065, 0.32)):
        rf = f0 * (1.0 + det)
        ph = 2.0 * math.pi * rf * t + rng.uniform(0.0, 6.28)
        reed = np.sin(ph) + 0.48 * np.sin(2.0 * ph + 0.2) + 0.30 * np.sin(3.0 * ph) + 0.16 * np.sin(4.0 * ph) + 0.09 * np.sin(5.0 * ph)
        sig += w * reed
    sig += 0.22 * np.sin(2.0 * math.pi * (f0 * 0.5) * t)
    sig = _one_pole_lp(sig, 1400.0 + brightness * 2400.0)
    # Micro-soupape uniquement sur les 20 premieres ms (aucun bruit de fond en sustain)
    vlen = min(n, int(0.020 * SAMPLE_RATE))
    valve = np.zeros(n, dtype=np.float64)
    if vlen > 0:
        valve[:vlen] = _one_pole_lp(rng.uniform(-1.0, 1.0, size=vlen), 620.0) * np.exp(-t[:vlen] / 0.005) * 0.08
    bellows = (1.0 - np.exp(-t / 0.028)) * np.exp(-t / max(0.32, decay_tau)) * (1.0 + 0.05 * np.sin(2.0 * math.pi * 4.2 * t))
    total = _apply_drive(0.75 * sig * bellows + valve, drive)
    return _normalize_and_pad(total, 0.90, 22.0)


def _resonator_bp(x: np.ndarray, freq_hz: float, bw_hz: float) -> np.ndarray:
    f = float(np.clip(freq_hz, 80.0, SAMPLE_RATE * 0.42))
    r = float(np.clip(np.exp(-math.pi * max(25.0, bw_hz) / SAMPLE_RATE), 0.70, 0.985))
    c1 = 2.0 * r * math.cos(2.0 * math.pi * f / SAMPLE_RATE)
    c2 = -(r * r)
    g = 1.0 - r
    out = np.empty_like(x)
    y1 = 0.0
    y2 = 0.0
    for i in range(len(x)):
        y = g * x[i] + c1 * y1 + c2 * y2
        y2 = y1
        y1 = y
        out[i] = y
    return out


def synthesize_synth_lead(rng: np.random.Generator, duration_ms: int, f0: float, arch: str, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    vib = 1.0 + 0.0055 * np.sin(2.0 * math.pi * 5.4 * t) * np.clip((t - 0.08) / 0.16, 0.0, 1.0)
    hz = f0 * vib
    if arch == "supersaw":
        sig = np.zeros(n, dtype=np.float64)
        for det in (-0.018, -0.008, 0.0, 0.008, 0.019):
            ph = np.cumsum((hz * (1.0 + det)) / SAMPLE_RATE) % 1.0
            sig += (2.0 * ph - 1.0) * 0.22
        sig += 0.22 * np.sin(np.cumsum((math.pi * hz) / SAMPLE_RATE))
    elif arch == "fm":
        ph_c = np.cumsum((2.0 * math.pi * hz) / SAMPLE_RATE)
        ratio = 2.0 if rng.random() < 0.5 else 3.0
        ph_m = np.cumsum((2.0 * math.pi * hz * ratio) / SAMPLE_RATE)
        idx = 1.3 + 4.0 * np.exp(-t / 0.16)
        sig = np.sin(ph_c + np.sin(ph_m) * idx)
    elif arch == "square":
        ph = np.cumsum(hz / SAMPLE_RATE) % 1.0
        pw = 0.5 + 0.26 * np.sin(2.0 * math.pi * 2.5 * t)
        raw = np.where(ph < pw, 0.85, -0.85) + 0.25 * np.where(((ph * 2.0) % 1.0) < 0.25, 1.0, -1.0)
        sig = np.round(raw * 6.0) / 6.0
    elif arch == "vocal":
        ph = np.cumsum(hz / SAMPLE_RATE) % 1.0
        src = 2.0 * ph - 1.0
        sig = 0.75 * _resonator_bp(src, 680.0, 110.0) + 0.55 * _resonator_bp(src, 1480.0, 150.0) + 0.18 * src
    else:
        ph = np.cumsum(hz / SAMPLE_RATE) % 1.0
        sync = (ph * (2.2 + 1.8 * np.exp(-t / 0.14))) % 1.0
        sig = 0.75 * np.sin((2.0 * sync - 1.0) * 3.4) + 0.25 * (2.0 * ph - 1.0)
    sig = _one_pole_lp(sig, 5800.0 if arch != "hard" else 7600.0)
    env = (1.0 - np.exp(-t / 0.008)) * np.exp(-t / max(0.24, duration_ms / 1200.0))
    return _normalize_and_pad(_apply_drive(sig * env, drive), 0.92, 16.0)


def synthesize_synth_pad(rng: np.random.Generator, duration_ms: int, f0: float, arch: str, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    u = np.clip(t / max(0.2, duration_ms / 1000.0), 0.0, 1.0)
    sig = np.zeros(n, dtype=np.float64)
    if arch == "glass":
        for cr, mr in ((1.0, 2.0), (1.498, 3.5), (2.0, 4.0), (3.002, 5.0)):
            ph_c = 2.0 * math.pi * (f0 * 0.5 * cr) * t
            ph_m = 2.0 * math.pi * (f0 * 0.5 * mr) * t
            sig += np.sin(ph_c + np.sin(ph_m) * (0.9 * np.sin(math.pi * u) + 0.35)) * 0.26
    elif arch == "dark":
        for ratio in (0.5, 1.0, 1.1892, 1.7818):
            ph = (f0 * 0.5 * ratio * t) % 1.0
            sig += (0.65 * np.sin(2.0 * math.pi * ph) + 0.35 * (2.0 * ph - 1.0)) * 0.28
        sig = _one_pole_lp(sig, 920.0)
    elif arch == "choir":
        raw = np.zeros(n, dtype=np.float64)
        for ratio in (1.0, 1.005, 1.498, 2.002):
            ph = (f0 * 0.5 * ratio * t) % 1.0
            raw += (2.0 * ph - 1.0) * 0.25
        sig = 0.72 * _resonator_bp(raw, 620.0, 120.0) + 0.50 * _resonator_bp(raw, 1120.0, 160.0) + 0.14 * raw
    elif arch == "strings":
        for idx, det in enumerate((-0.014, -0.007, -0.002, 0.003, 0.008, 0.015)):
            oct_m = 2.0 if idx == 5 else 1.0
            ph = np.cumsum((f0 * 0.5 * oct_m * (1.0 + det + 0.003 * np.sin(2.0 * math.pi * (1.2 + idx * 0.3) * t))) / SAMPLE_RATE) % 1.0
            sig += (2.0 * ph - 1.0) * 0.18
    else:
        for ratio, det in ((0.5, -0.008), (1.0, -0.003), (1.005, 0.004), (1.498, 0.008), (2.003, -0.006)):
            ph = (f0 * 0.5 * ratio * (1.0 + det) * t) % 1.0
            tri = 4.0 * np.abs(ph - 0.5) - 1.0
            sig += (0.55 * (2.0 * ph - 1.0) + 0.45 * tri) * 0.22
    sig = _one_pole_lp(sig, 4200.0 if arch != "dark" else 1100.0)
    atk = np.clip(t / 0.16, 0.0, 1.0)
    atk = 0.5 - 0.5 * np.cos(math.pi * atk)
    rel = np.where(u > 0.76, np.cos(((u - 0.76) / 0.24) * (math.pi * 0.5)), 1.0)
    return _normalize_and_pad(_apply_drive(sig * atk * np.maximum(0.0, rel), drive), 0.88, 24.0)


def synthesize_synth_stab(rng: np.random.Generator, duration_ms: int, f0: float, arch: str, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    chords = {
        "minor": (1.0, 1.1892, 1.4983, 1.7818),
        "major": (1.0, 1.2599, 1.4983, 1.8877),
        "organ": (1.0, 1.1892, 1.4983, 2.0000),
        "rave":  (1.0, 1.4983, 2.0000, 2.3784),
        "sus":   (1.0, 1.1225, 1.4983, 2.2449),
    }
    chord = chords.get(arch, chords["minor"])
    sig = np.zeros(n, dtype=np.float64)
    bend = (1.0 - 0.13 * np.exp(-t / 0.045)) if arch == "rave" else 1.0
    for ratio in chord:
        hz = f0 * 0.5 * ratio * bend
        ph = np.cumsum(hz / SAMPLE_RATE) % 1.0
        ph2 = np.cumsum((hz * (1.016 if arch == "rave" else 1.006)) / SAMPLE_RATE) % 1.0
        if arch == "organ":
            sig += (np.sin(2.0 * math.pi * ph + np.sin(8.0 * math.pi * ph) * np.exp(-t / 0.025)) * 0.55 + np.sin(4.0 * math.pi * ph) * 0.35) * 0.25
        elif arch == "sus":
            tri = 4.0 * np.abs(ph - 0.5) - 1.0
            sig += (0.65 * tri + 0.35 * (2.0 * ph2 - 1.0)) * 0.25
        else:
            sig += ((2.0 * ph - 1.0) * 0.5 + (2.0 * ph2 - 1.0) * 0.5) * 0.25
    tau = 0.11 if arch != "sus" else 0.22
    sig = _one_pole_lp(sig, 3800.0 if arch != "rave" else 6400.0)
    env = (1.0 - np.exp(-t / 0.003)) * np.exp(-t / tau)
    return _normalize_and_pad(_apply_drive(sig * env, drive), 0.92, 12.0)


def synthesize_synth_acid(rng: np.random.Generator, duration_ms: int, f0: float, arch: str, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    slide = (1.0 + 0.26 * np.exp(-t / 0.06) * np.cos(2.0 * math.pi * 6.0 * t)) if arch == "liquid" else (1.0 + 0.16 * np.exp(-t / 0.04))
    ph = np.cumsum((f0 * slide) / SAMPLE_RATE) % 1.0
    saw = 2.0 * ph - 1.0
    sq = np.where(ph < 0.5, 0.86, -0.86)
    if arch == "square":
        osc = 0.84 * sq + 0.16 * saw
    elif arch == "drive":
        osc = 0.78 * np.tanh(saw * 2.6) + 0.26 * sq
    elif arch == "liquid":
        osc = 0.32 * np.sin(2.0 * math.pi * ph) + 0.68 * saw
    else:
        osc = saw if arch == "saw" else (0.72 * saw + 0.28 * sq)
    lp1 = lp2 = lp3 = 0.0
    out = np.empty(n, dtype=np.float64)
    reso = 0.86 if arch == "scream" else (0.74 if arch == "liquid" else 0.62)
    base_c = 190.0 if arch == "square" else 280.0
    peak_c = 7800.0 if arch == "scream" else 5200.0
    acc_tau = 0.14 if arch == "scream" else 0.095
    for i in range(n):
        fe = math.exp(-t[i] / acc_tau)
        fc = base_c + (peak_c - base_c) * fe * fe
        f = min(0.68, (2.0 * math.pi * fc) / SAMPLE_RATE)
        lp1 += f * (osc[i] - lp1 - reso * 3.8 * math.tanh(lp3 * 1.2))
        lp2 += f * (lp1 - lp2)
        lp3 += f * (lp2 - lp3)
        out[i] = (lp2 - 0.55 * lp3) if arch == "liquid" else lp3
    if arch == "drive":
        out = np.where(out >= 0.0, np.tanh(out * 4.2), np.tanh(out * 2.6))
    env = (1.0 - np.exp(-t / 0.0025)) * np.exp(-t / max(0.18, duration_ms / 1300.0))
    return _normalize_and_pad(_apply_drive(out * env, drive), 0.92, 12.0)


def synthesize_synth_brass(rng: np.random.Generator, duration_ms: int, f0: float, arch: str, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    scoop = 1.0 - (0.032 if arch == "funk" else 0.02) * np.exp(-t / 0.032)
    sig = np.zeros(n, dtype=np.float64)
    if arch == "fm":
        ph = np.cumsum((f0 * scoop) / SAMPLE_RATE)
        idx = 1.2 + 3.0 * (1.0 - np.exp(-t / 0.028)) * np.exp(-t / 0.25)
        sig = np.sin(2.0 * math.pi * ph + np.sin(2.0 * math.pi * ph) * idx)
    elif arch == "cinema":
        for ratio in (0.5, 0.503, 0.749, 1.002):
            ph = np.cumsum((f0 * scoop * ratio) / SAMPLE_RATE) % 1.0
            sig += (2.0 * ph - 1.0) * 0.26
    elif arch == "warm":
        for det in (-0.006, -0.002, 0.002, 0.006):
            ph = np.cumsum((f0 * scoop * (1.0 + det)) / SAMPLE_RATE) % 1.0
            tri = 4.0 * np.abs(ph - 0.5) - 1.0
            sig += (0.72 * tri + 0.28 * (2.0 * ph - 1.0)) * 0.26
    else:
        for det in (-0.009, -0.003, 0.003, 0.009):
            ph = np.cumsum((f0 * scoop * (1.0 + det * (0.45 if arch == "funk" else 1.0))) / SAMPLE_RATE) % 1.0
            sig += (2.0 * ph - 1.0) * 0.25
    bloom = (1.0 - np.exp(-t / (0.018 if arch == "funk" else 0.085))) * np.exp(-t / (0.20 if arch == "funk" else 0.65))
    sig = _one_pole_lp(sig, 550.0 + bloom * (3600.0 if arch != "warm" else 2000.0))
    atk = np.clip(t / (0.006 if arch == "funk" else 0.028), 0.0, 1.0)
    env = atk * np.exp(-t / (0.18 if arch == "funk" else max(0.32, duration_ms / 1150.0)))
    return _normalize_and_pad(_apply_drive(sig * env, drive), 0.92, 16.0)


def synthesize_pluck(rng: np.random.Generator, duration_ms: int, f0: float, decay_tau: float, brightness: float, drive: float) -> np.ndarray:
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    p1 = (f0 * t) % 1.0
    p2 = (f0 * 1.005 * t) % 1.0
    saw = 2.0 * p1 - 1.0
    tri = 4.0 * np.abs(p2 - 0.5) - 1.0
    tine = np.sin(2.0 * math.pi * p1 + np.sin(6.0 * math.pi * p1) * 1.6) * np.exp(-t / 0.024)
    osc = 0.52 * saw + 0.34 * tri + 0.32 * tine
    sig = _one_pole_lp(osc, 1200.0 + brightness * 5600.0)
    env = (1.0 - np.exp(-t / 0.002)) * np.exp(-t / max(0.05, decay_tau * 0.55))
    return _normalize_and_pad(_apply_drive(sig * env, drive), 0.90, 12.0)


VOWEL_FORMANTS: dict[str, tuple[float, float, float]] = {
    "a": (760.0, 1220.0, 2650.0),
    "e": (520.0, 1840.0, 2550.0),
    "i": (310.0, 2240.0, 2980.0),
    "o": (460.0, 880.0, 2450.0),
    "u": (340.0, 740.0, 2320.0),
}


def synthesize_vocal_formant(
    rng: np.random.Generator,
    duration_ms: int,
    f0: float,
    vowel_seq: str,
    breath: float,
    drive: float,
    is_robot: bool,
) -> np.ndarray:
    """Synthèse vocale formant multi-syllabes (pour amorçage local FR/EN)."""
    n = int((duration_ms / 1000.0) * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE
    u = np.clip(t / max(0.15, duration_ms / 1000.0), 0.0, 1.0)
    # Légère prosodie / intonation parlée ou chantée
    contour = 1.0 + 0.08 * np.sin(2.0 * math.pi * 1.15 * u) - 0.06 * u
    vib = 0.0 if is_robot else 0.007 * np.sin(2.0 * math.pi * 5.2 * t)
    hz = f0 * contour * (1.0 + vib)
    ph = np.cumsum(hz / SAMPLE_RATE) % 1.0
    # Pulse glottal Rosenberg simplifié + souffle aspiré
    glottal = np.where(ph < 0.42, 0.5 * (1.0 - np.cos(math.pi * ph / 0.42)), np.where(ph < 0.62, np.cos(math.pi * (ph - 0.42) / 0.40), 0.0))
    glottal = glottal - np.mean(glottal)
    glottal = glottal / (np.max(np.abs(glottal)) + 1e-6)
    noise = rng.uniform(-1.0, 1.0, size=n)
    src = (1.0 - breath * 0.65) * glottal + (breath * 0.85) * _one_pole_hp(noise, 1400.0)
    if is_robot:
        src = 0.7 * (2.0 * ph - 1.0) + 0.3 * glottal

    vowels = [v for v in vowel_seq.split("-") if v in VOWEL_FORMANTS] or ["a", "e", "o"]
    seg = max(1, n // len(vowels))
    out = np.zeros(n, dtype=np.float64)
    for k, v in enumerate(vowels):
        i0 = k * seg
        i1 = n if k == len(vowels) - 1 else min(n, (k + 1) * seg)
        chunk = src[i0:i1]
        if len(chunk) == 0:
            continue
        f1, f2, f3 = VOWEL_FORMANTS[v]
        # Shift léger des formants selon le registre vocal (homme/femme/enfant)
        scale = float(np.clip((f0 / 165.0) ** 0.24, 0.82, 1.24))
        v_sig = (
            0.95 * _resonator_bp(chunk, f1 * scale, 85.0)
            + 0.68 * _resonator_bp(chunk, f2 * scale, 115.0)
            + 0.34 * _resonator_bp(chunk, f3 * scale, 160.0)
        )
        # Micro-consonne plosive/fricative en début de syllabe
        c_len = min(len(chunk), int(0.024 * SAMPLE_RATE))
        if c_len > 0:
            tc = np.arange(c_len, dtype=np.float64) / SAMPLE_RATE
            cons = _one_pole_hp(rng.uniform(-1.0, 1.0, size=c_len), 1900.0) * np.exp(-tc / 0.008) * 0.28
            v_sig[:c_len] += cons
        env_s = np.sin(np.linspace(0.0, math.pi, len(chunk))) ** 0.45
        out[i0:i1] = v_sig * env_s
    fade = np.clip(t / 0.012, 0.0, 1.0)
    return _normalize_and_pad(_apply_drive(out * fade, drive), 0.92, 18.0)


def main() -> None:
    parser = argparse.ArgumentParser(description="Genere un dataset synthetique multi-instruments V1+V2+V3 pour le pipeline ONNX")
    parser.add_argument("--count", type=int, default=1300, help="Nombre total de samples (reparti entre les instruments)")
    parser.add_argument(
        "--instruments",
        type=str,
        default=",".join(DEFAULT_INSTRUMENTS),
        help="Liste separee par virgules (V1, V2, V3: synth_lead,synth_pad,synth_stab,synth_acid,synth_brass,pluck,vocal_en,vocal_fr)",
    )
    parser.add_argument("--out-dir", type=Path, default=Path("data/processed_kicks"))
    parser.add_argument("--manifest", type=Path, default=Path("data/manifest.jsonl"))
    args = parser.parse_args()

    instruments = [s.strip().lower() for s in args.instruments.split(",") if s.strip()]
    instruments = [s for s in instruments if s in ALL_INSTRUMENTS]
    if not instruments:
        instruments = list(DEFAULT_INSTRUMENTS)

    args.out_dir.mkdir(parents=True, exist_ok=True)
    args.manifest.parent.mkdir(parents=True, exist_ok=True)

    rng = np.random.default_rng(42)
    records = []
    counts: dict[str, int] = {k: 0 for k in instruments}
    # Frequences melodiques (C3..C5) pour les instruments melodiques V2/V3
    melodic_freqs = [130.81, 146.83, 164.81, 174.61, 196.00, 220.00, 246.94, 261.63, 293.66, 329.63, 349.23, 392.00, 440.00, 523.25]

    for idx in tqdm(range(args.count), desc=f"Generation seed ({len(instruments)} instruments)"):
        inst = instruments[idx % len(instruments)]
        genre = GENRES[(idx // len(instruments)) % len(GENRES)]
        sub_hz = KEY_FREQS[(idx + idx // len(instruments)) % len(KEY_FREQS)]

        if inst == "kick":
            prompt_text, ratio, drive, click_g, start_hz, pitch_ms = KICK_RECIPES[counts[inst] % len(KICK_RECIPES)]
            dur_ms = int(rng.integers(240, 920))
            wav = synthesize_kick(
                rng=rng, duration_ms=dur_ms, sub_hz=sub_hz,
                body_ratio=float(np.clip(ratio + rng.normal(0.0, 0.05), 0.45, 0.90)),
                drive=float(np.clip(drive + rng.normal(0.0, 0.08), 0.05, 0.95)),
                click_gain=float(np.clip(click_g + rng.normal(0.0, 0.08), 0.05, 0.95)),
                start_hz=float(np.clip(start_hz + rng.normal(0.0, 20.0), 120.0, 420.0)),
                pitch_decay_ms=float(np.clip(pitch_ms + rng.normal(0.0, 5.0), 16.0, 120.0)),
            )
            category = "drums"
        elif inst == "snare":
            prompt_text, shell_hz, tau, click_g, drive = SNARE_RECIPES[counts[inst] % len(SNARE_RECIPES)]
            dur_ms = int(rng.integers(180, 420))
            sub_hz = float(np.clip(shell_hz + rng.normal(0.0, 16.0), 140.0, 280.0))
            wav = synthesize_snare(
                rng=rng, duration_ms=dur_ms, shell_hz=sub_hz,
                snappy_tau=float(np.clip(tau + rng.normal(0.0, 0.04), 0.08, 0.34)),
                click_gain=float(np.clip(click_g + rng.normal(0.0, 0.08), 0.35, 1.0)),
                drive=float(np.clip(drive + rng.normal(0.0, 0.06), 0.04, 0.72)),
            )
            category = "drums"
        elif inst == "hihat":
            prompt_text, tau, bright, drive = HIHAT_RECIPES[counts[inst] % len(HIHAT_RECIPES)]
            dur_ms = int(rng.integers(90, 220))
            wav = synthesize_hihat(
                rng=rng, duration_ms=dur_ms,
                decay_tau=float(np.clip(tau + rng.normal(0.0, 0.006), 0.009, 0.056)),
                brightness=float(np.clip(bright + rng.normal(0.0, 0.08), 0.25, 1.0)),
                drive=float(np.clip(drive + rng.normal(0.0, 0.05), 0.02, 0.50)),
            )
            category = "drums"
        elif inst == "openhat":
            prompt_text, tau, bright, drive = OPENHAT_RECIPES[counts[inst] % len(OPENHAT_RECIPES)]
            dur_ms = int(rng.integers(260, 760))
            wav = synthesize_openhat(
                rng=rng, duration_ms=dur_ms,
                decay_tau=float(np.clip(tau + rng.normal(0.0, 0.05), 0.12, 0.48)),
                brightness=float(np.clip(bright + rng.normal(0.0, 0.08), 0.35, 1.0)),
                drive=float(np.clip(drive + rng.normal(0.0, 0.05), 0.02, 0.55)),
            )
            category = "drums"
        elif inst == "tom":
            prompt_text, root_hz, tau, drive, mallet_g = TOM_RECIPES[counts[inst] % len(TOM_RECIPES)]
            dur_ms = int(rng.integers(260, 660))
            sub_hz = float(np.clip(root_hz + rng.normal(0.0, 12.0), 65.0, 220.0))
            wav = synthesize_tom(
                rng=rng, duration_ms=dur_ms, root_hz=sub_hz,
                decay_tau=float(np.clip(tau + rng.normal(0.0, 0.04), 0.10, 0.38)),
                drive=float(np.clip(drive + rng.normal(0.0, 0.06), 0.04, 0.60)),
                mallet_gain=float(np.clip(mallet_g + rng.normal(0.0, 0.08), 0.20, 0.95)),
            )
            category = "drums"
        elif inst == "bass":
            prompt_text, style, tau, drive, cutoff_n, env_amt = BASS_RECIPES[counts[inst] % len(BASS_RECIPES)]
            dur_ms = int(rng.integers(320, 1100))
            sub_hz = float(KEY_FREQS[counts[inst] % len(KEY_FREQS)])
            if style in ("acid", "pluck", "fm") and rng.random() < 0.45:
                sub_hz *= 2.0
            wav = synthesize_bass(
                rng=rng, duration_ms=dur_ms, root_hz=sub_hz, style=style,
                decay_tau=float(np.clip(tau + rng.normal(0.0, 0.06), 0.14, 0.85)),
                drive=float(np.clip(drive + rng.normal(0.0, 0.07), 0.05, 0.85)),
                cutoff_norm=float(np.clip(cutoff_n + rng.normal(0.0, 0.08), 0.10, 0.98)),
                env_amt=float(np.clip(env_amt + rng.normal(0.0, 0.08), 0.15, 0.98)),
            )
            category = "bass"
        elif inst == "bell":
            prompt_text, tau, bright, drive = BELL_RECIPES[counts[inst] % len(BELL_RECIPES)]
            dur_ms = int(rng.integers(260, 560))
            f0 = float(melodic_freqs[counts[inst] % len(melodic_freqs)] * 1.5)
            sub_hz = f0 / 8.0
            wav = synthesize_bell(rng, dur_ms, f0, float(np.clip(tau + rng.normal(0.0, 0.04), 0.12, 0.36)), float(np.clip(bright + rng.normal(0.0, 0.08), 0.25, 0.98)), float(np.clip(drive + rng.normal(0.0, 0.05), 0.02, 0.55)))
            category = "keys"
        elif inst == "flute":
            prompt_text, tau, breath, drive = FLUTE_RECIPES[counts[inst] % len(FLUTE_RECIPES)]
            dur_ms = int(rng.integers(580, 1080))
            f0 = float(melodic_freqs[(counts[inst] + 4) % len(melodic_freqs)])
            sub_hz = f0 / 8.0
            wav = synthesize_flute(rng, dur_ms, f0, float(np.clip(tau + rng.normal(0.0, 0.08), 0.34, 1.0)), float(np.clip(breath + rng.normal(0.0, 0.08), 0.10, 0.72)), float(np.clip(drive + rng.normal(0.0, 0.03), 0.0, 0.22)))
            category = "wind"
        elif inst == "harp":
            prompt_text, tau, bright, drive = HARP_RECIPES[counts[inst] % len(HARP_RECIPES)]
            dur_ms = int(rng.integers(520, 1050))
            f0 = float(melodic_freqs[counts[inst] % len(melodic_freqs)])
            sub_hz = f0 / 4.0
            wav = synthesize_harp(rng, dur_ms, f0, float(np.clip(tau + rng.normal(0.0, 0.08), 0.28, 0.92)), float(np.clip(bright + rng.normal(0.0, 0.08), 0.20, 0.85)), float(np.clip(drive + rng.normal(0.0, 0.03), 0.0, 0.25)))
            category = "strings"
        elif inst == "violin":
            prompt_text, tau, bright, drive = VIOLIN_RECIPES[counts[inst] % len(VIOLIN_RECIPES)]
            dur_ms = int(rng.integers(740, 1180))
            f0 = float(melodic_freqs[(counts[inst] + 2) % len(melodic_freqs)])
            sub_hz = f0 / 8.0
            wav = synthesize_violin(rng, dur_ms, f0, float(np.clip(tau + rng.normal(0.0, 0.10), 0.50, 1.15)), float(np.clip(bright + rng.normal(0.0, 0.08), 0.22, 0.88)), float(np.clip(drive + rng.normal(0.0, 0.04), 0.02, 0.30)))
            category = "strings"
        elif inst == "piano":
            prompt_text, tau, bright, drive = PIANO_RECIPES[counts[inst] % len(PIANO_RECIPES)]
            dur_ms = int(rng.integers(460, 920))
            f0 = float(melodic_freqs[counts[inst] % len(melodic_freqs)])
            sub_hz = f0 / 4.0
            wav = synthesize_piano(rng, dur_ms, f0, float(np.clip(tau + rng.normal(0.0, 0.07), 0.28, 0.85)), float(np.clip(bright + rng.normal(0.0, 0.08), 0.20, 0.88)), float(np.clip(drive + rng.normal(0.0, 0.03), 0.0, 0.26)))
            category = "keys"
        elif inst == "guitar":
            prompt_text, tau, bright, drive = GUITAR_RECIPES[counts[inst] % len(GUITAR_RECIPES)]
            dur_ms = int(rng.integers(320, 620))
            f0 = float(melodic_freqs[counts[inst] % (len(melodic_freqs) - 2)])
            sub_hz = f0 / 4.0
            wav = synthesize_guitar(rng, dur_ms, f0, float(np.clip(tau + rng.normal(0.0, 0.06), 0.20, 0.56)), float(np.clip(bright + rng.normal(0.0, 0.08), 0.28, 0.92)), float(np.clip(drive + rng.normal(0.0, 0.04), 0.02, 0.34)))
            category = "strings"
        elif inst == "synth_lead":
            prompt_text, arch, dur_s, drive = SYNTH_LEAD_RECIPES[counts[inst] % len(SYNTH_LEAD_RECIPES)]
            dur_ms = int(np.clip(rng.normal(dur_s * 1000.0, 90.0), 320, 1120))
            f0 = float(melodic_freqs[counts[inst] % len(melodic_freqs)])
            sub_hz = f0 / 4.0
            wav = synthesize_synth_lead(rng, dur_ms, f0, arch, float(np.clip(drive + rng.normal(0.0, 0.06), 0.06, 0.80)))
            category = "synth"
        elif inst == "synth_pad":
            prompt_text, arch, dur_s, drive = SYNTH_PAD_RECIPES[counts[inst] % len(SYNTH_PAD_RECIPES)]
            dur_ms = int(np.clip(rng.normal(dur_s * 1000.0, 80.0), 650, 1180))
            f0 = float(melodic_freqs[(counts[inst] + 3) % len(melodic_freqs)])
            sub_hz = f0 / 4.0
            wav = synthesize_synth_pad(rng, dur_ms, f0, arch, float(np.clip(drive + rng.normal(0.0, 0.04), 0.04, 0.42)))
            category = "synth"
        elif inst == "synth_stab":
            prompt_text, arch, dur_s, drive = SYNTH_STAB_RECIPES[counts[inst] % len(SYNTH_STAB_RECIPES)]
            dur_ms = int(np.clip(rng.normal(dur_s * 1000.0, 45.0), 180, 560))
            f0 = float(melodic_freqs[(counts[inst] + 1) % len(melodic_freqs)])
            sub_hz = f0 / 4.0
            wav = synthesize_synth_stab(rng, dur_ms, f0, arch, float(np.clip(drive + rng.normal(0.0, 0.07), 0.06, 0.85)))
            category = "synth"
        elif inst == "synth_acid":
            prompt_text, arch, dur_s, drive = SYNTH_ACID_RECIPES[counts[inst] % len(SYNTH_ACID_RECIPES)]
            dur_ms = int(np.clip(rng.normal(dur_s * 1000.0, 55.0), 200, 620))
            f0 = float(KEY_FREQS[counts[inst] % len(KEY_FREQS)] * 2.0)
            sub_hz = f0 / 2.0
            wav = synthesize_synth_acid(rng, dur_ms, f0, arch, float(np.clip(drive + rng.normal(0.0, 0.07), 0.12, 0.90)))
            category = "synth"
        elif inst == "synth_brass":
            prompt_text, arch, dur_s, drive = SYNTH_BRASS_RECIPES[counts[inst] % len(SYNTH_BRASS_RECIPES)]
            dur_ms = int(np.clip(rng.normal(dur_s * 1000.0, 80.0), 240, 1100))
            f0 = float(melodic_freqs[(counts[inst] + 2) % len(melodic_freqs)])
            sub_hz = f0 / 4.0
            wav = synthesize_synth_brass(rng, dur_ms, f0, arch, float(np.clip(drive + rng.normal(0.0, 0.06), 0.06, 0.72)))
            category = "synth"
        elif inst == "pluck":
            prompt_text, tau, bright, drive = PLUCK_RECIPES[counts[inst] % len(PLUCK_RECIPES)]
            dur_ms = int(rng.integers(220, 520))
            f0 = float(melodic_freqs[counts[inst] % len(melodic_freqs)])
            sub_hz = f0 / 4.0
            wav = synthesize_pluck(rng, dur_ms, f0, float(np.clip(tau + rng.normal(0.0, 0.04), 0.10, 0.42)), float(np.clip(bright + rng.normal(0.0, 0.08), 0.25, 0.96)), float(np.clip(drive + rng.normal(0.0, 0.04), 0.04, 0.40)))
            category = "keys"
        elif inst == "vocal_en":
            prompt_text, base_hz, seq, breath, drive, is_rob = VOCAL_EN_RECIPES[counts[inst] % len(VOCAL_EN_RECIPES)]
            dur_ms = int(rng.integers(520, 1160))
            f0 = float(np.clip(base_hz + rng.normal(0.0, 18.0), 75.0, 380.0))
            sub_hz = f0 / 2.0
            wav = synthesize_vocal_formant(rng, dur_ms, f0, seq, float(np.clip(breath + rng.normal(0.0, 0.06), 0.04, 0.72)), float(np.clip(drive + rng.normal(0.0, 0.05), 0.04, 0.80)), is_rob)
            category = "vocal"
        elif inst == "vocal_fr":
            prompt_text, base_hz, seq, breath, drive, is_rob = VOCAL_FR_RECIPES[counts[inst] % len(VOCAL_FR_RECIPES)]
            dur_ms = int(rng.integers(540, 1160))
            f0 = float(np.clip(base_hz + rng.normal(0.0, 18.0), 72.0, 395.0))
            sub_hz = f0 / 2.0
            wav = synthesize_vocal_formant(rng, dur_ms, f0, seq, float(np.clip(breath + rng.normal(0.0, 0.06), 0.04, 0.74)), float(np.clip(drive + rng.normal(0.0, 0.05), 0.04, 0.82)), is_rob)
            category = "vocal"
        else:  # accordion
            prompt_text, tau, bright, drive = ACCORDION_RECIPES[counts[inst] % len(ACCORDION_RECIPES)]
            dur_ms = int(rng.integers(480, 960))
            f0 = float(melodic_freqs[counts[inst] % len(melodic_freqs)])
            sub_hz = f0 / 4.0
            wav = synthesize_accordion(rng, dur_ms, f0, float(np.clip(tau + rng.normal(0.0, 0.08), 0.34, 0.88)), float(np.clip(bright + rng.normal(0.0, 0.08), 0.22, 0.84)), float(np.clip(drive + rng.normal(0.0, 0.03), 0.02, 0.24)))
            category = "wind"

        file_path = args.out_dir / f"seed_{inst}_{counts[inst]:04d}.wav"
        sf.write(file_path, wav, SAMPLE_RATE, subtype="PCM_24")
        counts[inst] += 1

        records.append({
            "file": str(file_path),
            "source_name": file_path.name,
            "duration_ms": dur_ms,
            "sub_hz": round(float(np.clip(sub_hz, 30.0, 90.0)), 2),
            "genre": genre,
            "prompt": f"{prompt_text} {genre.lower()}",
            "category": category,
            "sound_type": inst,
        })

    with args.manifest.open("w", encoding="utf-8") as f:
        for rec in records:
            f.write(json.dumps(rec, ensure_ascii=False) + "\n")

    print(f"Seed dataset genere : {len(records)} samples ({counts}) -> {args.manifest}")


if __name__ == "__main__":
    main()
