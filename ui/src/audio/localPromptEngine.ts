import type { KickDspParams, MusicalKeyOption, TailShape } from "../types/plugin";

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
    startFreqHz: 240,
    endFreqHz: 50,
    pitchDecayMs: 38,
    bodyRatio: 0.72,
    transientClickGain: 0.48,
    transientToneHz: 2100,
    driveAmount: 0.34,
    subHarmonicBoost: 0.3,
    lowpassCutoffHz: 2800,
    punchBoostDb: 3.5,
    tailShape: "tight",
  },
  "Trap / Hip-Hop": {
    startFreqHz: 175,
    endFreqHz: 41.2,
    pitchDecayMs: 58,
    bodyRatio: 0.85,
    transientClickGain: 0.28,
    transientToneHz: 1500,
    driveAmount: 0.24,
    subHarmonicBoost: 0.62,
    lowpassCutoffHz: 1850,
    punchBoostDb: 2.5,
    tailShape: "boomy",
  },
  House: {
    startFreqHz: 250,
    endFreqHz: 55,
    pitchDecayMs: 32,
    bodyRatio: 0.68,
    transientClickGain: 0.5,
    transientToneHz: 2400,
    driveAmount: 0.22,
    subHarmonicBoost: 0.25,
    lowpassCutoffHz: 3400,
    punchBoostDb: 4.5,
    tailShape: "tight",
  },
  "Hardstyle / Raw": {
    startFreqHz: 340,
    endFreqHz: 49,
    pitchDecayMs: 72,
    bodyRatio: 0.82,
    transientClickGain: 0.68,
    transientToneHz: 2900,
    driveAmount: 0.8,
    subHarmonicBoost: 0.45,
    lowpassCutoffHz: 5200,
    punchBoostDb: 5.5,
    tailShape: "gated",
  },
  "Drum & Bass": {
    startFreqHz: 285,
    endFreqHz: 58.27,
    pitchDecayMs: 26,
    bodyRatio: 0.62,
    transientClickGain: 0.56,
    transientToneHz: 2600,
    driveAmount: 0.38,
    subHarmonicBoost: 0.32,
    lowpassCutoffHz: 3900,
    punchBoostDb: 5.0,
    tailShape: "tight",
  },
  "Afro / Dancehall": {
    startFreqHz: 195,
    endFreqHz: 51.91,
    pitchDecayMs: 42,
    bodyRatio: 0.74,
    transientClickGain: 0.36,
    transientToneHz: 1800,
    driveAmount: 0.18,
    subHarmonicBoost: 0.44,
    lowpassCutoffHz: 2300,
    punchBoostDb: 3.5,
    tailShape: "round",
  },
  "Boom Bap / Lo-Fi": {
    startFreqHz: 165,
    endFreqHz: 61.74,
    pitchDecayMs: 36,
    bodyRatio: 0.7,
    transientClickGain: 0.24,
    transientToneHz: 1350,
    driveAmount: 0.32,
    subHarmonicBoost: 0.4,
    lowpassCutoffHz: 1450,
    punchBoostDb: 4.0,
    tailShape: "round",
  },
  "EDM / Big Room": {
    startFreqHz: 295,
    endFreqHz: 49,
    pitchDecayMs: 50,
    bodyRatio: 0.78,
    transientClickGain: 0.58,
    transientToneHz: 2700,
    driveAmount: 0.44,
    subHarmonicBoost: 0.42,
    lowpassCutoffHz: 4200,
    punchBoostDb: 5.0,
    tailShape: "round",
  },
  "Rock / Acoustique": {
    startFreqHz: 185,
    endFreqHz: 65.41,
    pitchDecayMs: 28,
    bodyRatio: 0.64,
    transientClickGain: 0.48,
    transientToneHz: 2200,
    driveAmount: 0.14,
    subHarmonicBoost: 0.2,
    lowpassCutoffHz: 3200,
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
}): KickDspParams {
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
  let bodyDecayMs = Math.round(targetDuration * base.bodyRatio);
  let transientClickGain = base.transientClickGain;
  let transientToneHz = base.transientToneHz;
  let driveAmount = base.driveAmount;
  let subHarmonicBoost = base.subHarmonicBoost;
  let lowpassCutoffHz = base.lowpassCutoffHz;
  let punchBoostDb = base.punchBoostDb;
  let tailShape: TailShape = base.tailShape;

  const detectedCues: string[] = [];

  // 1. Envelope / Length cues
  if (hasAny(text, ["sec", "tight", "court", "short", "snappy", "precis", "clean", "propre"])) {
    bodyDecayMs = Math.round(targetDuration * 0.56);
    pitchDecayMs = Math.round(pitchDecayMs * 0.72);
    tailShape = "tight";
    detectedCues.push("enveloppe courte et sèche");
  }
  if (hasAny(text, ["long", "ronde", "rond", "round", "boomy", "tenue", "sustain", "808", "lourd", "gras"])) {
    bodyDecayMs = Math.round(targetDuration * 0.84);
    subHarmonicBoost = Math.max(subHarmonicBoost, 0.58);
    tailShape = hasAny(text, ["808", "boomy", "lourd", "gras"]) ? "boomy" : "round";
    detectedCues.push("sub étendu et corps rond");
  }
  if (hasAny(text, ["gated", "gate", "coupe"])) {
    tailShape = "gated";
    bodyDecayMs = Math.round(targetDuration * 0.82);
    detectedCues.push("queue gated");
  }

  // 2. Frequency / Sub cues
  if (hasAny(text, ["sub", "profond", "deep", "grave", "basse", "infra"])) {
    endFreqHz = Math.min(endFreqHz, 44);
    subHarmonicBoost = clamp(subHarmonicBoost + 0.18, 0, 1);
    detectedCues.push("sub profond");
  }
  if (hasAny(text, ["punchy", "punch", "percutant", "club", "frappe", "coffre"])) {
    punchBoostDb = clamp(punchBoostDb + 2.2, 0, 9);
    startFreqHz = clamp(startFreqHz + 30, 110, 460);
    detectedCues.push("punch 105 Hz renforcé");
  }

  // 3. Transient / Click cues
  if (hasAny(text, ["cliquant", "claquante", "claque", "click", "attaque", "tranchant", "beater", "pointu", "laser", "psy"])) {
    transientClickGain = clamp(transientClickGain + 0.22, 0, 1);
    transientToneHz = clamp(transientToneHz + 550, 900, 4200);
    startFreqHz = clamp(startFreqHz + 45, 110, 460);
    if (hasAny(text, ["laser", "psy"])) {
      pitchDecayMs = clamp(pitchDecayMs + 42, 14, 160);
    }
    detectedCues.push("attaque transitoire marquée");
  }
  if (hasAny(text, ["doux", "douce", "feutre", "muffled", "mou", "sans click", "soft"])) {
    transientClickGain = clamp(transientClickGain - 0.3, 0.05, 1);
    lowpassCutoffHz = Math.min(lowpassCutoffHz, 1650);
    detectedCues.push("attaque adoucie");
  }

  // 4. Saturation / Tone cues
  if (hasAny(text, ["distordu", "sature", "saturation", "industriel", "indus", "raw", "hard", "agressif", "mordant", "crunch", "overdrive"])) {
    driveAmount = clamp(driveAmount + 0.36, 0, 1);
    lowpassCutoffHz = clamp(Math.max(lowpassCutoffHz, 4400), 450, 14000);
    detectedCues.push("saturation agressive");
  }
  if (hasAny(text, ["lo-fi", "lofi", "vintage", "chaud", "warm", "analogique", "analog", "12-bit", "tape", "vinyl", "vinyle", "dusty"])) {
    driveAmount = clamp(Math.max(driveAmount, 0.26), 0, 0.55);
    lowpassCutoffHz = Math.min(lowpassCutoffHz, 1650);
    transientToneHz = Math.min(transientToneHz, 1550);
    detectedCues.push("chaleur analogique / lo-fi");
  }
  if (hasAny(text, ["909", "tr909", "tr-909"])) {
    startFreqHz = clamp(Math.max(startFreqHz, 240), 110, 460);
    pitchDecayMs = clamp(Math.min(pitchDecayMs, 42), 14, 160);
    punchBoostDb = clamp(punchBoostDb + 1.5, 0, 9);
    detectedCues.push("caractère 909");
  }
  if (hasAny(text, ["rumble", "warehouse", "berlin", "berliner"])) {
    bodyDecayMs = Math.max(bodyDecayMs, Math.round(targetDuration * 0.85));
    subHarmonicBoost = clamp(subHarmonicBoost + 0.22, 0, 1);
    driveAmount = clamp(driveAmount + 0.16, 0, 1);
    lowpassCutoffHz = Math.min(lowpassCutoffHz, 2400);
    tailShape = "boomy";
    detectedCues.push("rumble warehouse");
  }
  if (hasAny(text, ["gabber", "uptempo", "piep", "terror", "hardcore"])) {
    startFreqHz = clamp(Math.max(startFreqHz, 360), 110, 460);
    driveAmount = clamp(Math.max(driveAmount, 0.88), 0, 1);
    lowpassCutoffHz = Math.max(lowpassCutoffHz, 6200);
    tailShape = "gated";
    detectedCues.push("distorsion gabber/hardcore");
  }
  if (hasAny(text, ["bois", "woody", "wood", "boise", "creux", "hollow"])) {
    transientToneHz = clamp(Math.min(transientToneHz, 1500), 900, 6500);
    punchBoostDb = clamp(punchBoostDb + 1.4, 0, 9);
    detectedCues.push("résonance bois / creuse");
  }
  if (hasAny(text, ["compresse", "compressed", "squash", "slam", "brickwall", "snap"])) {
    punchBoostDb = clamp(punchBoostDb + 1.8, 0, 9);
    transientClickGain = clamp(transientClickGain + 0.14, 0, 1);
    driveAmount = clamp(driveAmount + 0.14, 0, 1);
    detectedCues.push("compression punchy");
  }
  if (hasAny(text, ["filtre", "filtered", "etouffe", "sombre", "dark"])) {
    lowpassCutoffHz = Math.min(lowpassCutoffHz, 1250);
    detectedCues.push("filtre sombre");
  }
  if (hasAny(text, ["brillant", "bright", "airy", "ouvert", "open"])) {
    lowpassCutoffHz = Math.max(lowpassCutoffHz, 6800);
    transientToneHz = clamp(transientToneHz + 600, 900, 6500);
    detectedCues.push("brillance ouverte");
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

  // Normalize final bounds
  startFreqHz = Math.round(clamp(startFreqHz, 110, 460));
  endFreqHz = Number(clamp(endFreqHz, 32, 78).toFixed(2));
  pitchDecayMs = Math.round(clamp(pitchDecayMs, 14, 160));
  bodyDecayMs = Math.round(clamp(bodyDecayMs, 90, Math.min(1150, targetDuration * 0.92)));
  transientClickGain = Number(clamp(transientClickGain, 0, 1).toFixed(2));
  transientToneHz = Math.round(clamp(transientToneHz, 900, 6500));
  driveAmount = Number(clamp(driveAmount, 0, 1).toFixed(2));
  subHarmonicBoost = Number(clamp(subHarmonicBoost, 0, 1).toFixed(2));
  lowpassCutoffHz = Math.round(clamp(lowpassCutoffHz, 450, 16000));
  punchBoostDb = Number(clamp(punchBoostDb, 0, 9).toFixed(1));

  const genreSlug = input.genre
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, "_")
    .replace(/^_+|_+$/g, "");
  const keySlug = resolvedKeyId !== "free" ? `_${resolvedKeyId.toLowerCase()}` : `_${Math.round(endFreqHz)}hz`;
  const suggestedFilename = `kick_${genreSlug}${keySlug}`.slice(0, 48);

  const notes =
    detectedCues.length > 0
      ? `Analyse locale (${input.genre}, ${targetDuration} ms) : ${detectedCues.join(" · ")}.`
      : `Analyse locale calibrée sur le profil ${input.genre} (${targetDuration} ms, sub à ${endFreqHz} Hz).`;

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
