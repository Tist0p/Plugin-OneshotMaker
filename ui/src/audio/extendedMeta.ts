import type { KickDspParams, SoundType, TailShape } from "../types/plugin";

export const EXTENDED_SOUND_TYPES = new Set<SoundType>([
  "clap", "shaker", "crash", "ride", "cowbell",
  "sub_808", "spinz_808", "reese_bass", "upright_bass", "fm_growl",
  "koto", "banjo", "cello",
  "saxophone", "pan_flute", "ocarina",
  "rhodes", "marimba", "vibraphone",
  "vocal_chop",
  "downlifter", "impact", "sub_drop", "whoosh", "braam",
  "glitch", "laser", "tape_stop", "vinyl_crackle", "ambience",
  "alarm", "radio_static", "camera_shutter", "heartbeat",
  "thunder", "rain",
]);

export const EXTENDED_VFX_TYPES = new Set<SoundType>([
  "downlifter", "impact", "sub_drop", "whoosh", "braam",
  "glitch", "laser", "tape_stop", "vinyl_crackle", "ambience",
  "alarm", "radio_static", "camera_shutter", "heartbeat",
  "thunder", "rain",
]);

export const EXTENDED_SOUND_ID_MAP: Record<string, number> = {
  clap: 24,
  shaker: 25,
  crash: 26,
  ride: 27,
  cowbell: 28,
  sub_808: 29,
  spinz_808: 30,
  reese_bass: 31,
  upright_bass: 32,
  fm_growl: 33,
  koto: 34,
  banjo: 35,
  cello: 36,
  saxophone: 37,
  pan_flute: 38,
  ocarina: 39,
  rhodes: 40,
  marimba: 41,
  vibraphone: 42,
  vocal_chop: 43,
  downlifter: 44,
  impact: 45,
  sub_drop: 46,
  whoosh: 47,
  braam: 48,
  glitch: 49,
  laser: 50,
  tape_stop: 51,
  vinyl_crackle: 52,
  ambience: 53,
  alarm: 54,
  radio_static: 55,
  camera_shutter: 56,
  heartbeat: 57,
  thunder: 58,
  rain: 59,
};

export interface ExtendedBaseProfile {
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
  defaultDurationMs: number;
  isCymbalLike?: boolean;
  isPercLike?: boolean;
  isTonal?: boolean;
  isExtendedDur?: boolean;
}

export const EXTENDED_BASE_PROFILES: Partial<Record<SoundType, ExtendedBaseProfile>> = {
  // Drums
  clap: { startFreqHz: 240, endFreqHz: 55, pitchDecayMs: 16, bodyRatio: 0.42, transientClickGain: 0.88, transientToneHz: 2150, driveAmount: 0.22, subHarmonicBoost: 0.28, lowpassCutoffHz: 6800, punchBoostDb: 3.4, tailShape: "tight", defaultDurationMs: 280, isPercLike: true },
  shaker: { startFreqHz: 340, endFreqHz: 65, pitchDecayMs: 14, bodyRatio: 0.46, transientClickGain: 0.72, transientToneHz: 5200, driveAmount: 0.08, subHarmonicBoost: 0.16, lowpassCutoffHz: 10000, punchBoostDb: 1.5, tailShape: "round", defaultDurationMs: 200, isCymbalLike: true },
  crash: { startFreqHz: 320, endFreqHz: 55, pitchDecayMs: 22, bodyRatio: 0.88, transientClickGain: 0.76, transientToneHz: 4400, driveAmount: 0.18, subHarmonicBoost: 0.45, lowpassCutoffHz: 10000, punchBoostDb: 2.2, tailShape: "boomy", defaultDurationMs: 1850, isCymbalLike: true, isExtendedDur: true },
  ride: { startFreqHz: 350, endFreqHz: 60, pitchDecayMs: 18, bodyRatio: 0.82, transientClickGain: 0.84, transientToneHz: 4800, driveAmount: 0.12, subHarmonicBoost: 0.48, lowpassCutoffHz: 10000, punchBoostDb: 2.5, tailShape: "round", defaultDurationMs: 1200, isCymbalLike: true, isExtendedDur: true },
  cowbell: { startFreqHz: 295, endFreqHz: 58, pitchDecayMs: 14, bodyRatio: 0.44, transientClickGain: 0.86, transientToneHz: 2650, driveAmount: 0.28, subHarmonicBoost: 0.36, lowpassCutoffHz: 7200, punchBoostDb: 4.5, tailShape: "tight", defaultDurationMs: 320, isPercLike: true },

  // Bass
  sub_808: { startFreqHz: 155, endFreqHz: 41.2, pitchDecayMs: 42, bodyRatio: 0.90, transientClickGain: 0.22, transientToneHz: 1150, driveAmount: 0.20, subHarmonicBoost: 0.78, lowpassCutoffHz: 850, punchBoostDb: 3.5, tailShape: "boomy", defaultDurationMs: 920 },
  spinz_808: { startFreqHz: 225, endFreqHz: 43.65, pitchDecayMs: 28, bodyRatio: 0.86, transientClickGain: 0.56, transientToneHz: 1750, driveAmount: 0.38, subHarmonicBoost: 0.68, lowpassCutoffHz: 1650, punchBoostDb: 5.5, tailShape: "round", defaultDurationMs: 780 },
  reese_bass: { startFreqHz: 175, endFreqHz: 41.2, pitchDecayMs: 45, bodyRatio: 0.90, transientClickGain: 0.42, transientToneHz: 2850, driveAmount: 0.46, subHarmonicBoost: 0.76, lowpassCutoffHz: 2200, punchBoostDb: 4.2, tailShape: "round", defaultDurationMs: 1100, isExtendedDur: true },
  upright_bass: { startFreqHz: 185, endFreqHz: 49.0, pitchDecayMs: 24, bodyRatio: 0.68, transientClickGain: 0.64, transientToneHz: 1450, driveAmount: 0.08, subHarmonicBoost: 0.54, lowpassCutoffHz: 2600, punchBoostDb: 3.8, tailShape: "round", defaultDurationMs: 680, isTonal: true },
  fm_growl: { startFreqHz: 240, endFreqHz: 43.65, pitchDecayMs: 52, bodyRatio: 0.86, transientClickGain: 0.72, transientToneHz: 3900, driveAmount: 0.62, subHarmonicBoost: 0.64, lowpassCutoffHz: 4200, punchBoostDb: 5.8, tailShape: "gated", defaultDurationMs: 850, isExtendedDur: true },

  // Strings
  koto: { startFreqHz: 270, endFreqHz: 55.0, pitchDecayMs: 22, bodyRatio: 0.68, transientClickGain: 0.86, transientToneHz: 3450, driveAmount: 0.08, subHarmonicBoost: 0.48, lowpassCutoffHz: 7600, punchBoostDb: 3.2, tailShape: "tight", defaultDurationMs: 640, isTonal: true },
  banjo: { startFreqHz: 295, endFreqHz: 58.27, pitchDecayMs: 15, bodyRatio: 0.50, transientClickGain: 0.90, transientToneHz: 3800, driveAmount: 0.14, subHarmonicBoost: 0.40, lowpassCutoffHz: 8200, punchBoostDb: 4.4, tailShape: "tight", defaultDurationMs: 420, isTonal: true },
  cello: { startFreqHz: 165, endFreqHz: 43.65, pitchDecayMs: 74, bodyRatio: 0.92, transientClickGain: 0.44, transientToneHz: 1650, driveAmount: 0.12, subHarmonicBoost: 0.68, lowpassCutoffHz: 3400, punchBoostDb: 4.0, tailShape: "round", defaultDurationMs: 1350, isTonal: true, isExtendedDur: true },

  // Wind
  saxophone: { startFreqHz: 215, endFreqHz: 51.91, pitchDecayMs: 46, bodyRatio: 0.86, transientClickGain: 0.48, transientToneHz: 2350, driveAmount: 0.24, subHarmonicBoost: 0.58, lowpassCutoffHz: 4800, punchBoostDb: 3.6, tailShape: "round", defaultDurationMs: 920, isTonal: true },
  pan_flute: { startFreqHz: 190, endFreqHz: 55.0, pitchDecayMs: 44, bodyRatio: 0.86, transientClickGain: 0.54, transientToneHz: 2900, driveAmount: 0.04, subHarmonicBoost: 0.34, lowpassCutoffHz: 5200, punchBoostDb: 2.0, tailShape: "round", defaultDurationMs: 880, isTonal: true },
  ocarina: { startFreqHz: 205, endFreqHz: 58.27, pitchDecayMs: 36, bodyRatio: 0.82, transientClickGain: 0.34, transientToneHz: 2150, driveAmount: 0.02, subHarmonicBoost: 0.28, lowpassCutoffHz: 4200, punchBoostDb: 2.4, tailShape: "round", defaultDurationMs: 760, isTonal: true },

  // Keys
  rhodes: { startFreqHz: 220, endFreqHz: 49.0, pitchDecayMs: 28, bodyRatio: 0.88, transientClickGain: 0.58, transientToneHz: 2850, driveAmount: 0.16, subHarmonicBoost: 0.54, lowpassCutoffHz: 5400, punchBoostDb: 3.0, tailShape: "round", defaultDurationMs: 1050, isTonal: true, isExtendedDur: true },
  marimba: { startFreqHz: 245, endFreqHz: 55.0, pitchDecayMs: 15, bodyRatio: 0.54, transientClickGain: 0.72, transientToneHz: 1850, driveAmount: 0.04, subHarmonicBoost: 0.44, lowpassCutoffHz: 5600, punchBoostDb: 3.8, tailShape: "tight", defaultDurationMs: 460, isTonal: true },
  vibraphone: { startFreqHz: 235, endFreqHz: 55.0, pitchDecayMs: 56, bodyRatio: 0.90, transientClickGain: 0.52, transientToneHz: 2450, driveAmount: 0.04, subHarmonicBoost: 0.58, lowpassCutoffHz: 7800, punchBoostDb: 2.8, tailShape: "boomy", defaultDurationMs: 1300, isTonal: true, isExtendedDur: true },

  // Vocals (playable chop/choir synth)
  vocal_chop: { startFreqHz: 225, endFreqHz: 51.91, pitchDecayMs: 42, bodyRatio: 0.78, transientClickGain: 0.46, transientToneHz: 2550, driveAmount: 0.14, subHarmonicBoost: 0.62, lowpassCutoffHz: 6800, punchBoostDb: 3.2, tailShape: "round", defaultDurationMs: 920, isTonal: true, isExtendedDur: true },

  // VFX / SFX
  downlifter: { startFreqHz: 380, endFreqHz: 41.2, pitchDecayMs: 90, bodyRatio: 0.92, transientClickGain: 0.56, transientToneHz: 3600, driveAmount: 0.28, subHarmonicBoost: 0.66, lowpassCutoffHz: 8800, punchBoostDb: 4.0, tailShape: "round", defaultDurationMs: 1950, isTonal: true, isExtendedDur: true },
  impact: { startFreqHz: 340, endFreqHz: 38.89, pitchDecayMs: 65, bodyRatio: 0.90, transientClickGain: 0.88, transientToneHz: 2200, driveAmount: 0.44, subHarmonicBoost: 0.82, lowpassCutoffHz: 7200, punchBoostDb: 6.5, tailShape: "boomy", defaultDurationMs: 1600, isTonal: true, isExtendedDur: true },
  sub_drop: { startFreqHz: 185, endFreqHz: 32.7, pitchDecayMs: 110, bodyRatio: 0.94, transientClickGain: 0.24, transientToneHz: 950, driveAmount: 0.22, subHarmonicBoost: 0.90, lowpassCutoffHz: 620, punchBoostDb: 5.5, tailShape: "boomy", defaultDurationMs: 1850, isTonal: true, isExtendedDur: true },
  whoosh: { startFreqHz: 260, endFreqHz: 55.0, pitchDecayMs: 60, bodyRatio: 0.86, transientClickGain: 0.68, transientToneHz: 3200, driveAmount: 0.16, subHarmonicBoost: 0.48, lowpassCutoffHz: 9400, punchBoostDb: 3.0, tailShape: "round", defaultDurationMs: 950, isTonal: true, isExtendedDur: true },
  braam: { startFreqHz: 190, endFreqHz: 36.71, pitchDecayMs: 85, bodyRatio: 0.92, transientClickGain: 0.62, transientToneHz: 1850, driveAmount: 0.62, subHarmonicBoost: 0.84, lowpassCutoffHz: 4600, punchBoostDb: 6.0, tailShape: "boomy", defaultDurationMs: 2100, isTonal: true, isExtendedDur: true },
  glitch: { startFreqHz: 390, endFreqHz: 55.0, pitchDecayMs: 32, bodyRatio: 0.78, transientClickGain: 0.92, transientToneHz: 4800, driveAmount: 0.58, subHarmonicBoost: 0.46, lowpassCutoffHz: 9800, punchBoostDb: 4.5, tailShape: "gated", defaultDurationMs: 680, isTonal: true, isExtendedDur: true },
  laser: { startFreqHz: 440, endFreqHz: 55.0, pitchDecayMs: 48, bodyRatio: 0.62, transientClickGain: 0.84, transientToneHz: 5200, driveAmount: 0.34, subHarmonicBoost: 0.42, lowpassCutoffHz: 9800, punchBoostDb: 4.0, tailShape: "tight", defaultDurationMs: 480, isTonal: true, isExtendedDur: true },
  tape_stop: { startFreqHz: 260, endFreqHz: 49.0, pitchDecayMs: 95, bodyRatio: 0.92, transientClickGain: 0.48, transientToneHz: 2600, driveAmount: 0.28, subHarmonicBoost: 0.62, lowpassCutoffHz: 6200, punchBoostDb: 3.5, tailShape: "gated", defaultDurationMs: 1200, isTonal: true, isExtendedDur: true },
  vinyl_crackle: { startFreqHz: 180, endFreqHz: 49.0, pitchDecayMs: 40, bodyRatio: 0.92, transientClickGain: 0.66, transientToneHz: 3400, driveAmount: 0.24, subHarmonicBoost: 0.36, lowpassCutoffHz: 6800, punchBoostDb: 2.0, tailShape: "round", defaultDurationMs: 2600, isTonal: true, isExtendedDur: true },
  ambience: { startFreqHz: 165, endFreqHz: 43.65, pitchDecayMs: 100, bodyRatio: 0.94, transientClickGain: 0.30, transientToneHz: 1950, driveAmount: 0.14, subHarmonicBoost: 0.72, lowpassCutoffHz: 4800, punchBoostDb: 2.5, tailShape: "round", defaultDurationMs: 2800, isTonal: true, isExtendedDur: true },
  alarm: { startFreqHz: 360, endFreqHz: 58.27, pitchDecayMs: 55, bodyRatio: 0.90, transientClickGain: 0.64, transientToneHz: 3400, driveAmount: 0.36, subHarmonicBoost: 0.56, lowpassCutoffHz: 7600, punchBoostDb: 4.5, tailShape: "gated", defaultDurationMs: 1650, isTonal: true, isExtendedDur: true },
  radio_static: { startFreqHz: 290, endFreqHz: 55.0, pitchDecayMs: 45, bodyRatio: 0.88, transientClickGain: 0.78, transientToneHz: 3600, driveAmount: 0.44, subHarmonicBoost: 0.42, lowpassCutoffHz: 6200, punchBoostDb: 3.0, tailShape: "gated", defaultDurationMs: 1500, isTonal: true, isExtendedDur: true },
  camera_shutter: { startFreqHz: 380, endFreqHz: 62.0, pitchDecayMs: 16, bodyRatio: 0.40, transientClickGain: 0.94, transientToneHz: 4200, driveAmount: 0.24, subHarmonicBoost: 0.26, lowpassCutoffHz: 9400, punchBoostDb: 4.0, tailShape: "tight", defaultDurationMs: 260, isPercLike: true, isExtendedDur: true },
  heartbeat: { startFreqHz: 155, endFreqHz: 38.89, pitchDecayMs: 54, bodyRatio: 0.86, transientClickGain: 0.28, transientToneHz: 850, driveAmount: 0.16, subHarmonicBoost: 0.80, lowpassCutoffHz: 720, punchBoostDb: 5.0, tailShape: "boomy", defaultDurationMs: 980, isTonal: true, isExtendedDur: true },
  thunder: { startFreqHz: 210, endFreqHz: 34.65, pitchDecayMs: 110, bodyRatio: 0.94, transientClickGain: 0.76, transientToneHz: 2400, driveAmount: 0.34, subHarmonicBoost: 0.84, lowpassCutoffHz: 5800, punchBoostDb: 5.5, tailShape: "boomy", defaultDurationMs: 2900, isTonal: true, isExtendedDur: true },
  rain: { startFreqHz: 240, endFreqHz: 55.0, pitchDecayMs: 65, bodyRatio: 0.94, transientClickGain: 0.68, transientToneHz: 4600, driveAmount: 0.08, subHarmonicBoost: 0.42, lowpassCutoffHz: 9800, punchBoostDb: 2.0, tailShape: "round", defaultDurationMs: 2800, isTonal: true, isExtendedDur: true },
};

export function getExtendedStyleLabels(soundType: SoundType): Partial<Record<keyof KickDspParams, string>> | null {
  const mk = (
    startFreqHz: string, endFreqHz: string, pitchDecayMs: string, bodyDecayMs: string,
    transientClickGain: string, transientToneHz: string, driveAmount: string,
    subHarmonicBoost: string, lowpassCutoffHz: string, punchBoostDb: string
  ): Partial<Record<keyof KickDspParams, string>> => ({
    startFreqHz, endFreqHz, pitchDecayMs, bodyDecayMs,
    transientClickGain, transientToneHz, driveAmount,
    subHarmonicBoost, lowpassCutoffHz, punchBoostDb,
    lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
  });

  switch (soundType) {
    case "clap": return mk("Largeur", "Corps", "Écartement", "Salle", "Claquement", "Timbre", "Saturation", "Couches", "Brillance", "Punch");
    case "shaker": return mk("Frottement", "Hauteur", "Vitesse", "Longueur", "Grains", "Sable", "Saturation", "Corps", "Air", "Présence");
    case "crash": return mk("Éclat", "Hauteur", "Montée", "Résonance", "Baguette", "Bronze", "Saturation", "Cloche", "Air", "Impact");
    case "ride": return mk("Ping", "Cloche", "Réaction", "Tenue", "Olive", "Bronze", "Chaleur", "Wash", "Air", "Définition");
    case "cowbell": return mk("Accord", "Note", "Snap", "Tenue", "Mailloche", "Métal", "Phonk Drive", "Médiums", "Ouverture", "Punch");
    case "sub_808": return mk("Punch", "Note", "Chute", "Sustain", "Clic", "Harmonique", "Drive", "Sub", "Filtre", "Poids");
    case "spinz_808": return mk("Knock", "Note", "Drop", "Tenue", "Attaque", "Morsure", "Clipper", "Sub", "Ouverture", "Punch");
    case "reese_bass": return mk("Mouvement", "Note", "LFO", "Tenue", "Morsure", "Detune", "Drive", "Largeur", "Filtre", "Résonance");
    case "upright_bass": return mk("Tension", "Note", "Slide", "Résonance", "Doigt", "Bois", "Chaleur", "Caisse", "Ouverture", "Corps");
    case "fm_growl": return mk("Formant", "Note", "Wobble", "Tenue", "Morsure", "Ratio FM", "Distorsion", "Sub", "Filtre", "Agressivité");
    case "koto": return mk("Bend", "Note", "Pincement", "Résonance", "Onglet", "Corde", "Chaleur", "Bois", "Brillance", "Corps");
    case "banjo": return mk("Tension", "Note", "Snap", "Chute", "Médiator", "Peau", "Twang", "Caisse", "Brillance", "Présence");
    case "cello": return mk("Archet", "Note", "Vibrato", "Tenue", "Colophane", "Chevalet", "Grain", "Coffre", "Ouverture", "Chaleur");
    case "saxophone": return mk("Souffle", "Note", "Vibrato", "Tenue", "Anche", "Pavillon", "Growl", "Corps", "Brillance", "Présence");
    case "pan_flute": return mk("Souffle", "Note", "Vibrato", "Tenue", "Chiff", "Bambou", "Air", "Chaleur", "Clarté", "Espace");
    case "ocarina": return mk("Souffle", "Note", "Vibrato", "Tenue", "Attaque", "Terre cuite", "Air", "Rondeur", "Clarté", "Présence");
    case "rhodes": return mk("Vélocité", "Note", "Tremolo", "Sustain", "Cloche", "Tine", "Drive", "Chaleur", "Filtre", "Corps");
    case "marimba": return mk("Frappe", "Note", "Snap", "Résonance", "Maillet", "Bois", "Chaleur", "Résonateur", "Ouverture", "Punch");
    case "vibraphone": return mk("Frappe", "Note", "Tremolo", "Sustain", "Maillet", "Métal", "Chaleur", "Moteur", "Cristal", "Corps");
    case "vocal_chop": return mk("Voyelle", "Note", "Chop/LFO", "Tenue", "Attaque", "Formant", "Air", "Unison", "Clarté", "Présence");
    case "downlifter": return mk("Départ", "Base", "Courbe", "Descente", "Bruit", "Timbre", "Saturation", "Sub", "Filtre", "Impact");
    case "impact": return mk("Attaque", "Sub", "Chute", "Résonance", "Débris", "Métal", "Cinéma Drive", "Boom", "Ouverture", "Frappe");
    case "sub_drop": return mk("Départ", "Sub", "Vitesse", "Sustain", "Clic", "Harmonique", "Drive", "Infra", "Filtre", "Poids");
    case "whoosh": return mk("Vitesse", "Base", "Balayage", "Durée", "Air", "Centre", "Saturation", "Stéréo", "Ouverture", "Résonance");
    case "braam": return mk("Attaque", "Note", "Gonflement", "Tenue", "Cuivre", "Grain", "Disto", "Sub", "Ouverture", "Massivité");
    case "glitch": return mk("Densité", "Base", "Cadence", "Durée", "Artefacts", "Crush", "Disto", "Chaos", "Brillance", "Impact");
    case "laser": return mk("Départ", "Fin", "Chute", "Durée", "ZAP", "Modulation", "Drive", "Chorus", "Ouverture", "Morsure");
    case "tape_stop": return mk("Départ", "Ralenti", "Freinage", "Durée", "Bande", "Hauteur", "Usure", "Flutter", "Filtre", "Corps");
    case "vinyl_crackle": return mk("Hiss", "Fond", "Poussière", "Durée", "Craquements", "Pops", "Tape", "Chaleur", "Filtre", "Densité");
    case "ambience": return mk("Mouvement", "Fond", "LFO", "Tenue", "Air", "Texture", "Chaleur", "Profondeur", "Filtre", "Espace");
    case "alarm": return mk("Hauteur", "Base", "Cadence", "Durée", "Morsure", "Modulation", "Disto", "Écho", "Filtre", "Tension");
    case "radio_static": return mk("Scan", "Fond", "Vitesse", "Durée", "Grésillement", "Fréquence", "Drive", "Interférences", "Filtre", "Densité");
    case "camera_shutter": return mk("Miroir", "Corps", "Cadence", "Queue", "Déclic", "Mécanique", "Grain", "Ressort", "Air", "Netteté");
    case "heartbeat": return mk("Frappe", "Sub", "Intervalle", "Résonance", "Peau", "Sourd", "Chaleur", "Profondeur", "Filtre", "Tension");
    case "thunder": return mk("Éclair", "Grondement", "Roulement", "Durée", "Crack", "Fréquence", "Saturation", "Sub", "Distance", "Impact");
    case "rain": return mk("Intensité", "Fond", "Cadence", "Durée", "Gouttes", "Surface", "Chaleur", "Espace", "Air", "Densité");
    default: return null;
  }
}

function pick<T>(arr: readonly T[]): T {
  return arr[Math.floor(Math.random() * arr.length)];
}

export function generateExtendedRandomPrompt(soundType: SoundType): string | null {
  const bank: Partial<Record<SoundType, readonly string[]>> = {
    clap: [
      "Clap 808 sec et serre, claquement double net, punch trap propre",
      "Gros clap stadium en foule reverberant, large stereo, attaque puissante",
      "Clap 909 vintage punchy, saturation analogique chaude, grain club",
      "Clap acoustique organique en studio, mains naturelles, room bois",
      "Clap flam multiple decale, texture lo-fi vinyl, queue courte",
      "Clap industriel metallique distordu, tres agressif, gate serre",
    ],
    shaker: [
      "Shaker double accentue sec, sable fin brillant, groove house",
      "Shaker maracas latin chaud, grain organique, attaque souple",
      "Shaker cabasa metallique precis, tres brillant, coupe courte",
      "Shaker oeuf intime lo-fi, doux et feutre, boom bap",
      "Shaker rapide nerveux stereo, texture aeree trap",
      "Shaker bois tambourin leger, resonance naturelle",
    ],
    crash: [
      "Crash acoustique bronze brillant, explosion large, longue resonance",
      "Crash sombre vintage jazz, attaque douce, wash chaleureux",
      "Crash china agressif trash, saturation metallique mordante",
      "Crash court splash nerveux, coupe rapide, brillance claire",
      "Crash electronique 909 club, sheen brillant, tenue equilibree",
    ],
    ride: [
      "Ride ping cristallin precis, cloche metallique claire, jazz studio",
      "Ride bell lourde brillante, attaque nette, metal rock",
      "Ride sombre wash profond, halo large chaud, house minimale",
      "Ride vintage sizzle rivets, gresillement subtil doux",
      "Ride 909 electronique sec, definition haute techno",
    ],
    cowbell: [
      "Cowbell 808 phonk distordue, aggressive, saturation lourde",
      "Cowbell 808 classique seche, accord propre, trap bounce",
      "Cowbell latin salsa metallique, timbre chaud, frappe franche",
      "Cowbell grave lourde sombre, resonnante, industriel",
      "Cowbell aigue brillante claquante, courte et nerveuse",
    ],
    sub_808: [
      "808 sub pur sinus profond 40Hz, longue tenue chaude, tres propre",
      "808 sub sature tape chaud, harmoniques douces, trap melodique",
      "808 sub glide descendant dramatique, impact doux, drill sombre",
      "808 sub court punchy sec, kick integre leger, hip-hop moderne",
      "808 sub monstrueux distordu, infra puissant, rage trap",
    ],
    spinz_808: [
      "808 spinz classique punchy, knock franc, longue queue propre",
      "808 spinz overdrive clipper agressif, drill UK nerveux",
      "808 spinz glide haut nerveux, saturé chaud, trap Atlanta",
      "808 spinz court tight sec, frappe club directe",
      "808 spinz sombre filtre, gros sub profond, lo-fi",
    ],
    reese_bass: [
      "Reese bass sombre DnB, stereo large, filtre mouvant lent",
      "Reese bass neurofunk agressive, distordue notch, phaser violent",
      "Reese bass chaude UK garage, lowpass doux, detune subtil",
      "Reese bass cinema abyssale, lente et massive, sub profond",
      "Reese bass vocal formant, modulation rapide, dubstep",
    ],
    upright_bass: [
      "Contrebasse pizzicato jazz chaude, bruit de doigt naturel, bois profond",
      "Contrebasse slap rockabilly nerveuse, claquement franc de touche",
      "Contrebasse archet sombre cinematique, resonance ample grave",
      "Contrebasse boom bap lo-fi feutree, vinyle vintage chaud",
      "Contrebasse acoustique studio seche, attaque precise et ronde",
    ],
    fm_growl: [
      "FM growl dubstep monstrueux, modulation voyelle yoi, disto extreme",
      "FM growl bass house nerveux, court et metal, filtre mordant",
      "FM growl neuro wobble rapide, texture cyber agressive",
      "FM growl alien liquide, ratio inharmonique, resonance forte",
      "FM growl sombre industriel, sub massif, ecrase brickwall",
    ],
    koto: [
      "Koto japonais traditionnel, pincement vif, glissando subtil final",
      "Koto sombre trap melancolique, resonance boisee longue, reverb douce",
      "Koto brillant cristallin, attaque d'onglet nette, pentatonique",
      "Koto lo-fi vintage feutre, grain tape chaud, intime",
      "Koto tremolo nerveux dramatique, cinema samurai",
    ],
    banjo: [
      "Banjo bluegrass vif et twangy, attaque mediator claquante, sec",
      "Banjo sombre outlaw country, resonance metallique chaude",
      "Banjo lo-fi folk poussiereux, feutre doux, vintage",
      "Banjo electric bright nerveux, overdrive leger punchy",
      "Banjo percussif court staccato, peau tendue claquante",
    ],
    cello: [
      "Violoncelle archet expressif sombre, vibrato profond, cinema dramatique",
      "Violoncelle pizzicato sec et boise, attaque franche, rythme orchestral",
      "Violoncelle spiccato nerveux, sautillant et tendu, bande-originale",
      "Violoncelle solo intime chaud, colophane douce, melancolique",
      "Violoncelle drone grave puissant, caisse massive resonnante",
    ],
    saxophone: [
      "Saxophone tenor jazz veloute, souffle chaud, vibrato naturel lent",
      "Saxophone alto brillant funk, attaque franche, punch expressif",
      "Saxophone baryton sombre growl, rauque et sature, epic",
      "Saxophone soprano lyrique aerien, doux lo-fi nocturne",
      "Saxophone house club nerveux, riff sec et brillant",
    ],
    pan_flute: [
      "Flute de pan andine aerienne, souffle bambou chaud, vibrato doux",
      "Flute de pan etheree mystique, reverb ample, chiff prononce",
      "Flute de pan lo-fi feutree, douce et melancolique, intime",
      "Flute de pan vive staccato, attaque d'air rapide, lumineuse",
      "Flute de pan grave boisee, profondeur cinema, souffle ample",
    ],
    ocarina: [
      "Ocarina terre cuite pure, douce et magique, vibrato leger",
      "Ocarina medievale sombre, souffle discret, timbre rond",
      "Ocarina cristalline brillante, attaque rapide, jeu video retro",
      "Ocarina feutree intime lo-fi, chaleur vintage douce",
      "Ocarina grave ronde, air veloute, atmosphere reve",
    ],
    rhodes: [
      "Rhodes Mk1 chaud neo-soul, tremolo stereo doux, tine discret",
      "Rhodes brillant gospel bell, cloche tine marquee, cristallin",
      "Rhodes overdrive funk mordant, saturation tube chaude, nerveux",
      "Rhodes lo-fi tape vinyl, accordage instable doux, feutre",
      "Rhodes phaser psychédélique large, sustain long soyeux",
    ],
    marimba: [
      "Marimba bois tropical chaleureux, maillet doux, resonance tube",
      "Marimba xylophone brillant, maillet dur sec, attaque precise",
      "Marimba grave sombre africain, corps profond, naturel",
      "Marimba glass moderne pop, attaque claire, queue courte",
      "Marimba lo-fi feutre vintage, rond et apaisant",
    ],
    vibraphone: [
      "Vibraphone jazz chaud, moteur tremolo lent, lames douces",
      "Vibraphone cristallin celeste, long sustain irise, lumineux",
      "Vibraphone archet ethere mystique, gonflement lent reveur",
      "Vibraphone percussif court maillet dur, punch propre",
      "Vibraphone lo-fi nocturne sombre, chorus leger vintage",
    ],
    vocal_chop: [
      "Vocal chop aah angelique, choeur large stereo, formant aerien",
      "Vocal chop trap ooh pitch bend, coupe nerveuse, moderne",
      "Choeur cathedrale sombre grave, uuh massif, cinematique",
      "Vocal chop stutter glitch rapide, brillant eeh, EDM",
      "Vocal chop warm lo-fi soul, oh feutre, vibrato doux",
      "Vocal chop robot vocoder metallique, formant mouvant, cyber",
    ],
    downlifter: [
      "Downlifter whoosh air profond, chute longue cinematique, drop propre",
      "Downlifter sub glide descendant, basse pure massive, trap",
      "Downlifter laser sci-fi rapide, FM metallique, EDM",
      "Downlifter cymbale wash inversee descendante, lumineux",
      "Downlifter industriel sature sombre, freinage lourd, techno",
    ],
    impact: [
      "Impact boom cinematique massif, sub profond, queue longue hall",
      "Impact metallique anvil industriel, claque brute, trailer",
      "Impact explosion feu sourd, debris graves, film action",
      "Impact punch court slam, compression extreme, transition club",
      "Impact glass et sub hybride, etincelant et grave, epic",
    ],
    sub_drop: [
      "Sub drop 808 pur profond, descente douce de 110Hz a 32Hz",
      "Sub drop cinema ultra grave, longue vibration, puissant",
      "Sub drop sature gritty, harmoniques chaudes, dubstep",
      "Sub drop rapide nerveux, chute seche, transition trap",
      "Sub drop earthquake tremblant, infra massif",
    ],
    whoosh: [
      "Whoosh vent rapide gauche droite, balayage stereo large, air net",
      "Whoosh feu chaud profond, souffle grave puissant, cinema",
      "Whoosh metallique sci-fi aigu, swish futuriste, transition",
      "Whoosh sub grave lent, deplacement d'air massif, sombre",
      "Whoosh papier sec ultra rapide, clic aerien court",
    ],
    braam: [
      "Braam cinema cuivre massif, tres grave et sature, trailer epic",
      "Braam sombre horreur dissonant, metallique tendu, profond",
      "Braam sub analogique propre, accord de quinte lourd, noble",
      "Braam industriel distordu brutal, rugissement enorme",
      "Braam synthwave retro large, filtres ouverts brillants",
    ],
    glitch: [
      "Glitch stutter rapide bitcrush, artefacts numeriques secs, IDM",
      "Glitch granulaires sci-fi aleatoires, bips aigus et cuts",
      "Glitch vinyl skip casse, craquements et sauts temporels",
      "Glitch alien FM morphing, hachures metalliques nerveuses",
      "Glitch basse distordue dubstep, micro-boucle agressive",
    ],
    laser: [
      "Laser zap sci-fi rapide, balayage aigu descendant, propre",
      "Laser retro arcade 8-bit, pew pew square, ludique",
      "Laser FM agressif cyberpunk, modulation metallique, puissant",
      "Laser montant reverse plasma, energie brillante, EDM",
      "Laser triple rafale rapide, eco nerveux, trap FX",
    ],
    tape_stop: [
      "Tape stop vinyle DJ lent, arret progressif lourd, pitch down",
      "Tape stop rapide sec, freinage net de fin de mesure, trap",
      "Tape stop cassette lo-fi usagee, souffle et flutter chaud",
      "Tape stop synthwave epais, accord ralentissant sombre",
      "Tape stop brutal glitch, coupure seche numerique",
    ],
    vinyl_crackle: [
      "Vinyl crackle poussiereux vintage, craquements chauds, boom bap",
      "Vinyl crackle vieux disque use, gros pops aleatoires et hiss",
      "Vinyl crackle subtil propre, ambiance studio douce, lo-fi",
      "Vinyl crackle bande cassette tape, souffle analogique constant",
      "Vinyl crackle feu de cheminee sec, crepitements organiques",
    ],
    ambience: [
      "Ambience drone spatial profond, nappe sombre et respirante",
      "Ambience foret nocturne mysterieuse, souffle leger et harmoniques",
      "Ambience usine industrielle sombre, bourdonnement metallique bas",
      "Ambience cathedrale lumineuse, harmoniques celestes douces",
      "Ambience ocean lointain, vagues lentes filtre rose apaisant",
    ],
    alarm: [
      "Alarm sirene drill tendue, montee lente inquietante, sombre",
      "Alarm rave horn techno, pulsation rapide agressive, club",
      "Alarm sci-fi urgence double ton, metallique nette, vaisseau",
      "Alarm klaxon brouillard lointain, reverb ample grave",
      "Alarm bip numerique rapide, staccato nerveux, cyber",
    ],
    radio_static: [
      "Radio static sweep AM recherche frequence, sifflement et bruit",
      "Radio static talkie-walkie sec, gresillement medium, coupure",
      "Radio static court-circuit blanc, interferences rapides glitch",
      "Radio static morse signal lointain, tonalite fine et grain",
      "Radio static tempête electromagnetique, modulation sauvage",
    ],
    camera_shutter: [
      "Camera shutter reflex mecanique net, double clic miroir sec",
      "Camera shutter vintage argentique, declic lourd et ressort",
      "Camera shutter polaroid electrique, clic puis moteur rapide",
      "Camera shutter rafale rapide 3 coups, precis et brillant",
      "Camera shutter smartphone doux, clic court minimal propre",
    ],
    heartbeat: [
      "Heartbeat lent grave tendu, double battement sourd cinema",
      "Heartbeat rapide panique, impact sub fort, suspense horreur",
      "Heartbeat etouffe sous l eau, lowpass sombre profond",
      "Heartbeat sec stethoscope, bruit organique net et proche",
      "Heartbeat massif trailer, boom profond avec queue grave",
    ],
    thunder: [
      "Thunder coup de foudre proche, crack violent puis roulement long",
      "Thunder orage lointain sombre, grondement sub ample et doux",
      "Thunder tempete epique stereo, multiples eclats et echo vallee",
      "Thunder sec claquement d eclair rapide, tension cinema",
      "Thunder grondement apocalyptique massif, infra profond",
    ],
    rain: [
      "Rain pluie fine douce, stereo apaisante, gouttes discretes",
      "Rain averse lourde orage, rideau dense continu, riche",
      "Rain gouttes d eau cave resonnante, plinks cristallins echos",
      "Rain pluie sur fenetre vitree, tintements doux intimes",
      "Rain pluie lo-fi chaude filtree, ambiance sommeil detente",
    ],
  };

  const list = bank[soundType];
  return list ? pick(list) : null;
}

export function getExtendedLoopSteps(soundType: SoundType): { label: string; steps: { step: number; gain: number; semitones: number }[] } | null {
  switch (soundType) {
    case "clap": return { label: "Backbeat Clap", steps: [{ step: 4, gain: 0.95, semitones: 0 }, { step: 12, gain: 0.93, semitones: 0 }] };
    case "shaker": return { label: "Groove Shaker", steps: [0, 2, 4, 6, 8, 10, 12, 14].map((s, i) => ({ step: s, gain: i % 2 === 0 ? 0.9 : 0.52, semitones: 0 })) };
    case "crash": return { label: "Accent Crash", steps: [{ step: 0, gain: 0.9, semitones: 0 }] };
    case "ride": return { label: "Pattern Ride", steps: [{ step: 0, gain: 0.92, semitones: 0 }, { step: 4, gain: 0.85, semitones: 0 }, { step: 6, gain: 0.55, semitones: 0 }, { step: 8, gain: 0.9, semitones: 0 }, { step: 12, gain: 0.85, semitones: 0 }, { step: 14, gain: 0.55, semitones: 0 }] };
    case "cowbell": return { label: "Riff Cowbell", steps: [{ step: 0, gain: 0.95, semitones: 0 }, { step: 3, gain: 0.82, semitones: 0 }, { step: 6, gain: 0.9, semitones: 3 }, { step: 10, gain: 0.84, semitones: 0 }, { step: 12, gain: 0.9, semitones: -2 }] };
    case "sub_808":
    case "spinz_808":
    case "reese_bass":
    case "upright_bass":
    case "fm_growl":
      return {
        label: `Ligne ${soundType.replace("_", " ").toUpperCase()}`,
        steps: [
          { step: 0, gain: 0.95, semitones: 0 },
          { step: 6, gain: 0.88, semitones: 3 },
          { step: 10, gain: 0.86, semitones: -2 },
          { step: 14, gain: 0.80, semitones: 5 },
        ],
      };
    case "koto":
    case "banjo":
    case "marimba":
    case "vibraphone":
    case "rhodes":
      return {
        label: `Arpège ${soundType.charAt(0).toUpperCase() + soundType.slice(1)}`,
        steps: [
          { step: 0, gain: 0.9, semitones: 0 },
          { step: 2, gain: 0.78, semitones: 3 },
          { step: 4, gain: 0.85, semitones: 7 },
          { step: 8, gain: 0.88, semitones: 10 },
          { step: 10, gain: 0.76, semitones: 7 },
          { step: 12, gain: 0.84, semitones: 3 },
        ],
      };
    case "cello":
    case "saxophone":
    case "pan_flute":
    case "ocarina":
    case "vocal_chop":
      return {
        label: `Phrase ${soundType.replace("_", " ")}`,
        steps: [
          { step: 0, gain: 0.92, semitones: 0 },
          { step: 4, gain: 0.84, semitones: 3 },
          { step: 8, gain: 0.88, semitones: 7 },
          { step: 12, gain: 0.82, semitones: 5 },
        ],
      };
    default:
      if (EXTENDED_VFX_TYPES.has(soundType)) {
        return {
          label: `Déclencheur ${soundType.replace("_", " ")}`,
          steps: [{ step: 0, gain: 0.92, semitones: 0 }],
        };
      }
      return null;
  }
}
