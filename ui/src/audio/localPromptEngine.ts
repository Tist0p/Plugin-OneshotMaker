import type { KickDspParams, MusicalKeyOption, SoundType, TailShape } from "../types/plugin";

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
  const targetDuration = clamp(Math.round(input.durationMs || 380), 150, 1200);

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
  }

  let bodyDecayMs = Math.round(targetDuration * bodyRatio);
  const isSnare = soundType === "snare";
  const isHiHatClosed = soundType === "hihat";
  const isCymbal = soundType === "hihat" || soundType === "openhat";
  const isTom = soundType === "tom";
  const isBass = soundType === "bass";
  const isTonalV2 =
    soundType === "bell" ||
    soundType === "flute" ||
    soundType === "harp" ||
    soundType === "violin" ||
    soundType === "piano" ||
    soundType === "guitar" ||
    soundType === "accordion";

  const detectedCues: string[] = [];

  // 1. Envelope / Length cues
  if (hasAny(text, ["sec", "tight", "court", "short", "snappy", "precis", "clean", "propre"])) {
    const tightRatio = isHiHatClosed ? 0.14 : isSnare ? 0.26 : isTom ? 0.36 : 0.46;
    bodyDecayMs = Math.round(targetDuration * tightRatio);
    pitchDecayMs = Math.round(pitchDecayMs * 0.65);
    subHarmonicBoost = Math.min(subHarmonicBoost, isTom ? 0.32 : 0.24);
    driveAmount *= 0.72;
    tailShape = "tight";
    detectedCues.push("enveloppe courte et sèche");
  }
  if (hasAny(text, ["long", "ronde", "rond", "round", "boomy", "tenue", "sustain", "808", "lourd", "gras"])) {
    bodyDecayMs = Math.round(targetDuration * 0.88);
    subHarmonicBoost = Math.max(subHarmonicBoost, 0.72);
    if (hasAny(text, ["808"])) {
      startFreqHz = Math.min(startFreqHz, 185);
      lowpassCutoffHz = Math.min(lowpassCutoffHz, 1050);
    }
    tailShape = hasAny(text, ["808", "boomy", "lourd", "gras"]) ? "boomy" : "round";
    detectedCues.push("sub étendu et corps rond");
  }
  if (hasAny(text, ["gated", "gate", "coupe"])) {
    tailShape = "gated";
    bodyDecayMs = Math.round(targetDuration * 0.84);
    detectedCues.push("queue gated");
  }

  // 2. Frequency / Sub cues
  if (hasAny(text, ["sub", "profond", "deep", "grave", "basse", "infra"])) {
    endFreqHz = Math.min(endFreqHz, 42);
    subHarmonicBoost = clamp(subHarmonicBoost + 0.24, 0, 1);
    if (!isCymbal && !isSnare && !isTonalV2) {
      lowpassCutoffHz = Math.min(lowpassCutoffHz, 1150);
    }
    detectedCues.push("sub profond");
  }
  if (hasAny(text, ["punchy", "punch", "percutant", "club", "frappe", "coffre"])) {
    punchBoostDb = clamp(punchBoostDb + 2.6, 0, 9);
    startFreqHz = clamp(startFreqHz + 35, 110, 460);
    detectedCues.push("punch 105 Hz renforcé");
  }

  // 3. Transient / Click cues
  if (hasAny(text, ["cliquant", "claquante", "claque", "click", "attaque", "tranchant", "beater", "pointu", "laser", "psy"])) {
    transientClickGain = clamp(Math.max(transientClickGain + 0.3, 0.7), 0, 1);
    transientToneHz = clamp(transientToneHz + 450, 650, 6500);
    startFreqHz = clamp(startFreqHz + 55, 110, 460);
    if (hasAny(text, ["laser", "psy"])) {
      startFreqHz = clamp(Math.max(startFreqHz + 60, 380), 110, 460);
      pitchDecayMs = clamp(pitchDecayMs + 55, 14, 160);
      lowpassCutoffHz = Math.max(lowpassCutoffHz, 2100);
    }
    detectedCues.push("attaque transitoire marquée");
  }
  if (hasAny(text, ["doux", "douce", "feutre", "muffled", "mou", "sans click", "soft"])) {
    transientClickGain = isCymbal ? 0.38 : isSnare ? 0.3 : 0.06;
    transientToneHz = Math.min(transientToneHz, isCymbal ? 3200 : isSnare ? 1900 : 950);
    driveAmount *= 0.6;
    lowpassCutoffHz = Math.min(lowpassCutoffHz, isCymbal ? 5200 : isSnare ? 3600 : 820);
    detectedCues.push("attaque adoucie");
  }

  // 4. Saturation / Tone cues
  if (hasAny(text, ["distordu", "sature", "saturation", "industriel", "indus", "raw", "hard", "agressif", "mordant", "crunch", "overdrive"])) {
    driveAmount = clamp(Math.max(driveAmount + 0.44, 0.74), 0, 1);
    lowpassCutoffHz = clamp(Math.max(lowpassCutoffHz, 2350), 280, 10000);
    detectedCues.push("saturation agressive");
  }
  if (hasAny(text, ["lo-fi", "lofi", "vintage", "chaud", "warm", "analogique", "analog", "12-bit", "tape", "vinyl", "vinyle", "dusty"])) {
    driveAmount = clamp(Math.max(driveAmount, 0.22), 0, isTonalV2 ? 0.38 : 0.55);
    lowpassCutoffHz = Math.min(
      lowpassCutoffHz,
      isCymbal ? 4600 : isSnare ? 3800 : isTonalV2 ? 3200 : 920
    );
    transientToneHz = Math.min(
      transientToneHz,
      isCymbal ? 3400 : isSnare ? 2200 : isTonalV2 ? 2600 : 1100
    );
    detectedCues.push("chaleur analogique / lo-fi");
  }
  if (hasAny(text, ["909", "tr909", "tr-909"])) {
    startFreqHz = clamp(Math.max(startFreqHz, 245), 110, 460);
    pitchDecayMs = clamp(Math.min(pitchDecayMs, 38), 14, 160);
    punchBoostDb = clamp(punchBoostDb + 1.8, 0, 9);
    detectedCues.push("caractère 909");
  }
  if (hasAny(text, ["rumble", "warehouse", "berlin", "berliner"])) {
    bodyDecayMs = Math.max(bodyDecayMs, Math.round(targetDuration * 0.88));
    subHarmonicBoost = clamp(subHarmonicBoost + 0.26, 0, 1);
    driveAmount = clamp(driveAmount + 0.2, 0, 1);
    if (!isCymbal && !isSnare) {
      lowpassCutoffHz = Math.min(lowpassCutoffHz, 1150);
    }
    tailShape = "boomy";
    detectedCues.push("rumble warehouse");
  }
  if (hasAny(text, ["gabber", "uptempo", "piep", "terror", "hardcore"])) {
    startFreqHz = clamp(Math.max(startFreqHz, 370), 110, 460);
    driveAmount = clamp(Math.max(driveAmount, 0.9), 0, 1);
    lowpassCutoffHz = Math.max(lowpassCutoffHz, 3200);
    tailShape = "gated";
    detectedCues.push("distorsion gabber/hardcore");
  }
  if (hasAny(text, ["bois", "woody", "wood", "boise", "creux", "hollow"])) {
    transientToneHz = clamp(Math.min(transientToneHz, 1050), 650, 6500);
    transientClickGain = Math.max(transientClickGain, 0.52);
    punchBoostDb = clamp(punchBoostDb + 1.8, 0, 9);
    detectedCues.push("résonance bois / creuse");
  }
  if (hasAny(text, ["compresse", "compressed", "squash", "slam", "brickwall", "snap"])) {
    punchBoostDb = clamp(punchBoostDb + 2.0, 0, 9);
    transientClickGain = clamp(transientClickGain + 0.18, 0, 1);
    driveAmount = clamp(driveAmount + 0.16, 0, 1);
    detectedCues.push("compression punchy");
  }
  if (hasAny(text, ["filtre", "filtered", "etouffe", "sombre", "dark"])) {
    lowpassCutoffHz = Math.min(
      lowpassCutoffHz,
      isCymbal ? 3600 : isSnare ? 2400 : isTonalV2 ? 1950 : 720
    );
    transientClickGain *= 0.65;
    detectedCues.push("filtre sombre");
  }
  if (hasAny(text, ["brillant", "bright", "airy", "ouvert", "open", "cristallin", "celeste"])) {
    lowpassCutoffHz = Math.max(lowpassCutoffHz, isCymbal ? 9200 : isSnare ? 6200 : isTonalV2 ? 8400 : 3000);
    transientToneHz = clamp(transientToneHz + 450, 650, 6500);
    detectedCues.push("brillance ouverte");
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
  bodyDecayMs = Math.round(clamp(bodyDecayMs, 90, Math.min(1150, targetDuration * 0.92)));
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
];

function pickRandom<T>(items: readonly T[]): T {
  return items[Math.floor(Math.random() * items.length)];
}

export function generateRandomPrompt(soundType: SoundType): string {
  if (soundType === "snare") {
    const bases = ["Snare", "Caisse claire", "Snare studio", "Rim snare"];
    const bodies = ["sec et snappy", "court et nerveux", "compressé et tight", "acoustique nature", "bois et creux", "gated punchy"];
    const attacks = ["click de baguette très présent", "attaque claquante nette", "frappe pointue et boisée", "snap transitoire marqué", "attaque douce vintage"];
    const tails = ["timbre chaud maîtrisé", "caisse équilibrée", "sans aigu agressif", "queue courte et propre", "frappe club"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(attacks)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "hihat") {
    const bases = ["Hi-Hat fermé", "Hi-Hat", "Closed hat", "Hat studio"];
    const bodies = ["ultra sec et court", "tight et précis", "snappy nerveux", "acoustique fermé", "micro minimal"];
    const attacks = ["click net de baguette", "attaque tranchante", "transitoire fine et propre", "frappe organique rapide"];
    const tails = ["extinction immédiate", "aigus propres", "grain lo-fi contrôlé", "bronze subtil"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(attacks)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "openhat") {
    const bases = ["OpenHat", "Hi-Hat ouvert", "Cymbale OpenHat", "OpenHat acoustique"];
    const bodies = ["organique et aéré", "brillant et naturel", "fluide et vivant", "vintage chaleureux", "équilibré et large"];
    const attacks = ["attaque de baguette naturelle", "transitoire souple en bronze", "frappe ouverte expressive", "impact net et doux"];
    const tails = ["shimmer bronze naturel", "tenue aérée", "queue progressive sans dureté", "souffle acoustique"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(attacks)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "tom") {
    const bases = ["Tom acoustique", "Rack tom", "Floor tom", "Tom de batterie"];
    const bodies = ["bois et creux", "naturel et percutant", "rond et organique", "sec et frappé", "profond et tendu"];
    const attacks = ["frappe de mailloche boisée", "attaque nette de peau", "click modéré et chaud", "transitoire acoustique punchy"];
    const tails = ["résonance naturelle du fût", "peau détendue chaude", "chute propre sans sub artificiel", "timbre live"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(attacks)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "bass") {
    const bases = ["Bass", "Sub bass", "Basse reese", "Bass acid 303", "Bass pluck", "Bass FM"];
    const bodies = ["profonde et ronde", "grasse detuned", "nerveuse et punchy", "sombre et dense", "808 tenue longue", "growl agressif"];
    const filters = ["filtre résonant mordant", "lowpass chaud analogique", "ouverture dynamique", "médiums creusés propres", "harmoniques riches"];
    const tails = ["sub verrouillé stable", "glide léger à l'attaque", "extinction nette staccato", "sustain club puissant"];
    return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(filters)}, ${pickRandom(RANDOM_SHARED_TEXTURES)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "bell") {
    const bases = ["Bell cristalline", "Cloche tubulaire", "Bell en bronze", "Carillon synthétique", "Glockenspiel"];
    const colors = ["brillante et céleste", "sombre cathédrale", "métallique pure", "vintage lo-fi", "chaleureuse en laiton"];
    const attacks = ["attaque de battant précise", "impact clair et net", "frappe feutrée douce", "transitoire étincelante"];
    const tails = ["résonance longue irisée", "partiels scintillants", "chute courte staccato", "halo harmonique ouvert"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(attacks)}, ${pickRandom(tails)}.`;
  }
  if (soundType === "flute") {
    const bases = ["Flûte traversière", "Flûte de concert", "Flûte en bois", "Flûte traversière solo"];
    const colors = ["aérienne et douce", "chaude et boisée", "brillante et agile", "intime lo-fi", "lyrique expressive"];
    const breath = ["souffle d'embouchure naturel", "chiff discret à l'attaque", "air velouté", "attaque douce legato"];
    const vibrato = ["vibrato expressif léger", "tenue stable et pure", "fin de note souple", "couleur de chambre"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(breath)} et ${pickRandom(vibrato)}.`;
  }
  if (soundType === "harp") {
    const bases = ["Harpe celtique", "Harpe de concert", "Harpe acoustique", "Harpe pincée"];
    const colors = ["cristalline et lumineuse", "douce et feutrée", "boisée et chaleureuse", "éthérée céleste", "intime vintage"];
    const pluck = ["pincement de doigt délicat", "attaque nette en nylon", "transitoire perlée", "jeu arpégé doux"];
    const tails = ["résonance de table longue", "extinction propre et ronde", "harmoniques aériennes", "sustain soyeux"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(pluck)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "violin") {
    const bases = ["Violon solo", "Violon classique", "Violon acoustique", "Violon expressif"];
    const colors = ["chaud et boisé", "sombre mélancolique", "brillant dramatique", "intime vintage", "lyrique et profond"];
    const bowing = ["coup d'archet doux", "attaque franche de colophane", "pizzicato sec et précis", "legato chantant"];
    const tails = ["vibrato expressif naturel", "résonance de caisse équilibrée", "tenue tendue cinéma", "couleur de studio"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(bowing)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "piano") {
    const bases = ["Piano à queue", "Piano droit feutré", "Piano studio", "Piano acoustique"];
    const colors = ["chaud et intime", "brillant concert", "doux néo-classique", "vintage lo-fi tape", "sombre cinématique"];
    const hammer = ["attaque de marteau franche", "feutre doux étouffé", "transitoire précise et claire", "frappe dynamique"];
    const tails = ["résonance de table d'harmonie", "étouffoir court staccato", "sustain rond naturel", "cordes équilibrées"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(hammer)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "guitar") {
    const bases = ["Guitare acoustique", "Guitare folk", "Guitare classique nylon", "Guitare studio"];
    const colors = ["boisée et chaleureuse", "brillante et claquante", "douce et feutrée", "vintage lo-fi", "intime fingerstyle"];
    const pick = ["attaque de médiator nette", "pincement aux doigts rond", "gratté précis", "transitoire de corde vive"];
    const tails = ["résonance de caisse naturelle", "extinction sèche staccato", "chaleur des médiums", "tenue acoustique propre"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(pick)} et ${pickRandom(tails)}.`;
  }
  if (soundType === "accordion") {
    const bases = ["Accordéon musette", "Accordéon parisien", "Accordéon acoustique", "Accordéon chromatique"];
    const colors = ["chaleureux et festif", "vintage rétro", "mélancolique doux", "riche et expressif", "large chorus musette"];
    const bellow = ["attaque de soufflet nette", "mise en vibration souple", "jeu détaché staccato", "pression régulière"];
    const tails = ["anches légèrement désaccordées", "grain boisé naturel", "souffle discret réaliste", "tenue chaleureuse"];
    return `${pickRandom(bases)} ${pickRandom(colors)}, ${pickRandom(bellow)} et ${pickRandom(tails)}.`;
  }

  const bases = ["Kick", "Kick studio", "Gros kick", "Kick club"];
  const bodies = ["très sec et percutant", "lourd et rond", "court et propre", "boomy 808", "gated puissant", "warehouse rumble"];
  const attacks = ["attaque claquante", "click précis médium-aigu", "attaque douce feutrée", "beater pointu", "attaque laser haute"];
  const subs = ["sub profond", "sub propre 50Hz", "grave tendu", "coffre punchy", "basse ronde"];
  return `${pickRandom(bases)} ${pickRandom(bodies)}, ${pickRandom(subs)}, ${pickRandom(attacks)} et ${pickRandom(RANDOM_SHARED_TEXTURES)}.`;
}
