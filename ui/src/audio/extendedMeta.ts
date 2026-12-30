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

const EXT_SHARED_SPACES: readonly string[] = [
  "sec studio mono",
  "sans reverb direct",
  "room bois intime",
  "reverb hall large",
  "reverb cathedrale immense",
  "echo ping-pong stereo",
  "delay dub lointain",
  "slapback court vintage",
  "stereo panoramique large",
  "grain lo-fi vinyl tape",
  "bitcrush retro 12-bit",
  "propre mix ready moderne",
];

const EXT_SHARED_COLORS: readonly string[] = [
  "sombre et feutre",
  "brillant et cristallin",
  "chaud analogique",
  "tres sature agressif",
  "propre et soyeux",
  "vintage poussiereux",
  "grave et profond",
  "aigu et aerien",
  "raw industriel brutal",
  "doux et intime",
];

const EXT_SHARED_MOTIONS: readonly string[] = [
  "queue courte staccato",
  "longue tenue sustain",
  "attaque nette snappy",
  "gonflement reverse aspire",
  "modulation stutter hachee",
  "relief dynamique naturel",
  "compression punchy club",
  "balayage vivant organique",
];

export function generateExtendedRandomPrompt(soundType: SoundType): string | null {
  type Spec = {
    bases: readonly string[];
    colors: readonly string[];
    motions?: readonly string[];
    spaces?: readonly string[];
  };

  const specs: Partial<Record<SoundType, Spec>> = {
    clap: {
      bases: ["Clap 808 trap", "Clap stadium foule", "Clap 909 club", "Clap acoustique mains", "Clap flam decale", "Clap industriel metal", "Clap gospel groupe", "Clap garage shuffle", "Clap boom bap vintage", "Clap house energique"],
      colors: ["sec et serre", "large et resonnant", "chaud analogique", "sature agressif", "lo-fi vinyl", "brillant et claquant", "sombre et etouffe", "propre studio", "metallique raw", "organique bois"],
      motions: ["claquement double net", "multi-couches decalees", "gate court nerveux", "attaque explosive", "transitoire ronde", "rebound echo court", "frappe unisson serree", "queue coupee nette"],
    },
    shaker: {
      bases: ["Shaker oeuf", "Maracas latines", "Cabasa metallique", "Shaker double house", "Shaker bois graines", "Tambourin leger", "Shekere africain", "Shaker tube aluminium", "Shaker studio fin", "Shaker trap rapide"],
      colors: ["sable fin brillant", "chaud organique", "precis metallique", "doux feutre lo-fi", "aerien et clair", "sombre filtre", "vintage cassette", "sec et nerveux", "croustillant aigu", "boise naturel"],
      motions: ["groove accentue", "double frappe rapide", "attaque souple", "coupe courte staccato", "roulement fluide", "sable epais vivant", "tremolo leger", "impact net"],
    },
    crash: {
      bases: ["Crash bronze studio", "Crash dark jazz", "Crash china trash", "Splash court nerveux", "Crash 909 club", "Crash orchestre large", "Crash rock lourd", "Crash vintage ride-crash", "Crash lo-fi cassette", "Crash sizzle rivets"],
      colors: ["brillant et eclatant", "sombre et chaleureux", "agressif sature", "cristallin aerien", "metallique raw", "feutre vintage", "grave profond", "sheen scintillant", "crade overdrive", "pur harmonique"],
      motions: ["explosion longue", "coupe rapide tight", "gonflement reverse", "wash progressif", "attaque baguette nette", "halo irise", "queue etouffee", "vibration ample"],
    },
    ride: {
      bases: ["Ride jazz dark", "Ride ping studio", "Ride cloche bell", "Ride sizzle rivets", "Ride 909 techno", "Ride rock lourde", "Ride vintage bronze", "Ride minimal house", "Ride dry funk", "Ride ambient shimmer"],
      colors: ["brillant cristallin", "sombre profond", "chaud boise", "metallique tranchant", "aerien soyeux", "vintage lo-fi", "grave lourd", "pur et propre", "sature crunch", "etincelant"],
      motions: ["ping precis olive", "halo wash ample", "gresillement subtil", "cloche marquee", "tenue equilibree", "coupe seche", "shimmer doux", "attaque directe"],
    },
    cowbell: {
      bases: ["Cowbell 808 trap", "Cowbell phonk memphis", "Cowbell latin salsa", "Cowbell mambo bois", "Cowbell industriel metal", "Cowbell retro 80s", "Cowbell drift rage", "Cowbell house disco", "Cowbell studio seche", "Cowbell lourde grave"],
      colors: ["distordue agressive", "seche classique", "chaude metallique", "sombre grave", "aigue brillante", "saturee raw", "propre accordee", "lo-fi cassette", "crunch overdrive", "claquante nette"],
      motions: ["frappe franche", "bounce court", "resonance longue", "double coup rapide", "attaque maillet dure", "echo slapback", "gate serre", "accent punchy"],
    },
    sub_808: {
      bases: ["808 sub pur sinus", "808 sub tape chaud", "808 sub glide drill", "808 sub rage distordu", "808 sub court punchy", "808 sub infra cinema", "808 sub trap melodique", "808 sub boom bap", "808 sub UK sombre", "808 sub club rond"],
      colors: ["tres profond 40Hz", "propre sans buzz", "sature harmoniques chaudes", "clippe agressif", "sombre etouffe", "rond analogique", "infra massif", "vintage lo-fi", "tendu et lourd", "veloute"],
      motions: ["glide descendant dramatique", "longue tenue sustain", "impact court sec", "kick integre leger", "drop rapide initial", "vibration stable", "queue etouffee", "pulse puissant"],
    },
    spinz_808: {
      bases: ["808 spinz classique", "808 spinz drill UK", "808 spinz Atlanta", "808 spinz overdrive", "808 spinz sombre lo-fi", "808 spinz court tight", "808 spinz clipper rage", "808 spinz glide nerveux", "808 spinz club lourd", "808 spinz clean studio"],
      colors: ["punchy et franc", "tres sature brutal", "chaud analogique", "sombre filtre", "mordant agressif", "propre et rond", "infra massif", "crunch gritty", "tendu precis", "epais"],
      motions: ["knock franc a l'attaque", "glide haut nerveux", "longue queue propre", "chute rapide serree", "slide descendant", "rebond grave", "attaque laser", "sustain lourd"],
    },
    reese_bass: {
      bases: ["Reese bass DnB", "Reese bass neurofunk", "Reese bass UK garage", "Reese bass cinema abyss", "Reese bass vocal formant", "Reese bass dubstep", "Reese bass techno sombre", "Reese bass trap epique", "Reese bass analog vintage", "Reese bass liquid"],
      colors: ["sombre et massive", "agressive distordue", "chaude et ronde", "stereo tres large", "metallique notch", "profonde infra", "mordante raw", "soyeuse filtree", "crade fuzz", "hypnotique"],
      motions: ["filtre mouvant lent", "phaser violent", "wobble rapide", "detune vivant", "modulation formant", "gonflement epique", "stutter hache", "respiration ample"],
    },
    upright_bass: {
      bases: ["Contrebasse pizzicato jazz", "Contrebasse slap rockabilly", "Contrebasse archet arco", "Contrebasse boom bap", "Contrebasse acoustique studio", "Contrebasse orchestre sombre", "Contrebasse funk nerveuse", "Contrebasse chamber intime", "Contrebasse walking swing", "Contrebasse folk chaude"],
      colors: ["chaude et boisee", "sombre profonde", "feutree lo-fi", "claquante seche", "vintage vinyl", "ronde naturelle", "expressive dramatique", "intime douce", "grave massive", "brillante studio"],
      motions: ["bruit de doigt naturel", "claquement de touche", "tenue d'archet longue", "pincement court staccato", "slide discret", "resonance de caisse", "attaque precise", "vibrato lent"],
    },
    fm_growl: {
      bases: ["FM growl dubstep yoi", "FM growl bass house", "FM growl neuro wobble", "FM growl alien liquide", "FM growl industriel", "FM growl riddim metal", "FM growl cyber glitch", "FM growl psytrance", "FM growl trap brutal", "FM growl monster"],
      colors: ["monstrueux sature", "metallique mordant", "agressif distordu", "sombre ecrase", "liquide resonant", "brillant cyber", "ultra grave massif", "crade bitcrush", "raw brutal", "tendu nerveux"],
      motions: ["modulation voyelle yoi", "wobble rapide nerveux", "filtre formant vivant", "attaque courte punch", "stutter hache", "ratio inharmonique", "morphing brutal", "bend descendant"],
    },
    koto: {
      bases: ["Koto japonais traditionnel", "Koto sombre trap", "Koto brillant cristallin", "Koto lo-fi vintage", "Koto tremolo samurai", "Koto pentatonique zen", "Koto cinema epique", "Koto moderne pop", "Koto grave koto-bass", "Koto electrique sature"],
      colors: ["boise chaleureux", "cristallin lumineux", "sombre melancolique", "feutre poussiereux", "brillant pur", "vintage tape", "grave profond", "dramatique tendu", "delicat aerien", "mordant sature"],
      motions: ["glissando final subtil", "pincement d'onglet vif", "tremolo nerveux rapide", "longue resonance", "attaque staccato seche", "echo ping-pong", "reverse mystique", "bend expressif"],
    },
    banjo: {
      bases: ["Banjo bluegrass vif", "Banjo outlaw sombre", "Banjo lo-fi folk", "Banjo electric bright", "Banjo percussif staccato", "Banjo country classique", "Banjo desert western", "Banjo punk overdrive", "Banjo acoustique studio", "Banjo irish rapide"],
      colors: ["twangy brillant", "sombre metallique", "poussiereux vintage", "chaud boise", "sature crunch", "sec et claquant", "feutre doux", "aigu tranchant", "grave rond", "organique"],
      motions: ["attaque mediator nette", "chute rapide seche", "snap de peau tendue", "resonance claire", "echo slapback", "double pincement", "staccato court", "vibration vive"],
    },
    cello: {
      bases: ["Violoncelle archet arco", "Violoncelle pizzicato", "Violoncelle spiccato", "Violoncelle solo intime", "Violoncelle drone massif", "Violoncelle cinema drame", "Violoncelle baroque chaud", "Violoncelle sombre horreur", "Violoncelle moderne pop", "Violoncelle ensemble grave"],
      colors: ["sombre melancolique", "chaud et boise", "grave puissant", "dramatique tendu", "doux et feutre", "brillant expressif", "vintage lo-fi", "intime naturel", "profond resonant", "raw colophane"],
      motions: ["vibrato profond lent", "attaque franche colophane", "pizzicato sec precis", "sautillant nerveux", "gonflement lent", "tenue longue drone", "reverse aspire", "legato chantant"],
    },
    saxophone: {
      bases: ["Saxophone tenor jazz", "Saxophone alto funk", "Saxophone baryton growl", "Saxophone soprano aerien", "Saxophone house club", "Saxophone lo-fi nocturne", "Saxophone brass soul", "Saxophone smooth ballad", "Saxophone bebop vif", "Saxophone cinema noir"],
      colors: ["veloute chaud", "brillant incisif", "rauque sature growl", "doux aerien", "sombre nocturne", "vintage vinyl", "cuivre puissant", "feutre intime", "mordant funky", "pur expressif"],
      motions: ["souffle chaud naturel", "vibrato lent expressif", "riff sec staccato", "scoop montant attaque", "longue tenue lyrique", "echo salle jazz", "frappe nerveuse", "glissando subtil"],
    },
    pan_flute: {
      bases: ["Flute de pan andine", "Flute de pan mystique", "Flute de pan lo-fi", "Flute de pan staccato", "Flute de pan grave boisee", "Flute de pan cinema epique", "Flute de pan zen douce", "Flute de pan tropicale", "Flute de pan etheree", "Flute de pan solo studio"],
      colors: ["aerienne chaude", "etheree cristalline", "feutree melancolique", "sombre profonde", "lumineuse pure", "boisee naturelle", "vintage poussiereuse", "douce intime", "brillante ouverte", "brumeuse"],
      motions: ["chiff d'air prononce", "vibrato doux lent", "attaque rapide staccato", "souffle ample long", "echo montagne", "reverse planant", "tenue fragile", "accent vif"],
    },
    ocarina: {
      bases: ["Ocarina terre cuite", "Ocarina medievale", "Ocarina cristalline", "Ocarina lo-fi feutree", "Ocarina grave ronde", "Ocarina foret magique", "Ocarina retro jeu video", "Ocarina concert pure", "Ocarina nocturne", "Ocarina cinema reve"],
      colors: ["pure et magique", "sombre mysterieuse", "brillante et claire", "chaude vintage", "ronde veloutee", "aerienne douce", "feutree intime", "lumineuse celeste", "grave boisee", "nostalgique"],
      motions: ["vibrato leger naturel", "souffle discret doux", "attaque rapide staccato", "tenue pure longue", "echo grotte", "reverse feerique", "note coulee", "finale souple"],
    },
    rhodes: {
      bases: ["Rhodes Mk1 neo-soul", "Rhodes gospel bell", "Rhodes overdrive funk", "Rhodes lo-fi tape", "Rhodes phaser large", "Rhodes jazz ballad", "Rhodes accord m7 chaud", "Rhodes house 90s", "Rhodes cinema reve", "Rhodes tremolo stereo"],
      colors: ["chaud et veloute", "brillant cristallin", "mordant sature tube", "feutre vinyl vintage", "sombre nocturne", "soyeux analogique", "cloche tine marquee", "propre studio", "rond profond", "irise spatial"],
      motions: ["tremolo stereo doux", "accord tenu long", "attaque cloche tine", "wow tape instable", "phaser lent planant", "coupure seche funk", "echo dub", "sustain chaleureux"],
    },
    marimba: {
      bases: ["Marimba bois tropical", "Marimba xylophone dur", "Marimba grave africain", "Marimba glass moderne", "Marimba lo-fi feutre", "Marimba orchestre concert", "Marimba house percussif", "Marimba cinema tendu", "Marimba minimal pop", "Marimba bamboo chaud"],
      colors: ["chaleureux boise", "brillant sec", "sombre profond", "clair cristallin", "feutre vintage", "rond naturel", "doux apaisant", "percussif net", "grave resonant", "lumineux"],
      motions: ["maillet doux rond", "frappe dure precise", "queue courte staccato", "resonance tube longue", "echo ping-pong", "roulement subtil", "attaque nette", "rebond organique"],
    },
    vibraphone: {
      bases: ["Vibraphone jazz chaud", "Vibraphone cristallin celeste", "Vibraphone archet ethere", "Vibraphone percussif court", "Vibraphone lo-fi nocturne", "Vibraphone cinema mystere", "Vibraphone soul doux", "Vibraphone fusion brillant", "Vibraphone chorus vintage", "Vibraphone solo studio"],
      colors: ["lumineux irise", "chaud et doux", "sombre mysterieux", "cristallin pur", "vintage tape", "ethere celeste", "metallique veloute", "brillant ouvert", "feutre intime", "profond"],
      motions: ["moteur tremolo lent", "gonflement lent archet", "long sustain reverbere", "maillet dur court", "echo spatial", "reverse reveur", "vibrato leger", "chute douce"],
    },
    vocal_chop: {
      bases: [
        "Choeur angelique aah femme",
        "Vocal chop trap ooh homme glide",
        "Choeur cathedrale sombre uuh grave",
        "Vocal chop stutter eeh pop",
        "Voix soul chaleureuse oh femme",
        "Vocal chop whisper souffle intime",
        "Choeur ethere celeste aah large",
        "Vocal chop rnb falsetto ooh bend",
        "Vocal chop sliced house eh ah",
        "Choeur gospel chaud femme homme",
        "Vocal chop enfant aigu lumineux",
        "Vocal chop vocoder robot cyber",
      ],
      colors: ["aerien et humain", "sombre et profond", "brillant cristallin", "chaud et veloute", "intime souffle", "ethere planant", "lo-fi vinyl feutre", "expressif naturel", "grave puissant", "lumineux celeste"],
      motions: ["diphtongue ooh vers aah", "glide pitch bend doux", "chop decoupe rythmique", "entree lente en choeur", "vibrato humain naturel", "echo ping-pong spatial", "reverse aspire mystique", "tenue ample respirante"],
    },
    downlifter: {
      bases: ["Downlifter whoosh air", "Downlifter sub glide", "Downlifter laser sci-fi", "Downlifter cymbale wash", "Downlifter industriel freinage", "Downlifter cinema gravite", "Downlifter pluie descendante", "Downlifter siren fall", "Downlifter tape ralentie", "Downlifter abyssal"],
      colors: ["profond cinematique", "sombre massif", "brillant metallique", "sature agressif", "aerien large", "propre moderne", "grave infra", "retro analog", "etincelant", "tendu"],
      motions: ["chute longue exponentielle", "descente rapide seche", "balayage filtre resonnant", "freinage lourd", "spirale stereo", "vibration sub", "queue progressive", "coupure nette"],
    },
    impact: {
      bases: ["Impact boom cinematique", "Impact enclume anvil metal", "Impact explosion feu debris", "Impact club slam court", "Impact verre glass hybride", "Impact tambour taiko geant", "Impact porte lourde fer", "Impact tonnerre sub", "Impact trailer brasier", "Impact coup poing basse"],
      colors: ["massif et profond", "metallique industriel", "sombre catastrophique", "brillant cristallin", "sature brutal", "sec compresse", "infra enorme", "chaud organique", "crisp agressif", "epique"],
      motions: ["queue longue hall", "frappe seche immediate", "debris graves etales", "reverb cathedrale", "sub drop integre", "echo vallee", "chute tendue", "explosion stereo"],
    },
    sub_drop: {
      bases: ["Sub drop 808 pur", "Sub drop cinema infra", "Sub drop sature gritty", "Sub drop rapide trap", "Sub drop earthquake seisme", "Sub drop dubstep lourd", "Sub drop film horreur", "Sub drop club impact", "Sub drop analogique chaud", "Sub drop abyssal"],
      colors: ["ultra grave profond", "propre sinus pur", "sature harmoniques", "sombre etouffe", "monstrueux distordu", "rond chaleureux", "massif tendu", "brutal clippe", "subtil doux", "vibrant"],
      motions: ["descente douce longue", "chute seche rapide", "tremblement lent", "glide massif", "queue etiree", "impact net initial", "courbe exponentielle", "extinction propre"],
    },
    whoosh: {
      bases: ["Whoosh vent rapide", "Whoosh feu flame chaud", "Whoosh metal sci-fi swish", "Whoosh sub air massif", "Whoosh papier sec snap", "Whoosh epee lame vive", "Whoosh jet avion passage", "Whoosh fantome ethere", "Whoosh eau vague", "Whoosh electricite plasma"],
      colors: ["aerien stereo large", "chaud profond", "aigu futuriste", "sombre massif", "sec ultra rapide", "sature agressif", "cristallin net", "feutre doux", "metallique tendu", "organique"],
      motions: ["balayage gauche droite", "balayage droite gauche", "passage tres court", "traversee lente ample", "effet doppler marque", "reverse aspire", "rotation stereo", "pic brutal central"],
    },
    braam: {
      bases: ["Braam cuivre cinema", "Braam horreur dissonant", "Braam analogique quinte", "Braam industriel brutal", "Braam synthwave 80s", "Braam cor de brume", "Braam robot geant", "Braam trailer apocalyptique", "Braam trombone grave", "Braam sub organique"],
      colors: ["massif tres grave", "sature rugissant", "sombre tendu", "brillant epique", "propre noble", "metallique dissonant", "enorme stereo", "chaud analogique", "raw agressif", "abyssal"],
      motions: ["gonflement lent majestueux", "attaque cuivree franche", "longue resonance hall", "pitch scoop initial", "vibration grave", "ouverture filtre", "chute sombre", "echo gigantesque"],
    },
    glitch: {
      bases: ["Glitch stutter bitcrush", "Glitch granulaire sci-fi", "Glitch vinyle skip casse", "Glitch alien FM morph", "Glitch dubstep micro-boucle", "Glitch erreur numerique", "Glitch modem retro", "Glitch bande dechiree", "Glitch robot bug", "Glitch IDM rapide"],
      colors: ["sec numerique", "agressif distordu", "aigu cristallin", "crade lo-fi 8-bit", "metallique alien", "chaud vinyl", "brutal sature", "aleatoire fou", "brillant cyber", "sombre glitch"],
      motions: ["hachures ultra rapides", "sauts stereo pan", "micro-repetitions", "stutter saccade", "degradation progressive", "rafale chaotique", "coupures seches", "morphing brutal"],
    },
    laser: {
      bases: ["Laser zap sci-fi", "Laser retro arcade 8-bit", "Laser FM cyberpunk", "Laser plasma montant", "Laser triple rafale", "Laser pistolet futuriste", "Laser canon lourd", "Laser bulle psytrance", "Laser neon synthwave", "Laser etincelle aigu"],
      colors: ["propre brillant", "square retro", "metallique agressif", "electrique sature", "cristallin aigu", "grave puissant", "cyber lumineux", "crade bitcrush", "chaud analog", "tranchant"],
      motions: ["balayage aigu descendant", "montee reverse rapide", "rafale triple echo", "chute rapide zap", "ping-pong stereo", "modulation rapide", "rebond court", "tir sec"],
    },
    tape_stop: {
      bases: ["Tape stop vinyle DJ", "Tape stop rapide trap", "Tape stop cassette lo-fi", "Tape stop synthwave epais", "Tape stop brutal glitch", "Tape stop bande reel-to-reel", "Tape stop accord majeur", "Tape stop sombre club", "Tape stop radio coupee", "Tape stop cinema drame"],
      colors: ["chaud analogique", "use poussiereux", "sombre lourd", "brillant retro", "sature crade", "propre net", "vintage nostalgique", "sec brutal", "epais stereo", "doux feutre"],
      motions: ["arret progressif lourd", "freinage net rapide", "flutter et souffle", "coupure seche finale", "descente pitch profonde", "ralenti dramatique", "double freinage", "deceleration courbe"],
    },
    vinyl_crackle: {
      bases: ["Vinyl crackle poussiereux", "Vinyl crackle vieux disque", "Vinyl crackle studio subtil", "Vinyl crackle cassette tape", "Vinyl crackle feu cheminee", "Vinyl crackle platine 33T", "Vinyl crackle 78T antique", "Vinyl crackle boom bap", "Vinyl crackle pluie chaude", "Vinyl crackle club nocturne"],
      colors: ["chaud vintage", "gros pops organiques", "subtil et propre", "sombre feutre", "croustillant sec", "nostalgique analogique", "poussiereux lo-fi", "doux apaisant", "riche texture", "intime"],
      motions: ["craquements reguliers", "pops aleatoires marques", "souffle constant doux", "crepitements rapides", "saut discret aiguille", "ambiance continue", "respiration chaude", "bed homogène"],
    },
    ambience: {
      bases: ["Ambience drone spatial", "Ambience foret nocturne", "Ambience usine industrielle", "Ambience cathedrale celeste", "Ambience ocean lointain", "Ambience grotte souterraine", "Ambience ville pluie nuit", "Ambience vaisseau spatial", "Ambience vent arctique", "Ambience temple zen"],
      colors: ["sombre profonde", "lumineuse etheree", "chaude organique", "metallique industrielle", "mysterieuse brumeuse", "apaisante soyeuse", "froide cristalline", "lourde abyssale", "vintage tape", "cosmique large"],
      motions: ["respiration tres lente", "vagues lentes stereo", "harmoniques flottantes", "bourdonnement continu", "ouverture progressive", "scintillement discret", "gonflement ample", "echo infini"],
    },
    alarm: {
      bases: ["Alarm sirene drill", "Alarm rave horn techno", "Alarm sci-fi double ton", "Alarm klaxon brouillard", "Alarm bip numerique cyber", "Alarm alerte sous-marin", "Alarm sirene police lointaine", "Alarm usine urgence", "Alarm vaisseau alerte rouge", "Alarm sonar echo"],
      colors: ["tendue sombre", "agressive saturee", "metallique nette", "grave lointaine", "brillante percante", "distordue raw", "retro analogique", "cyber froide", "dramatique", "intense"],
      motions: ["montee lente inquietante", "pulsation rapide club", "double ton alterne", "staccato rapide bip", "reverb ample lointaine", "balayage cyclique", "echo ping-pong", "gate agressif"],
    },
    radio_static: {
      bases: ["Radio static sweep AM", "Radio talkie-walkie sec", "Radio signal morse lointain", "Radio tempete electro", "Radio FM hors frequence", "Radio transmission spatiale", "Radio court-circuit blanc", "Radio TV neige vintage", "Radio police brouillee", "Radio sonar chiffre"],
      colors: ["gresillant lo-fi", "sec medium", "metallique cyber", "brut sature", "sombre lointain", "aigu sifflant", "poussiereux vintage", "crade bitcrush", "electrique", "nerveux"],
      motions: ["recherche de frequence", "coupures seches walkie", "tonalite fine morse", "interferences sauvages", "modulation rapide", "scan continu", "parasites aleatoires", "echo spatial"],
    },
    camera_shutter: {
      bases: ["Camera shutter reflex", "Camera vintage argentique", "Camera polaroid electrique", "Camera rafale triple", "Camera smartphone minimal", "Camera obturateur leica", "Camera appareil jetable", "Camera cinema bobine", "Camera vieux flash", "Camera micro-clic macro"],
      colors: ["mecanique net", "lourd metallique", "sec et propre", "vintage ressort", "brillant precis", "doux discret", "crisp moderne", "clac boise", "compact", "chirurgical"],
      motions: ["double clic miroir", "declic et moteur", "rafale 3 coups", "clic court unique", "retour ressort franc", "claquement instantane", "echo studio", "attaque ultra nette"],
    },
    heartbeat: {
      bases: ["Heartbeat lent grave", "Heartbeat rapide panique", "Heartbeat sous l eau", "Heartbeat stethoscope sec", "Heartbeat massif trailer", "Heartbeat tension horreur", "Heartbeat calme profond", "Heartbeat double pulse club", "Heartbeat alien organique", "Heartbeat cinema final"],
      colors: ["sourd profond", "etouffe sombre", "organique proche", "infra massif", "tendu nerveux", "chaud intime", "sature lourd", "propre rond", "dramatique", "sombre"],
      motions: ["double battement lent", "pulsation acceleree", "impact sub fort", "queue grave ample", "rebond feutre", "silence tendu", "frappe directe", "echo caverne"],
    },
    thunder: {
      bases: ["Thunder foudre proche", "Thunder orage lointain", "Thunder tempete epique", "Thunder eclair sec rapide", "Thunder apocalyptique infra", "Thunder orage montagne", "Thunder roulement nuit", "Thunder pluie tonnerre", "Thunder nuage electrique", "Thunder impact celeste"],
      colors: ["sombre massif", "profond infra", "violent sature", "doux lointain", "epique stereo", "sec electrique", "ample resonant", "brutal raw", "grave lourd", "dramatique"],
      motions: ["crack puis roulement", "grondement continu long", "multiples eclats stereo", "echo vallee immense", "deflagration rapide", "queue progressive", "vibration sub", "rebond lointain"],
    },
    rain: {
      bases: ["Rain pluie fine douce", "Rain averse lourde orage", "Rain gouttes cave resonnante", "Rain pluie fenetre vitree", "Rain pluie lo-fi filtree", "Rain foret tropicale", "Rain toit tole metallique", "Rain trottoir nuit", "Rain grotte cristalline", "Rain brume legere"],
      colors: ["douce apaisante", "dense riche", "cristalline brillante", "chaude lo-fi", "intime feutree", "sombre orageuse", "aerienne pure", "metallique legere", "vintage tape", "humide profonde"],
      motions: ["gouttes discretes", "plinks resonnants echos", "rideau continu stereo", "tintements legers", "ondulations lentes", "averse intense", "ambiance sommeil", "rebonds multiples"],
    },
  };

  const spec = specs[soundType];
  if (!spec) return null;
  const color = Math.random() < 0.72 ? pick(spec.colors) : pick(EXT_SHARED_COLORS);
  const motion = spec.motions && Math.random() < 0.75 ? pick(spec.motions) : pick(EXT_SHARED_MOTIONS);
  const space = pick(spec.spaces || EXT_SHARED_SPACES);
  return `${pick(spec.bases)}, ${color}, ${motion}, ${space}`;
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
