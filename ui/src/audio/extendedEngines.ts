import type { KickDspParams, SoundType } from "../types/plugin";

function clamp(v: number, lo: number, hi: number): number {
  return Math.min(hi, Math.max(lo, v));
}

function normText(s: string): string {
  return s
    .toLowerCase()
    .normalize("NFD")
    .replace(/[\u0300-\u036f]/g, "");
}

function hashStr(s: string): number {
  let h = 2166136261 >>> 0;
  for (let i = 0; i < s.length; i++) {
    h ^= s.charCodeAt(i);
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h >>> 0;
}

class Rng {
  private s: number;
  constructor(seed: number) {
    this.s = (seed >>> 0) || 1;
  }
  /** Uniform [-1, 1] */
  bi(): number {
    this.s = (Math.imul(this.s, 1664525) + 1013904223) >>> 0;
    return (this.s / 0xffffffff) * 2 - 1;
  }
  /** Uniform [0, 1) */
  uni(): number {
    return (this.bi() + 1) * 0.5;
  }
}

class Biquad {
  private b0 = 1; private b1 = 0; private b2 = 0; private a1 = 0; private a2 = 0;
  private x1 = 0; private x2 = 0; private y1 = 0; private y2 = 0;
  private sr: number;
  constructor(sr: number) {
    this.sr = sr;
  }
  setBP(fc: number, q: number): void {
    const f = clamp(fc, 25, this.sr * 0.44);
    const w0 = (2 * Math.PI * f) / this.sr;
    const alpha = Math.sin(w0) / (2 * Math.max(0.25, q));
    const a0 = 1 + alpha;
    this.b0 = alpha / a0; this.b1 = 0; this.b2 = -alpha / a0;
    this.a1 = (-2 * Math.cos(w0)) / a0; this.a2 = (1 - alpha) / a0;
  }
  setLP(fc: number, q = 0.707): void {
    const f = clamp(fc, 25, this.sr * 0.44);
    const w0 = (2 * Math.PI * f) / this.sr;
    const c = Math.cos(w0);
    const alpha = Math.sin(w0) / (2 * Math.max(0.25, q));
    const a0 = 1 + alpha;
    this.b0 = (1 - c) * 0.5 / a0; this.b1 = (1 - c) / a0; this.b2 = (1 - c) * 0.5 / a0;
    this.a1 = (-2 * c) / a0; this.a2 = (1 - alpha) / a0;
  }
  setHP(fc: number, q = 0.707): void {
    const f = clamp(fc, 15, this.sr * 0.44);
    const w0 = (2 * Math.PI * f) / this.sr;
    const c = Math.cos(w0);
    const alpha = Math.sin(w0) / (2 * Math.max(0.25, q));
    const a0 = 1 + alpha;
    this.b0 = (1 + c) * 0.5 / a0; this.b1 = -(1 + c) / a0; this.b2 = (1 + c) * 0.5 / a0;
    this.a1 = (-2 * c) / a0; this.a2 = (1 - alpha) / a0;
  }
  setNotch(fc: number, q = 2.0): void {
    const f = clamp(fc, 30, this.sr * 0.44);
    const w0 = (2 * Math.PI * f) / this.sr;
    const c = Math.cos(w0);
    const alpha = Math.sin(w0) / (2 * Math.max(0.25, q));
    const a0 = 1 + alpha;
    this.b0 = 1 / a0; this.b1 = (-2 * c) / a0; this.b2 = 1 / a0;
    this.a1 = (-2 * c) / a0; this.a2 = (1 - alpha) / a0;
  }
  tick(x: number): number {
    const y = this.b0 * x + this.b1 * this.x1 + this.b2 * this.x2 - this.a1 * this.y1 - this.a2 * this.y2;
    this.x2 = this.x1; this.x1 = x;
    this.y2 = this.y1; this.y1 = Number.isFinite(y) ? y : 0;
    return this.y1;
  }
}

function softClip(x: number, amt: number): number {
  const k = 1 + amt * 6.5;
  return amt <= 0.02 ? x : Math.tanh(x * k) / Math.max(0.15, Math.tanh(k));
}

function applySimpleRoom(outL: Float32Array, outR: Float32Array, sr: number, wet: number, size: number, rng: Rng): void {
  if (wet <= 0.005) return;
  const n = outL.length;
  const delaysMs = [11.3, 17.9, 25.1, 34.7, 47.3, 61.1].map((d) => d * clamp(size, 0.4, 2.2) * (0.94 + 0.12 * rng.uni()));
  const bufsL = delaysMs.map((ms) => new Float32Array(Math.max(32, Math.floor((ms * sr) / 1000))));
  const bufsR = delaysMs.map((ms) => new Float32Array(Math.max(32, Math.floor(((ms + 2.1) * sr) / 1000))));
  const idxL = bufsL.map(() => 0);
  const idxR = bufsR.map(() => 0);
  const fb = clamp(0.28 + size * 0.24, 0.2, 0.72);
  let dampL = 0, dampR = 0;

  for (let i = 0; i < n; i++) {
    const inL = outL[i];
    const inR = outR[i];
    let accL = 0, accR = 0;
    for (let k = 0; k < bufsL.length; k++) {
      const bL = bufsL[k], bR = bufsR[k];
      const yL = bL[idxL[k]];
      const yR = bR[idxR[k]];
      const s = k % 2 === 0 ? 1 : -1;
      accL += yL * s;
      accR += yR * s;
      bL[idxL[k]] = inL * 0.35 + yR * fb * 0.5 + yL * fb * 0.42;
      bR[idxR[k]] = inR * 0.35 + yL * fb * 0.5 + yR * fb * 0.42;
      idxL[k] = (idxL[k] + 1) % bL.length;
      idxR[k] = (idxR[k] + 1) % bR.length;
    }
    dampL = dampL * 0.45 + accL * 0.22;
    dampR = dampR * 0.45 + accR * 0.22;
    outL[i] = inL * (1 - wet * 0.35) + dampL * wet;
    outR[i] = inR * (1 - wet * 0.35) + dampR * wet;
  }
}

export interface PromptMods {
  brightness: number; // -1 (very dark) .. +1 (very bright)
  drive: number;      // 0 .. 1 extra saturation
  clean: number;      // 0 .. 1 drive reduction
  bitcrush: number;   // 0 .. 1 digital crush
  space: number;      // -1 (explicitly dry) .. +1 (huge reverb)
  roomSize: number;   // 0.5 .. 2.2
  delayMix: number;   // 0 .. 0.68
  delayMs: number;    // 85 .. 340
  width: number;      // 0 (mono) .. 1.75 (ultra wide), default 1.0
  pitchMul: number;   // 0.5 .. 2.0
  loFi: number;       // 0 .. 1 vinyl/tape character
  warmth: number;     // 0 .. 1 analog low-mid warmth
  stutter: number;    // 0 .. 1 rhythmic chop/tremolo
  lengthBias: number; // -1 (short/tight) .. +1 (long/sustain)
  reverse: boolean;
}

function hasWord(q: string, words: readonly string[]): boolean {
  for (const w of words) {
    if (q.includes(w)) return true;
  }
  return false;
}

function hasNegated(q: string, words: readonly string[]): boolean {
  const negs = ["sans ", "pas de ", "pas d'", "no ", "without ", "zero "];
  for (const n of negs) {
    for (const w of words) {
      if (q.includes(n + w)) return true;
    }
  }
  return false;
}

function parsePromptMods(rawPrompt: string): PromptMods {
  const q = normText(rawPrompt || "");
  const intense = hasWord(q, ["tres ", "hyper", "ultra", "mega", "extrem", "enorme", "massif", "very ", "super ", "violent", "massiv"]);
  const subtle = hasWord(q, ["leger", "un peu", "subtil", "discret", "doucement", "slightly", "subtle", "light "]);
  const scale = intense ? 1.45 : subtle ? 0.48 : 1.0;

  let brightness = 0;
  if (hasWord(q, ["sombre", "dark", "etouffe", "muffled", "sourd", "mat ", "ferme", "obscur", "nocturne", "abyss", "souterrain", "feutre"])) {
    brightness -= 0.72 * scale;
  }
  if (hasWord(q, ["brillant", "bright", "cristal", "etincel", "clair", "aerien", "open", "aigu", "sparkl", "shimmer", "lumineu", "irise", "scintill"])) {
    brightness += 0.72 * scale;
  }
  brightness = clamp(brightness, -1, 1);

  let drive = 0;
  if (hasWord(q, ["disto", "sature", "sale", "crade", "crunch", "overdrive", "fuzz", "brutal", "agressif", "raw", "hard", "gritty", "rage", "clipp", "mordant", "violent", "punk"])) {
    drive = clamp(0.62 * scale, 0, 1);
  }
  let clean = 0;
  if (hasWord(q, ["propre", "clean", "pur ", "pure", "soyeux", "doux", "soft", "delicat"])) {
    clean = clamp(0.68 * scale, 0, 1);
    drive *= 0.25;
  }
  if (hasNegated(q, ["disto", "saturation", "drive"])) {
    drive = 0;
    clean = 0.85;
  }

  let bitcrush = 0;
  if (hasWord(q, ["bitcrush", "crush", "8bit", "8-bit", "12bit", "12-bit", "arcade", "pixel", "lo-res", "numerique", "chip"])) {
    bitcrush = clamp(0.65 * scale, 0, 1);
  }

  let space = 0;
  let roomSize = 1.0;
  const revWords = ["reverb", "reverber", "salle", "room", "hall", "cathedrale", "espace", "spatial", "lointain", "distant", "ethere", "planant", "arena", "stadium", "vallee", "cave", "grotte", "ample", "celeste"];
  const dryWords = ["sec", "seche", "dry", "intime", "close", "proche", "studio", "mat ", "direct"];
  if (hasNegated(q, ["reverb", "echo", "salle", "espace"])) {
    space = -1.0;
  } else {
    if (hasWord(q, dryWords)) space -= 0.78 * scale;
    if (hasWord(q, revWords)) space += 0.78 * scale;
  }
  if (hasWord(q, ["cathedrale", "hall", "arena", "stadium", "vallee", "abyss", "ocean", "immense", "enorme", "geant", "epic", "epique"])) {
    roomSize = 1.9;
  } else if (hasWord(q, ["cave", "grotte", "espace", "spatial", "ethere", "planant", "lointain"])) {
    roomSize = 1.55;
  } else if (hasWord(q, ["room", "studio", "bois", "intime", "petit", "chambre"])) {
    roomSize = 0.75;
  }
  space = clamp(space, -1, 1);

  let delayMix = 0;
  let delayMs = 185;
  if (!hasNegated(q, ["echo", "delay", "rebond"])) {
    if (hasWord(q, ["echo", "delay", "rebond", "dub", "slapback", "cascade", "ping-pong", "pingpong", "repet"])) {
      delayMix = clamp(0.42 * scale, 0, 0.68);
      if (hasWord(q, ["slapback", "court", "rapide"])) delayMs = 98;
      else if (hasWord(q, ["dub", "long", "cathedrale", "vallee", "lointain", "space"])) delayMs = 295;
      else if (hasWord(q, ["ping-pong", "pingpong", "stereo", "large"])) delayMs = 215;
    }
  }

  let width = 1.0;
  if (hasWord(q, ["mono", "centre", "center", "focal", "etroit", "narrow"])) {
    width = 0.0;
  } else if (hasWord(q, ["stereo", "large", "wide", "panoramique", "immense", "enorme", "surround", "chorus", "unison"])) {
    width = clamp(1.38 + 0.25 * (scale - 0.5), 1.2, 1.75);
  }

  let pitchMul = 1.0;
  if (hasWord(q, ["infra", "abyss", "tres grave", "ultra grave", "monstrueux", "titan", "geant", "sub"])) {
    pitchMul = 0.74;
  } else if (hasWord(q, ["grave", "deep", "bas ", "baryton", "lourd"])) {
    pitchMul = 0.85;
  }
  if (hasWord(q, ["enfant", "child", "chipmunk", "tres aigu", "ultra aigu"])) {
    pitchMul = 1.5;
  } else if (hasWord(q, ["aigu", "high", "haut", "perche", "soprano", "fin "])) {
    pitchMul = Math.max(pitchMul, 1.24);
  }
  pitchMul = clamp(pitchMul, 0.5, 2.0);

  let loFi = 0;
  if (hasWord(q, ["lofi", "lo-fi", "vinyl", "vinyle", "cassette", "tape", "poussiere", "vintage", "use", "vieux", "retro", "nostalg"])) {
    loFi = clamp(0.62 * scale, 0, 1);
  }

  let warmth = 0;
  if (hasWord(q, ["chaud", "warm", "analog", "veloute", "feutre", "rond", "bois", "soyeux", "chaleureux"])) {
    warmth = clamp(0.68 * scale, 0, 1);
  }

  let stutter = 0;
  if (hasWord(q, ["stutter", "hache", "gate", "gated", "tremolo", "pulse", "pulsat", "chop", "slice", "coupe"])) {
    stutter = clamp(0.68 * scale, 0, 1);
  }

  let lengthBias = 0;
  if (hasWord(q, ["court", "short", "staccato", "snappy", "tight", "bref", "sec", "seche"])) {
    lengthBias -= 0.7 * scale;
  }
  if (hasWord(q, ["long", "sustain", "tenue", "etire", "infini", "lent", "ample", "drone"])) {
    lengthBias += 0.68 * scale;
  }
  lengthBias = clamp(lengthBias, -1, 1);

  const reverse = hasWord(q, ["reverse", "inverse", "reculons", "arriere", "backward", "aspire", "suction"]);

  return {
    brightness, drive, clean, bitcrush, space, roomSize,
    delayMix, delayMs, width, pitchMul, loFi, warmth, stutter, lengthBias, reverse,
  };
}

function applyStereoPostFx(
  L: Float32Array,
  R: Float32Array,
  sr: number,
  mods: PromptMods,
  baseRoomWet: number,
  baseRoomSize: number,
  rng: Rng,
  skipStutter = false
): void {
  const n = L.length;
  if (n < 8) return;

  // 1) Lo-Fi wow/flutter subtle tape pitch wobble + warm dust crackles
  if (mods.loFi > 0.05) {
    const depthSamples = Math.min(28, sr * 0.00055 * mods.loFi);
    const copyL = L.slice();
    const copyR = R.slice();
    const dustProb = 0.00075 * mods.loFi;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const wob = (Math.sin(2 * Math.PI * 1.45 * t) * 0.65 + Math.sin(2 * Math.PI * 6.8 * t) * 0.35) * depthSamples;
      const pos = clamp(i - depthSamples - wob, 0, n - 2);
      const i0 = Math.floor(pos);
      const fr = pos - i0;
      const dustL = rng.uni() < dustProb ? rng.bi() * 0.14 * mods.loFi : 0;
      const dustR = rng.uni() < dustProb ? rng.bi() * 0.14 * mods.loFi : 0;
      L[i] = copyL[i0] * (1 - fr) + copyL[i0 + 1] * fr + dustL;
      R[i] = copyR[i0] * (1 - fr) + copyR[i0 + 1] * fr + dustR;
    }
  }

  // 2) Bitcrush / sample-rate reduction when explicitly requested
  if (mods.bitcrush > 0.05) {
    const holdN = Math.max(2, Math.round(2 + mods.bitcrush * 14));
    const levels = Math.max(4, Math.round(32 - mods.bitcrush * 26));
    let holdL = 0, holdR = 0;
    const mix = clamp(mods.bitcrush * 0.85, 0, 0.9);
    for (let i = 0; i < n; i++) {
      if (i % holdN === 0) {
        holdL = Math.round(L[i] * levels) / levels;
        holdR = Math.round(R[i] * levels) / levels;
      }
      L[i] = L[i] * (1 - mix) + holdL * mix;
      R[i] = R[i] * (1 - mix) + holdR * mix;
    }
  }

  // 3) Extra saturation / analog warmth driven by prompt words
  const extraDrive = clamp(mods.drive * 0.72 + mods.warmth * 0.22 - mods.clean * 0.35, 0, 0.88);
  if (extraDrive > 0.04) {
    for (let i = 0; i < n; i++) {
      L[i] = softClip(L[i] * (1 + extraDrive * 0.85), extraDrive);
      R[i] = softClip(R[i] * (1 + extraDrive * 0.85), extraDrive);
    }
  }

  // 4) Optional rhythmic smooth stutter/tremolo gate (smooth cosine edges, no harsh clicks)
  if (mods.stutter > 0.08 && !skipStutter) {
    const rate = 6.0 + mods.stutter * 10.0;
    const depth = clamp(0.45 + mods.stutter * 0.5, 0, 0.92);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const ph = (t * rate) % 1;
      const wave = 0.5 + 0.5 * Math.cos(2 * Math.PI * (ph - 0.28));
      const shape = Math.pow(wave, 1.8);
      const g = (1 - depth) + depth * shape;
      L[i] *= g;
      R[i] *= g;
    }
  }

  // 5) Prompt-aware room reverb (can FORCE dry when "sec"/"sans reverb" is requested!)
  let roomWet = baseRoomWet;
  let roomSize = baseRoomSize;
  if (mods.space < -0.05) {
    roomWet = Math.max(0, baseRoomWet * (1 + mods.space * 1.15));
    roomSize = Math.min(baseRoomSize, 0.65);
  } else if (mods.space > 0.05) {
    roomWet = clamp(baseRoomWet + mods.space * 0.52, 0, 0.76);
    roomSize = clamp(Math.max(baseRoomSize, mods.roomSize), 0.6, 2.2);
  }
  if (roomWet > 0.01) {
    applySimpleRoom(L, R, sr, roomWet, roomSize, rng);
  }

  // 6) Stereo ping-pong echo / delay
  if (mods.delayMix > 0.04) {
    const dL = Math.max(64, Math.floor((mods.delayMs * sr) / 1000));
    const dR = Math.max(64, Math.floor(((mods.delayMs * 1.25) * sr) / 1000));
    const bufL = new Float32Array(dL);
    const bufR = new Float32Array(dR);
    let idxL = 0, idxR = 0, lpDampL = 0, lpDampR = 0;
    const fb = clamp(0.32 + mods.delayMix * 0.42, 0.25, 0.64);
    for (let i = 0; i < n; i++) {
      const yL = bufL[idxL];
      const yR = bufR[idxR];
      lpDampL = lpDampL * 0.38 + yL * 0.62;
      lpDampR = lpDampR * 0.38 + yR * 0.62;
      bufL[idxL] = L[i] + lpDampR * fb;
      bufR[idxR] = R[i] + lpDampL * fb;
      L[i] += lpDampL * mods.delayMix;
      R[i] += lpDampR * mods.delayMix;
      idxL = (idxL + 1) % dL;
      idxR = (idxR + 1) % dR;
    }
  }

  // 7) M/S stereo width ("mono" -> 0, "large"/"stereo" -> up to 1.75)
  if (Math.abs(mods.width - 1.0) > 0.02) {
    for (let i = 0; i < n; i++) {
      const mid = (L[i] + R[i]) * 0.5;
      const side = (L[i] - R[i]) * 0.5 * mods.width;
      L[i] = mid + side;
      R[i] = mid - side;
    }
  }

  // 8) Reverse buffer ("reverse"/"inverse"/"aspire") with smooth swell tail
  if (mods.reverse) {
    L.reverse();
    R.reverse();
    const fadeIn = Math.min(n, Math.floor(0.018 * sr));
    const fadeOut = Math.min(n, Math.floor(0.009 * sr));
    for (let i = 0; i < fadeIn; i++) {
      const g = i / fadeIn;
      L[i] *= g; R[i] *= g;
    }
    for (let i = 0; i < fadeOut; i++) {
      const g = i / fadeOut;
      L[n - 1 - i] *= g; R[n - 1 - i] *= g;
    }
  }
}

export interface ExtendedStereoResult {
  left: Float32Array;
  right: Float32Array;
  durationSec: number;
}

/**
 * Renders any of the 36 extended instruments & VFX/SFX with rich stereo imaging,
 * multiple prompt-driven synthesis archetypes, human-formant vocal chop acoustics,
 * and universal prompt-word sound design modulation.
 */
export function renderExtendedStereo(
  type: SoundType,
  params: KickDspParams,
  sr: number,
  variationSeed: number,
  prompt: string
): ExtendedStereoResult | null {
  // IMPORTANT: parse prompt words strictly from the user/random prompt (not auto-generated notes)
  // so generated technical cue summaries never falsely hijack descriptors like "reverb" or "sombre".
  const q = normText(prompt || "");
  const mods = parsePromptMods(prompt || "");
  const has = (words: string[]) => words.some((w) => q.includes(w));
  const promptHash = hashStr(q + ":" + type);
  const rng = new Rng(((variationSeed >>> 0) * 2654435761) ^ promptHash ^ (params.durationMs * 37));
  const vA = rng.bi();
  const vB = rng.bi();
  const vC = rng.bi();

  const durationSec = clamp(params.durationMs / 1000, 0.15, 3.6);
  const n = Math.floor(durationSec * sr);
  const L = new Float32Array(n);
  const R = new Float32Array(n);

  const fSub = clamp(params.endFreqHz * (mods.pitchMul > 1.05 ? 1.0 + (mods.pitchMul - 1.0) * 0.35 : mods.pitchMul < 0.95 ? 1.0 - (1.0 - mods.pitchMul) * 0.4 : 1.0), 28.0, 92.0);
  const click = clamp(params.transientClickGain, 0, 1);
  const harm = clamp(params.subHarmonicBoost, 0, 1);
  const drive = clamp(params.driveAmount + mods.drive * 0.45 - mods.clean * 0.35, 0, 1);
  const lenScale = mods.lengthBias < 0 ? 1 + mods.lengthBias * 0.48 : 1 + mods.lengthBias * 0.38;
  const bodySec = clamp((params.bodyDecayMs / 1000) * lenScale, 0.055, 3.2);
  const toneHz = clamp(params.transientToneHz * (1 + mods.brightness * 0.42), 550, 7800);
  const lpHz = clamp(params.lowpassCutoffHz * Math.pow(2, mods.brightness * 1.15), 260, 14500);
  const punchNorm = clamp(params.punchBoostDb / 9, 0, 1);
  const twoPi = Math.PI * 2;
  const pickArch = (count: number) => ((variationSeed >>> 0) + (promptHash >>> 4)) % count;

  // Helper to place a musical fundamental in an appropriate octave (respecting prompt pitch words)
  const noteHz = (oct: number) => params.endFreqHz * mods.pitchMul * Math.pow(2, oct) * (1 + 0.0025 * vA);

  let handled = true;
  let roomWet = 0;
  let roomSize = 1.0;
  let handledStutterInternally = false;

  if (type === "clap") {
    // 5 archetypes: 0=808 tight, 1=stadium crowd, 2=909 club, 3=organic studio hands, 4=industrial metal gated
    let arch = pickArch(5);
    if (has(["808", "trap", "sec", "serre", "tight"])) arch = 0;
    else if (has(["crowd", "foule", "stadium", "hall", "large", "reverb", "enorme"])) arch = 1;
    else if (has(["909", "club", "house", "punch", "vintage"])) arch = 2;
    else if (has(["acoustique", "naturel", "organique", "main", "bois", "studio", "room"])) arch = 3;
    else if (has(["indus", "metal", "disto", "agressif", "gate", "raw", "hard"])) arch = 4;

    const layers = arch === 1 ? 9 : arch === 3 ? 5 : arch === 4 ? 4 : 3 + Math.round(harm * 3);
    const spreadMs = arch === 1 ? 42 : arch === 3 ? 24 : arch === 0 ? 11 + (params.pitchDecayMs * 0.08) : 14 + (params.pitchDecayMs * 0.14);
    const bpL = new Biquad(sr); const bpR = new Biquad(sr);
    const center = clamp(arch === 4 ? 1950 : arch === 0 ? 1350 : 1200 + (toneHz - 1800) * 0.45, 750, 3800);
    bpL.setBP(center * (1 + 0.06 * vA), arch === 4 ? 2.4 : arch === 3 ? 1.05 : 1.35);
    bpR.setBP(center * (1 - 0.06 * vB), arch === 4 ? 2.4 : arch === 3 ? 1.05 : 1.35);

    const offsets: number[] = [];
    for (let k = 0; k < layers; k++) {
      offsets.push((k === 0 ? 0 : (k * spreadMs) / layers + rng.uni() * 4.5) / 1000);
    }
    const tailTau = clamp(bodySec * (arch === 1 ? 0.85 : arch === 0 ? 0.24 : arch === 4 ? 0.36 : 0.42), 0.035, 0.55);

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      let envL = 0, envR = 0;
      for (let k = 0; k < layers; k++) {
        const dt = t - offsets[k];
        if (dt < 0) continue;
        const isLast = k === layers - 1;
        const tau = isLast ? tailTau : (arch === 1 ? 0.018 : 0.0085);
        const amp = isLast ? 0.95 : 0.62 + 0.32 * rng.uni();
        const pan = layers > 1 ? (k / (layers - 1)) * 2 - 1 : 0;
        const width = arch === 1 ? 0.88 : arch === 0 ? 0.28 : 0.55;
        const e = Math.exp(-dt / tau) * amp;
        envL += e * (1 - pan * width * 0.45);
        envR += e * (1 + pan * width * 0.45);
      }
      if (params.tailShape === "gated" && t > bodySec * 0.55) {
        const g = Math.exp(-(t - bodySec * 0.55) / 0.006);
        envL *= g; envR *= g;
      }
      const wL = rng.bi(), wR = rng.bi();
      let sL = bpL.tick(wL) * envL;
      let sR = bpR.tick(wR) * envR;
      // Optional crisp body knock & metallic ring
      const snap = t < 0.012 ? Math.sin(twoPi * (arch === 4 ? 420 : 185) * t) * Math.exp(-t / 0.003) * (0.28 + click * 0.38) : 0;
      const metal = arch === 4 ? Math.sin(twoPi * 612 * t) * Math.sin(twoPi * 947 * t) * Math.exp(-t / 0.09) * 0.42 : 0;
      L[i] = sL + snap + metal;
      R[i] = sR + snap + metal;
    }
    roomWet = arch === 1 ? 0.56 : arch === 3 ? 0.28 : arch === 2 ? 0.16 : 0.08;
    roomSize = arch === 1 ? 1.85 : arch === 3 ? 0.85 : 1.0;
  } else if (type === "shaker") {
    // 5 archetypes: 0=egg fine, 1=maracas warm, 2=cabasa metal, 3=double-accent house, 4=seed rattle
    let arch = pickArch(5);
    if (has(["maraca", "latin", "chaud", "bois", "warm"])) arch = 1;
    else if (has(["cabasa", "metal", "metallique", "precis", "sharp"])) arch = 2;
    else if (has(["double", "house", "groove", "accent", "rapide", "trap"])) arch = 3;
    else if (has(["graine", "seed", "rattle", "organique", "tambourin", "bois"])) arch = 4;
    else if (has(["oeuf", "egg", "doux", "feutre", "intime", "lo-fi", "lofi"])) arch = 0;

    const hpL = new Biquad(sr); const hpR = new Biquad(sr);
    const bpL = new Biquad(sr); const bpR = new Biquad(sr);
    const fBase = arch === 2 ? 6200 : arch === 1 ? 3800 : arch === 0 ? 4800 : 5200;
    hpL.setHP(arch === 1 ? 1900 : 3200); hpR.setHP(arch === 1 ? 1900 : 3200);
    bpL.setBP(clamp(fBase + (toneHz - 4000) * 0.5, 2200, 10500), arch === 2 ? 2.1 : 1.1);
    bpR.setBP(clamp(fBase * 1.06 + (toneHz - 4000) * 0.5, 2200, 10500), arch === 2 ? 2.1 : 1.1);

    const peaks = arch === 3 ? [0.0, 0.048 + 0.025 * rng.uni()] : [0.0];
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      let env = 0;
      for (let p = 0; p < peaks.length; p++) {
        const dt = t - peaks[p];
        if (dt < 0) continue;
        const atk = Math.max(0.008, (arch === 2 ? 0.012 : arch === 3 ? 0.018 : 0.028) * (0.7 + (1 - click) * 0.7));
        const dec = Math.max(0.022, bodySec * (arch === 3 ? 0.34 : 0.58));
        const e = dt < atk ? Math.pow(dt / atk, 1.4) : Math.exp(-(dt - atk) / dec);
        env += e * (p === 0 ? 1.0 : 0.68);
      }
      // Micro bead collisions
      const beadDens = arch === 4 ? 0.09 : arch === 2 ? 0.16 : 0.03;
      const beadL = rng.uni() < beadDens ? (0.4 + 0.9 * rng.uni()) : 0.25;
      const beadR = rng.uni() < beadDens ? (0.4 + 0.9 * rng.uni()) : 0.25;
      const wL = rng.bi() * (arch === 4 || arch === 2 ? beadL : 1.0);
      const wR = rng.bi() * (arch === 4 || arch === 2 ? beadR : 1.0);
      L[i] = (bpL.tick(hpL.tick(wL)) * 0.85 + wL * 0.12 * click) * env;
      R[i] = (bpR.tick(hpR.tick(wR)) * 0.85 + wR * 0.12 * click) * env;
    }
    roomWet = arch === 1 || arch === 4 ? 0.14 : 0.06;
    roomSize = 0.65;
  } else if (type === "crash" || type === "ride") {
    const isCrash = type === "crash";
    // 5 archetypes: 0=bright bronze, 1=dark vintage jazz, 2=china/trash (crash) or sizzle rivets (ride), 3=splash/short (crash) or heavy bell (ride), 4=909 club
    let arch = pickArch(5);
    if (has(["dark", "sombre", "jazz", "vintage", "chaud", "warm"])) arch = 1;
    else if (has(["china", "trash", "sizzle", "rivet", "agressif", "sale", "crunch"])) arch = 2;
    else if (has(["splash", "court", "sec", "bell", "cloche", "lourd", "heavy", "ping"])) arch = 3;
    else if (has(["909", "club", "techno", "electro", "electronique"])) arch = 4;
    else if (has(["brillant", "bright", "bronze", "acoustique", "studio"])) arch = 0;

    const ratios = arch === 2
      ? [1.0, 1.29, 1.61, 1.97, 2.38, 2.86, 3.41, 4.19, 5.13]
      : [1.0, 1.342, 1.618, 2.04, 2.66, 3.21, 3.89, 4.71, 5.83];
    const baseM = (isCrash ? 270 : 340) * (arch === 1 ? 0.82 : arch === 3 ? 1.18 : 1.0) * (1 + 0.04 * vA);
    const phL = ratios.map(() => rng.uni() * twoPi);
    const phR = ratios.map(() => rng.uni() * twoPi);
    const hp = new Biquad(sr); hp.setHP(isCrash ? (arch === 1 ? 1200 : 1850) : (arch === 1 ? 1400 : 2400));
    const washTau = isCrash
      ? clamp(bodySec * (arch === 3 ? 0.34 : arch === 1 ? 0.72 : 0.92), 0.14, 2.6)
      : clamp(bodySec * (arch === 1 ? 0.86 : 0.62), 0.18, 1.9);
    let prevL = 0, prevR = 0;

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const fmD = (isCrash ? 0.85 : 0.45) * (arch === 2 ? 1.7 : 1.0) * Math.exp(-t / (isCrash ? 0.32 : 0.12));
      let mL = 0, mR = 0;
      for (let k = 0; k < ratios.length; k++) {
        const fL = baseM * ratios[k] * (1 + 0.008 * k * (vB * 0.5));
        const fR = baseM * ratios[k] * (1.003 + 0.009 * k * (vC * 0.5));
        phL[k] += (twoPi * fL) / sr;
        phR[k] += (twoPi * fR) / sr;
        const w = 1 / (1 + 0.16 * k);
        mL += Math.sin(phL[k] + fmD * prevL * (k % 2 === 0 ? 1 : -0.8)) * w;
        mR += Math.sin(phR[k] + fmD * prevR * (k % 2 === 0 ? -0.8 : 1)) * w;
      }
      prevL = mL / 4.2; prevR = mR / 4.2;
      const shimmer = 1 + 0.08 * Math.sin(twoPi * (isCrash ? 4.4 : 3.2) * t + vA);
      const washEnv = Math.exp(-t / washTau) * (t < 0.004 ? t / 0.004 : 1) * shimmer;
      const sizzle = (!isCrash && arch === 2 && rng.uni() < 0.08) ? 1.65 : 1.0;
      const stickPing = !isCrash
        ? Math.exp(-t / (arch === 3 ? 0.16 : 0.08)) * (Math.sin(twoPi * (arch === 3 ? 1180 : 2860) * t) * 0.55 + Math.sin(twoPi * (arch === 3 ? 2390 : 4120) * t) * 0.35) * (0.45 + click * 0.75)
        : Math.exp(-t / 0.015) * (rng.bi() * 0.55 + Math.sin(twoPi * 3200 * t) * 0.25) * (0.4 + click * 0.6);
      const airL = hp.tick(rng.bi()) * (arch === 4 ? 0.85 : 0.55) * sizzle;
      const airR = rng.bi() * 0.38 * sizzle;
      const cMix = arch === 4 ? 0.22 : 0.58 + harm * 0.24;
      L[i] = (prevL * cMix + airL) * washEnv + stickPing;
      R[i] = (prevR * cMix + airR) * washEnv + stickPing * 0.94;
    }
    roomWet = arch === 1 ? 0.32 : 0.18;
    roomSize = 1.45;
  } else if (type === "cowbell") {
    // 5 archetypes: 0=TR-808 classic, 1=Phonk distorted, 2=Latin salsa, 3=Heavy low industrial, 4=Bright high crisp
    let arch = pickArch(5);
    if (has(["phonk", "disto", "sature", "agressif", "drift", "memphis"])) arch = 1;
    else if (has(["latin", "salsa", "acoustique", "chaud", "mambo"])) arch = 2;
    else if (has(["grave", "lourd", "sombre", "indus", "low", "deep"])) arch = 3;
    else if (has(["aigu", "brillant", "bright", "claqu", "court", "high"])) arch = 4;
    else if (has(["808", "trap", "classic", "sec"])) arch = 0;

    const pitchBase = arch === 3 ? 380 : arch === 4 ? 710 : arch === 2 ? 495 : 540;
    const f1 = pitchBase * (1 + 0.04 * vA) * (fSub / 55);
    const f2 = f1 * (arch === 2 ? 1.38 : 1.481);
    const bp = new Biquad(sr); bp.setBP(f1 * 1.45, arch === 1 ? 1.6 : 1.25);
    let p1 = 0, p2 = 0, p3 = 0;
    const tau = clamp(bodySec * (arch === 2 ? 0.72 : arch === 1 ? 0.56 : 0.42), 0.05, 0.55);

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const drop = 1 + (arch === 2 ? 0.035 : 0.012) * Math.exp(-t / 0.018);
      p1 += (twoPi * f1 * drop) / sr;
      p2 += (twoPi * f2 * drop) / sr;
      p3 += (twoPi * f1 * 2.71 * drop) / sr;
      let osc: number;
      if (arch === 2) {
        osc = Math.sin(p1) * 0.55 + Math.sin(p2) * 0.42 + Math.sin(p3) * 0.25 * Math.exp(-t / 0.08);
      } else {
        const sq1 = Math.sin(p1) >= 0 ? 1 : -1;
        const sq2 = Math.sin(p2) >= 0 ? 1 : -1;
        osc = sq1 * 0.52 + sq2 * 0.48 + (arch === 1 ? Math.sin(p3) * 0.28 : 0);
      }
      const mallet = t < 0.008 ? Math.exp(-t / 0.0018) * rng.bi() * (0.35 + click * 0.55) : 0;
      const env = (t < 0.001 ? t / 0.001 : 1) * (0.72 * Math.exp(-t / tau) + 0.28 * Math.exp(-t / 0.025));
      const drv = arch === 1 ? Math.max(0.68, drive) : drive;
      const s = softClip(bp.tick(osc * 1.15) * env + mallet, drv * 0.9);
      L[i] = s; R[i] = s * (1 - 0.06 * Math.sin(twoPi * 3.1 * t));
    }
    roomWet = arch === 2 ? 0.22 : 0.1;
  } else if (type === "sub_808" || type === "spinz_808") {
    const isSpinz = type === "spinz_808";
    // 5 archetypes each: clean, tape/warm, glide/drill, rage/disto, short punch
    let arch = pickArch(5);
    if (has(["glide", "drill", "slide", "uk", "descend"])) arch = 2;
    else if (has(["disto", "rage", "clip", "agressif", "overdrive", "monstr"])) arch = 3;
    else if (has(["court", "short", "sec", "tight", "punch"])) arch = 4;
    else if (has(["tape", "chaud", "warm", "sature", "analog", "vintage"])) arch = 1;
    else if (has(["pur", "clean", "propre", "sinus", "profond"])) arch = 0;

    let phase = 0;
    const lp = new Biquad(sr);
    lp.setLP(clamp(lpHz * (isSpinz ? 1.2 : 0.72), 140, 3800), 0.75);
    const startHz = isSpinz ? Math.max(fSub * 3.8, 175) : Math.max(fSub * 2.2, 105);
    const pitchTau = clamp((params.pitchDecayMs / 1000) * (isSpinz ? 0.62 : 0.95), 0.012, 0.14);
    const decayTau = clamp(bodySec * (arch === 4 ? 0.42 : 1.05), 0.12, 2.2);

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const glideMul = arch === 2 ? (1 + 0.52 * Math.exp(-t / 0.11) - 0.18 * Math.pow(u, 2.0)) : 1.0;
      const hz = (fSub + (startHz - fSub) * Math.exp(-t / pitchTau)) * glideMul;
      phase += (twoPi * Math.max(24, hz)) / sr;
      let osc = Math.sin(phase)
        + Math.sin(phase * 2 + 0.15) * (isSpinz ? 0.28 + harm * 0.22 : 0.14 + harm * 0.28)
        + (isSpinz ? Math.sin(phase * 3) * (0.14 + harm * 0.16) : 0);
      if (arch === 3) {
        // Hard soft-clip rage harmonic grind
        osc = Math.tanh(osc * (3.2 + drive * 4.5)) * 0.92;
      } else if (arch === 1) {
        osc = Math.tanh(osc * (1.55 + drive * 1.4));
      }
      const knock = t < 0.018
        ? Math.exp(-t / (isSpinz ? 0.0042 : 0.0028)) * (Math.sin(twoPi * (isSpinz ? 280 : 155) * t) * 0.6 + rng.bi() * 0.4) * (isSpinz ? 0.42 + click * 0.42 : click * 0.28)
        : 0;
      const env = (t < 0.0012 ? t / 0.0012 : 1) * (params.tailShape === "gated" && u > 0.85 ? Math.exp(-(u - 0.85) / 0.03) : Math.exp(-t / decayTau));
      const s = lp.tick(osc * env + knock);
      L[i] = s; R[i] = s; // Keep 808 strictly phase-centered
    }
  } else if (type === "reese_bass") {
    // 5 archetypes: 0=dark DnB, 1=neuro notch/phaser, 2=UKG warm, 3=cinematic abyss, 4=vocal formant wobble
    let arch = pickArch(5);
    if (has(["neuro", "agressif", "phaser", "notch", "disto", "mordant"])) arch = 1;
    else if (has(["ukg", "garage", "chaud", "warm", "doux", "soft"])) arch = 2;
    else if (has(["cinema", "abyss", "lent", "massif", "epique", "epic"])) arch = 3;
    else if (has(["vocal", "formant", "wobble", "dubstep", "talk"])) arch = 4;
    else if (has(["dnb", "sombre", "dark", "stereo", "large"])) arch = 0;

    const voices = 7;
    const phL = new Float64Array(voices);
    const phR = new Float64Array(voices);
    const dets = [-0.022, -0.013, -0.006, 0, 0.006, 0.013, 0.022];
    const lpL = new Biquad(sr); const lpR = new Biquad(sr);
    const notch = new Biquad(sr);
    let subPh = 0;
    const lfoRate = arch === 4 ? 3.8 + punchNorm * 4.5 : arch === 1 ? 1.8 + punchNorm * 2.4 : arch === 3 ? 0.45 : 1.05 + (params.pitchDecayMs / 160) * 1.8;

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const lfo = 0.5 + 0.5 * Math.sin(twoPi * lfoRate * t + vA * Math.PI);
      const drift = 1 + 0.004 * Math.sin(twoPi * 0.65 * t);
      const spread = (arch === 2 ? 0.55 : arch === 1 ? 1.35 : 0.95) * (0.65 + harm * 0.75);
      let sL = 0, sR = 0;
      for (let k = 0; k < voices; k++) {
        const dL = 1 + dets[k] * spread * (k % 2 === 0 ? 1 : 0.7);
        const dR = 1 - dets[k] * spread * (k % 2 === 0 ? 0.85 : 1.05);
        phL[k] += (fSub * drift * dL) / sr;
        phR[k] += (fSub * drift * dR) / sr;
        if (phL[k] >= 1) phL[k] -= 1;
        if (phR[k] >= 1) phR[k] -= 1;
        const wL = arch === 2 ? (phL[k] < 0.5 ? 0.7 : -0.7) * 0.35 + (2 * phL[k] - 1) * 0.65 : (2 * phL[k] - 1);
        const wR = arch === 2 ? (phR[k] < 0.5 ? 0.7 : -0.7) * 0.35 + (2 * phR[k] - 1) * 0.65 : (2 * phR[k] - 1);
        sL += wL; sR += wR;
      }
      sL /= voices; sR /= voices;
      subPh += (twoPi * fSub * drift) / sr;
      const sub = Math.sin(subPh) * (0.48 + harm * 0.25);

      if (i % 16 === 0) {
        const fc = arch === 4
          ? 260 + lfo * 1850
          : arch === 2
          ? 180 + lfo * Math.min(1200, lpHz * 0.7)
          : 220 + lfo * Math.min(3400, lpHz * 1.15);
        lpL.setLP(fc, arch === 1 || arch === 4 ? 3.8 : 1.4);
        lpR.setLP(fc * 1.04, arch === 1 || arch === 4 ? 3.8 : 1.4);
        if (arch === 1) notch.setNotch(380 + lfo * 1650, 2.8);
      }
      let outL = softClip(lpL.tick(sL), drive * 0.85);
      let outR = softClip(lpR.tick(sR), drive * 0.85);
      if (arch === 1) { outL = notch.tick(outL); outR = notch.tick(outR); }
      const env = (t < 0.014 ? t / 0.014 : 1) * (u > 0.86 ? (1 - u) / 0.14 : 1);
      L[i] = (outL * 0.78 + sub) * env;
      R[i] = (outR * 0.78 + sub) * env;
    }
  } else if (type === "upright_bass") {
    // 5 archetypes: 0=jazz pizzicato warm, 1=rockabilly slap, 2=arco bowed cinema, 3=lo-fi boom bap, 4=studio tight
    let arch = pickArch(5);
    if (has(["slap", "rockabilly", "claqu", "funk"])) arch = 1;
    else if (has(["archet", "arco", "bow", "cinema", "sombre", "dark"])) arch = 2;
    else if (has(["lofi", "lo-fi", "boom", "bap", "feutre", "vintage"])) arch = 3;
    else if (has(["sec", "tight", "court", "studio", "precis"])) arch = 4;
    else if (has(["jazz", "pizz", "chaud", "warm", "bois"])) arch = 0;

    const f0 = noteHz(0);
    const delayLen = Math.max(40, Math.min(2400, Math.round(sr / f0)));
    const ring = new Float32Array(delayLen);
    let lp0 = 0;
    for (let k = 0; k < delayLen; k++) {
      lp0 = lp0 * (arch === 3 ? 0.78 : 0.6) + rng.bi() * (arch === 3 ? 0.22 : 0.4);
      ring[k] = lp0 * Math.sin((Math.PI * k) / delayLen);
    }
    let idx = 0, lpLoop = 0, arcoPh = 0;
    const fb = arch === 4 ? 0.985 : arch === 3 ? 0.991 : 0.995;

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      let core = 0;
      if (arch === 2) {
        const vib = 1 + (t > 0.14 ? 0.0045 : 0) * Math.sin(twoPi * 4.8 * t);
        arcoPh += (f0 * vib) / sr;
        if (arcoPh >= 1) arcoPh -= 1;
        const saw = 2 * arcoPh - 1;
        core = (saw * 0.55 + Math.sin(twoPi * arcoPh) * 0.45) * (t < 0.09 ? t / 0.09 : 1) * Math.exp(-t / Math.max(0.28, bodySec));
      } else {
        const cur = ring[idx];
        const next = ring[(idx + 1) % delayLen];
        lpLoop = lpLoop * 0.52 + (cur * 0.65 + next * 0.35) * 0.48;
        ring[idx] = lpLoop * fb;
        idx = (idx + 1) % delayLen;
        core = cur * 1.4;
      }
      // Wooden body resonance (big upright spruce box ~95 Hz + 195 Hz + fingerboard thump)
      const body = Math.sin(twoPi * (f0 * 2.0) * t) * Math.exp(-t / 0.18) * 0.22
        + Math.sin(twoPi * 108 * t) * Math.exp(-t / 0.14) * (0.28 + harm * 0.25);
      const slap = arch === 1 && t < 0.014
        ? Math.exp(-t / 0.0028) * (rng.bi() * 0.72 + Math.sin(twoPi * 1950 * t) * 0.45) * (0.65 + click * 0.5)
        : t < 0.016
        ? Math.exp(-t / 0.0045) * rng.bi() * (0.14 + click * 0.22)
        : 0;
      const env = t < 0.002 ? t / 0.002 : 1;
      const s = softClip((core + body + slap) * env, drive * 0.45);
      L[i] = s; R[i] = s * 0.985;
    }
    roomWet = arch === 2 ? 0.26 : 0.14;
    roomSize = 1.1;
  } else if (type === "fm_growl") {
    // 5 archetypes: 0=dubstep yoi vowel, 1=bass house punch, 2=neuro wobble, 3=alien liquid, 4=industrial crush
    let arch = pickArch(5);
    if (has(["house", "court", "sec", "punch", "club"])) arch = 1;
    else if (has(["wobble", "neuro", "rapide", "cyber"])) arch = 2;
    else if (has(["alien", "liquide", "liquid", "psy", "scifi", "sci-fi"])) arch = 3;
    else if (has(["indus", "brickwall", "sombre", "crush", "ecrase", "raw"])) arch = 4;
    else if (has(["dubstep", "yoi", "voyelle", "monstr", "growl"])) arch = 0;

    let pC = 0, pM1 = 0, pM2 = 0, pSub = 0;
    const f1 = new Biquad(sr); const f2 = new Biquad(sr);
    const wobRate = arch === 2 ? 5.2 + punchNorm * 4.5 : arch === 1 ? 1.8 : 2.3 + (params.pitchDecayMs / 160) * 3.0;
    const mRatio = arch === 3 ? 2.718 : arch === 4 ? 1.414 : arch === 1 ? 3.0 : 2.0;

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const lfo = 0.5 - 0.5 * Math.cos(twoPi * wobRate * t);
      const pitchBend = arch === 1 ? 1 + 0.35 * Math.exp(-t / 0.03) : 1 + 0.08 * Math.sin(twoPi * 1.4 * t);
      const hz = fSub * pitchBend;
      pC += (twoPi * hz) / sr;
      pM1 += (twoPi * hz * mRatio) / sr;
      pM2 += (twoPi * hz * (mRatio * 2.0 + 0.03)) / sr;
      pSub += (twoPi * fSub) / sr;

      const idx1 = (1.6 + harm * 3.8) * (arch === 1 ? Math.exp(-t / 0.14) : (0.35 + 0.85 * lfo));
      const idx2 = (0.6 + click * 2.2) * (0.25 + 0.75 * lfo);
      const mod = Math.sin(pM1 + Math.sin(pM2) * idx2) * idx1;
      const raw = Math.sin(pC + mod) * 0.78 + Math.sin(pSub) * 0.45;
      if (i % 16 === 0) {
        const vf1 = arch === 0 ? 320 + lfo * 620 : 240 + lfo * 950;
        const vf2 = arch === 0 ? 950 + (1 - lfo) * 1650 : 1200 + lfo * 2400;
        f1.setBP(vf1, 2.8 + punchNorm * 2.2);
        f2.setBP(vf2, 3.2 + punchNorm * 2.2);
      }
      const vowel = f1.tick(raw) * 1.45 + f2.tick(raw) * 1.15;
      const crushed = arch === 4 ? Math.round(vowel * 12) / 12 : vowel;
      const env = (t < 0.002 ? t / 0.002 : 1) * (u > 0.88 ? (1 - u) / 0.12 : 1) * (arch === 1 ? Math.exp(-t / Math.max(0.12, bodySec * 0.58)) : 1);
      const s = softClip((crushed * 0.82 + Math.sin(pSub) * 0.32) * env, Math.max(0.55, drive));
      L[i] = s;
      R[i] = s * (1 - 0.12 * lfo) + (arch === 2 || arch === 3 ? Math.sin(pM1) * 0.09 * env : 0);
    }
  } else if (type === "koto" || type === "banjo") {
    const isKoto = type === "koto";
    // 5 archetypes
    let arch = pickArch(5);
    if (has(["sombre", "dark", "trap", "melancol", "outlaw"])) arch = 1;
    else if (has(["brillant", "bright", "cristal", "electric", "twang"])) arch = 2;
    else if (has(["lofi", "lo-fi", "vintage", "feutre", "poussiere"])) arch = 3;
    else if (has(["tremolo", "court", "staccato", "sec", "percussif", "drama"])) arch = 4;
    else arch = 0;

    const f0 = noteHz(isKoto ? 2 : 3);
    const delayBase = sr / f0;
    const bufSz = Math.max(64, Math.min(2048, Math.ceil(delayBase) + 32));
    const ring = new Float32Array(bufSz);
    const initLen = Math.floor(delayBase);
    let lp0 = 0;
    for (let k = 0; k < initLen; k++) {
      lp0 = lp0 * (arch === 3 ? 0.65 : 0.25) + rng.bi() * (arch === 3 ? 0.35 : 0.75);
      ring[k] = lp0;
    }
    // Bridge-side comb pluck for authentic nasal koto / twangy banjo bite
    const pickPos = Math.max(2, Math.floor(initLen * (isKoto ? 0.14 : 0.10)));
    const cp = ring.slice();
    for (let k = 0; k < initLen; k++) ring[k] = cp[k] - 0.55 * cp[(k + pickPos) % initLen];

    let wIdx = 0, lpL = 0;
    const fb = isKoto ? (arch === 4 ? 0.992 : 0.9965) : (arch === 4 ? 0.980 : 0.989);
    const damp = isKoto ? 0.24 : 0.32;
    const bpBody = new Biquad(sr);
    bpBody.setBP(isKoto ? 420 : 780, isKoto ? 1.8 : 2.6);

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      // Koto traditional upward/downward final pitch push! Banjo initial tight twang bend!
      const bend = isKoto
        ? (arch === 0 || arch === 1 ? 1 + 0.055 * Math.pow(clamp((t - 0.16) / 0.35, 0, 1), 1.6) * (vA >= 0 ? 1 : -0.6) : 1 + 0.02 * Math.exp(-t / 0.04))
        : 1 + 0.032 * Math.exp(-t / 0.022);
      const curDelay = clamp(delayBase / bend, 12, bufSz - 2);
      let rp = wIdx - curDelay;
      while (rp < 0) rp += bufSz;
      const i0 = Math.floor(rp), frac = rp - i0;
      const delayed = ring[i0] * (1 - frac) + ring[(i0 + 1) % bufSz] * frac;
      lpL = lpL * damp + delayed * (1 - damp);
      // Koto tremolo option (archetype 4)
      const trem = isKoto && arch === 4 ? (0.62 + 0.38 * Math.abs(Math.sin(twoPi * 11.5 * t))) : 1.0;
      ring[wIdx] = lpL * fb;
      wIdx = (wIdx + 1) % bufSz;
      const plectrum = t < 0.011
        ? Math.exp(-t / 0.0022) * (rng.bi() * 0.65 + Math.sin(twoPi * (isKoto ? 3600 : 4400) * t) * 0.55) * (0.55 + click * 0.55)
        : 0;
      const head = !isKoto
        ? Math.sin(twoPi * 365 * t) * Math.exp(-t / 0.045) * (0.28 + harm * 0.25)
        : Math.sin(twoPi * 240 * t) * Math.exp(-t / 0.09) * (0.22 + harm * 0.25);
      const s = softClip((delayed * 1.15 + bpBody.tick(delayed) * 0.55 + head + plectrum) * trem * Math.exp(-t / Math.max(0.14, bodySec * 1.1)), drive * 0.55);
      L[i] = s; R[i] = s * (1 - 0.05 * Math.sin(twoPi * 2.1 * t));
    }
    roomWet = arch === 1 ? 0.34 : isKoto ? 0.22 : 0.14;
    roomSize = arch === 1 ? 1.55 : 0.95;
  } else if (type === "cello") {
    // 5 archetypes: 0=expressive arco, 1=pizzicato, 2=spiccato, 3=solo intimate warm, 4=massive dark drone
    let arch = pickArch(5);
    if (has(["pizz", "pizzicato", "sec", "doigt"])) arch = 1;
    else if (has(["spicc", "sautill", "nerveux", "court", "stacc"])) arch = 2;
    else if (has(["intime", "chaud", "warm", "doux", "solo", "melancol"])) arch = 3;
    else if (has(["drone", "massif", "grave", "sombre", "dark", "puissant"])) arch = 4;
    else arch = 0;

    const f0 = noteHz(1);
    const bp1 = new Biquad(sr); const bp2 = new Biquad(sr);
    bp1.setBP(210, 2.2); bp2.setBP(580, 1.8);
    let p1 = 0, p2 = 0, p3 = 0;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const vib = arch === 1 ? 1 : 1 + (t > 0.16 ? Math.min(1, (t - 0.16) / 0.22) : 0) * (0.0065 + harm * 0.004) * Math.sin(twoPi * (4.9 + 0.4 * vA) * t);
      p1 += (f0 * vib) / sr; if (p1 >= 1) p1 -= 1;
      p2 += (f0 * 1.003 * vib) / sr; if (p2 >= 1) p2 -= 1;
      p3 += (f0 * 0.5 * vib) / sr; if (p3 >= 1) p3 -= 1;
      const saw = (2 * p1 - 1) * 0.52 + (2 * p2 - 1) * 0.36 + Math.sin(twoPi * p3) * (arch === 4 ? 0.55 : 0.18);
      const rosin = (arch === 0 || arch === 2 || arch === 4) && t < 0.12 ? rng.bi() * Math.exp(-t / 0.04) * (0.14 + click * 0.18) : 0;
      const wood = bp1.tick(saw + rosin) * 0.95 + bp2.tick(saw) * 0.72;
      let env: number;
      if (arch === 1) env = (t < 0.002 ? t / 0.002 : 1) * Math.exp(-t / Math.max(0.08, bodySec * 0.38));
      else if (arch === 2) env = (t < 0.012 ? t / 0.012 : 1) * Math.exp(-t / Math.max(0.06, bodySec * 0.24));
      else env = (t < 0.12 ? 0.5 - 0.5 * Math.cos((Math.PI * t) / 0.12) : 1) * Math.exp(-t / Math.max(0.32, bodySec * 1.35));
      const s = softClip((wood * 0.72 + saw * 0.28) * env, drive * 0.48);
      L[i] = s; R[i] = s * 0.96 + wood * env * 0.08 * (vB >= 0 ? 1 : -1);
    }
    roomWet = arch === 4 ? 0.38 : 0.24;
    roomSize = 1.4;
  } else if (type === "saxophone") {
    // 5 archetypes: 0=tenor jazz velvet, 1=alto bright funk, 2=baritone growl, 3=soprano airy, 4=club staccato
    let arch = pickArch(5);
    if (has(["alto", "funk", "brillant", "bright", "punch"])) arch = 1;
    else if (has(["baryton", "baritone", "growl", "grave", "sombre", "rauque", "sature"])) arch = 2;
    else if (has(["soprano", "aerien", "doux", "soft", "lo-fi", "nocturne"])) arch = 3;
    else if (has(["club", "house", "sec", "stacc", "court", "riff"])) arch = 4;
    else arch = 0;

    const oct = arch === 2 ? 1 : arch === 3 ? 3 : 2;
    const f0 = noteHz(oct);
    let ph = 0, gPh = 0;
    const lp = new Biquad(sr); const bp = new Biquad(sr);
    bp.setBP(arch === 2 ? 620 : arch === 3 ? 1650 : 1050, 2.0);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const scoop = 1 - (arch === 4 ? 0.04 : 0.025) * Math.exp(-t / 0.032);
      const vib = 1 + (t > 0.14 ? Math.min(1, (t - 0.14) / 0.2) : 0) * 0.0055 * Math.sin(twoPi * 5.2 * t);
      ph += (twoPi * f0 * scoop * vib) / sr;
      gPh += (twoPi * 72) / sr;
      const growlMod = arch === 2 ? (1 + 0.42 * Math.sin(gPh)) : 1;
      // Single-reed asymmetric nonlinear waveform (odd + warm even harmonics)
      let reed = Math.sin(ph) * 0.58 + Math.sin(ph * 2) * 0.34 + Math.sin(ph * 3) * 0.26 + Math.sin(ph * 4) * 0.12 + Math.sin(ph * 5) * 0.09;
      reed = Math.tanh(reed * (1.25 + drive * 1.9 + (arch === 2 ? 1.1 : 0))) * growlMod;
      const breath = rng.bi() * (0.045 + click * 0.09) * (t < 0.04 ? 1.6 : 0.7);
      if (i % 16 === 0) lp.setLP(clamp(lpHz * (0.45 + 0.5 * Math.exp(-t / 0.32)), 700, 8200), 1.0);
      const env = (t < (arch === 4 ? 0.01 : 0.036) ? t / (arch === 4 ? 0.01 : 0.036) : 1) * Math.exp(-t / Math.max(0.12, bodySec * (arch === 4 ? 0.42 : 1.18)));
      const s = (lp.tick(reed) * 0.7 + bp.tick(reed + breath) * 0.55) * env;
      L[i] = s; R[i] = s * 0.96;
    }
    roomWet = arch === 3 ? 0.28 : 0.18;
    roomSize = 1.15;
  } else if (type === "pan_flute" || type === "ocarina") {
    const isPan = type === "pan_flute";
    let arch = pickArch(5);
    if (has(["ethere", "mystique", "reverb", "espace", "space"])) arch = 1;
    else if (has(["lo-fi", "lofi", "feutre", "doux", "intime"])) arch = 2;
    else if (has(["vif", "stacc", "court", "rapide", "retro", "jeu", "brillant"])) arch = 3;
    else if (has(["grave", "bois", "profond", "sombre", "cinema"])) arch = 4;
    else arch = 0;

    const f0 = noteHz(arch === 4 ? 2 : 3);
    const bpAir = new Biquad(sr); bpAir.setBP(f0 * (isPan ? 2.0 : 1.05), isPan ? 3.2 : 5.5);
    const bpChiff = new Biquad(sr); bpChiff.setBP(f0 * 2.9, 2.2);
    let ph = 0;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const scoop = 1 - (isPan ? 0.022 : 0.014) * Math.exp(-t / 0.038);
      const vib = 1 + (t > 0.12 ? Math.min(1, (t - 0.12) / 0.22) : 0) * (isPan ? 0.004 : 0.006) * Math.sin(twoPi * 5.0 * t);
      ph += (twoPi * f0 * scoop * vib) / sr;
      const w = rng.bi();
      const air = bpAir.tick(w) * (isPan ? 0.22 + click * 0.28 : 0.08 + click * 0.1);
      const chiff = t < 0.055 ? bpChiff.tick(w) * Math.exp(-t / 0.018) * (isPan ? 0.72 : 0.28) * (0.5 + click * 0.6) : 0;
      // Pan flute: hollow odd harmonics (closed pipe); Ocarina: ultra-pure Helmholtz vessel sine
      const tone = isPan
        ? Math.sin(ph) * 0.84 + Math.sin(ph * 3) * (0.14 + harm * 0.14) + Math.sin(ph * 2) * 0.05
        : Math.sin(ph) * 0.96 + Math.sin(ph * 2) * (0.04 + harm * 0.08);
      const atk = t < (arch === 3 ? 0.016 : 0.048) ? t / (arch === 3 ? 0.016 : 0.048) : 1;
      const env = atk * Math.exp(-t / Math.max(0.14, bodySec * (arch === 3 ? 0.45 : 1.2)));
      const s = softClip(tone * env + air * env + chiff, drive * 0.22);
      L[i] = s; R[i] = s * (1 - 0.04 * Math.sin(twoPi * 2.2 * t));
    }
    roomWet = arch === 1 ? 0.42 : 0.22;
    roomSize = arch === 1 ? 1.65 : 1.05;
  } else if (type === "rhodes") {
    // 5 archetypes: 0=Mk1 warm neo-soul, 1=gospel bright tine bell, 2=funk overdrive bark, 3=lo-fi tape wobble, 4=phaser wide
    let arch = pickArch(5);
    if (has(["gospel", "bell", "cloche", "brillant", "cristal"])) arch = 1;
    else if (has(["funk", "overdrive", "disto", "bark", "mordant", "nerveux"])) arch = 2;
    else if (has(["lofi", "lo-fi", "tape", "vinyl", "feutre", "vintage"])) arch = 3;
    else if (has(["phaser", "psychedel", "large", "stereo", "spatial"])) arch = 4;
    else arch = 0;

    const f0 = noteHz(2);
    const notes = arch === 0 || arch === 4 ? [1.0, 1.189, 1.498, 1.782] : [1.0]; // warm m7 chord option on classic Rhodes!
    const phases = notes.map(() => 0);
    const phNotch = new Biquad(sr);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const wow = arch === 3 ? 1 + 0.005 * Math.sin(twoPi * 1.9 * t) : 1;
      let sum = 0;
      for (let k = 0; k < notes.length; k++) {
        const f = f0 * notes[k] * wow;
        phases[k] += (twoPi * f) / sr;
        const p = phases[k];
        const tine = Math.sin(p * 7.0 + Math.sin(p) * 0.4) * Math.exp(-t / (arch === 1 ? 0.28 : 0.11)) * (arch === 1 ? 0.55 : 0.28 + click * 0.35);
        const body = Math.sin(p) * Math.exp(-t / Math.max(0.25, bodySec * 1.15)) + Math.sin(p * 2) * (0.14 + harm * 0.18) * Math.exp(-t / 0.32);
        sum += (body + tine) / notes.length;
      }
      const tremL = 0.72 + 0.28 * Math.sin(twoPi * (arch === 4 ? 1.8 : 4.2) * t);
      const tremR = 0.72 + 0.28 * Math.sin(twoPi * (arch === 4 ? 1.8 : 4.2) * t + Math.PI);
      const drv = arch === 2 ? Math.max(0.52, drive) : drive * 0.55;
      let sL = softClip(sum * tremL, drv);
      let sR = softClip(sum * tremR, drv);
      if (arch === 4) {
        if (i % 16 === 0) phNotch.setNotch(520 + 950 * (0.5 + 0.5 * Math.sin(twoPi * 0.75 * t)), 1.8);
        sL = phNotch.tick(sL);
      }
      const atk = t < 0.002 ? t / 0.002 : 1;
      L[i] = sL * atk; R[i] = sR * atk;
    }
    roomWet = arch === 1 || arch === 4 ? 0.28 : 0.16;
    roomSize = 1.15;
  } else if (type === "marimba" || type === "vibraphone") {
    const isVib = type === "vibraphone";
    let arch = pickArch(5);
    if (has(["xylophone", "dur", "brillant", "cristal", "celeste", "pop"])) arch = 1;
    else if (has(["grave", "sombre", "africain", "dark", "lo-fi", "nocturne"])) arch = 2;
    else if (has(["archet", "bow", "ethere", "mystique", "reve"])) arch = 3;
    else if (has(["court", "sec", "percussif", "punch"])) arch = 4;
    else arch = 0;

    const f0 = noteHz(isVib ? 3 : 2);
    // Real marimba & vibraphone bars have 1 : 4 : 10 harmonic tuning!
    const partials = isVib ? [1.0, 4.0, 9.86] : [1.0, 3.98, 9.2];
    const pAmps = isVib ? [0.85, 0.28, 0.12] : [0.88, 0.32 + click * 0.22, 0.14];
    const pDecs = isVib ? [1.25, 0.42, 0.18] : [0.46, 0.12, 0.04];
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      let sum = 0;
      for (let k = 0; k < partials.length; k++) {
        sum += Math.sin(twoPi * f0 * partials[k] * t) * pAmps[k] * Math.exp(-t / Math.max(0.02, bodySec * pDecs[k] * (arch === 4 ? 0.55 : 1.0)));
      }
      const mallet = t < 0.01 && arch !== 3
        ? Math.exp(-t / (arch === 1 ? 0.0014 : 0.0028)) * (rng.bi() * 0.45 + Math.sin(twoPi * (isVib ? 1900 : 1200) * t) * 0.55) * (0.35 + click * 0.55)
        : 0;
      const motor = isVib ? (0.76 + 0.24 * Math.sin(twoPi * (arch === 2 ? 2.6 : 5.4) * t)) : 1.0;
      const atk = isVib && arch === 3 ? (t < 0.18 ? 0.5 - 0.5 * Math.cos((Math.PI * t) / 0.18) : 1) : (t < 0.001 ? t / 0.001 : 1);
      const s = softClip((sum * motor + mallet) * atk, drive * 0.3);
      L[i] = s; R[i] = s * (isVib ? (0.85 + 0.15 * Math.cos(twoPi * 4.2 * t)) : 1.0);
    }
    roomWet = isVib ? 0.3 : 0.16;
    roomSize = isVib ? 1.4 : 0.85;
  } else if (type === "vocal_chop") {
    // 7 archetypes (6 human + vocoder only when explicitly requested):
    // 0=angelic mixed choir, 1=trap/rnb solo glide, 2=dark cathedral choir,
    // 3=sliced phrase vocal chop, 4=warm soul/gospel, 5=whisper/intimate breath, 6=vocoder robot
    let arch = pickArch(6); // default random avoids robot unless prompted
    if (has(["robot", "vocoder", "cyber", "android", "talkbox"])) arch = 6;
    else if (has(["whisper", "chuchot", "souffle", "breath", "asmr", "intime"])) arch = 5;
    else if (has(["chop", "stutter", "glitch", "edm", "house", "slice", "cut", "pop"])) arch = 3;
    else if (has(["trap", "rnb", "drill", "bend", "glide", "slide", "falsetto"])) arch = 1;
    else if (has(["cathedrale", "uuh", "sombre", "dark", "grave", "cinema", "gothic", "epic"])) arch = 2;
    else if (has(["soul", "gospel", "warm", "chaud", "lofi", "lo-fi", "doux"])) arch = 4;
    else if (has(["aah", "angel", "choeur", "choir", "lumineu", "celeste", "lush", "ethere"])) arch = 0;

    // Register & formant tract length scaling (real human vocal tract acoustics!)
    let formantScale = 1.0;
    let baseOct = arch === 2 ? 2.0 : arch === 1 || arch === 3 ? 3.15 : 2.75;
    if (has(["enfant", "child", "chipmunk"])) {
      formantScale = 1.28;
      baseOct = 3.65;
    } else if (has(["femme", "soprano", "female", "girl", "diva", "angel", "celeste"])) {
      formantScale = 1.15;
      baseOct = Math.max(baseOct, 3.1);
    } else if (has(["homme", "baryton", "male", "bass", "grave", "dark", "sombre", "cathedrale"])) {
      formantScale = 0.85;
      baseOct = Math.min(baseOct, 2.25);
    }
    const f0 = clamp(noteHz(baseOct), 110, 680);

    // Human vowel table: [F0_chest/nasal, F1, F2, F3, F4_singerAir, Qscale]
    const VOWELS: Record<string, [number, number, number, number, number, number]> = {
      aah: [275, 760, 1220, 2580, 3350, 1.0],
      eh:  [265, 530, 1840, 2540, 3320, 1.05],
      ee:  [255, 310, 2260, 3020, 3550, 1.1],
      oh:  [275, 490,  890, 2480, 3260, 1.0],
      ooh: [260, 350,  710, 2380, 3150, 0.95],
      uuh: [260, 410, 1080, 2420, 3220, 0.95],
    };

    const pickVowel = (vKey: string) => VOWELS[vKey] || VOWELS.aah;
    const hasTok = (toks: string[]) => toks.some((tk) => new RegExp(`(^|[^a-z])${tk}([^a-z]|$)`).test(q));
    let vStartKey = "aah", vEndKey = "oh";
    if (hasTok(["aah", "ah", "aaa"])) { vStartKey = "aah"; vEndKey = "oh"; }
    else if (hasTok(["eeh", "eh", "eee"])) { vStartKey = "eh"; vEndKey = "aah"; }
    else if (hasTok(["iih", "ii", "iii", "ee"])) { vStartKey = "ee"; vEndKey = "eh"; }
    else if (hasTok(["ooh", "ou", "ooo"])) { vStartKey = "ooh"; vEndKey = "aah"; }
    else if (hasTok(["uuh", "uu", "uuu"])) { vStartKey = "uuh"; vEndKey = "ooh"; }
    else if (hasTok(["oh", "oo"])) { vStartKey = "oh"; vEndKey = "uuh"; }
    else if (arch === 0) { vStartKey = "ooh"; vEndKey = "aah"; }
    else if (arch === 1) { vStartKey = "ooh"; vEndKey = "aah"; }
    else if (arch === 2) { vStartKey = "uuh"; vEndKey = "ooh"; }
    else if (arch === 3) { vStartKey = "eh";  vEndKey = "oh"; }
    else if (arch === 4) { vStartKey = "oh";  vEndKey = "aah"; }
    else if (arch === 5) { vStartKey = "aah"; vEndKey = "eh"; }

    // Rosenberg glottal pulse wave (smooth rounded opening + gentle closing edge — zero harsh saw buzz!)
    const glottalPulse = (u: number, openR: number, closeR: number): number => {
      if (u < openR) {
        return 0.5 * (1 - Math.cos((Math.PI * u) / Math.max(0.05, openR)));
      }
      if (u < openR + closeR) {
        return Math.cos((Math.PI * 0.5 * (u - openR)) / Math.max(0.05, closeR));
      }
      return 0;
    };

    interface ChoirVoice {
      ratio: number;
      pan: number;
      delaySec: number;
      vibRate: number;
      vibDelay: number;
      vibDepth: number;
      phase: number;
      driftPh: number;
      openR: number;
      closeR: number;
      breathAmt: number;
      fScale: number;
      prevPulse: number;
    }

    const voices: ChoirVoice[] = [];
    if (arch === 0) {
      // 6-voice staggered mixed angelic choir
      const spec = [
        [1.0, -0.78, 0.0, 4.7, 0.14],
        [1.004, 0.72, 0.022, 5.3, 0.16],
        [1.189, -0.42, 0.036, 5.0, 0.12],
        [1.498, 0.44, 0.052, 5.6, 0.18],
        [0.5, -0.18, 0.015, 4.4, 0.17],
        [2.0, 0.16, 0.044, 5.8, 0.15],
      ];
      for (const [r, pan, dSec, vr, vd] of spec) {
        voices.push({
          ratio: r, pan, delaySec: dSec + rng.uni() * 0.016,
          vibRate: vr + rng.bi() * 0.25, vibDelay: vd, vibDepth: 0.0085 + harm * 0.005,
          phase: rng.uni(), driftPh: rng.uni() * twoPi,
          openR: 0.46 + rng.uni() * 0.07, closeR: 0.18 + rng.uni() * 0.05,
          breathAmt: 0.14 + click * 0.12, fScale: formantScale * (0.96 + rng.uni() * 0.08),
          prevPulse: 0,
        });
      }
    } else if (arch === 2) {
      // 5-voice dark cathedral minor choir
      const spec = [
        [0.5, -0.68, 0.0, 4.3, 0.16],
        [1.0, 0.65, 0.026, 4.8, 0.18],
        [1.189, -0.34, 0.048, 5.1, 0.15],
        [1.498, 0.32, 0.038, 4.5, 0.17],
        [0.996, 0.0, 0.012, 4.9, 0.14],
      ];
      for (const [r, pan, dSec, vr, vd] of spec) {
        voices.push({
          ratio: r, pan, delaySec: dSec + rng.uni() * 0.018,
          vibRate: vr, vibDelay: vd, vibDepth: 0.007,
          phase: rng.uni(), driftPh: rng.uni() * twoPi,
          openR: 0.52 + rng.uni() * 0.05, closeR: 0.2 + rng.uni() * 0.04,
          breathAmt: 0.16 + click * 0.1, fScale: formantScale * (0.95 + rng.uni() * 0.07),
          prevPulse: 0,
        });
      }
    } else if (arch === 4) {
      // Soulful lead + soft warm 3rd harmony
      const spec = [
        [1.0, -0.14, 0.0, 5.2, 0.12],
        [1.003, 0.24, 0.014, 5.5, 0.15],
        [1.189, 0.52, 0.028, 4.9, 0.16],
      ];
      for (const [r, pan, dSec, vr, vd] of spec) {
        voices.push({
          ratio: r, pan, delaySec: dSec,
          vibRate: vr, vibDelay: vd, vibDepth: 0.011,
          phase: rng.uni(), driftPh: rng.uni() * twoPi,
          openR: 0.44 + rng.uni() * 0.05, closeR: 0.16 + rng.uni() * 0.04,
          breathAmt: 0.18 + click * 0.12, fScale: formantScale * (0.98 + rng.uni() * 0.04),
          prevPulse: 0,
        });
      }
    } else {
      // Expressive double-tracked human solo (trap glide, sliced chop, whisper, or vocoder)
      const count = arch === 5 ? 2 : 3;
      const pans = count === 2 ? [-0.42, 0.42] : [0.0, -0.35, 0.35];
      const dets = count === 2 ? [1.0, 1.002] : [1.0, 0.9965, 1.0035];
      for (let k = 0; k < count; k++) {
        voices.push({
          ratio: dets[k], pan: pans[k], delaySec: k * 0.008,
          vibRate: 5.0 + k * 0.35, vibDelay: 0.12, vibDepth: arch === 1 ? 0.01 : 0.0075,
          phase: k * 0.27, driftPh: rng.uni() * twoPi,
          openR: arch === 5 ? 0.58 : 0.45, closeR: arch === 5 ? 0.26 : 0.17,
          breathAmt: arch === 5 ? 0.92 : arch === 1 ? 0.24 : 0.18,
          fScale: formantScale * (0.99 + k * 0.012),
          prevPulse: 0,
        });
      }
    }

    // Sliced phrase chop sequence (musical pitched syllables, NOT harsh synth gating!)
    const chopSeq = [
      { sem: 0,  v: "aah" },
      { sem: 3,  v: "eh"  },
      { sem: 7,  v: "ooh" },
      { sem: 5,  v: "oh"  },
      { sem: 12, v: "ee"  },
    ];
    const numSlices = arch === 3 ? clamp(Math.round(durationSec * 4.2), 3, 5) : 1;
    if (arch === 3) handledStutterInternally = true;

    // 5 resonant vocal formants per stereo bus (chest/nasal + F1 + F2 + F3 + singer air F4)
    const f0L = new Biquad(sr); const f0R = new Biquad(sr);
    const f1L = new Biquad(sr); const f1R = new Biquad(sr);
    const f2L = new Biquad(sr); const f2R = new Biquad(sr);
    const f3L = new Biquad(sr); const f3R = new Biquad(sr);
    const f4L = new Biquad(sr); const f4R = new Biquad(sr);
    const breathHp = new Biquad(sr); breathHp.setHP(1100, 0.7);
    const chestLp = new Biquad(sr); chestLp.setLP(480, 0.8);

    let pink = 0;
    const vStart = pickVowel(vStartKey);
    const vEnd = pickVowel(vEndKey);

    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);

      // Slice timing & vowel morph
      const sliceLen = durationSec / numSlices;
      const sliceIdx = arch === 3 ? Math.min(numSlices - 1, Math.floor(t / sliceLen)) : 0;
      const sliceU = arch === 3 ? ((t - sliceIdx * sliceLen) / Math.max(0.02, sliceLen)) : u;
      const slicePitch = arch === 3 ? Math.pow(2, chopSeq[sliceIdx % chopSeq.length].sem / 12) : 1.0;

      // Dynamic diphthong morph
      const morphU = clamp(Math.pow(u, 0.85), 0, 1);
      const curVA = arch === 3 ? pickVowel(chopSeq[sliceIdx % chopSeq.length].v) : vStart;
      const curVB = arch === 3 ? pickVowel(chopSeq[(sliceIdx + 1) % chopSeq.length].v) : vEnd;
      const morphMix = arch === 3 ? sliceU * 0.45 : morphU;

      if (i % 16 === 0) {
        const qMul = (arch === 5 ? 0.82 : 1.0) * (curVA[5] * (1 - morphMix) + curVB[5] * morphMix);
        const Fn = clamp((curVA[0] * (1 - morphMix) + curVB[0] * morphMix) * formantScale, 150, 420);
        const F1 = clamp((curVA[1] * (1 - morphMix) + curVB[1] * morphMix) * formantScale, 240, 1150);
        const F2 = clamp((curVA[2] * (1 - morphMix) + curVB[2] * morphMix) * formantScale, 580, 2900);
        const F3 = clamp((curVA[3] * (1 - morphMix) + curVB[3] * morphMix) * formantScale, 1900, 3900);
        const F4 = clamp((curVA[4] * (1 - morphMix) + curVB[4] * morphMix) * formantScale, 2700, 4600);
        f0L.setBP(Fn, 3.6); f0R.setBP(Fn * 1.02, 3.6);
        f1L.setBP(F1, 6.8 * qMul); f1R.setBP(F1 * 1.025, 6.8 * qMul);
        f2L.setBP(F2, 8.2 * qMul); f2R.setBP(F2 * 0.975, 8.2 * qMul);
        f3L.setBP(F3, 9.8 * qMul); f3R.setBP(F3 * 1.02, 9.8 * qMul);
        f4L.setBP(F4, 7.2); f4R.setBP(F4 * 0.985, 7.2);
      }

      // Expressive vocal scoop / bend / soul melisma
      let pitchEnv = slicePitch;
      if (arch === 1) {
        // Trap/R&B upward scoop + subtle emotional fall near end
        pitchEnv *= (1 - 0.14 * Math.exp(-t / 0.055) - 0.07 * Math.pow(u, 2.6));
      } else if (arch === 4) {
        // Warm soul turn
        pitchEnv *= (1 - 0.06 * Math.exp(-t / 0.045) + 0.025 * Math.exp(-Math.pow((u - 0.35) / 0.09, 2)));
      } else if (arch === 3) {
        // Quick lively vocal slide into each slice
        pitchEnv *= (1 - 0.08 * Math.exp(-(sliceU * sliceLen) / 0.022));
      } else {
        pitchEnv *= (1 - 0.022 * Math.exp(-t / 0.06));
      }

      // Pink-ish aspirated breath noise
      pink = pink * 0.86 + rng.bi() * 0.14;
      const aspRaw = breathHp.tick(rng.bi()) * 0.65 + pink * 0.45;
      // Soft h-/s- human onset puff at note or slice start
      const onsetDt = arch === 3 ? (sliceU * sliceLen) : t;
      const puff = onsetDt < 0.065 ? aspRaw * Math.exp(-onsetDt / 0.022) * (0.38 + click * 0.38) : 0;

      let glotL = 0, glotR = 0, airL = 0, airR = 0;
      const vWeight = 1 / Math.sqrt(voices.length);
      for (let k = 0; k < voices.length; k++) {
        const v = voices[k];
        const vt = t - v.delaySec;
        if (vt < 0) continue;
        const vAtk = arch === 0 || arch === 2 ? Math.min(1, vt / 0.13) : arch === 5 ? Math.min(1, vt / 0.08) : Math.min(1, vt / 0.024);
        const vibOn = vt > v.vibDelay ? Math.min(1, (vt - v.vibDelay) / 0.18) : 0;
        // Organic slow pitch drift (jitter) + subtle amplitude shimmer
        const drift = 1 + 0.0028 * Math.sin(v.driftPh + twoPi * 0.85 * vt) + 0.0014 * Math.sin(v.driftPh * 1.7 + twoPi * 2.3 * vt);
        const vib = 1 + vibOn * v.vibDepth * Math.sin(twoPi * v.vibRate * vt + k * 0.9);
        const shimmer = 1 + 0.045 * Math.sin(twoPi * (3.7 + k * 0.7) * vt + v.driftPh);
        v.phase += (f0 * v.ratio * pitchEnv * drift * vib) / sr;
        if (v.phase >= 1) v.phase -= 1;

        // Smooth Rosenberg glottal pulse + slight DC-removed derivative warmth
        const rawPulse = glottalPulse(v.phase, v.openR, v.closeR) - 0.32;
        const glot = rawPulse * 0.78 + (rawPulse - v.prevPulse) * 1.85;
        v.prevPulse = rawPulse;
        const voiced = arch === 5 ? glot * 0.22 : glot;
        const breath = aspRaw * v.breathAmt * (arch === 5 ? 1.35 : 0.72);
        const gain = vAtk * shimmer * vWeight;
        const panL = Math.cos(((v.pan + 1) * 0.5) * Math.PI * 0.5);
        const panR = Math.sin(((v.pan + 1) * 0.5) * Math.PI * 0.5);
        glotL += voiced * gain * panL;
        glotR += voiced * gain * panR;
        airL += breath * gain * panL;
        airR += breath * gain * panR;
      }

      if (arch === 6) {
        // Explicit channel-vocoder mode ONLY when user asks for robot/vocoder
        const ring = Math.sin(twoPi * 118 * t);
        glotL *= 0.62 + 0.55 * ring;
        glotR *= 0.62 + 0.55 * ring;
      }

      const exL = glotL + airL * 0.55 + puff * 0.48;
      const exR = glotR + airR * 0.55 + puff * 0.48;
      const chest = chestLp.tick((glotL + glotR) * 0.5) * (arch === 5 ? 0.12 : 0.55);

      const outL =
        f0L.tick(exL) * 0.72 +
        f1L.tick(exL) * 1.35 +
        f2L.tick(exL + airL * 0.35) * 1.05 +
        f3L.tick(exL + airL * 0.45) * 0.58 +
        f4L.tick(exL + airL * 0.65) * 0.34 +
        chest * 0.48;
      const outR =
        f0R.tick(exR) * 0.72 +
        f1R.tick(exR) * 1.35 +
        f2R.tick(exR + airR * 0.35) * 1.05 +
        f3R.tick(exR + airR * 0.45) * 0.58 +
        f4R.tick(exR + airR * 0.65) * 0.34 +
        chest * 0.48;

      // Smooth cosine syllable micro-fades for sliced chops (no harsh clicking gate!)
      let env = 1.0;
      if (arch === 3) {
        const sDur = sliceLen;
        const sT = sliceU * sDur;
        const sFadeIn = Math.min(0.012, sDur * 0.16);
        const sFadeOut = Math.min(0.024, sDur * 0.24);
        const sEnv = sT < sFadeIn ? 0.5 - 0.5 * Math.cos((Math.PI * sT) / sFadeIn)
          : sT > sDur - sFadeOut ? 0.5 + 0.5 * Math.cos((Math.PI * (sT - (sDur - sFadeOut))) / sFadeOut)
          : 1;
        env = sEnv * (u > 0.9 ? (1 - u) / 0.1 : 1);
      } else {
        const atkT = arch === 0 || arch === 2 ? 0.11 : arch === 5 ? 0.08 : 0.032;
        const atk = t < atkT ? 0.5 - 0.5 * Math.cos((Math.PI * t) / atkT) : 1;
        const rel = u > 0.74 ? Math.pow((1 - u) / 0.26, 0.85) : 1;
        env = atk * rel;
      }

      L[i] = softClip(outL * env * 1.65, drive * 0.28);
      R[i] = softClip(outR * env * 1.65, drive * 0.28);
    }

    roomWet = arch === 0 || arch === 2 ? 0.48 : arch === 5 ? 0.22 : arch === 3 ? 0.24 : 0.34;
    roomSize = arch === 2 ? 1.95 : arch === 0 ? 1.55 : 1.15;
  } else if (type === "downlifter") {
    // 5 archetypes: 0=air whoosh fall, 1=sub glide drop, 2=sci-fi laser FM, 3=cymbal shimmer fall, 4=industrial brake
    let arch = pickArch(5);
    if (has(["sub", "glide", "basse", "trap"])) arch = 1;
    else if (has(["laser", "scifi", "sci-fi", "fm", "metal", "edm"])) arch = 2;
    else if (has(["cymbale", "shimmer", "lumineu", "wash", "brillant"])) arch = 3;
    else if (has(["indus", "sature", "sombre", "freinage", "lourd", "techno"])) arch = 4;
    else arch = 0;

    const bpL = new Biquad(sr); const bpR = new Biquad(sr);
    let ph = 0, phM = 0;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const inv = 1 - u;
      const hz = Math.max(30, (arch === 1 ? 160 : arch === 2 ? 1400 : 480) * Math.pow(0.06, Math.pow(u, 0.72)));
      ph += (twoPi * hz) / sr;
      phM += (twoPi * hz * 1.618) / sr;
      let sL = 0, sR = 0;
      if (i % 16 === 0) {
        const fc = clamp(180 + 7200 * Math.pow(inv, 1.8), 110, sr * 0.42);
        bpL.setBP(fc, 1.8 + punchNorm * 2.2);
        bpR.setBP(fc * 1.07, 1.8 + punchNorm * 2.2);
      }
      if (arch === 1) {
        sL = Math.sin(ph) + 0.32 * Math.sin(ph * 2); sR = sL;
      } else if (arch === 2) {
        sL = Math.sin(ph + Math.sin(phM) * (3.2 * inv)) * 0.8 + rng.bi() * 0.12;
        sR = Math.sin(ph * 1.01 + Math.sin(phM) * (3.2 * inv)) * 0.8 + rng.bi() * 0.12;
      } else if (arch === 3) {
        sL = bpL.tick(rng.bi()) * 1.4 + Math.sin(ph * 3.1) * 0.25;
        sR = bpR.tick(rng.bi()) * 1.4 + Math.sin(ph * 3.13) * 0.25;
      } else if (arch === 4) {
        sL = softClip((Math.sin(ph) + bpL.tick(rng.bi()) * 0.9) * 1.6, Math.max(0.55, drive));
        sR = softClip((Math.sin(ph * 1.005) + bpR.tick(rng.bi()) * 0.9) * 1.6, Math.max(0.55, drive));
      } else {
        sL = bpL.tick(rng.bi()) * 1.6 + Math.sin(ph * 0.5) * 0.32;
        sR = bpR.tick(rng.bi()) * 1.6 + Math.sin(ph * 0.5) * 0.32;
      }
      const env = (t < 0.01 ? t / 0.01 : 1) * Math.pow(inv, 0.85);
      L[i] = sL * env; R[i] = sR * env;
    }
    roomWet = 0.26; roomSize = 1.4;
  } else if (type === "impact") {
    // 5 archetypes: 0=cinematic boom hall, 1=anvil metallic, 2=explosion debris, 3=club slam punch, 4=glass+sub hybrid
    let arch = pickArch(5);
    if (has(["anvil", "metal", "metallique", "indus", "enclume"])) arch = 1;
    else if (has(["explosion", "feu", "fire", "debris", "action"])) arch = 2;
    else if (has(["punch", "slam", "court", "club", "compresse"])) arch = 3;
    else if (has(["glass", "verre", "cristal", "etincel", "hybrid"])) arch = 4;
    else arch = 0;

    let ph = 0;
    const lp = new Biquad(sr); lp.setLP(arch === 2 ? 920 : 1850, 0.9);
    const ratios = [1, 1.41, 1.89, 2.53, 3.21, 4.14];
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const hz = Math.max(28, 34 + (145 * Math.exp(-t / 0.095)));
      ph += (twoPi * hz) / sr;
      const boom = Math.sin(ph) * Math.exp(-t / (arch === 3 ? 0.24 : 0.78));
      const debris = lp.tick(rng.bi()) * Math.exp(-t / (arch === 2 ? 0.65 : 0.32)) * (arch === 2 ? 1.4 : 0.75);
      let clang = 0;
      if (arch === 1 || arch === 4) {
        const bm = arch === 4 ? 1240 : 410;
        for (const r of ratios) clang += Math.sin(twoPi * bm * r * t) * Math.exp(-t / (arch === 4 ? 0.35 : 0.55));
        clang *= (0.14 + click * 0.14);
      }
      const s = softClip((boom * 0.95 + debris + clang) * (t < 0.001 ? t / 0.001 : 1), Math.max(arch === 3 ? 0.65 : 0.35, drive));
      L[i] = s; R[i] = s * 0.98 + debris * 0.18 * (vA >= 0 ? 1 : -1) + clang * 0.18 * Math.sin(twoPi * 3.1 * t);
    }
    roomWet = arch === 0 ? 0.55 : arch === 3 ? 0.14 : 0.36;
    roomSize = arch === 0 ? 2.1 : 1.4;
  } else if (type === "sub_drop") {
    let arch = pickArch(4);
    if (has(["sature", "gritty", "disto", "dubstep"])) arch = 1;
    else if (has(["rapide", "court", "sec", "trap"])) arch = 2;
    else if (has(["trembl", "earthquake", "seisme", "infra"])) arch = 3;
    else arch = 0;
    let ph = 0;
    const startF = arch === 2 ? 145 : 108;
    const endF = Math.min(36, fSub);
    const tau = arch === 2 ? 0.24 : 0.62;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const quake = arch === 3 ? 1 + 0.12 * Math.sin(twoPi * 8.5 * t) : 1;
      const hz = (endF + (startF - endF) * Math.exp(-t / tau)) * quake;
      ph += (twoPi * Math.max(22, hz)) / sr;
      let s = Math.sin(ph) + Math.sin(ph * 2) * (arch === 1 ? 0.45 : harm * 0.22);
      s = softClip(s, arch === 1 ? Math.max(0.65, drive) : drive * 0.4);
      const env = (t < 0.004 ? t / 0.004 : 1) * Math.pow(1 - u, 0.55);
      L[i] = s * env; R[i] = s * env;
    }
  } else if (type === "whoosh") {
    // 5 archetypes: 0=wind stereo sweep, 1=deep fire, 2=metallic sci-fi swish, 3=massive sub air, 4=fast paper snap
    let arch = pickArch(5);
    if (has(["feu", "fire", "chaud", "flame", "profond"])) arch = 1;
    else if (has(["metal", "scifi", "sci-fi", "futur", "swish", "aigu"])) arch = 2;
    else if (has(["sub", "grave", "massif", "sombre", "lourd"])) arch = 3;
    else if (has(["papier", "paper", "rapide", "court", "sec", "snap"])) arch = 4;
    else arch = 0;

    const dirRL = has(["droite gauche", "right to left", "r->l"]) || (!has(["gauche droite", "left to right", "l->r"]) && vA < 0);
    const bpL = new Biquad(sr); const bpR = new Biquad(sr);
    let ph = 0;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const bell = Math.sin(Math.PI * Math.pow(u, arch === 4 ? 0.72 : 1.08));
      const panU = dirRL ? 1 - u : u;
      if (i % 16 === 0) {
        const fc = arch === 3 ? 90 + bell * 620 : arch === 1 ? 180 + bell * 1600 : arch === 2 ? 680 + bell * 6200 : 280 + bell * 4400;
        const qRes = arch === 2 ? 4.2 : 1.6 + punchNorm * 2.4;
        bpL.setBP(fc, qRes);
        bpR.setBP(fc * 1.12, qRes);
      }
      const wL = rng.bi(), wR = rng.bi();
      ph += (twoPi * (arch === 2 ? 240 + bell * 980 : 58 + bell * 120)) / sr;
      const tone = Math.sin(ph) * (arch === 3 ? 0.55 : arch === 2 ? 0.28 : 0.14);
      const sL = (bpL.tick(wL) * 1.8 + tone) * bell * Math.cos(panU * Math.PI * 0.48);
      const sR = (bpR.tick(wR) * 1.8 + tone) * bell * Math.sin(panU * Math.PI * 0.48 + 0.04);
      L[i] = softClip(sL, drive * 0.55);
      R[i] = softClip(sR, drive * 0.55);
    }
    roomWet = 0.22; roomSize = 1.25;
  } else if (type === "braam") {
    // 5 archetypes: 0=cinema epic brass, 1=horror dissonant, 2=analog clean fifth, 3=industrial brutal, 4=synthwave wide
    let arch = pickArch(5);
    if (has(["horreur", "horror", "disson", "metal", "tendu", "effray"])) arch = 1;
    else if (has(["propre", "clean", "analog", "noble", "quinte"])) arch = 2;
    else if (has(["indus", "brutal", "disto", "rugis", "enorme", "agressif"])) arch = 3;
    else if (has(["synthwave", "retro", "80s", "brillant", "large"])) arch = 4;
    else arch = 0;

    const ratios = arch === 1 ? [0.5, 0.531, 0.707, 1.0, 1.06] : arch === 2 ? [0.5, 1.0, 1.498, 2.0] : [0.5, 0.504, 0.749, 1.003, 1.498];
    const ph = ratios.map(() => 0);
    const lpL = new Biquad(sr); const lpR = new Biquad(sr);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const scoop = 1 - 0.055 * Math.exp(-t / 0.14);
      let sL = 0, sR = 0;
      for (let k = 0; k < ratios.length; k++) {
        const hz = fSub * 1.0 * ratios[k] * scoop;
        ph[k] += hz / sr; if (ph[k] >= 1) ph[k] -= 1;
        const saw = 2 * ph[k] - 1;
        if (k % 2 === 0) sL += saw; else sR += saw;
      }
      const mixL = sL * 0.65 + sR * 0.35;
      const mixR = sR * 0.65 + sL * 0.35;
      const swell = Math.min(1, t / 0.085) * Math.exp(-t / Math.max(0.45, bodySec * 1.35));
      if (i % 16 === 0) {
        const fc = clamp(240 + swell * (arch === 4 ? 4200 : arch === 2 ? 1850 : 2800), 120, 9000);
        lpL.setLP(fc, 1.6); lpR.setLP(fc * 1.05, 1.6);
      }
      const drv = arch === 3 ? Math.max(0.78, drive) : Math.max(0.38, drive);
      L[i] = softClip(lpL.tick(mixL), drv) * swell;
      R[i] = softClip(lpR.tick(mixR), drv) * swell;
      if (u > 0.9) { const f = (1 - u) / 0.1; L[i] *= f; R[i] *= f; }
    }
    roomWet = 0.42; roomSize = 1.95;
  } else if (type === "glitch") {
    // 5 archetypes: 0=bitcrush stutter, 1=granular sci-fi bleeps, 2=vinyl skip, 3=FM alien morph, 4=dubstep micro-loop
    let arch = pickArch(5);
    if (has(["granul", "scifi", "sci-fi", "bip", "bleep", "aleat"])) arch = 1;
    else if (has(["vinyl", "vinyle", "skip", "craque", "casse"])) arch = 2;
    else if (has(["alien", "fm", "morph", "metal"])) arch = 3;
    else if (has(["basse", "dubstep", "boucle", "loop", "agressif"])) arch = 4;
    else arch = 0;

    let curFreq = 220, curPan = 0, segRem = 0, hold = 0, holdCnt = 0, ph = 0, mode = 0;
    for (let i = 0; i < n; i++) {
      if (segRem <= 0) {
        segRem = Math.floor(sr * (0.012 + rng.uni() * (arch === 1 ? 0.048 : 0.085)));
        curFreq = arch === 4 ? fSub * (1 + Math.floor(rng.uni() * 4)) : 120 + rng.uni() * 2800;
        curPan = rng.bi() * 0.88;
        mode = Math.floor(rng.uni() * 4);
      }
      segRem--;
      ph += (twoPi * curFreq) / sr;
      let raw = 0;
      if (arch === 2) {
        raw = mode === 0 ? (rng.uni() < 0.05 ? rng.bi() : 0) : Math.sin(ph) * 0.35 + rng.bi() * 0.2;
      } else if (arch === 3) {
        raw = Math.sin(ph + Math.sin(ph * (1.7 + mode * 0.8)) * (2.5 + click * 3.0));
      } else {
        raw = mode === 0 ? Math.sin(ph) : mode === 1 ? (Math.sin(ph) >= 0 ? 0.9 : -0.9) : mode === 2 ? rng.bi() : 0;
      }
      // Sample-and-hold bitcrush
      const crushN = arch === 0 ? Math.max(2, Math.round(4 + (1 - click) * 14)) : arch === 1 ? 2 : 6;
      if (holdCnt <= 0) { hold = Math.round(raw * 6) / 6; holdCnt = crushN; }
      holdCnt--;
      const s = softClip(hold, Math.max(0.25, drive));
      L[i] = s * (1 - curPan * 0.5);
      R[i] = s * (1 + curPan * 0.5);
    }
  } else if (type === "laser") {
    let arch = pickArch(5);
    if (has(["retro", "arcade", "8bit", "8-bit", "pew", "square"])) arch = 1;
    else if (has(["fm", "cyber", "metal", "agressif"])) arch = 2;
    else if (has(["montant", "reverse", "plasma", "up"])) arch = 3;
    else if (has(["triple", "rafale", "burst", "eco", "echo"])) arch = 4;
    else arch = 0;

    let ph = 0, phM = 0;
    const shots = arch === 4 ? [0, 0.32, 0.64] : [0];
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      let s = 0;
      for (const st of shots) {
        const lu = (u - st) / (arch === 4 ? 0.32 : 1.0);
        if (lu < 0 || lu > 1) continue;
        const pCurve = arch === 3 ? Math.pow(lu, 0.55) : 1 - Math.pow(lu, 0.38);
        const hz = (arch === 1 ? 180 : 95) + pCurve * (arch === 2 ? 4200 : 2800 + click * 1400);
        ph += (twoPi * hz) / sr;
        phM += (twoPi * hz * 1.9) / sr;
        const w = arch === 1 ? (Math.sin(ph) >= 0 ? 0.85 : -0.85) : arch === 2 ? Math.sin(ph + Math.sin(phM) * 2.8) : Math.sin(ph) * 0.72 + Math.sin(ph * 2) * 0.28;
        s += w * Math.sin(Math.PI * Math.min(1, lu));
      }
      L[i] = softClip(s, drive * 0.6);
      R[i] = softClip(s * 0.94, drive * 0.6);
    }
    roomWet = 0.16;
  } else if (type === "tape_stop") {
    let arch = pickArch(4);
    if (has(["cassette", "lofi", "lo-fi", "flutter", "usure"])) arch = 2;
    else if (has(["brutal", "glitch", "coupure", "sec"])) arch = 3;
    else if (has(["rapide", "court", "trap"])) arch = 1;
    else arch = 0;

    const chord = [1.0, 1.189, 1.498, 1.782];
    const ph = chord.map(() => 0);
    const lp = new Biquad(sr);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const speed = Math.max(0.02, Math.pow(1 - u, arch === 1 ? 2.4 : arch === 3 ? 3.5 : 1.55));
      const flutter = arch === 2 ? 1 + 0.015 * Math.sin(twoPi * 12 * t) : 1;
      let sum = 0;
      for (let k = 0; k < chord.length; k++) {
        ph[k] += (fSub * 4 * chord[k] * speed * flutter) / sr;
        if (ph[k] >= 1) ph[k] -= 1;
        sum += (2 * ph[k] - 1) * 0.25;
      }
      if (i % 16 === 0) lp.setLP(clamp(160 + 5200 * speed, 100, 8000), 1.1);
      const hiss = arch === 2 ? rng.bi() * 0.08 * speed : 0;
      const s = softClip(lp.tick(sum) + hiss, Math.max(0.2, drive));
      const env = arch === 3 && u > 0.92 ? 0 : Math.pow(1 - u, 0.35);
      L[i] = s * env; R[i] = s * env * (1 - 0.05 * Math.sin(twoPi * 3.0 * t));
    }
  } else if (type === "vinyl_crackle") {
    let arch = pickArch(4);
    if (has(["use", "gros", "pop", "vieux", "heavy"])) arch = 1;
    else if (has(["subtil", "propre", "doux", "studio"])) arch = 2;
    else if (has(["cassette", "tape", "souffle", "feu", "cheminee"])) arch = 3;
    else arch = 0;

    let pink = 0;
    const lp = new Biquad(sr); lp.setLP(arch === 3 ? 2800 : 5200, 0.7);
    const hp = new Biquad(sr); hp.setHP(1100, 0.7);
    const prob = arch === 1 ? 0.0028 : arch === 2 ? 0.0005 : 0.0014 + click * 0.0018;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const wn = rng.bi();
      pink = pink * 0.92 + wn * 0.08;
      const hiss = lp.tick(pink) * (arch === 3 ? 0.48 : 0.16);
      const popL = rng.uni() < prob ? (rng.bi() * (0.7 + rng.uni() * 0.5)) : 0;
      const popR = rng.uni() < prob ? (rng.bi() * (0.7 + rng.uni() * 0.5)) : 0;
      const fade = Math.min(1, u / 0.06) * Math.min(1, (1 - u) / 0.08);
      L[i] = (hiss + hp.tick(popL) * 0.95) * fade;
      R[i] = (hiss * 0.92 + popR * 0.85) * fade;
    }
  } else if (type === "ambience") {
    let arch = pickArch(5);
    if (has(["foret", "forest", "nuit", "mystere", "vent", "wind"])) arch = 1;
    else if (has(["usine", "indus", "metal", "bourdon", "machine"])) arch = 2;
    else if (has(["cathedrale", "celeste", "lumineu", "choeur", "angel"])) arch = 3;
    else if (has(["ocean", "vague", "wave", "mer", "eau", "water"])) arch = 4;
    else arch = 0;

    const ratios = arch === 3 ? [1, 1.498, 2, 2.52, 3] : arch === 2 ? [0.5, 0.707, 1.0, 1.41] : [0.5, 1.0, 1.189, 1.498];
    const ph = ratios.map(() => 0);
    let pink = 0;
    const lp = new Biquad(sr);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const wave = 0.5 + 0.5 * Math.sin(twoPi * (arch === 4 ? 0.35 : 0.65) * t);
      pink = pink * 0.97 + rng.bi() * 0.03;
      let padL = 0, padR = 0;
      for (let k = 0; k < ratios.length; k++) {
        const drift = 1 + 0.004 * Math.sin(twoPi * (0.2 + k * 0.11) * t + k);
        ph[k] += (twoPi * fSub * 2 * ratios[k] * drift) / sr;
        const w = Math.sin(ph[k]) * 0.28 + Math.sin(ph[k] * 1.004) * 0.14;
        if (k % 2 === 0) padL += w; else padR += w;
      }
      if (i % 32 === 0) lp.setLP(clamp(220 + wave * (arch === 3 ? 2800 : 1200), 120, 6000), 0.9);
      const noiseBed = lp.tick(pink) * (arch === 4 ? 1.8 * wave : arch === 1 ? 1.2 : 0.45);
      const fade = Math.min(1, u / 0.15) * Math.min(1, (1 - u) / 0.18);
      L[i] = (padL * 0.72 + padR * 0.28 + noiseBed) * fade;
      R[i] = (padR * 0.72 + padL * 0.28 + noiseBed * 0.9) * fade;
    }
    roomWet = 0.48; roomSize = 2.0;
  } else if (type === "alarm") {
    let arch = pickArch(5);
    if (has(["rave", "horn", "techno", "club", "agressif"])) arch = 1;
    else if (has(["scifi", "sci-fi", "urgence", "double", "vaisseau"])) arch = 2;
    else if (has(["klaxon", "brouillard", "foghorn", "lointain", "grave"])) arch = 3;
    else if (has(["bip", "beep", "numerique", "cyber", "stacc"])) arch = 4;
    else arch = 0;

    let ph = 0;
    const lp = new Biquad(sr); lp.setLP(arch === 3 ? 1200 : 5400, 1.3);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      let hz = 440;
      let gate = 1;
      if (arch === 0) hz = 520 + 480 * (0.5 + 0.5 * Math.sin(twoPi * 1.1 * t - Math.PI / 2));
      else if (arch === 1) { hz = 620 * Math.pow(1.5, ((t * 4) % 1) < 0.5 ? 0 : 1); gate = ((t * 8) % 1) < 0.65 ? 1 : 0.1; }
      else if (arch === 2) hz = ((t * 3.5) % 1) < 0.5 ? 880 : 622;
      else if (arch === 3) hz = 110 + 18 * Math.sin(twoPi * 0.4 * t);
      else { hz = 1480; gate = ((t * 7.5) % 1) < 0.4 ? 1 : 0; }
      ph += (twoPi * hz) / sr;
      const raw = arch === 1 || arch === 3 ? Math.sin(ph) * 0.5 + (Math.sin(ph) >= 0 ? 0.5 : -0.5) : Math.sin(ph) * 0.72 + Math.sin(ph * 2) * 0.28;
      const s = softClip(lp.tick(raw) * gate, Math.max(arch === 1 ? 0.55 : 0.25, drive));
      const fade = Math.min(1, u / 0.03) * Math.min(1, (1 - u) / 0.08);
      L[i] = s * fade; R[i] = s * fade * (0.94 + 0.06 * Math.sin(twoPi * 3.0 * t));
    }
    roomWet = arch === 3 ? 0.48 : 0.28; roomSize = 1.6;
  } else if (type === "radio_static") {
    let arch = pickArch(4);
    if (has(["talkie", "walkie", "sec", "medium"])) arch = 1;
    else if (has(["morse", "signal", "lointain", "tonalite"])) arch = 2;
    else if (has(["tempete", "electro", "sauvage", "glitch", "court-circuit"])) arch = 3;
    else arch = 0;

    const bp = new Biquad(sr);
    let ph = 0;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      if (i % 64 === 0) {
        const fc = arch === 1 ? 1450 : 420 + 3800 * (0.5 + 0.5 * Math.sin(twoPi * (arch === 3 ? 5.2 : 1.3) * t));
        bp.setBP(fc, arch === 1 ? 2.4 : 4.2);
      }
      const stat = bp.tick(rng.bi()) * 1.4;
      const hetF = 650 + 1850 * Math.sin(twoPi * 0.75 * t);
      ph += (twoPi * (arch === 2 ? 1050 : hetF)) / sr;
      const whistle = Math.sin(ph) * (arch === 2 ? (((t * 6) % 1) < 0.45 ? 0.42 : 0) : 0.16 * (0.5 + 0.5 * Math.sin(twoPi * 2.1 * t)));
      const s = softClip(stat + whistle + rng.bi() * 0.12, Math.max(0.35, drive));
      const fade = Math.min(1, u / 0.02) * Math.min(1, (1 - u) / 0.04);
      L[i] = s * fade; R[i] = (stat * 0.7 - whistle * 0.3 + rng.bi() * 0.15) * fade;
    }
  } else if (type === "camera_shutter") {
    let arch = pickArch(4);
    if (has(["argentique", "vintage", "lourd", "ressort"])) arch = 1;
    else if (has(["polaroid", "moteur", "electrique"])) arch = 2;
    else if (has(["rafale", "burst", "3", "triple"])) arch = 3;
    else arch = 0;

    const clicks = arch === 3 ? [0, 0.085, 0.17] : [0, 0.042];
    const hp = new Biquad(sr); hp.setHP(1650, 1.2);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      let s = 0;
      for (let k = 0; k < clicks.length; k++) {
        const dt = t - clicks[k];
        if (dt < 0) continue;
        s += hp.tick(rng.bi()) * Math.exp(-dt / (arch === 1 ? 0.0085 : 0.0042)) * (k === 0 ? 1.0 : 0.72);
        s += Math.sin(twoPi * (k === 0 ? 2250 : 1480) * dt) * Math.exp(-dt / 0.0028) * 0.65;
        if (arch === 1) s += Math.sin(twoPi * 420 * dt) * Math.exp(-dt / 0.016) * 0.45;
      }
      if (arch === 2 && t > 0.065) {
        s += Math.sin(twoPi * 260 * t) * (0.22 + 0.14 * Math.sin(twoPi * 32 * t)) * Math.exp(-(t - 0.065) / 0.12);
      }
      L[i] = softClip(s, drive * 0.4); R[i] = L[i] * 0.96;
    }
    roomWet = 0.08;
  } else if (type === "heartbeat") {
    let arch = pickArch(4);
    if (has(["rapide", "panique", "horreur", "suspense"])) arch = 1;
    else if (has(["etouffe", "eau", "water", "sombre", "profond"])) arch = 2;
    else if (has(["massif", "trailer", "boom", "cinema"])) arch = 3;
    else arch = 0;

    const gap = arch === 1 ? 0.175 : 0.27;
    const lp = new Biquad(sr); lp.setLP(arch === 2 ? 145 : arch === 3 ? 280 : 210, 0.9);
    let ph1 = 0, ph2 = 0;
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      let s = 0;
      if (t >= 0) {
        const hz1 = 42 + 65 * Math.exp(-t / 0.045);
        ph1 += (twoPi * hz1) / sr;
        s += Math.sin(ph1) * Math.exp(-t / (arch === 3 ? 0.18 : 0.10));
      }
      if (t >= gap) {
        const dt = t - gap;
        const hz2 = 38 + 48 * Math.exp(-dt / 0.038);
        ph2 += (twoPi * hz2) / sr;
        s += Math.sin(ph2) * Math.exp(-dt / (arch === 3 ? 0.26 : 0.14)) * 0.78;
      }
      const out = softClip(lp.tick(s * 1.45), Math.max(arch === 3 ? 0.35 : 0.12, drive));
      L[i] = out; R[i] = out;
    }
    roomWet = arch === 3 ? 0.34 : 0.12; roomSize = 1.4;
  } else if (type === "thunder") {
    let arch = pickArch(4);
    if (has(["lointain", "distant", "doux", "sombre"])) arch = 1;
    else if (has(["tempete", "storm", "epique", "stereo", "vallee"])) arch = 2;
    else if (has(["apocalyp", "massif", "infra", "boom"])) arch = 3;
    else arch = 0;

    const lpL = new Biquad(sr); const lpR = new Biquad(sr);
    let ph = 0;
    const strikes = arch === 2 ? [0.02, 0.42, 0.98] : [0.02];
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      let crack = 0, roll = 0;
      for (const st of strikes) {
        const dt = t - st;
        if (dt < 0) continue;
        if (arch !== 1) crack += rng.bi() * Math.exp(-dt / 0.055) * (arch === 0 ? 1.25 : 0.85);
        roll += Math.exp(-dt / (arch === 3 ? 1.8 : 1.15)) * (0.65 + 0.35 * Math.sin(twoPi * (2.1 + st) * dt + vA));
      }
      if (i % 32 === 0) {
        const fc = clamp(140 + (1 - u) * (arch === 1 ? 260 : 620), 80, 1200);
        lpL.setLP(fc, 1.1); lpR.setLP(fc * 1.12, 1.1);
      }
      ph += (twoPi * (36 + 18 * Math.exp(-t / 0.3))) / sr;
      const sub = Math.sin(ph) * (arch === 3 ? 0.58 : 0.32) * roll;
      const rL = lpL.tick(rng.bi() * roll * 2.2) + crack * 0.65 + sub;
      const rR = lpR.tick(rng.bi() * roll * 2.2) + crack * 0.58 + sub;
      const fade = Math.min(1, (1 - u) / 0.14);
      L[i] = softClip(rL, Math.max(0.28, drive)) * fade;
      R[i] = softClip(rR, Math.max(0.28, drive)) * fade;
    }
    roomWet = 0.45; roomSize = 2.15;
  } else if (type === "rain") {
    let arch = pickArch(5);
    if (has(["lourd", "averse", "heavy", "orage", "dense"])) arch = 1;
    else if (has(["goutte", "drop", "cave", "plink", "cristal", "eau"])) arch = 2;
    else if (has(["fenetre", "window", "vitre", "intime"])) arch = 3;
    else if (has(["lo-fi", "lofi", "chaud", "sommeil", "filtre"])) arch = 4;
    else arch = 0;

    const lpL = new Biquad(sr); const lpR = new Biquad(sr);
    const hp = new Biquad(sr); hp.setHP(arch === 4 ? 320 : 620, 0.7);
    lpL.setLP(arch === 4 ? 2600 : arch === 1 ? 8200 : 5600, 0.7);
    lpR.setLP(arch === 4 ? 2400 : arch === 1 ? 7800 : 5200, 0.7);

    // Stereo water droplet ping resonators
    const drops: { t0: number; hz: number; pan: number; amp: number }[] = [];
    const numDrops = arch === 2 ? 22 : arch === 3 ? 16 : 9;
    for (let d = 0; d < numDrops; d++) {
      drops.push({
        t0: rng.uni() * Math.max(0.2, durationSec - 0.12),
        hz: 720 + rng.uni() * (arch === 2 ? 2200 : 1400),
        pan: rng.bi() * 0.85,
        amp: (arch === 2 ? 0.55 : 0.25) * (0.5 + 0.6 * rng.uni()),
      });
    }
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      const u = t / Math.max(0.05, durationSec);
      const bedAmt = arch === 2 ? 0.18 : arch === 1 ? 0.78 : 0.45;
      let sL = lpL.tick(hp.tick(rng.bi())) * bedAmt;
      let sR = lpR.tick(rng.bi()) * bedAmt;
      for (const dr of drops) {
        const dt = t - dr.t0;
        if (dt >= 0 && dt < 0.085) {
          // Authentic bubble pitch rise!
          const p = Math.sin(twoPi * (dr.hz + 420 * dt * 8) * dt) * Math.exp(-dt / 0.022) * dr.amp;
          sL += p * (1 - dr.pan * 0.5);
          sR += p * (1 + dr.pan * 0.5);
        }
      }
      const fade = Math.min(1, u / 0.08) * Math.min(1, (1 - u) / 0.12);
      L[i] = sL * fade; R[i] = sR * fade;
    }
    roomWet = arch === 2 ? 0.54 : 0.18; roomSize = arch === 2 ? 1.85 : 0.9;
  } else {
    handled = false;
  }

  if (!handled) return null;

  // Apply explicit envelope tightness when prompt specifies "court/staccato/sec"
  if (mods.lengthBias < -0.25 && !mods.reverse) {
    const tightness = clamp(0.24 + (1 + mods.lengthBias) * 0.52, 0.22, 0.8);
    for (let i = 0; i < n; i++) {
      const u = i / Math.max(1, n - 1);
      if (u > tightness) {
        const g = Math.exp(-(u - tightness) / Math.max(0.08, 0.18 * (1 + mods.lengthBias * 0.4)));
        L[i] *= g;
        R[i] *= g;
      }
    }
  }

  // Full stereo prompt-driven post-FX chain (lo-fi, bitcrush, drive, stutter, room, ping-pong echo, M/S width, reverse)
  applyStereoPostFx(L, R, sr, mods, roomWet, roomSize, rng, handledStutterInternally);

  // Master DC + brightness-modulated LPF + warmth low-mid tilt + normalize + click-free fades
  const masterLpL = new Biquad(sr); const masterLpR = new Biquad(sr);
  const dcL = new Biquad(sr); const dcR = new Biquad(sr);
  const warmL = new Biquad(sr); const warmR = new Biquad(sr);
  const brightCut = mods.brightness < -0.1
    ? clamp(580 + (1 + mods.brightness) * 4800, 420, lpHz)
    : mods.brightness > 0.1
    ? clamp(Math.max(lpHz, 8200 + mods.brightness * 6200), 1200, sr * 0.44)
    : clamp(lpHz, 350, sr * 0.43);
  const loFiCut = mods.loFi > 0.08 ? Math.min(brightCut, 4400 - mods.loFi * 1800) : brightCut;
  masterLpL.setLP(clamp(loFiCut, 350, sr * 0.44), mods.brightness < -0.35 ? 0.9 : 0.707);
  masterLpR.setLP(clamp(loFiCut, 350, sr * 0.44), mods.brightness < -0.35 ? 0.9 : 0.707);
  dcL.setHP(24, 0.707); dcR.setHP(24, 0.707);
  warmL.setLP(340, 0.85); warmR.setLP(340, 0.85);
  const airL = new Biquad(sr); const airR = new Biquad(sr);
  airL.setHP(3200, 0.75); airR.setHP(3200, 0.75);
  const warmAmt = mods.warmth * 0.42 + (mods.brightness < -0.1 ? -mods.brightness * 0.25 : 0);
  const airAmt = mods.brightness > 0.1 ? mods.brightness * 0.52 : 0;

  let maxAbs = 0;
  for (let i = 0; i < n; i++) {
    let sL = dcL.tick(L[i]);
    let sR = dcR.tick(R[i]);
    if (warmAmt > 0.02) { sL += warmL.tick(sL) * warmAmt; sR += warmR.tick(sR) * warmAmt; }
    if (airAmt > 0.02) { sL += airL.tick(sL) * airAmt; sR += airR.tick(sR) * airAmt; }
    L[i] = masterLpL.tick(sL);
    R[i] = masterLpR.tick(sR);
    const a = Math.max(Math.abs(L[i]), Math.abs(R[i]));
    if (a > maxAbs) maxAbs = a;
  }
  const norm = maxAbs > 1e-5 ? 0.955 / maxAbs : 1;
  const fadeOutN = Math.min(n, Math.floor(0.01 * sr));
  const fadeInN = Math.min(n, Math.floor(0.002 * sr));
  for (let i = 0; i < n; i++) {
    const rem = n - 1 - i;
    const fOut = rem < fadeOutN ? rem / fadeOutN : 1;
    const fIn = i < fadeInN ? i / fadeInN : 1;
    L[i] *= norm * fOut * fIn;
    R[i] *= norm * fOut * fIn;
  }

  return { left: L, right: R, durationSec };
}
