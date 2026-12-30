import type { KickDspParams, MusicalKeyOption, SoundType, TailShape } from "../types/plugin";
import { EXTENDED_BASE_PROFILES, generateExtendedRandomPrompt } from "./extendedMeta";

export const MUSICAL_KEYS: MusicalKeyOption[] = [
  { id: "free", label: "Libre (selon prompt)", freqHz: null },
  { id: "C1", label: "C1 — 32.70 Hz", freqHz: 32.7 },
  { id: "C#1", label: "C#1 — 34.65 Hz", freqHz: 34.65 },
  { id: "D1", label: "D1 — 36.71 Hz", freqHz: 36.71 },
  { id: "D#1", label: "D#1 — 38.89 Hz", freqHz: 38.89 },
  { id: "E1", label: "E1 — 41.20 Hz", freqHz: 41.2 },
  { id: "F1", label: "F1 — 43.65 Hz", freqHz: 43.65 },
  { id: "F#1", label: "F#1 — 46.25 Hz", freqHz: 46.25 },
  { id: "G1", label: "G1 — 49.00 Hz", freqHz: 49.0 },
  { id: "G#1", label: "G#1 — 51.91 Hz", freqHz: 51.91 },
  { id: "A1", label: "A1 — 55.00 Hz", freqHz: 55.0 },
  { id: "A#1", label: "A#1 — 58.27 Hz", freqHz: 58.27 },
  { id: "B1", label: "B1 — 61.74 Hz", freqHz: 61.74 },
  { id: "C2", label: "C2 — 65.41 Hz", freqHz: 65.41 },
];

interface GenreProfile {
  startFreqHz: number;
  endFreqHz: number;
  pitchDecayMs: number;
  bodyRatio: number;
  transientClickGain: number;
  transientToneHz: number;
  driveAmount: number;
  subHarmonicBoost: number;
  lowpassCutoffHz: number;
  punchBoostDb: number;
  tailShape: TailShape;
}

const GENRE_PROFILES: Record<string, GenreProfile> = {
  Techno: {
    startFreqHz: 235,
    endFreqHz: 50,
    pitchDecayMs: 36,
    bodyRatio: 0.7,
    transientClickGain: 0.42,
    transientToneHz: 1550,
    driveAmount: 0.32,
    subHarmonicBoost: 0.34,
    lowpassCutoffHz: 1450,
    punchBoostDb: 3.8,
    tailShape: "tight",
  },
  "Trap / Hip-Hop": {
    startFreqHz: 170,
    endFreqHz: 41.2,
    pitchDecayMs: 56,
    bodyRatio: 0.86,
    transientClickGain: 0.22,
    transientToneHz: 1150,
    driveAmount: 0.22,
    subHarmonicBoost: 0.65,
    lowpassCutoffHz: 950,
    punchBoostDb: 2.5,
    tailShape: "boomy",
  },
  House: {
    startFreqHz: 245,
    endFreqHz: 55,
    pitchDecayMs: 32,
    bodyRatio: 0.66,
    transientClickGain: 0.44,
    transientToneHz: 1750,
    driveAmount: 0.2,
    subHarmonicBoost: 0.28,
    lowpassCutoffHz: 1750,
    punchBoostDb: 4.5,
    tailShape: "tight",
  },
  "Hardstyle / Raw": {
    startFreqHz: 330,
    endFreqHz: 49,
    pitchDecayMs: 72,
    bodyRatio: 0.82,
    transientClickGain: 0.62,
    transientToneHz: 2200,
    driveAmount: 0.78,
    subHarmonicBoost: 0.46,
    lowpassCutoffHz: 2600,
    punchBoostDb: 5.5,
    tailShape: "gated",
  },
  "Drum & Bass": {
    startFreqHz: 280,
    endFreqHz: 58.27,
    pitchDecayMs: 26,
    bodyRatio: 0.6,
    transientClickGain: 0.48,
    transientToneHz: 1900,
    driveAmount: 0.36,
    subHarmonicBoost: 0.34,
    lowpassCutoffHz: 1950,
    punchBoostDb: 5.0,
    tailShape: "tight",
  },
  "Afro / Dancehall": {
    startFreqHz: 190,
    endFreqHz: 51.91,
    pitchDecayMs: 42,
    bodyRatio: 0.74,
    transientClickGain: 0.32,
    transientToneHz: 1400,
    driveAmount: 0.16,
    subHarmonicBoost: 0.46,
    lowpassCutoffHz: 1250,
    punchBoostDb: 3.5,
    tailShape: "round",
  },
  "Boom Bap / Lo-Fi": {
    startFreqHz: 160,
    endFreqHz: 61.74,
    pitchDecayMs: 36,
    bodyRatio: 0.68,
    transientClickGain: 0.2,
    transientToneHz: 1100,
    driveAmount: 0.3,
    subHarmonicBoost: 0.42,
    lowpassCutoffHz: 880,
    punchBoostDb: 4.0,
    tailShape: "round",
  },
  "EDM / Big Room": {
    startFreqHz: 290,
    endFreqHz: 49,
    pitchDecayMs: 48,
    bodyRatio: 0.78,
    transientClickGain: 0.5,
    transientToneHz: 1950,
    driveAmount: 0.42,
    subHarmonicBoost: 0.44,
    lowpassCutoffHz: 2050,
    punchBoostDb: 5.0,
    tailShape: "round",
  },
  "Rock / Acoustique": {
    startFreqHz: 185,
    endFreqHz: 65.41,
    pitchDecayMs: 28,
    bodyRatio: 0.64,
    transientClickGain: 0.42,
    transientToneHz: 1650,
    driveAmount: 0.14,
    subHarmonicBoost: 0.22,
    lowpassCutoffHz: 1650,
    punchBoostDb: 3.0,
    tailShape: "tight",
  },
};

function clamp(v: number, min: number, max: number): number {
  return Math.min(max, Math.max(min, v));
}

function hasAny(text: string, words: string[]): boolean {
  return words.some((w) => text.includes(w));
}

function escapeRegExp(s: string): string {
  return s.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
}

function isTokenMatch(text: string, phrase: string): number {
  const re = new RegExp(`(^|[^a-z0-9])${escapeRegExp(phrase)}([^a-z0-9]|$)`, "i");
  const m = re.exec(text);
  if (!m) return -1;
  return m.index + m[1].length;
}

/**
 * Computes how strongly a matched descriptor should be applied based on
 * French/English beginner intensifiers & attenuators immediately before it.
 * Returns 0 if absent or negated ("pas", "sans", "zero", "aucun").
 */
function getMatchIntensity(text: string, words: string[]): number {
  let foundPos = -1;
  for (const w of words) {
    const pos = isTokenMatch(text, w);
    if (pos >= 0) {
      foundPos = pos;
      break;
    }
  }
  if (foundPos < 0) return 0;

  const prefix = text
    .slice(Math.max(0, foundPos - 32), foundPos)
    .replace(/[^a-z0-9]+/g, " ")
    .trim();
  const toks = prefix ? prefix.split(" ") : [];
  const last1 = toks.slice(-1).join(" ");
  const last2 = toks.slice(-2).join(" ");
  const last3 = toks.slice(-3).join(" ");
  const last4 = toks.slice(-4).join(" ");

  if (
    last4 === "un tout petit peu" ||
    last2 === "pas trop" ||
    last2 === "a peine" ||
    last1 === "legerement" ||
    last1 === "subtilement" ||
    last1 === "faiblement" ||
    last1 === "peu" ||
    last1 === "softly"
  ) {
    return 0.42;
  }
  if (
    last2 === "un peu" ||
    last2 === "assez peu" ||
    last1 === "plutot" ||
    last1 === "moyennement" ||
    last1 === "slightly"
  ) {
    return 0.58;
  }
  if (
    last3 === "pas du tout" ||
    last2 === "pas de" ||
    last2 === "pas d" ||
    last2 === "pas le" ||
    last2 === "pas la" ||
    last2 === "sans aucun" ||
    last2 === "sans aucune" ||
    last1 === "sans" ||
    last1 === "pas" ||
    last1 === "zero" ||
    last1 === "aucun" ||
    last1 === "aucune" ||
    last1 === "no"
  ) {
    return 0;
  }
  if (
    last2 === "a fond" ||
    last2 === "vraiment tres" ||
    last2 === "tres tres" ||
    last1 === "hyper" ||
    last1 === "super" ||
    last1 === "mega" ||
    last1 === "ultra" ||
    last1 === "extremement" ||
    last1 === "enormement" ||
    last1 === "trop" ||
    last1 === "max" ||
    last1 === "maximum" ||
    last1 === "totalement" ||
    last1 === "completement" ||
    last1 === "tellement" ||
    last1 === "superbement" ||
    last1 === "dingue" ||
    last1 === "monstrueux" ||
    last1 === "monstrueuse"
  ) {
    return 1.72;
  }
  if (
    last2 === "beaucoup de" ||
    last2 === "beaucoup d" ||
    last2 === "plein de" ||
    last2 === "bien plus" ||
    last1 === "tres" ||
    last1 === "beaucoup" ||
    last1 === "bien" ||
    last1 === "fort" ||
    last1 === "fortement" ||
    last1 === "carrement" ||
    last1 === "franchement" ||
    last1 === "vraiment" ||
    last1 === "massivement" ||
    last1 === "plus" ||
    last1 === "davantage" ||
    last1 === "very" ||
    last1 === "really" ||
    last1 === "extremely"
  ) {
    return 1.42;
  }
  return 1.0;
}

/**
 * 100% local, zero-API semantic prompt parser that converts French/English sound
 * design cues + genre + duration + optional Key/Note lock into exact Kick DSP parameters.
 */
export function generateLocalKickParams(input: {
  prompt: string;
  genre: string;
  durationMs: number;
  lockedKeyId: string;
  soundType?: SoundType;
}): KickDspParams {
  const soundType: SoundType = input.soundType ?? "kick";
  const rawPrompt = input.prompt.trim();
  const text = rawPrompt
    .toLowerCase()
    .normalize("NFD")
    .replace(/[\u0300-\u036f]/g, "");

  const base = GENRE_PROFILES[input.genre] ?? GENRE_PROFILES["Techno"];
  const targetDuration = clamp(Math.round(input.durationMs || 380), 150, 3500);

  let startFreqHz = base.startFreqHz;
  let endFreqHz = base.endFreqHz;
  let pitchDecayMs = base.pitchDecayMs;
  let bodyRatio = base.bodyRatio;
  let transientClickGain = base.transientClickGain;
  let transientToneHz = base.transientToneHz;
  let driveAmount = base.driveAmount;
  let subHarmonicBoost = base.subHarmonicBoost;
  let lowpassCutoffHz = base.lowpassCutoffHz;
  let punchBoostDb = base.punchBoostDb;
  let tailShape: TailShape = base.tailShape;

  // Calibration V.1 par type de percussion
  if (soundType === "snare") {
    startFreqHz = clamp(startFreqHz, 175, 290);
    pitchDecayMs = 16;
    bodyRatio = 0.34;
    transientClickGain = Math.max(0.76, transientClickGain);
    transientToneHz = clamp(transientToneHz + 450, 1750, 2900);
    subHarmonicBoost = 0.3;
    lowpassCutoffHz = clamp(lowpassCutoffHz * 2.6, 3600, 5600);
  } else if (soundType === "hihat") {
    startFreqHz = 340;
    pitchDecayMs = 14;
    bodyRatio = 0.14;
    transientClickGain = 0.8;
    transientToneHz = 4200;
    driveAmount = Math.min(driveAmount, 0.28);
    subHarmonicBoost = 0.12;
    lowpassCutoffHz = 8600;
    punchBoostDb = 1.5;
    tailShape = "tight";
  } else if (soundType === "openhat") {
    startFreqHz = 310;
    pitchDecayMs = 18;
    bodyRatio = 0.6;
    transientClickGain = 0.62;
    transientToneHz = 3600;
    driveAmount = Math.min(driveAmount, 0.28);
    subHarmonicBoost = 0.24;
    lowpassCutoffHz = 8400;
    punchBoostDb = 1.5;
    tailShape = "round";
  } else if (soundType === "tom") {
    startFreqHz = clamp(startFreqHz * 1.12, 185, 330);
    pitchDecayMs = 24;
    bodyRatio = 0.48;
    transientClickGain = 0.64;
    transientToneHz = 1350;
    subHarmonicBoost = 0.42;
    lowpassCutoffHz = clamp(lowpassCutoffHz * 1.8, 2100, 3800);
    tailShape = "tight";
  } else if (soundType === "bass") {
    startFreqHz = clamp(startFreqHz * 0.68, 110, 220);
    endFreqHz = clamp(endFreqHz, 32.7, 65.41);
    pitchDecayMs = 22;
    bodyRatio = 0.78;
    transientClickGain = 0.36;
    transientToneHz = 1550;
    driveAmount = clamp(driveAmount, 0.14, 0.5);
    subHarmonicBoost = 0.62;
    lowpassCutoffHz = clamp(lowpassCutoffHz * 0.95, 480, 2600);
    punchBoostDb = clamp(punchBoostDb, 2.0, 6.0);
    tailShape = "round";
  } else if (soundType === "bell") {
    // Hybrid percussive/melodic: shorter, stronger metallic strike impact
    startFreqHz = 340;
    endFreqHz = 55;
    pitchDecayMs = 14;
    bodyRatio = 0.56;
    transientClickGain = 0.88;
    transientToneHz = 4600;
    driveAmount = 0.14;
    subHarmonicBoost = 0.42;
    lowpassCutoffHz = 9600;
    punchBoostDb = 4.2;
    tailShape = "tight";
  } else if (soundType === "flute") {
    // Open-open cylindrical pipe: soft air-jet onset, pure fundamental + gentle vibrato
    startFreqHz = 195;
    endFreqHz = 55;
    pitchDecayMs = 42;
    bodyRatio = 0.88;
    transientClickGain = 0.46;
    transientToneHz = 2400;
    driveAmount = 0.02;
    subHarmonicBoost = 0.24;
    lowpassCutoffHz = 4600;
    punchBoostDb = 1.5;
    tailShape = "round";
  } else if (soundType === "harp") {
    // Deep warm resonant concert harp with sympathetic wooden soundboard
    startFreqHz = 225;
    endFreqHz = 49;
    pitchDecayMs = 18;
    bodyRatio = 0.92;
    transientClickGain = 0.58;
    transientToneHz = 2750;
    driveAmount = 0.04;
    subHarmonicBoost = 0.68;
    lowpassCutoffHz = 6800;
    punchBoostDb = 3.2;
    tailShape = "boomy";
  } else if (soundType === "violin") {
    // Expressive sustained bowed string (longer default body ratio)
    startFreqHz = 190;
    endFreqHz = 55;
    pitchDecayMs = 68;
    bodyRatio = 0.94;
    transientClickGain = 0.48;
    transientToneHz = 2150;
    driveAmount = 0.11;
    subHarmonicBoost = 0.58;
    lowpassCutoffHz = 4500;
    punchBoostDb = 3.2;
    tailShape = "round";
  } else if (soundType === "piano") {
    // Acoustic grand: felt hammer transient + two-stage steel string decay
    startFreqHz = 245;
    endFreqHz = 49;
    pitchDecayMs = 15;
    bodyRatio = 0.82;
    transientClickGain = 0.72;
    transientToneHz = 1950;
    driveAmount = 0.06;
    subHarmonicBoost = 0.42;
    lowpassCutoffHz = 5400;
    punchBoostDb = 2.8;
    tailShape = "round";
  } else if (soundType === "guitar") {
    // Shorter, punchier acoustic plucked guitar with pick attack
    startFreqHz = 250;
    endFreqHz = 41.2;
    pitchDecayMs = 16;
    bodyRatio = 0.62;
    transientClickGain = 0.82;
    transientToneHz = 2900;
    driveAmount = 0.08;
    subHarmonicBoost = 0.46;
    lowpassCutoffHz = 5200;
    punchBoostDb = 3.6;
    tailShape = "tight";
  } else if (soundType === "accordion") {
    // Warm musette free-reed bank, zero background hiss
    startFreqHz = 185;
    endFreqHz = 55;
    pitchDecayMs = 30;
    bodyRatio = 0.86;
    transientClickGain = 0.24;
    transientToneHz = 1750;
    driveAmount = 0.1;
    subHarmonicBoost = 0.62;
    lowpassCutoffHz = 3600;
    punchBoostDb = 2.8;
    tailShape = "round";
  } else if (soundType === "trumpet") {
    // Expressive brass trumpet: bright lip attack + warm bell projection
    startFreqHz = 285;
    endFreqHz = 58.27;
    pitchDecayMs = 34;
    bodyRatio = 0.84;
    transientClickGain = 0.52;
    transientToneHz = 2600;
    driveAmount = 0.22;
    subHarmonicBoost = 0.48;
    lowpassCutoffHz = 6200;
    punchBoostDb = 3.8;
    tailShape = "round";
  } else if (soundType === "riser") {
    // VFX Riser: dramatic upward sweep & resonant tension noise
    startFreqHz = 310;
    endFreqHz = 55;
    pitchDecayMs = 72;
    bodyRatio = 0.92;
    transientClickGain = 0.58;
    transientToneHz = 3800;
    driveAmount = 0.28;
    subHarmonicBoost = 0.64;
    lowpassCutoffHz = 9200;
    punchBoostDb = 4.2;
    tailShape = "gated";
  } else if (soundType === "noise_texture") {
    // VFX Noise / Texture: evolving filtered air/tape bed & vinyl crackles
    startFreqHz = 180;
    endFreqHz = 49;
    pitchDecayMs = 56;
    bodyRatio = 0.9;
    transientClickGain = 0.36;
    transientToneHz = 2400;
    driveAmount = 0.18;
    subHarmonicBoost = 0.42;
    lowpassCutoffHz = 6400;
    punchBoostDb = 2.0;
    tailShape = "round";
  } else if (soundType === "pluck") {
    startFreqHz = 280;
    endFreqHz = 55;
    pitchDecayMs = 16;
    bodyRatio = 0.52;
    transientClickGain = 0.72;
    transientToneHz = 3200;
    driveAmount = 0.08;
    subHarmonicBoost = 0.46;
    lowpassCutoffHz = 7200;
    punchBoostDb = 3.2;
    tailShape = "tight";
  } else if (soundType === "synth_lead") {
    startFreqHz = 260;
    endFreqHz = 55;
    pitchDecayMs = 34;
    bodyRatio = 0.86;
    transientClickGain = 0.54;
    transientToneHz = 2800;
    driveAmount = 0.24;
    subHarmonicBoost = 0.56;
    lowpassCutoffHz = 6400;
    punchBoostDb = 3.6;
    tailShape = "round";
  } else if (soundType === "synth_pad") {
    startFreqHz = 175;
    endFreqHz = 49;
    pitchDecayMs = 74;
    bodyRatio = 0.92;
    transientClickGain = 0.2;
    transientToneHz = 1950;
    driveAmount = 0.12;
    subHarmonicBoost = 0.68;
    lowpassCutoffHz = 4600;
    punchBoostDb = 2.2;
    tailShape = "round";
  } else if (soundType === "synth_stab") {
    startFreqHz = 275;
    endFreqHz = 55;
    pitchDecayMs = 18;
    bodyRatio = 0.48;
    transientClickGain = 0.76;
    transientToneHz = 3100;
    driveAmount = 0.3;
    subHarmonicBoost = 0.52;
    lowpassCutoffHz = 6800;
    punchBoostDb = 4.6;
    tailShape = "tight";
  } else if (soundType === "synth_acid") {
    startFreqHz = 230;
    endFreqHz = 49;
    pitchDecayMs = 28;
    bodyRatio = 0.64;
    transientClickGain = 0.82;
    transientToneHz = 2500;
    driveAmount = 0.56;
    subHarmonicBoost = 0.48;
    lowpassCutoffHz = 5800;
    punchBoostDb = 6.2;
    tailShape = "tight";
  } else if (soundType === "synth_brass") {
    startFreqHz = 220;
    endFreqHz = 49;
    pitchDecayMs = 42;
    bodyRatio = 0.84;
    transientClickGain = 0.42;
    transientToneHz = 2350;
    driveAmount = 0.26;
    subHarmonicBoost = 0.6;
    lowpassCutoffHz = 5400;
    punchBoostDb = 3.8;
    tailShape = "round";
  } else if (soundType === "vocal_en" || soundType === "vocal_fr") {
    startFreqHz = 190;
    endFreqHz = 49;
    pitchDecayMs = 36;
    bodyRatio = 0.68;
    transientClickGain = 0.38;
    transientToneHz = 2600;
    driveAmount = 0.1;
    subHarmonicBoost = 0.34;
    lowpassCutoffHz = 7800;
    punchBoostDb = 2.4;
    tailShape = "round";
  } else if (EXTENDED_BASE_PROFILES[soundType]) {
    const ext = EXTENDED_BASE_PROFILES[soundType]!;
    startFreqHz = ext.startFreqHz;
    endFreqHz = ext.endFreqHz;
    pitchDecayMs = ext.pitchDecayMs;
    bodyRatio = ext.bodyRatio;
    transientClickGain = ext.transientClickGain;
    transientToneHz = ext.transientToneHz;
    driveAmount = ext.driveAmount;
    subHarmonicBoost = ext.subHarmonicBoost;
    lowpassCutoffHz = ext.lowpassCutoffHz;
    punchBoostDb = ext.punchBoostDb;
    tailShape = ext.tailShape;
  }

  let bodyDecayMs = Math.round(targetDuration * bodyRatio);
  const extProfile = EXTENDED_BASE_PROFILES[soundType];
  const isSnare = soundType === "snare";
  const isHiHatClosed = soundType === "hihat";
  const isCymbal = soundType === "hihat" || soundType === "openhat" || Boolean(extProfile?.isCymbalLike);
  const isTom = soundType === "tom";
  const isBass =
    soundType === "bass" ||
    soundType === "sub_808" ||
    soundType === "spinz_808" ||
    soundType === "reese_bass" ||
    soundType === "fm_growl";
  const isTonalV2 =
    soundType === "bell" ||
    soundType === "pluck" ||
    soundType === "flute" ||
    soundType === "harp" ||
    soundType === "violin" ||
    soundType === "piano" ||
    soundType === "guitar" ||
    soundType === "accordion" ||
    soundType === "trumpet" ||
    soundType === "synth_lead" ||
    soundType === "synth_pad" ||
    soundType === "synth_stab" ||
    soundType === "synth_acid" ||
    soundType === "synth_brass" ||
    soundType === "vocal_en" ||
    soundType === "vocal_fr" ||
    soundType === "riser" ||
    soundType === "noise_texture" ||
    Boolean(extProfile?.isTonal);

  const detectedCues: string[] = [];

  const intensityTag = (w: number) =>
    w >= 1.6 ? " (très fort)" : w >= 1.3 ? " (renforcé)" : w > 0 && w <= 0.65 ? " (léger)" : "";

  // 1. Envelope / Length cues
  const dryW = getMatchIntensity(text, ["sec", "tight", "court", "courte", "short", "snappy", "precis", "clean", "propre"]);
  if (dryW > 0) {
    const baseTightRatio = isHiHatClosed ? 0.14 : isSnare ? 0.26 : isTom ? 0.36 : 0.46;
    const tightRatio = clamp(baseTightRatio / Math.pow(dryW, 0.35), 0.1, 0.72);
    bodyDecayMs = Math.round(targetDuration * tightRatio);
    pitchDecayMs = Math.round(pitchDecayMs * clamp(1 - 0.32 * dryW, 0.35, 0.88));
    subHarmonicBoost = Math.min(subHarmonicBoost, clamp(0.32 - 0.08 * dryW, 0.08, isTom ? 0.38 : 0.3));
    driveAmount *= clamp(1 - 0.25 * dryW, 0.45, 0.9);
    tailShape = "tight";
    detectedCues.push(`enveloppe courte et sèche${intensityTag(dryW)}`);
  }
  const longW = getMatchIntensity(text, ["long", "longue", "ronde", "rond", "round", "boomy", "tenue", "sustain", "808", "lourd", "lourde", "gras", "grasse"]);
  if (longW > 0) {
    bodyDecayMs = Math.round(targetDuration * clamp(0.76 + 0.12 * longW, 0.72, 0.94));
    subHarmonicBoost = clamp(Math.max(subHarmonicBoost, 0.6 + 0.14 * longW), 0, 1);
    if (hasAny(text, ["808"])) {
      startFreqHz = Math.min(startFreqHz, 185);
      lowpassCutoffHz = Math.min(lowpassCutoffHz, 1050);
    }
    tailShape = hasAny(text, ["808", "boomy", "lourd", "lourde", "gras", "grasse"]) ? "boomy" : "round";
    detectedCues.push(`sub étendu et corps rond${intensityTag(longW)}`);
  }
  if (getMatchIntensity(text, ["gated", "gate", "coupe", "coupee"]) > 0) {
    tailShape = "gated";
    bodyDecayMs = Math.round(targetDuration * 0.84);
    detectedCues.push("queue gated");
  }

  // 2. Frequency / Sub cues
  const subW = getMatchIntensity(text, ["sub", "profond", "profonde", "deep", "grave", "graves", "basse", "basses", "infra"]);
  if (subW > 0) {
    endFreqHz = Math.min(endFreqHz, clamp(45 - 3.5 * subW, 33, 45));
    subHarmonicBoost = clamp(subHarmonicBoost + 0.22 * subW, 0, 1);
    if (!isCymbal && !isSnare && !isTonalV2) {
      lowpassCutoffHz = Math.min(lowpassCutoffHz, clamp(1350 - 220 * subW, 650, 1400));
    }
    detectedCues.push(`sub profond${intensityTag(subW)}`);
  }
  const punchW = getMatchIntensity(text, ["punchy", "punch", "percutant", "percutante", "club", "frappe", "coffre"]);
  if (punchW > 0) {
    punchBoostDb = clamp(punchBoostDb + 2.3 * punchW, 0, 9);
    startFreqHz = clamp(startFreqHz + 30 * punchW, 110, 460);
    detectedCues.push(`punch 105 Hz renforcé${intensityTag(punchW)}`);
  }

  // 3. Transient / Click cues
  const clickW = getMatchIntensity(text, ["cliquant", "claquante", "claque", "click", "clic", "attaque", "tranchant", "tranchante", "beater", "pointu", "pointue", "laser", "psy"]);
  if (clickW > 0) {
    transientClickGain = clamp(Math.max(transientClickGain + 0.24 * clickW, 0.56 + 0.14 * clickW), 0, 1);
    transientToneHz = clamp(transientToneHz + 380 * clickW, 650, 6500);
    startFreqHz = clamp(startFreqHz + 45 * clickW, 110, 460);
    if (hasAny(text, ["laser", "psy"])) {
      startFreqHz = clamp(Math.max(startFreqHz + 60 * clickW, 380), 110, 460);
      pitchDecayMs = clamp(pitchDecayMs + Math.round(45 * clickW), 14, 160);
      lowpassCutoffHz = Math.max(lowpassCutoffHz, 2100);
    }
    detectedCues.push(`attaque transitoire marquée${intensityTag(clickW)}`);
  }
  const softW = hasAny(text, ["sans click", "sans clic", "sans attaque"])
    ? 1.25
    : getMatchIntensity(text, ["doux", "douce", "feutre", "feutree", "muffled", "mou", "molle", "soft", "doucement"]);
  if (softW > 0) {
    const k = clamp(softW, 0.4, 1.8);
    transientClickGain = clamp(
      (isCymbal ? 0.42 : isSnare ? 0.34 : 0.12) / Math.pow(k, 0.65),
      0.02,
      0.55
    );
    transientToneHz = Math.min(transientToneHz, isCymbal ? 3400 : isSnare ? 2000 : 1050);
    driveAmount *= clamp(1 - 0.34 * k, 0.25, 0.85);
    lowpassCutoffHz = Math.min(
      lowpassCutoffHz,
      clamp((isCymbal ? 5600 : isSnare ? 3900 : 960) / Math.pow(k, 0.35), 420, 7200)
    );
    detectedCues.push(`attaque adoucie${intensityTag(softW)}`);
  }

  // 4. Saturation / Tone cues
  const satW = getMatchIntensity(text, ["distordu", "distordue", "sature", "saturee", "saturation", "industriel", "industrielle", "indus", "raw", "hard", "agressif", "agressive", "mordant", "crunch", "overdrive", "disto"]);
  if (satW > 0) {
    driveAmount = clamp(Math.max(driveAmount + 0.34 * satW, 0.56 + 0.18 * satW), 0, 1);
    lowpassCutoffHz = clamp(Math.max(lowpassCutoffHz, 2100 + 350 * satW), 280, 10000);
    detectedCues.push(`saturation agressive${intensityTag(satW)}`);
  }
  const warmW = getMatchIntensity(text, ["lo-fi", "lofi", "vintage", "chaud", "chaude", "warm", "analogique", "analog", "12-bit", "tape", "vinyl", "vinyle", "dusty"]);
  if (warmW > 0) {
    driveAmount = clamp(Math.max(driveAmount, 0.18 * warmW), 0, isTonalV2 ? 0.38 : 0.6);
    lowpassCutoffHz = Math.min(
      lowpassCutoffHz,
      isCymbal ? 4600 : isSnare ? 3800 : isTonalV2 ? 3200 : 920
    );
    transientToneHz = Math.min(
      transientToneHz,
      isCymbal ? 3400 : isSnare ? 2200 : isTonalV2 ? 2600 : 1100
    );
    detectedCues.push(`chaleur analogique / lo-fi${intensityTag(warmW)}`);
  }
  if (hasAny(text, ["909", "tr909", "tr-909"])) {
    startFreqHz = clamp(Math.max(startFreqHz, 245), 110, 460);
    pitchDecayMs = clamp(Math.min(pitchDecayMs, 38), 14, 160);
    punchBoostDb = clamp(punchBoostDb + 1.8, 0, 9);
    detectedCues.push("caractère 909");
  }
  const rumbleW = getMatchIntensity(text, ["rumble", "warehouse", "berlin", "berliner"]);
  if (rumbleW > 0) {
    bodyDecayMs = Math.max(bodyDecayMs, Math.round(targetDuration * 0.88));
    subHarmonicBoost = clamp(subHarmonicBoost + 0.24 * rumbleW, 0, 1);
    driveAmount = clamp(driveAmount + 0.18 * rumbleW, 0, 1);
    if (!isCymbal && !isSnare) {
      lowpassCutoffHz = Math.min(lowpassCutoffHz, 1150);
    }
    tailShape = "boomy";
    detectedCues.push(`rumble warehouse${intensityTag(rumbleW)}`);
  }
  if (hasAny(text, ["gabber", "uptempo", "piep", "terror", "hardcore"])) {
    startFreqHz = clamp(Math.max(startFreqHz, 370), 110, 460);
    driveAmount = clamp(Math.max(driveAmount, 0.9), 0, 1);
    lowpassCutoffHz = Math.max(lowpassCutoffHz, 3200);
    tailShape = "gated";
    detectedCues.push("distorsion gabber/hardcore");
  }
  const woodW = getMatchIntensity(text, ["bois", "woody", "wood", "boise", "creux", "creuse", "hollow"]);
  if (woodW > 0) {
    transientToneHz = clamp(Math.min(transientToneHz, 1050), 650, 6500);
    transientClickGain = Math.max(transientClickGain, clamp(0.45 * woodW, 0.35, 0.78));
    punchBoostDb = clamp(punchBoostDb + 1.6 * woodW, 0, 9);
    detectedCues.push(`résonance bois / creuse${intensityTag(woodW)}`);
  }
  const compW = getMatchIntensity(text, ["compresse", "compressed", "squash", "slam", "brickwall", "snap"]);
  if (compW > 0) {
    punchBoostDb = clamp(punchBoostDb + 1.8 * compW, 0, 9);
    transientClickGain = clamp(transientClickGain + 0.16 * compW, 0, 1);
    driveAmount = clamp(driveAmount + 0.14 * compW, 0, 1);
    detectedCues.push(`compression punchy${intensityTag(compW)}`);
  }
  const darkW = getMatchIntensity(text, ["filtre", "filtered", "etouffe", "etouffee", "sombre", "dark"]);
  if (darkW > 0) {
    const cap = isCymbal ? 3800 : isSnare ? 2600 : isTonalV2 ? 2100 : 780;
    lowpassCutoffHz = Math.min(lowpassCutoffHz, clamp(cap / Math.pow(darkW, 0.38), 320, 4800));
    transientClickGain *= clamp(1 - 0.32 * darkW, 0.25, 0.85);
    detectedCues.push(`filtre sombre${intensityTag(darkW)}`);
  }
  const brightW = getMatchIntensity(text, ["brillant", "brillante", "bright", "airy", "ouvert", "ouverte", "open", "cristallin", "cristalline", "celeste"]);
  if (brightW > 0) {
    const floor = isCymbal ? 8800 : isSnare ? 5800 : isTonalV2 ? 7800 : 2600;
    lowpassCutoffHz = clamp(Math.max(lowpassCutoffHz, floor + 700 * brightW), 280, 10000);
    transientToneHz = clamp(transientToneHz + 420 * brightW, 650, 6500);
    detectedCues.push(`brillance ouverte${intensityTag(brightW)}`);
  }

  // 4b. Beginner / naive everyday expressions ("gros", "enorme", "petit", "qui tape", "sale", "sourdingue"...)
  const bigW = getMatchIntensity(text, ["gros", "grosse", "enorme", "massif", "massive", "fat", "puissant", "puissante", "bourrin", "epais", "epaisse"]);
  if (bigW > 0) {
    subHarmonicBoost = clamp(subHarmonicBoost + 0.18 * bigW, 0, 1);
    punchBoostDb = clamp(punchBoostDb + 1.8 * bigW, 0, 9);
    bodyDecayMs = Math.max(bodyDecayMs, Math.round(targetDuration * clamp(0.68 + 0.14 * bigW, 0.65, 0.92)));
    driveAmount = clamp(driveAmount + 0.1 * bigW, 0, isTonalV2 ? 0.55 : 0.95);
    detectedCues.push(`présence massive${intensityTag(bigW)}`);
  }
  const smallW = getMatchIntensity(text, ["petit", "petite", "mini", "fin", "fine", "discret", "discrete", "leger", "legere", "subtil", "subtile", "timide"]);
  if (smallW > 0) {
    bodyDecayMs = Math.round(bodyDecayMs * clamp(1 - 0.28 * smallW, 0.42, 0.85));
    punchBoostDb = clamp(punchBoostDb - 1.5 * smallW, 0, 9);
    driveAmount *= clamp(1 - 0.3 * smallW, 0.2, 0.85);
    transientClickGain *= clamp(1 - 0.16 * smallW, 0.35, 0.92);
    detectedCues.push(`rendu fin / discret${intensityTag(smallW)}`);
  }
  const hitW = getMatchIntensity(text, ["qui tape", "qui cogne", "qui pousse", "qui defonce", "qui pete", "qui frappe", "qui envoie", "violent", "violente", "enerve", "enervee", "brutal", "brutale", "fort", "forte"]);
  if (hitW > 0) {
    punchBoostDb = clamp(punchBoostDb + 2.2 * hitW, 0, 9);
    transientClickGain = clamp(transientClickGain + 0.22 * hitW, 0, 1);
    driveAmount = clamp(driveAmount + 0.22 * hitW, 0, 1);
    startFreqHz = clamp(startFreqHz + 32 * hitW, 110, 460);
    detectedCues.push(`impact énergique${intensityTag(hitW)}`);
  }
  const snapNaiveW = getMatchIntensity(text, ["qui claque", "qui pique", "clac", "tic", "net", "nette", "aigu", "aigue", "percant", "percante", "cristal"]);
  if (snapNaiveW > 0) {
    transientClickGain = clamp(transientClickGain + 0.24 * snapNaiveW, 0, 1);
    transientToneHz = clamp(transientToneHz + 480 * snapNaiveW, 650, 6500);
    lowpassCutoffHz = clamp(Math.max(lowpassCutoffHz, isCymbal ? 8800 : 4800), 280, 10000);
    detectedCues.push(`attaque nette et claquante${intensityTag(snapNaiveW)}`);
  }
  const muffledNaiveW = getMatchIntensity(text, ["bouchon", "sous l eau", "sous leau", "loin", "lointain", "ferme", "fermee", "sourdingue", "sourd", "sourde", "rondouillard"]);
  if (muffledNaiveW > 0) {
    const cap = isCymbal ? 3200 : isSnare ? 2200 : isTonalV2 ? 1750 : 680;
    lowpassCutoffHz = Math.min(lowpassCutoffHz, clamp(cap / Math.pow(muffledNaiveW, 0.35), 320, 4200));
    transientClickGain *= clamp(1 - 0.35 * muffledNaiveW, 0.18, 0.8);
    detectedCues.push(`son feutré / étouffé${intensityTag(muffledNaiveW)}`);
  }
  const dirtyNaiveW = getMatchIntensity(text, ["sale", "crade", "degueu", "casse", "cassee", "gresille", "bruit", "bruyant", "bruyante", "rapeux", "rapeuse"]);
  if (dirtyNaiveW > 0) {
    driveAmount = clamp(driveAmount + 0.32 * dirtyNaiveW, 0, 1);
    transientClickGain = clamp(transientClickGain + 0.14 * dirtyNaiveW, 0, 1);
    detectedCues.push(`grain sale / texturé${intensityTag(dirtyNaiveW)}`);
  }
  const vibeNaiveW = getMatchIntensity(text, ["qui tremble", "qui vibre", "qui resonne", "qui dure", "infini", "interminable"]);
  if (vibeNaiveW > 0) {
    bodyDecayMs = Math.max(bodyDecayMs, Math.round(targetDuration * clamp(0.84 + 0.08 * vibeNaiveW, 0.8, 0.94)));
    pitchDecayMs = clamp(pitchDecayMs + Math.round(18 * vibeNaiveW), 14, 160);
    subHarmonicBoost = clamp(subHarmonicBoost + 0.18 * vibeNaiveW, 0, 1);
    detectedCues.push(`résonance prolongée${intensityTag(vibeNaiveW)}`);
  }
  const calmNaiveW = getMatchIntensity(text, ["calme", "tranquille", "zen", "reposant", "apaisant", "tout doux", "joli", "mignon"]);
  if (calmNaiveW > 0) {
    driveAmount *= clamp(1 - 0.45 * calmNaiveW, 0.08, 0.65);
    transientClickGain *= clamp(1 - 0.25 * calmNaiveW, 0.15, 0.78);
    lowpassCutoffHz = Math.min(lowpassCutoffHz, isCymbal ? 6200 : isSnare ? 4200 : 3800);
    detectedCues.push(`caractère doux et posé${intensityTag(calmNaiveW)}`);
  }

  if (isBass) {
    if (hasAny(text, ["reese", "detune", "unison", "wide", "epais"])) {
      transientToneHz = clamp(3400, 2800, 4200);
      subHarmonicBoost = Math.max(subHarmonicBoost, 0.72);
      driveAmount = clamp(Math.max(driveAmount, 0.42), 0.28, 0.78);
      lowpassCutoffHz = clamp(lowpassCutoffHz, 750, 2200);
      detectedCues.push("basse reese detuned");
    }
    if (hasAny(text, ["acid", "acide", "303", "reso", "resonant", "squelch"])) {
      transientToneHz = clamp(2300, 1900, 2700);
      transientClickGain = Math.max(transientClickGain, 0.78);
      punchBoostDb = clamp(punchBoostDb + 2.8, 5.5, 9.0);
      lowpassCutoffHz = clamp(Math.max(lowpassCutoffHz, 1750), 900, 3600);
      driveAmount = clamp(Math.max(driveAmount, 0.48), 0.32, 0.85);
      detectedCues.push("filtre acid 303");
    }
    if (hasAny(text, ["fm", "growl", "gronde", "metallique", "metal", "wobble"])) {
      transientToneHz = clamp(5200, 4600, 6500);
      driveAmount = clamp(Math.max(driveAmount, 0.62), 0.45, 0.92);
      transientClickGain = Math.max(transientClickGain, 0.62);
      lowpassCutoffHz = clamp(Math.max(lowpassCutoffHz, 2200), 1400, 4800);
      detectedCues.push("growl FM");
    }
    if (hasAny(text, ["pluck", "staccato", "slap", "funk", "rebond"])) {
      bodyDecayMs = Math.round(targetDuration * 0.34);
      transientClickGain = Math.max(transientClickGain, 0.74);
      tailShape = "tight";
      detectedCues.push("basse pluck nerveuse");
    }
    if (hasAny(text, ["moog", "analogique", "analog", "ronde", "rond", "warm", "chaud", "808"])) {
      transientToneHz = clamp(transientToneHz, 650, 1450);
      subHarmonicBoost = Math.max(subHarmonicBoost, 0.7);
      detectedCues.push("sub analogique rond");
    }
  }
  if (isTonalV2) {
    if (hasAny(text, ["vibrato", "expressif", "lyrique", "chante"])) {
      pitchDecayMs = clamp(pitchDecayMs + 28, 30, 140);
      detectedCues.push("vibrato expressif");
    }
    if (hasAny(text, ["musette", "chorus", "detune", "large", "parisien"])) {
      subHarmonicBoost = clamp(Math.max(subHarmonicBoost, 0.82), 0, 1);
      detectedCues.push("accordage musette / chorus");
    }
    if (hasAny(text, ["staccato", "pizz", "pizzicato", "sec", "short"])) {
      bodyDecayMs = Math.round(targetDuration * 0.36);
      transientClickGain = clamp(Math.max(transientClickGain, 0.68), 0, 1);
      tailShape = "tight";
      detectedCues.push("jeu staccato");
    }
    if (hasAny(text, ["feutre", "intime", "doux", "soft", "nylon", "ballade"])) {
      lowpassCutoffHz = Math.min(lowpassCutoffHz, 2600);
      transientClickGain = Math.min(transientClickGain, 0.34);
      detectedCues.push("timbre feutré doux");
    }
    if (hasAny(text, ["cathedrale", "bronze", "glockenspiel", "metal", "cloche", "tubulaire"])) {
      lowpassCutoffHz = Math.max(lowpassCutoffHz, 8600);
      subHarmonicBoost = Math.max(subHarmonicBoost, 0.64);
      detectedCues.push("harmoniques cristallines");
    }
  }

  // 5. Explicit Hz extraction from prompt (e.g. "50Hz", "48 Hz", "43.65Hz") if key is free
  const hzMatch = text.match(/(\d{2}(?:[.,]\d{1,2})?)\s*hz/);
  if (hzMatch) {
    const parsedHz = Number(hzMatch[1].replace(",", "."));
    if (!Number.isNaN(parsedHz) && parsedHz >= 30 && parsedHz <= 80) {
      endFreqHz = Number(parsedHz.toFixed(2));
      detectedCues.push(`fondamentale explicite ${endFreqHz} Hz`);
    }
  }

  // 6. Musical Key / Note Lock overrides fundamental sub frequency
  let resolvedKeyId = input.lockedKeyId || "free";
  const matchedKey = MUSICAL_KEYS.find((k) => k.id === resolvedKeyId);
  if (matchedKey && matchedKey.freqHz !== null) {
    endFreqHz = matchedKey.freqHz;
    detectedCues.unshift(`tonalité verrouillée ${matchedKey.id} (${matchedKey.freqHz} Hz)`);
  } else {
    resolvedKeyId = "free";
  }

  if (isCymbal) {
    lowpassCutoffHz = Math.max(lowpassCutoffHz, 2600);
  }

  // Normalize final bounds
  startFreqHz = Math.round(clamp(startFreqHz, 110, 460));
  endFreqHz = Number(clamp(endFreqHz, 32, 78).toFixed(2));
  pitchDecayMs = Math.round(clamp(pitchDecayMs, 14, 160));
  bodyDecayMs = Math.round(clamp(bodyDecayMs, 90, Math.min(3200, targetDuration * 0.92)));
  transientClickGain = Number(clamp(transientClickGain, 0, 1).toFixed(2));
  transientToneHz = Math.round(clamp(transientToneHz, 650, 6500));
  driveAmount = Number(clamp(driveAmount, 0, 1).toFixed(2));
  subHarmonicBoost = Number(clamp(subHarmonicBoost, 0, 1).toFixed(2));
  lowpassCutoffHz = Math.round(clamp(lowpassCutoffHz, 280, 10000));
  punchBoostDb = Number(clamp(punchBoostDb, 0, 9).toFixed(1));

  const genreSlug = input.genre
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, "_")
    .replace(/^_+|_+$/g, "");
  const keySlug =
    resolvedKeyId !== "free"
      ? `_${resolvedKeyId.toLowerCase()}`
      : isCymbal
      ? `_${lowpassCutoffHz}hz`
      : `_${Math.round(endFreqHz)}hz`;
  const suggestedFilename = `${soundType}_${genreSlug || "studio"}${keySlug}`.slice(0, 48);

  const labelType = soundType.toUpperCase();
  const notes =
    detectedCues.length > 0
      ? `Analyse locale (${labelType} · ${input.genre}, ${targetDuration} ms) : ${detectedCues.join(" · ")}.`
      : `Analyse locale calibrée (${labelType} · ${input.genre}, ${targetDuration} ms).`;

  return {
    startFreqHz,
    endFreqHz,
    lockedKeyId: resolvedKeyId,
    pitchDecayMs,
    bodyDecayMs,
    transientClickGain,
    transientToneHz,
    driveAmount,
    subHarmonicBoost,
    lowpassCutoffHz,
    punchBoostDb,
    tailShape,
    suggestedFilename,
    soundDesignNotes: notes,
    durationMs: targetDuration,
  };
}

const RANDOM_SHARED_TEXTURES = [
  "saturation analogique chaleureuse",
  "chaleur vintage tape",
  "grain lo-fi vinyl 12-bit",
  "compression studio punchy",
  "caractère 909 précis",
  "timbre raw industriel",
  "son organique naturel",
  "couleur sombre filtrée",
  "présence mix ready moderne",
  "texture brillante cristalline",
  "patine cassette poussiéreuse",
  "overdrive lampe chaud",
  "dynamique brute directe",
  "relief stéréo panoramique",
  "caractère sec minimaliste",
  "harmoniques douces veloutées",
  "grain rétro 8-bit subtle",
  "finesse acoustique de chambre",
  "poids cinéma profond",
  "énergie club percutante",
];

function pickRandom<T>(items: readonly T[]): T {
  return items[Math.floor(Math.random() * items.length)];
}

export function generateRandomPrompt(soundType: SoundType): string {
  const extRandom = generateExtendedRandomPrompt(soundType);
  if (extRandom) return extRandom;

  if (soundType === "snare") {
    const bases = ["Snare", "Caisse claire", "Snare studio", "Rim snare", "Snare 808", "Snare 909", "Snare trap", "Snare acoustique", "Snare boom bap"];
    const bodies = ["sec et snappy", "court et nerveux", "compressé et tight", "acoustique nature", "bois et creux", "gated punchy", "épais et lourd", "claquant et brillant", "sombre et profond", "tendu et précis", "lo-fi feutré", "industriel saturé"];
    const attacks = ["click de baguette très présent", "attaque claquante nette", "frappe pointue et boisée", "snap transitoire marqué", "attaque douce vintage", "rimshot tranchant", "impact de peau ferme", "transitoire explosive", "attaque sèche immédiate", "grain de timbre vif"];
    const tails = ["timbre chaud maîtrisé", "caisse équilibrée", "sans aigu agressif", "queue courte et propre", "frappe club", "réverbération hall courte", "extinction immédiate", "reverb gated 80s", "sustain de timbre subtil", "finition studio pro"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(attacks)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "hihat") {
    const bases = ["Hi-Hat fermé", "Hi-Hat", "Closed hat", "Hat studio", "Hat 808", "Hat 909", "Hat trap", "Hat jazz", "Hat minimal"];
    const bodies = ["ultra sec et court", "tight et précis", "snappy nerveux", "acoustique fermé", "micro minimal", "brillant métallique", "sombre filtré", "croustillant lo-fi", "tranchant et fin", "velouté discret", "sableux vintage"];
    const attacks = ["click net de baguette", "attaque tranchante", "transitoire fine et propre", "frappe organique rapide", "olive boisée nette", "coup de pied serré", "impulsion sèche", "attaque brillante cristalline", "grain fin de bronze"];
    const tails = ["extinction immédiate", "aigus propres", "grain lo-fi contrôlé", "bronze subtil", "sans queue parasite", "réverbération room infime", "coupure razor tight", "éclat discret"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(attacks)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "openhat") {
    const bases = ["OpenHat", "Hi-Hat ouvert", "Cymbale OpenHat", "OpenHat acoustique", "OpenHat 909", "OpenHat house", "OpenHat disco", "OpenHat trap", "OpenHat vintage"];
    const bodies = ["organique et aéré", "brillant et naturel", "fluide et vivant", "vintage chaleureux", "équilibré et large", "sombre bronze", "croustillant et long", "sec et rythmé", "soyeux ouvert", "saturé club"];
    const attacks = ["attaque de baguette naturelle", "transitoire souple en bronze", "frappe ouverte expressive", "impact net et doux", "click brillant précis", "ouverture franche", "coup de baguette vif", "attaque veloutée"];
    const tails = ["shimmer bronze naturel", "tenue aérée", "queue progressive sans dureté", "souffle acoustique", "sizzle délicat", "extinction propre", "halo stéréo fin", "cymbale ample"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(attacks)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "tom") {
    const bases = ["Tom acoustique", "Rack tom", "Floor tom", "Tom de batterie", "Tom 808", "Tom 909", "Tom tribal", "Tom cinéma", "Tom disco"];
    const bodies = ["bois et creux", "naturel et percutant", "rond et organique", "sec et frappé", "profond et tendu", "lourd résonnant", "court staccato", "chaleureux érable", "sombre caverneux", "électronique punchy"];
    const attacks = ["frappe de mailloche boisée", "attaque nette de peau", "click modéré et chaud", "transitoire acoustique punchy", "beater ferme précis", "impact de baguette vif", "attaque douce feutrée", "frappe franche"];
    const tails = ["résonance naturelle du fût", "peau détendue chaude", "chute propre sans sub artificiel", "timbre live", "pitch drop subtil", "queue courte sèche", "room studio naturelle", "corps plein"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(attacks)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "bass") {
    const bases = ["Bass", "Sub bass", "Basse reese", "Bass acid 303", "Bass pluck", "Bass FM", "Bass analogique", "Bass house", "Bass funk", "Bass wobble", "Bass moog", "Bass neuro"];
    const bodies = ["profonde et ronde", "grasse detuned", "nerveuse et punchy", "sombre et dense", "808 tenue longue", "growl agressif", "chaude veloutée", "claquante slappée", "massive saturée", "hypnotique propre", "métallique mordante", "sèche minimaliste"];
    const filters = ["filtre résonant mordant", "lowpass chaud analogique", "ouverture dynamique", "médiums creusés propres", "harmoniques riches", "enveloppe de filtre rapide", "notch mouvant", "saturation lampe douce", "cutoff sombre fermé", "morsure FM aiguë"];
    const tails = ["sub verrouillé stable", "glide léger à l'attaque", "extinction nette staccato", "sustain club puissant", "queue ronde naturelle", "poids infra massif", "tenue propre mono", "rebond rythmique"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(filters)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "bell") {
    const bases = ["Bell cristalline", "Cloche tubulaire", "Bell en bronze", "Carillon synthétique", "Glockenspiel", "Celesta brillante", "Cloche FM DX7", "Bell de temple", "Bell glass moderne", "Bell sombre gothique"];
    const colors = ["brillante et céleste", "sombre cathédrale", "métallique pure", "vintage lo-fi", "chaleureuse en laiton", "glacée cristalline", "dorée harmonique", "mystique éthérée", "aiguë étincelante", "grave majestueuse"];
    const attacks = ["attaque de battant précise", "impact clair et net", "frappe feutrée douce", "transitoire étincelante", "maillet dur brillant", "touche légère perlée", "marteau rond doux", "déclic métallique"];
    const tails = ["résonance longue irisée", "partiels scintillants", "chute courte staccato", "halo harmonique ouvert", "reverb cathédrale ample", "extinction sèche", "écho magique doux", "vibration pure"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(attacks)}, ${pickRandom(tails)}.`;
  }
  if (soundType === "flute") {
    const bases = ["Flûte traversière", "Flûte de concert", "Flûte en bois", "Flûte traversière solo", "Flûte baroque", "Flûte jazz", "Flûte bamboo", "Flûte alto grave", "Flûte céleste"];
    const colors = ["aérienne et douce", "chaude et boisée", "brillante et agile", "intime lo-fi", "lyrique expressive", "sombre nocturne", "mélancolique pure", "éthérée planante", "lumineuse vive", "feutrée vintage"];
    const breath = ["souffle d'embouchure naturel", "chiff discret à l'attaque", "air velouté", "attaque douce legato", "staccato léger rapide", "souffle profond ample", "frappe de langue nette", "brise organique"];
    const vibrato = ["vibrato expressif léger", "tenue stable et pure", "fin de note souple", "couleur de chambre", "reverb hall douce", "écho subtil lointain", "finale respirante", "timbre boisé chaud"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(breath)} et ${pickRandom(vibrato)}.`;
  }
  if (soundType === "harp") {
    const bases = ["Harpe celtique", "Harpe de concert", "Harpe acoustique", "Harpe pincée", "Harpe électrique", "Harpe baroque", "Harpe féerique", "Harpe lo-fi", "Harpe orchestre"];
    const colors = ["cristalline et lumineuse", "douce et feutrée", "boisée et chaleureuse", "éthérée céleste", "intime vintage", "brillante irisée", "sombre mystique", "argentée pure", "romantique ronde", "poussiéreuse tape"];
    const pluck = ["pincement de doigt délicat", "attaque nette en nylon", "transitoire perlée", "jeu arpégé doux", "onglet précis brillant", "corde pincée ample", "glissando subtil", "note détachée pure"];
    const tails = ["résonance de table longue", "extinction propre et ronde", "harmoniques aériennes", "sustain soyeux", "reverb spatiale douce", "queue courte intime", "halo doré", "chaleur naturelle"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(pluck)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "violin") {
    const bases = ["Violon solo", "Violon classique", "Violon acoustique", "Violon expressif", "Violon alto grave", "Violon folk fiddle", "Violon cinéma", "Violon dramatique", "Violon intime"];
    const colors = ["chaud et boisé", "sombre mélancolique", "brillant dramatique", "intime vintage", "lyrique et profond", "nerveux tendu", "doux romantique", "raw colophane", "éthéré céleste", "austère nocturne"];
    const bowing = ["coup d'archet doux", "attaque franche de colophane", "pizzicato sec et précis", "legato chantant", "spiccato sautillant", "tremolo tendu rapide", "gonflement lent expressif", "archet proche intime"];
    const tails = ["vibrato expressif naturel", "résonance de caisse équilibrée", "tenue tendue cinéma", "couleur de studio", "reverb salle de concert", "extinction sèche", "queue mélancolique", "chaleur boisée"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(bowing)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "piano") {
    const bases = ["Piano à queue", "Piano droit feutré", "Piano studio", "Piano acoustique", "Piano électrique", "Piano préparé", "Piano honky-tonk", "Piano néo-classique", "Piano concert hall"];
    const colors = ["chaud et intime", "brillant concert", "doux néo-classique", "vintage lo-fi tape", "sombre cinématique", "cristallin lumineux", "poussiéreux nostalgique", "velouté profond", "sec moderne pop", "dramatique grave"];
    const hammer = ["attaque de marteau franche", "feutre doux étouffé", "transitoire précise et claire", "frappe dynamique", "jeu délicat pianissimo", "impact fortissimo tendu", "touche légère perlée", "bruit de mécanique subtil"];
    const tails = ["résonance de table d'harmonie", "étouffoir court staccato", "sustain rond naturel", "cordes équilibrées", "pédale longue ample", "reverb salle chaude", "chute sèche studio", "halo feutré"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(hammer)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "guitar") {
    const bases = ["Guitare acoustique", "Guitare folk", "Guitare classique nylon", "Guitare studio", "Guitare électrique clean", "Guitare jazz hollow", "Guitare 12 cordes", "Guitare flamenco", "Guitare lo-fi tape"];
    const colors = ["boisée et chaleureuse", "brillante et claquante", "douce et feutrée", "vintage lo-fi", "intime fingerstyle", "sombre mélancolique", "cristalline ouverte", "légèrement saturée", "ronde naturelle", "ensoleillée vive"];
    const pick = ["attaque de médiator nette", "pincement aux doigts rond", "gratté précis", "transitoire de corde vive", "coup sec staccato", "jeu arpégé doux", "palm mute serré", "slide léger naturel"];
    const tails = ["résonance de caisse naturelle", "extinction sèche staccato", "chaleur des médiums", "tenue acoustique propre", "echo slapback léger", "room bois intime", "sustain brillant", "queue ronde"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(pick)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "accordion") {
    const bases = ["Accordéon musette", "Accordéon parisien", "Accordéon acoustique", "Accordéon chromatique", "Bandonéon tango", "Accordéon folk celte", "Accordéon vintage 50s", "Accordéon orchestre", "Accordéon lo-fi"];
    const colors = ["chaleureux et festif", "vintage rétro", "mélancolique doux", "riche et expressif", "large chorus musette", "sombre dramatique", "poussiéreux intime", "brillant vif", "nostalgique rond", "organique sec"];
    const bellow = ["attaque de soufflet nette", "mise en vibration souple", "jeu détaché staccato", "pression régulière", "gonflement expressif", "accent rythmé", "note longue respirante", "tenue douce"];
    const tails = ["anches légèrement désaccordées", "grain boisé naturel", "souffle discret réaliste", "tenue chaleureuse", "reverb rue parisienne", "queue courte sèche", "chorus ample", "relief acoustique"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(bellow)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "trumpet") {
    const bases = ["Trompette solo", "Trompette jazz", "Trompette cuivrée", "Trompette fanfare", "Bugle chaud", "Trompette sourdine harmon", "Trompette mariachi", "Trompette cinéma", "Trompette funk stab"];
    const colors = ["brillante et puissante", "feutrée avec sourdine", "chaude vintage", "incisive et lumineuse", "expressive cinéma", "sombre nocturne", "cuivrée saturée", "veloutée intime", "héroïque ouverte", "tranchante"];
    const atk = ["attaque franche de langue", "mise en lèvre douce", "accent staccato net", "souffle nerveux", "scoop jazz initial", "impact fortissimo", "jeu détaché précis", "gonflement subtil"];
    const tails = ["vibrato naturel en fin de note", "projection pavillon ouverte", "grain cuivre léger", "tenue noble", "reverb club jazz", "chute courte nette", "écho salle ample", "finale souple"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(atk)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "riser") {
    const bases = [
      "Riser whoosh jet", "Riser shepard sirène", "Riser braam cinéma",
      "Riser alien sci-fi FM", "Riser stutter chopper", "Riser shimmer cymbale inversée",
      "Riser corde orchestre tendue", "Riser sub montant profond", "Riser bruit blanc club",
      "Riser laser plasma ascendant", "Riser choeur éthéré montant",
    ];
    const colors = ["tendu et filtré", "brillant et nerveux", "sombre industriel", "aérien large", "agressif saturé", "métallique profond", "cristallin céleste", "chaud analogique", "raw brutal", "cyber futuriste"];
    const motion = ["montée de pitch exponentielle", "balayage résonant progressif", "accélération rythmique trance", "modulation warp en spirale", "gonflement stereo immense", "tremolo qui accélère", "ascension douce longue", "montée éclair nerveuse"];
    const tails = ["coupure nette avant le drop", "tension progressive longue", "fin gated sèche", "impact imminent", "echo suspendu", "aspiration finale", "explosion lumineuse", "arrêt brutal"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(motion)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "noise_texture") {
    const bases = [
      "Nappe texture mélodique majeure", "Atmosphère mineure sombre", "Drone profond analogique",
      "Texture éthérée sus2 spatiale", "Lit sonore vinyle lumineux", "Nappe cristalline pluie fine",
      "Brume cosmique lente", "Vent polaire doux", "Sous-bois nocturne mystère",
      "Bourdonnement industriel bas", "Texture cassette nostalgique",
    ];
    const colors = ["chaleureuse en bande tape", "poussiéreuse lo-fi", "aérienne filtrée", "soyeuse harmonique", "organique cinéma", "sombre souterraine", "brillante stellaire", "feutrée intime", "froide métallique", "ronde veloutée"];
    const motion = ["accord tenu et respiration lente", "harmoniques douces et craquements discrets", "mouvement lent de formant", "gonflement progressif homogène", "ondulation stéréo ample", "modulation fine vivante", "dérive organique lente", "vagues douces régulières"];
    const tails = ["sustain long et ample", "fondu doux naturel", "plateau volumineux équilibré", "espace immersif", "reverb cathédrale lointaine", "profondeur infinie", "queue soyeuse", "halo chaleureux"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(motion)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "pluck") {
    const bases = ["Pluck clavier moderne", "Pluck synthétique", "Pluck tropical lumineux", "Pluck house", "Pluck trance cristallin", "Pluck future bass", "Pluck kalimba hybride", "Pluck analogique court", "Pluck FM perlé", "Pluck sombre techno"];
    const colors = ["cristallin et nerveux", "doux et rond", "métallique précis", "vintage analogique", "sombre et feutré", "brillant et joyeux", "chaud boisé", "saturé mordant", "aérien pur", "cyber sec"];
    const atk = ["attaque très claquante", "transitoire de filtre vive", "frappe staccato sèche", "pincement perlé", "snap immédiat net", "déclic lumineux", "impulsion courte", "attaque punchy"];
    const tails = ["chute rapide et propre", "résonance discrète", "harmoniques brillantes", "punch club léger", "echo ping-pong", "reverb spatiale douce", "extinction razor tight", "queue ronde"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(atk)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "synth_lead") {
    const bases = [
      "Lead supersaw trance", "Lead FM cyber métallique", "Lead square rétro 8-bit",
      "Lead vocal chantant formant", "Lead hard sync industriel", "Lead analogique mono 70s",
      "Lead synthwave 80s", "Lead hyperpop brillant", "Lead flute hybride", "Lead acid nerveux",
    ];
    const colors = ["incisif et brillant", "épais et large", "agressif saturé", "chaud rétro 80s", "expressif aérien", "sombre mordant", "cristallin pur", "crade bitcrush", "massif stéréo", "lyrique rond"];
    const motion = ["vibrato naturel en tenue", "glide rapide à l'attaque", "filtre résonant ouvert", "modulation dynamique", "portamento expressif", "unison large vivant", "pitch bend doux", "pulsation rythmique"];
    const tails = ["présence mix lead", "sustain puissant", "médiums tranchants", "queue propre", "echo delay stereo", "reverb hall ample", "coupure nette", "tenue héroïque"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(motion)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "synth_pad") {
    const bases = [
      "Pad analogique chaud vintage", "Pad glass cristallin FM shimmer", "Pad dark drone sub profond",
      "Pad choir choeur vocal éthéré", "Pad strings ensemble orchestral", "Pad ambient cosmique",
      "Pad tape nostalgique", "Pad synthwave lumineux", "Pad organ doux", "Pad souffle boréal",
    ];
    const colors = ["enveloppant et ample", "sombre et profond", "lumineux céleste", "vintage tape", "spatial planant", "chaud velouté", "brillant irisé", "feutré lo-fi", "massif stéréo", "mystérieux"];
    const motion = ["attaque lente respirante", "chorus large detuned", "balayage de filtre doux", "ondulation organique", "dérive lente harmonique", "shimmer scintillant", "gonflement progressif", "mouvement lent vivant"];
    const tails = ["sustain long et ample", "fondu soyeux", "plateau dense équilibré", "profondeur immersive", "reverb cathédrale", "horizon infini", "nuage doux", "chaleur stable"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(motion)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "synth_stab") {
    const bases = [
      "Stab minor deep techno", "Stab major house lumineux", "Stab organ M1 garage FM",
      "Stab rave 90s hoover distordu", "Stab sus éthéré spatial", "Stab brass analogique",
      "Stab chord neo-soul", "Stab dub techno echo", "Stab jungle raw", "Stab trance sec",
    ];
    const colors = ["punchy et brillant", "sombre et tendu", "saturé nerveux", "sec et percussif", "chaleureux analogique", "profond filtré", "brutal raw", "vintage 90s", "large stéréo", "cristallin"];
    const atk = ["enveloppe de filtre nerveuse", "attaque claquante", "accent résonant sec", "impact net", "frappe directe", "snap club massif", "coupe franche", "morsure immédiate"];
    const tails = ["extinction rapide tight", "queue courte gated", "punch club immédiat", "relief franc", "echo dub rebondissant", "reverb salle courte", "chute sèche", "fin propre"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(atk)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "synth_acid") {
    const bases = [
      "Acid 303 saw squelch classique", "Acid 303 square hollow sub", "Acid 303 scream haute résonance",
      "Acid 303 drive fuzz industriel", "Acid 303 liquid psy bulle", "Acid 303 techno warehouse",
      "Acid 303 minimal sec", "Acid 303 rave 90s", "Acid 303 sombre electro", "Acid 303 sub profond",
    ];
    const colors = ["mordant et saturé", "agressif tendu", "nerveux et sec", "overdrive analogique", "hypnotique sombre", "brutal fuzz", "liquide brillant", "creux profond", "raw crade", "metallique vif"];
    const filt = ["balayage de filtre très résonant", "accent squelch marqué", "slide subtil à l'attaque", "modulation vive", "cutoff fermé sombre", "ouverture explosive", "enveloppe acide sèche", "résonance hurlante"];
    const tails = ["caractère TB-303 net", "queue courte tendue", "punch rave", "médiums grinçants", "distortion chaude", "echo court club", "coupure sèche", "grain analogique"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(filt)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "synth_brass") {
    const bases = [
      "Synth brass 80s Juno OB", "Synth brass FM DX7 métallique", "Synth brass cinéma braam épique",
      "Synth brass warm doux sourdine", "Synth brass funk staccato punchy", "Synth brass CS-80 majestueux",
      "Synth brass synthwave large", "Synth brass trap lourd", "Synth brass analogique sec", "Synth brass rétro fanfare",
    ];
    const colors = ["puissant et majestueux", "chaud et rétro", "brillant cinéma", "épais et large", "sombre synthwave", "cuivré saturé", "feutré velouté", "incisif punchy", "noble profond", "vintage analogique"];
    const atk = ["gonflement de filtre progressif", "attaque franche cuivrée", "léger pitch scoop initial", "bloom analogique", "accent staccato net", "frappe puissante", "ouverture vive", "mise en lèvre douce"];
    const tails = ["saturation douce", "sustain riche et plein", "relief large", "tenue noble", "reverb hall grande", "chute rapide funk", "écho 80s ample", "présence massive"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(atk)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "vocal_en") {
    const genders = ["Deep male", "Soft female", "Warm choir", "Young child", "Mature baritone", "Bright soprano", "Android cyber", "Dark demon", "Vintage announcer", "Soulful gospel"];
    const styles = ["robot vocoder voice", "airy whisper voice", "harmony chorus voice", "radio megaphone voice", "raspy gritty voice", "autotune pop vocal", "expressive sung voice", "monotone cyber voice", "intimate breathy voice", "dramatic narrator voice"];
    const delivery = ["crisp articulation", "intimate breathy texture", "wide stereo unison", "lo-fi band-limited grit", "saturated aggressive edge", "clean modern clarity", "smooth natural vibrato", "fast energetic pace", "slow cinematic delivery", "subtle metallic ring"];
    const spaces = ["dry close studio", "wide cathedral reverb", "slapback echo delay", "warm tape patina", "clean mix ready", "distant foggy hall"];
    return `${pickRandom(genders)} ${pickRandom(styles)}, ${pickRandom(delivery)}, ${pickRandom(spaces)}`;
  }
  if (soundType === "vocal_fr") {
    const genders = ["Voix d'homme grave", "Voix de femme douce", "Choeur éthéré large", "Voix d'enfant aiguë", "Voix baryton profonde", "Voix soprano lumineuse", "Voix robotique android", "Voix de démon sombre", "Voix présentateur radio", "Voix soul chaleureuse"];
    const styles = ["chuchotée aérienne", "vocoder métallique net", "chantée expressive", "autotune moderne calibrée", "éraillée saturée agressive", "téléphone mégaphone lo-fi", "harmonie unison cinématique", "monotone cyber précise", "intime feutrée", "dramatique grave"];
    const delivery = ["souffle réaliste", "vibrato doux naturel", "débit lent solennel", "rythme vif énergique", "articulation cristalline", "timbre chaleureux rond", "formants graves tendus", "présence brillante nette"];
    const spaces = ["sec proche studio", "grande reverb cathédrale", "echo ping-pong subtil", "grain bande vintage", "stéréo large enveloppante", "salle intime bois"];
    return `${pickRandom(genders)} ${pickRandom(styles)}, ${pickRandom(delivery)}, ${pickRandom(spaces)}`;
  }

  const bases = ["Kick", "Kick studio", "Gros kick", "Kick club", "Kick 808", "Kick 909", "Kick techno", "Kick hardstyle", "Kick boom bap", "Kick acoustique", "Kick trap", "Kick house"];
  const bodies = ["très sec et percutant", "lourd et rond", "court et propre", "boomy 808", "gated puissant", "warehouse rumble", "profond et tendu", "saturé agressif", "compact et snappy", "chaud analogique", "sec minimal", "massif épais"];
  const attacks = ["attaque claquante", "click précis médium-aigu", "attaque douce feutrée", "beater pointu", "attaque laser haute", "impact de bois sec", "frappe directe nette", "snap vif moderne", "transitoire propre", "morsure agressive"];
  const subs = ["sub profond", "sub propre 50Hz", "grave tendu", "coffre punchy", "basse ronde", "infra contrôlé", "fondation lourde", "queue courte serrée", "chute rapide nette", "poids massif"];
  return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(subs)}, ${pickRandom(attacks)} et ${pickRandom(RANDOM_SHARED_TEXTURES)}.`;
}
