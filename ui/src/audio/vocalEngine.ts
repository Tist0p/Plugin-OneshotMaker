import type { KickDspParams } from "../types/plugin";

export type VocalLang = "en" | "fr";

interface PhonemeDef {
  f1: number;
  f2: number;
  f3: number;
  bw1: number;
  bw2: number;
  bw3: number;
  // Optional glide end formants for diphthongs
  f1End?: number;
  f2End?: number;
  f3End?: number;
  voiced: boolean;
  isVowel: boolean;
  isNasal?: boolean;
  isPause?: boolean;
  noiseGain?: number;
  noiseFreq?: number;
  noiseQ?: number;
  plosive?: boolean;
  burstFreq?: number;
  durMs: number;
  amp: number;
}

const PHONEMES: Record<string, PhonemeDef> = {
  // Pause (compact micro-bridge for connected, natural speech)
  "_":   { f1: 500, f2: 1500, f3: 2500, bw1: 120, bw2: 150, bw3: 200, voiced: false, isVowel: false, isPause: true, durMs: 20, amp: 0 },
  "__":  { f1: 500, f2: 1500, f3: 2500, bw1: 120, bw2: 150, bw3: 200, voiced: false, isVowel: false, isPause: true, durMs: 115, amp: 0 },

  // Oral vowels
  "i":   { f1: 280, f2: 2280, f3: 3000, bw1: 60, bw2: 95, bw3: 140, voiced: true, isVowel: true, durMs: 92, amp: 0.92 },
  "I":   { f1: 390, f2: 1990, f3: 2550, bw1: 65, bw2: 100, bw3: 145, voiced: true, isVowel: true, durMs: 78, amp: 0.90 },
  "e":   { f1: 390, f2: 2140, f3: 2680, bw1: 60, bw2: 95, bw3: 140, voiced: true, isVowel: true, durMs: 92, amp: 0.96 },
  "E":   { f1: 570, f2: 1840, f3: 2500, bw1: 72, bw2: 105, bw3: 150, voiced: true, isVowel: true, durMs: 95, amp: 0.98 },
  "ae":  { f1: 690, f2: 1720, f3: 2450, bw1: 82, bw2: 110, bw3: 150, voiced: true, isVowel: true, durMs: 105, amp: 1.00 },
  "a":   { f1: 760, f2: 1260, f3: 2480, bw1: 88, bw2: 105, bw3: 155, voiced: true, isVowel: true, durMs: 108, amp: 1.04 },
  "A":   { f1: 720, f2: 1100, f3: 2440, bw1: 85, bw2: 100, bw3: 155, voiced: true, isVowel: true, durMs: 112, amp: 1.04 },
  "O":   { f1: 590, f2: 940,  f3: 2450, bw1: 78, bw2: 95, bw3: 155, voiced: true, isVowel: true, durMs: 102, amp: 1.00 },
  "o":   { f1: 420, f2: 810,  f3: 2420, bw1: 68, bw2: 90, bw3: 150, voiced: true, isVowel: true, durMs: 104, amp: 0.98 },
  "u":   { f1: 310, f2: 830,  f3: 2260, bw1: 60, bw2: 90, bw3: 145, voiced: true, isVowel: true, durMs: 98, amp: 0.92 },
  "U":   { f1: 430, f2: 1020, f3: 2290, bw1: 68, bw2: 95, bw3: 145, voiced: true, isVowel: true, durMs: 82, amp: 0.90 },
  "y":   { f1: 280, f2: 1850, f3: 2300, bw1: 60, bw2: 95, bw3: 140, voiced: true, isVowel: true, durMs: 94, amp: 0.90 }, // French u
  "2":   { f1: 430, f2: 1520, f3: 2380, bw1: 66, bw2: 95, bw3: 140, voiced: true, isVowel: true, durMs: 95, amp: 0.92 }, // French eu
  "@":   { f1: 500, f2: 1480, f3: 2460, bw1: 75, bw2: 105, bw3: 150, voiced: true, isVowel: true, durMs: 66, amp: 0.80 }, // schwa
  "3r":  { f1: 480, f2: 1350, f3: 1700, bw1: 75, bw2: 100, bw3: 120, voiced: true, isVowel: true, durMs: 108, amp: 0.94 }, // EN er/ur

  // French nasal vowels (lower F1 emphasis + wider bandwidth)
  "an~": { f1: 660, f2: 1120, f3: 2480, bw1: 115, bw2: 135, bw3: 170, voiced: true, isVowel: true, isNasal: true, durMs: 112, amp: 0.98 },
  "on~": { f1: 460, f2: 880,  f3: 2420, bw1: 110, bw2: 130, bw3: 170, voiced: true, isVowel: true, isNasal: true, durMs: 112, amp: 0.96 },
  "in~": { f1: 540, f2: 1620, f3: 2480, bw1: 115, bw2: 135, bw3: 170, voiced: true, isVowel: true, isNasal: true, durMs: 105, amp: 0.94 },

  // English diphthongs
  "eI":  { f1: 500, f2: 1920, f3: 2560, f1End: 310, f2End: 2260, f3End: 2880, bw1: 68, bw2: 98, bw3: 145, voiced: true, isVowel: true, durMs: 132, amp: 1.00 },
  "aI":  { f1: 740, f2: 1220, f3: 2480, f1End: 320, f2End: 2220, f3End: 2860, bw1: 80, bw2: 102, bw3: 150, voiced: true, isVowel: true, durMs: 145, amp: 1.02 },
  "oU":  { f1: 490, f2: 960,  f3: 2440, f1End: 320, f2End: 790,  f3End: 2290, bw1: 72, bw2: 95, bw3: 150, voiced: true, isVowel: true, durMs: 130, amp: 0.98 },
  "aU":  { f1: 730, f2: 1260, f3: 2460, f1End: 330, f2End: 820,  f3End: 2280, bw1: 82, bw2: 102, bw3: 150, voiced: true, isVowel: true, durMs: 138, amp: 1.00 },
  "OI":  { f1: 570, f2: 910,  f3: 2440, f1End: 320, f2End: 2150, f3End: 2800, bw1: 78, bw2: 100, bw3: 150, voiced: true, isVowel: true, durMs: 138, amp: 0.98 },

  // Nasals & approximants
  "m":   { f1: 280, f2: 1120, f3: 2200, bw1: 95, bw2: 140, bw3: 180, voiced: true, isVowel: false, isNasal: true, durMs: 68, amp: 0.56 },
  "n":   { f1: 290, f2: 1620, f3: 2560, bw1: 95, bw2: 140, bw3: 180, voiced: true, isVowel: false, isNasal: true, durMs: 66, amp: 0.56 },
  "N":   { f1: 290, f2: 1380, f3: 2350, bw1: 95, bw2: 145, bw3: 185, voiced: true, isVowel: false, isNasal: true, durMs: 68, amp: 0.54 },
  "l":   { f1: 350, f2: 1180, f3: 2620, bw1: 72, bw2: 115, bw3: 165, voiced: true, isVowel: false, durMs: 64, amp: 0.68 },
  "r":   { f1: 420, f2: 1280, f3: 1680, bw1: 80, bw2: 115, bw3: 135, voiced: true, isVowel: false, durMs: 62, amp: 0.62 },
  "R":   { f1: 480, f2: 1180, f3: 2350, bw1: 110, bw2: 150, bw3: 200, voiced: true, isVowel: false, noiseGain: 0.16, noiseFreq: 1150, noiseQ: 1.4, durMs: 56, amp: 0.44 }, // French uvular R
  "w":   { f1: 300, f2: 760,  f3: 2240, bw1: 68, bw2: 95, bw3: 150, voiced: true, isVowel: false, durMs: 58, amp: 0.72 },
  "j":   { f1: 280, f2: 2200, f3: 2920, bw1: 66, bw2: 100, bw3: 150, voiced: true, isVowel: false, durMs: 56, amp: 0.72 },

  // Fricatives
  "s":   { f1: 360, f2: 1700, f3: 2650, bw1: 100, bw2: 140, bw3: 200, voiced: false, isVowel: false, noiseGain: 0.52, noiseFreq: 5600, noiseQ: 2.2, durMs: 78, amp: 0.52 },
  "z":   { f1: 320, f2: 1680, f3: 2620, bw1: 95, bw2: 135, bw3: 190, voiced: true,  isVowel: false, noiseGain: 0.36, noiseFreq: 4800, noiseQ: 2.0, durMs: 74, amp: 0.54 },
  "S":   { f1: 360, f2: 1900, f3: 2600, bw1: 100, bw2: 140, bw3: 200, voiced: false, isVowel: false, noiseGain: 0.54, noiseFreq: 2900, noiseQ: 1.8, durMs: 84, amp: 0.56 }, // sh/ch
  "Z":   { f1: 340, f2: 1880, f3: 2580, bw1: 95, bw2: 135, bw3: 190, voiced: true,  isVowel: false, noiseGain: 0.36, noiseFreq: 2600, noiseQ: 1.8, durMs: 80, amp: 0.56 }, // j/ge
  "f":   { f1: 380, f2: 1380, f3: 2450, bw1: 110, bw2: 150, bw3: 200, voiced: false, isVowel: false, noiseGain: 0.34, noiseFreq: 3800, noiseQ: 1.1, durMs: 74, amp: 0.42 },
  "v":   { f1: 330, f2: 1350, f3: 2420, bw1: 95, bw2: 140, bw3: 190, voiced: true,  isVowel: false, noiseGain: 0.24, noiseFreq: 3200, noiseQ: 1.2, durMs: 68, amp: 0.48 },
  "T":   { f1: 380, f2: 1620, f3: 2520, bw1: 105, bw2: 145, bw3: 200, voiced: false, isVowel: false, noiseGain: 0.28, noiseFreq: 4200, noiseQ: 1.3, durMs: 66, amp: 0.38 }, // unvoiced th
  "D":   { f1: 340, f2: 1600, f3: 2480, bw1: 95, bw2: 135, bw3: 190, voiced: true,  isVowel: false, noiseGain: 0.20, noiseFreq: 2900, noiseQ: 1.2, durMs: 56, amp: 0.46 }, // voiced th
  "h":   { f1: 520, f2: 1480, f3: 2480, bw1: 120, bw2: 150, bw3: 200, voiced: false, isVowel: false, noiseGain: 0.30, noiseFreq: 1850, noiseQ: 0.9, durMs: 58, amp: 0.38 },

  // Plosives (silence closure + transient burst)
  "p":   { f1: 280, f2: 1000, f3: 2200, bw1: 100, bw2: 150, bw3: 200, voiced: false, isVowel: false, plosive: true, burstFreq: 1450, noiseGain: 0.42, noiseFreq: 1600, noiseQ: 1.1, durMs: 74, amp: 0.46 },
  "t":   { f1: 280, f2: 1750, f3: 2650, bw1: 100, bw2: 150, bw3: 200, voiced: false, isVowel: false, plosive: true, burstFreq: 3400, noiseGain: 0.48, noiseFreq: 3800, noiseQ: 1.5, durMs: 72, amp: 0.50 },
  "k":   { f1: 280, f2: 1480, f3: 2450, bw1: 100, bw2: 150, bw3: 200, voiced: false, isVowel: false, plosive: true, burstFreq: 2150, noiseGain: 0.46, noiseFreq: 2250, noiseQ: 1.4, durMs: 76, amp: 0.50 },
  "b":   { f1: 240, f2: 960,  f3: 2180, bw1: 95, bw2: 140, bw3: 190, voiced: true,  isVowel: false, plosive: true, burstFreq: 1100, noiseGain: 0.24, noiseFreq: 1200, noiseQ: 1.1, durMs: 62, amp: 0.44 },
  "d":   { f1: 250, f2: 1680, f3: 2580, bw1: 95, bw2: 140, bw3: 190, voiced: true,  isVowel: false, plosive: true, burstFreq: 2850, noiseGain: 0.26, noiseFreq: 3100, noiseQ: 1.4, durMs: 60, amp: 0.46 },
  "g":   { f1: 240, f2: 1420, f3: 2380, bw1: 95, bw2: 140, bw3: 190, voiced: true,  isVowel: false, plosive: true, burstFreq: 1750, noiseGain: 0.25, noiseFreq: 1900, noiseQ: 1.3, durMs: 64, amp: 0.46 },
};

const EN_DICT: Record<string, string[]> = {
  the: ["D", "@"],
  cake: ["k", "eI", "k"],
  is: ["I", "z"],
  a: ["@"],
  an: ["ae", "n"],
  lie: ["l", "aI"],
  i: ["aI"],
  my: ["m", "aI"],
  me: ["m", "i"],
  we: ["w", "i"],
  you: ["j", "u"],
  your: ["j", "O", "r"],
  are: ["A", "r"],
  be: ["b", "i"],
  to: ["t", "u"],
  of: ["@","v"],
  in: ["I", "n"],
  on: ["A", "n"],
  no: ["n", "oU"],
  yes: ["j", "E", "s"],
  go: ["g", "oU"],
  so: ["s", "oU"],
  now: ["n", "aU"],
  one: ["w", "@", "n"],
  two: ["t", "u"],
  three: ["T", "r", "i"],
  hello: ["h", "E", "l", "oU"],
  hey: ["h", "eI"],
  hi: ["h", "aI"],
  yeah: ["j", "ae"],
  oh: ["oU"],
  world: ["w", "3r", "l", "d"],
  alien: ["eI", "l", "i", "@", "n"],
  forge: ["f", "O", "r", "d", "Z"],
  shot: ["S", "A", "t"],
  bass: ["b", "eI", "s"],
  drop: ["d", "r", "A", "p"],
  beat: ["b", "i", "t"],
  sound: ["s", "aU", "n", "d"],
  voice: ["v", "OI", "s"],
  music: ["m", "j", "u", "z", "I", "k"],
  fire: ["f", "aI", "3r"],
  night: ["n", "aI", "t"],
  light: ["l", "aI", "t"],
  dark: ["d", "A", "r", "k"],
  love: ["l", "@", "v"],
  time: ["t", "aI", "m"],
  dream: ["d", "r", "i", "m"],
  ghost: ["g", "oU", "s", "t"],
  free: ["f", "r", "i"],
  never: ["n", "E", "v", "3r"],
  always: ["O", "l", "w", "eI", "z"],
  system: ["s", "I", "s", "t", "@", "m"],
  online: ["A", "n", "l", "aI", "n"],
  robot: ["r", "oU", "b", "A", "t"],
  machine: ["m", "@", "S", "i", "n"],
  welcome: ["w", "E", "l", "k", "@", "m"],
  this: ["D", "I", "s"],
  that: ["D", "ae", "t"],
  what: ["w", "@", "t"],
  why: ["w", "aI"],
  who: ["h", "u"],
  here: ["h", "I", "r"],
  there: ["D", "E", "r"],
  not: ["n", "A", "t"],
  all: ["O", "l"],
  right: ["r", "aI", "t"],
  feel: ["f", "i", "l"],
  real: ["r", "i", "l"],
  dead: ["d", "E", "d"],
  run: ["r", "@", "n"],
  stop: ["s", "t", "A", "p"],
  wait: ["w", "eI", "t"],
  come: ["k", "@", "m"],
  back: ["b", "ae", "k"],
  break: ["b", "r", "eI", "k"],
  down: ["d", "aU", "n"],
  up: ["@","p"],
  shadow: ["S", "ae", "d", "oU"],
  echo: ["E", "k", "oU"],
  power: ["p", "aU", "3r"],
  future: ["f", "j", "u", "t", "S", "3r"],
};

const FR_DICT: Record<string, string[]> = {
  le: ["l", "@"],
  la: ["l", "a"],
  les: ["l", "e"],
  un: ["in~"],
  une: ["y", "n"],
  des: ["d", "e"],
  de: ["d", "@"],
  du: ["d", "y"],
  gateau: ["g", "a", "t", "o"],
  est: ["E"],
  et: ["e"],
  es: ["E"],
  suis: ["s", "U", "i"],
  sont: ["s", "on~"],
  mensonge: ["m", "an~", "s", "on~", "Z"],
  bonjour: ["b", "on~", "Z", "u", "R"],
  salut: ["s", "a", "l", "y"],
  merci: ["m", "E", "R", "s", "i"],
  oui: ["w", "i"],
  non: ["n", "on~"],
  je: ["Z", "@"],
  tu: ["t", "y"],
  il: ["i", "l"],
  elle: ["E", "l"],
  nous: ["n", "u"],
  vous: ["v", "u"],
  ils: ["i", "l"],
  mon: ["m", "on~"],
  ton: ["t", "on~"],
  son: ["s", "on~"],
  ma: ["m", "a"],
  ta: ["t", "a"],
  sa: ["s", "a"],
  ce: ["s", "@"],
  ces: ["s", "e"],
  cette: ["s", "E", "t"],
  pour: ["p", "u", "R"],
  dans: ["d", "an~"],
  avec: ["a", "v", "E", "k"],
  sans: ["s", "an~"],
  sur: ["s", "y", "R"],
  sous: ["s", "u"],
  plus: ["p", "l", "y"],
  tout: ["t", "u"],
  tous: ["t", "u", "s"],
  pas: ["p", "a"],
  rien: ["R", "j", "in~"],
  jamais: ["Z", "a", "m", "E"],
  toujours: ["t", "u", "Z", "u", "R"],
  encore: ["an~", "k", "O", "R"],
  bien: ["b", "j", "in~"],
  mal: ["m", "a", "l"],
  nuit: ["n", "U", "i"],
  jour: ["Z", "u", "R"],
  monde: ["m", "on~", "d"],
  voix: ["v", "w", "a"],
  basse: ["b", "a", "s"],
  temps: ["t", "an~"],
  feu: ["f", "2"],
  ombre: ["on~", "b", "R"],
  reve: ["R", "E", "v"],
  echo: ["e", "k", "o"],
  libre: ["l", "i", "b", "R"],
  futur: ["f", "y", "t", "y", "R"],
  robot: ["R", "o", "b", "o"],
  machine: ["m", "a", "S", "i", "n"],
  qui: ["k", "i"],
  que: ["k", "@"],
  quoi: ["k", "w", "a"],
  ou: ["u"],
  mais: ["m", "E"],
  donc: ["d", "on~", "k"],
  viens: ["v", "j", "in~"],
  reste: ["R", "E", "s", "t"],
  ecoute: ["e", "k", "u", "t"],
  arrete: ["a", "R", "E", "t"],
  ciel: ["s", "j", "E", "l"],
  vie: ["v", "i"],
  mort: ["m", "O", "R"],
  coeur: ["k", "2", "R"],
  aime: ["E", "m"],
  fait: ["f", "E"],
  ici: ["i", "s", "i"],
  tres: ["t", "R", "E"],
  trop: ["t", "R", "o"],
  comme: ["k", "O", "m"],
};

function stripAccents(str: string): string {
  return str
    .normalize("NFD")
    .replace(/[\u0300-\u036f]/g, "")
    .toLowerCase();
}

function isVowelChar(ch: string): boolean {
  return "aeiouyéèêëàâäîïôöùûü".includes(ch);
}

function g2pFrenchWord(rawWord: string): string[] {
  const w = rawWord.toLowerCase().trim();
  if (!w) return [];
  const plain = stripAccents(w).replace(/[^a-z]/g, "");
  if (!plain) return [];
  if (FR_DICT[plain]) return FR_DICT[plain];

  // Keep accent hints for e/é/è/ê/ç
  const norm = w
    .replace(/œ/g, "oe")
    .replace(/æ/g, "ae")
    .replace(/[^a-zéèêëàâäîïôöùûüç]/g, "");
  if (!norm) return [];

  const out: string[] = [];
  const n = norm.length;
  for (let i = 0; i < n; ) {
    const c = norm[i];
    const c1 = norm[i + 1] ?? "";
    const c2 = norm[i + 2] ?? "";
    const nextIsVowel = c1 ? isVowelChar(c1) : false;
    const afterTwoIsConsOrEnd = !c2 || !isVowelChar(c2);

    // Trigraphs
    if (norm.startsWith("eau", i)) { out.push("o"); i += 3; continue; }
    if (norm.startsWith("ain", i) && afterTwoIsConsOrEnd && c2 !== "n") { out.push("in~"); i += 3; continue; }
    if (norm.startsWith("ein", i) && afterTwoIsConsOrEnd && c2 !== "n") { out.push("in~"); i += 3; continue; }
    if (norm.startsWith("oin", i)) { out.push("w", "in~"); i += 3; continue; }
    if (norm.startsWith("ien", i) && (i + 3 === n || !isVowelChar(norm[i + 3]))) { out.push("j", "in~"); i += 3; continue; }
    if (norm.startsWith("ill", i)) { out.push("j"); i += 3; continue; }

    // Digraphs
    if (c === "o" && c1 === "u") { out.push("u"); i += 2; continue; }
    if (c === "o" && c1 === "i") { out.push("w", "a"); i += 2; continue; }
    if ((c === "a" || c === "e") && c1 === "u") { out.push(c === "a" ? "o" : "2"); i += 2; continue; }
    if ((c === "a" || c === "e") && c1 === "i") { out.push("E"); i += 2; continue; }
    if (c === "o" && c1 === "e") { out.push("2"); i += 2; continue; }
    if (c === "c" && c1 === "h") { out.push("S"); i += 2; continue; }
    if (c === "p" && c1 === "h") { out.push("f"); i += 2; continue; }
    if (c === "g" && c1 === "n") { out.push("n", "j"); i += 2; continue; }
    if (c === "q" && c1 === "u") { out.push("k"); i += 2; continue; }
    if (c === "t" && c1 === "h") { out.push("t"); i += 2; continue; }
    if (c === "o" && (c1 === "n" || c1 === "m") && afterTwoIsConsOrEnd && c2 !== c1) { out.push("on~"); i += 2; continue; }
    if ((c === "a" || c === "e") && (c1 === "n" || c1 === "m") && afterTwoIsConsOrEnd && c2 !== c1) { out.push("an~"); i += 2; continue; }
    if ((c === "i" || c === "y") && (c1 === "n" || c1 === "m") && afterTwoIsConsOrEnd && c2 !== c1) { out.push("in~"); i += 2; continue; }
    if (c === "u" && (c1 === "n" || c1 === "m") && i + 2 === n) { out.push("in~"); i += 2; continue; }

    // Deduplicate double consonants
    if (c === c1 && !isVowelChar(c)) {
      i += 1;
      continue;
    }

    // Silent final letters in French
    if (i === n - 1 && n > 2 && "estdpx".includes(c)) {
      break;
    }
    if (i === n - 1 && n > 1 && c === "e") {
      break;
    }

    // Single letters
    switch (c) {
      case "a": case "à": case "â": case "ä": out.push("a"); break;
      case "é": out.push("e"); break;
      case "è": case "ê": case "ë": out.push("E"); break;
      case "e": out.push(nextIsVowel ? "@" : (c1 && !isVowelChar(c1) && c2 && !isVowelChar(c2) ? "E" : "@")); break;
      case "i": case "î": case "ï": case "y": out.push(nextIsVowel && i + 1 < n ? "j" : "i"); break;
      case "o": case "ô": case "ö": out.push("o"); break;
      case "u": case "ù": case "û": case "ü": out.push("y"); break;
      case "ç": out.push("s"); break;
      case "c": out.push("eiéèêy".includes(c1) ? "s" : "k"); break;
      case "g": out.push("eiéèêy".includes(c1) ? "Z" : "g"); break;
      case "j": out.push("Z"); break;
      case "r": out.push("R"); break;
      case "s": out.push(i > 0 && isVowelChar(norm[i - 1]) && nextIsVowel ? "z" : "s"); break;
      case "x": out.push("k", "s"); break;
      case "h": break;
      case "q": out.push("k"); break;
      case "w": out.push("w"); break;
      default:
        if (PHONEMES[c]) out.push(c);
        break;
    }
    i += 1;
  }
  return out.length > 0 ? out : ["@"];
}

function g2pEnglishWord(rawWord: string): string[] {
  const w = stripAccents(rawWord).replace(/[^a-z]/g, "");
  if (!w) return [];
  if (EN_DICT[w]) return EN_DICT[w];

  const hasSilentFinalE = w.length > 2 && w.endsWith("e") && !isVowelChar(w[w.length - 2]);
  const out: string[] = [];
  const n = w.length;

  for (let i = 0; i < n; ) {
    const c = w[i];
    const c1 = w[i + 1] ?? "";
    const c2 = w[i + 2] ?? "";

    // Skip final silent e
    if (hasSilentFinalE && i === n - 1) break;

    // Trigraphs
    if (w.startsWith("igh", i)) { out.push("aI"); i += 3; continue; }
    if (w.startsWith("tch", i)) { out.push("t", "S"); i += 3; continue; }
    if (w.startsWith("ing", i) && i + 3 === n) { out.push("I", "N"); i += 3; continue; }
    if (w.startsWith("tion", i)) { out.push("S", "@", "n"); i += 4; continue; }

    // Digraphs
    if (c === "s" && c1 === "h") { out.push("S"); i += 2; continue; }
    if (c === "c" && c1 === "h") { out.push("t", "S"); i += 2; continue; }
    if (c === "t" && c1 === "h") { out.push(i === 0 && n <= 4 ? "D" : "T"); i += 2; continue; }
    if (c === "p" && c1 === "h") { out.push("f"); i += 2; continue; }
    if (c === "n" && c1 === "g") { out.push("N"); i += 2; continue; }
    if (c === "c" && c1 === "k") { out.push("k"); i += 2; continue; }
    if (c === "k" && c1 === "n" && i === 0) { out.push("n"); i += 2; continue; }
    if (c === "w" && c1 === "h") { out.push("w"); i += 2; continue; }
    if (c === "q" && c1 === "u") { out.push("k", "w"); i += 2; continue; }
    if (c === "e" && c1 === "e") { out.push("i"); i += 2; continue; }
    if (c === "e" && c1 === "a") { out.push("i"); i += 2; continue; }
    if (c === "o" && c1 === "o") { out.push("u"); i += 2; continue; }
    if (c === "o" && c1 === "u") { out.push("aU"); i += 2; continue; }
    if (c === "o" && c1 === "w") { out.push(i + 2 === n ? "oU" : "aU"); i += 2; continue; }
    if (c === "o" && (c1 === "i" || c1 === "y")) { out.push("OI"); i += 2; continue; }
    if (c === "a" && (c1 === "i" || c1 === "y")) { out.push("eI"); i += 2; continue; }
    if (c === "o" && c1 === "a") { out.push("oU"); i += 2; continue; }
    if ((c === "e" || c === "i" || c === "u") && c1 === "r" && (!c2 || !isVowelChar(c2))) { out.push("3r"); i += 2; continue; }
    if (c === "a" && c1 === "r" && (!c2 || !isVowelChar(c2))) { out.push("A", "r"); i += 2; continue; }
    if (c === "o" && c1 === "r" && (!c2 || !isVowelChar(c2))) { out.push("O", "r"); i += 2; continue; }

    // Deduplicate double consonants
    if (c === c1 && !isVowelChar(c)) {
      i += 1;
      continue;
    }

    // Magic-e long vowel
    const magicE = hasSilentFinalE && i === n - 3 && !isVowelChar(c1);
    switch (c) {
      case "a": out.push(magicE ? "eI" : "ae"); break;
      case "e": out.push(magicE ? "i" : "E"); break;
      case "i": out.push(magicE ? "aI" : "I"); break;
      case "o": out.push(magicE ? "oU" : "A"); break;
      case "u": out.push(magicE ? "u" : "@"); break;
      case "y": out.push(i === 0 ? "j" : (n <= 3 ? "aI" : "i")); break;
      case "c": out.push("eiy".includes(c1) ? "s" : "k"); break;
      case "g": out.push("eiy".includes(c1) ? "Z" : "g"); break;
      case "j": out.push("d", "Z"); break;
      case "q": out.push("k"); break;
      case "x": out.push("k", "s"); break;
      default:
        if (PHONEMES[c]) out.push(c);
        break;
    }
    i += 1;
  }
  return out.length > 0 ? out : ["@"];
}

function textToPhonemes(text: string, lang: VocalLang): string[] {
  const cleaned = text.trim();
  if (!cleaned) return ["_"];
  const tokens = cleaned.match(/[A-Za-zÀ-ÖØ-öø-ÿœæ']+|[,.!?;:]/g) ?? [];
  const seq: string[] = [];
  for (const tok of tokens) {
    if (",.!;?:".includes(tok)) {
      seq.push(tok === "," || tok === ";" ? "_" : "__");
      continue;
    }
    const wordPhones = lang === "fr" ? g2pFrenchWord(tok) : g2pEnglishWord(tok);
    if (wordPhones.length > 0) {
      for (const p of wordPhones) seq.push(p);
      seq.push("_");
    }
  }
  while (seq.length > 0 && (seq[seq.length - 1] === "_" || seq[seq.length - 1] === "__")) {
    seq.pop();
  }
  return seq.length > 0 ? seq : ["_"];
}

interface BiquadBP {
  b0: number; b1: number; b2: number;
  a1: number; a2: number;
  x1: number; x2: number;
  y1: number; y2: number;
}

function makeBP(fs: number, freq: number, bw: number): BiquadBP {
  const f = Math.max(80, Math.min(fs * 0.44, freq));
  const b = Math.max(30, bw);
  const q = Math.max(0.5, f / b);
  const w0 = (2 * Math.PI * f) / fs;
  const alpha = Math.sin(w0) / (2 * q);
  const a0 = 1 + alpha;
  return {
    b0: alpha / a0,
    b1: 0,
    b2: -alpha / a0,
    a1: (-2 * Math.cos(w0)) / a0,
    a2: (1 - alpha) / a0,
    x1: 0, x2: 0, y1: 0, y2: 0,
  };
}

function updateBP(flt: BiquadBP, fs: number, freq: number, bw: number): void {
  const f = Math.max(80, Math.min(fs * 0.44, freq));
  const b = Math.max(30, bw);
  const q = Math.max(0.5, f / b);
  const w0 = (2 * Math.PI * f) / fs;
  const alpha = Math.sin(w0) / (2 * q);
  const a0 = 1 + alpha;
  flt.b0 = alpha / a0;
  flt.b1 = 0;
  flt.b2 = -alpha / a0;
  flt.a1 = (-2 * Math.cos(w0)) / a0;
  flt.a2 = (1 - alpha) / a0;
}

function tickBP(flt: BiquadBP, x: number): number {
  const y = flt.b0 * x + flt.b1 * flt.x1 + flt.b2 * flt.x2 - flt.a1 * flt.y1 - flt.a2 * flt.y2;
  flt.x2 = flt.x1; flt.x1 = x;
  flt.y2 = flt.y1; flt.y1 = y;
  return y;
}

interface VoiceStyle {
  baseF0: number;
  formantScale: number;
  speedMul: number;
  robot: boolean;
  whisper: boolean;
  gritty: boolean;
  choir: boolean;
  radio: boolean;
  autotune: boolean;
  vibratoDepth: number;
  breathAmt: number;
  satBoost: number;
  melodyMode: string;
}

function parseVoiceStyle(promptText: string, params: KickDspParams): VoiceStyle {
  const p = stripAccents(promptText || "");
  const isFemale = params.vocalGender !== "male";
  let baseF0 = isFemale ? 228 : 108;
  let formantScale = isFemale ? 1.17 : 0.93;
  let speedMul = 1.0;
  let breathAmt = 0.08 + Math.max(0, Math.min(1, params.transientClickGain)) * 0.14;
  let satBoost = 0;

  if (/(enfant|child|kid|chipmunk|helium)/.test(p)) {
    baseF0 = 315;
    formantScale = 1.32;
  } else if (/(demon|monstre|monster|evil|ogre|abyss)/.test(p)) {
    baseF0 = 78;
    formantScale = 0.84;
    satBoost += 0.35;
  } else if (/(aigu|high|sharp|bright|clair)/.test(p)) {
    baseF0 = isFemale ? 255 : 148;
    formantScale = isFemale ? 1.22 : 1.02;
  } else if (/(grave|deep|baryton|baritone|sub)/.test(p)) {
    baseF0 = isFemale ? 192 : 94;
    formantScale = isFemale ? 1.09 : 0.89;
  }

  // Respect locked musical pitch if user explicitly chose a key (transpose into comfortable vocal range)
  if (params.lockedKeyId && params.lockedKeyId !== "free" && params.endFreqHz > 25) {
    let target = params.endFreqHz;
    const minHz = baseF0 > 180 ? 185 : 90;
    while (target < minHz) target *= 2;
    while (target > minHz * 2.2) target *= 0.5;
    baseF0 = target;
  }

  const robot = /(robot|vocoder|cyborg|android|synth|mech|ai)/.test(p);
  const whisper = /(whisper|chuchot|murmur|souffl|breath|airy|intime)/.test(p);
  const gritty = /(gritt|eraill|rasp|dirty|disto|satur|harsh|scream|shout|cri|agressif|growl)/.test(p);
  const choir = /(choeur|choir|chorus|unison|harmon|ethereal|angel|stereo|double|large)/.test(p);
  const radio = /(radio|telephone|phone|lofi|lo-fi|megaphone|vintage|walkie|old)/.test(p);
  const autotune = /(autotune|auto-tune|tune|pitch correction|trap vocal|hyperpop)/.test(p);

  if (/(lent|slow|cinemat|epic|dramat|majest)/.test(p)) speedMul *= 0.78;
  if (/(rapide|fast|quick|speed|rap|urgent|energi)/.test(p)) speedMul *= 1.28;
  if (whisper) breathAmt = 0.34;
  if (gritty) satBoost += 0.45;
  // Pitch-independent formant shifter (-1..+1 => ~0.73x..1.37x vocal tract shift without shifting f0)
  const formantShift = Math.max(-1, Math.min(1, params.vocalFormantShift ?? 0));
  formantScale *= Math.pow(2, formantShift * 0.45);

  const melodyMode = params.vocalMelodyMode ?? "spoken";
  const baseVib = /(vibrato|opera|chante|sung|melod|express|soul|diva)/.test(p) ? 0.022 : (robot ? 0.0 : 0.006);
  const vibratoDepth = melodyMode === "adlib" ? Math.max(baseVib, 0.026) : baseVib;

  return {
    baseF0,
    formantScale,
    speedMul,
    robot,
    whisper,
    gritty,
    choir,
    radio,
    autotune: autotune || melodyMode === "trap_chop",
    vibratoDepth,
    breathAmt,
    satBoost,
    melodyMode,
  };
}

export function synthesizeVocalSpeech(
  lang: VocalLang,
  voicePrompt: string,
  spokenText: string,
  params: KickDspParams,
  sampleRate: number,
  seedInput: number,
  targetDurationSec: number
): Float32Array {
  const defaultPhrase = lang === "fr" ? "le gâteau est un mensonge" : "the cake is a lie";
  const textToSpeak = spokenText && spokenText.trim().length > 0 ? spokenText.trim() : defaultPhrase;
  const isQuestion = textToSpeak.includes("?");
  const style = parseVoiceStyle(voicePrompt, params);
  const seq = textToPhonemes(textToSpeak, lang);

  // Subtle pace influence from bodyDecayMs (centered around ~1400ms)
  const decayPace = 0.85 + Math.max(0.0, Math.min(1.0, (2400 - params.bodyDecayMs) / 2200)) * 0.34;
  const speed = Math.max(0.58, Math.min(1.65, style.speedMul * decayPace));

  interface Seg {
    def: PhonemeDef;
    startSec: number;
    endSec: number;
  }
  const segs: Seg[] = [];
  let cursor = 0.035; // tiny lead-in to prevent click
  for (let i = 0; i < seq.length; i++) {
    const key = seq[i];
    const def = PHONEMES[key] ?? PHONEMES["@"];
    // Lengthen final vowel slightly for natural cadence
    const isLastVowel = def.isVowel && i >= seq.length - 2;
    const dur = (def.durMs / 1000) * (isLastVowel ? 1.28 : 1.0) / speed;
    segs.push({ def, startSec: cursor, endSec: cursor + dur });
    cursor += dur;
  }
  const naturalLenSec = cursor + 0.14;
  const maxAllowedSec = Math.max(0.35, Math.min(3.6, targetDurationSec));
  const timeFitScale = naturalLenSec > maxAllowedSec ? maxAllowedSec / naturalLenSec : 1.0;

  if (timeFitScale < 1.0) {
    for (const s of segs) {
      s.startSec *= timeFitScale;
      s.endSec *= timeFitScale;
    }
  }

  const totalSec = Math.min(3.6, Math.max(naturalLenSec * timeFitScale, maxAllowedSec));
  const totalSamples = Math.max(256, Math.floor(totalSec * sampleRate));
  const out = new Float32Array(totalSamples);

  const voices = style.choir ? [-0.011, 0.0, 0.012] : [0.0];
  let seed = (Math.floor(seedInput) ^ 0x9e3779b9) >>> 0;
  const nextRand = () => {
    seed = (seed * 1664525 + 1013904223) >>> 0;
    return seed / 2147483648 - 1;
  };

  for (let vIdx = 0; vIdx < voices.length; vIdx++) {
    const detune = 1 + voices[vIdx];
    const voiceGain = style.choir ? (vIdx === 1 ? 0.56 : 0.38) : 1.0;

    const flt1 = makeBP(sampleRate, 500, 80);
    const flt2 = makeBP(sampleRate, 1500, 110);
    const flt3 = makeBP(sampleRate, 2500, 150);
    const noiseFlt = makeBP(sampleRate, 3200, 1400);
    const chestFlt = makeBP(sampleRate, Math.max(90, style.baseF0 * 1.1), 130);

    let phase = vIdx * 0.31;
    let curF1 = 500, curF2 = 1500, curF3 = 2500;
    let curBw1 = 80, curBw2 = 110, curBw3 = 150;
    let curVoiced = 0, curNoise = 0, curAmp = 0;
    let segIdx = 0;
    const ctrlStep = 32; // update filter coeffs every 32 samples (~0.7ms)

    const fScale = style.formantScale * (1 + voices[vIdx] * 0.25);

    for (let i = 0; i < totalSamples; i++) {
      const t = i / sampleRate;
      while (segIdx < segs.length - 1 && t > segs[segIdx].endSec) {
        segIdx++;
      }
      const seg = segs[segIdx];
      const inSpeech = t >= seg.startSec && t <= seg.endSec && !seg.def.isPause;
      const segLen = Math.max(0.008, seg.endSec - seg.startSec);
      const localU = Math.max(0, Math.min(1, (t - seg.startSec) / segLen));

      let targetF1 = seg.def.f1 * fScale;
      let targetF2 = seg.def.f2 * fScale;
      let targetF3 = seg.def.f3 * fScale;
      if (seg.def.f1End !== undefined && seg.def.f2End !== undefined) {
        // Diphthong glide after initial hold
        const g = Math.max(0, Math.min(1, (localU - 0.16) / 0.72));
        const gs = g * g * (3 - 2 * g);
        targetF1 = (seg.def.f1 + (seg.def.f1End - seg.def.f1) * gs) * fScale;
        targetF2 = (seg.def.f2 + (seg.def.f2End - seg.def.f2) * gs) * fScale;
        targetF3 = (seg.def.f3 + ((seg.def.f3End ?? seg.def.f3) - seg.def.f3) * gs) * fScale;
      }

      const prevDef = segIdx > 0 ? segs[segIdx - 1].def : null;
      const nextDef = segIdx < segs.length - 1 ? segs[segIdx + 1].def : null;
      const prevIsBreak = !prevDef || prevDef.isPause || (prevDef.plosive && !prevDef.voiced);
      const nextIsBreak = !nextDef || nextDef.isPause || (nextDef.plosive && !nextDef.voiced);
      const legatoPrev = !prevIsBreak && (seg.def.voiced && prevDef!.voiced ? 0.80 : 0.46);
      const legatoNext = !nextIsBreak && (seg.def.voiced && nextDef!.voiced ? 0.80 : 0.46);
      const inFloor = prevIsBreak ? 0.08 : (legatoPrev as number);
      const outFloor = nextIsBreak ? 0.08 : (legatoNext as number);

      const smooth = 0.0031;
      curF1 += (targetF1 - curF1) * smooth;
      curF2 += (targetF2 - curF2) * smooth;
      curF3 += (targetF3 - curF3) * smooth;
      curBw1 += (seg.def.bw1 - curBw1) * smooth;
      curBw2 += (seg.def.bw2 - curBw2) * smooth;
      curBw3 += (seg.def.bw3 - curBw3) * smooth;

      let targetAmp = 0;
      let targetVoiced = 0;
      let targetNoise = 0;
      if (inSpeech) {
        if (seg.def.plosive) {
          // Compact closure gap followed by crisp transient burst (keeps words linked)
          if (localU < 0.24) {
            targetAmp = seg.def.voiced ? 0.28 : 0.08;
            targetVoiced = seg.def.voiced ? 0.45 : 0.0;
            targetNoise = 0.0;
          } else {
            const burstU = (localU - 0.24) / 0.76;
            const burstEnv = Math.exp(-burstU * 6.0);
            targetAmp = seg.def.amp * (0.58 + 0.78 * burstEnv);
            targetVoiced = seg.def.voiced ? 0.65 : 0.0;
            targetNoise = (seg.def.noiseGain ?? 0.4) * (0.28 + 1.1 * burstEnv);
          }
        } else {
          // Legato coarticulation envelope: keep voiced syllables smoothly connected
          const envIn = inFloor + (1 - inFloor) * Math.min(1, localU / 0.16);
          const envOut = outFloor + (1 - outFloor) * Math.min(1, (1 - localU) / 0.18);
          targetAmp = seg.def.amp * Math.min(envIn, envOut);
          // Retain soft tonal core even when whispering (intimate half-whisper, never pure hiss)
          targetVoiced = seg.def.voiced ? (style.whisper ? 0.42 : 1.0) : 0.0;
          targetNoise = (seg.def.noiseGain ?? 0) + (seg.def.voiced ? style.breathAmt * (seg.def.isVowel ? 0.20 : 0.10) : 0);
          if (style.whisper && seg.def.isVowel) {
            targetNoise = Math.max(targetNoise, 0.26);
          }
        }
      } else if (seg.def.isPause && seg.def.durMs <= 30 && prevDef && nextDef && !prevDef.isPause && !nextDef.isPause) {
        // Gentle micro-liaison across short inter-word boundary instead of dead silence drop
        targetAmp = (prevDef.voiced && nextDef.voiced) ? 0.22 : 0.04;
        targetVoiced = (prevDef.voiced && nextDef.voiced) ? (style.whisper ? 0.25 : 0.55) : 0.0;
      }

      const envSmooth = seg.def.plosive ? 0.028 : 0.0062;
      curAmp += (targetAmp - curAmp) * envSmooth;
      curVoiced += (targetVoiced - curVoiced) * 0.010;
      curNoise += (targetNoise - curNoise) * 0.014;

      if (i % ctrlStep === 0) {
        updateBP(flt1, sampleRate, curF1, curBw1);
        updateBP(flt2, sampleRate, curF2, curBw2);
        updateBP(flt3, sampleRate, curF3, curBw3);
        const nf = seg.def.noiseFreq ?? (seg.def.isVowel ? curF2 : 3400);
        const nq = seg.def.noiseQ ?? 1.4;
        updateBP(noiseFlt, sampleRate, nf, Math.max(120, nf / nq));
      }

      // Natural sentence prosody contour + melodic pitch generator + subtle organic jitter
      const rawNoise = nextRand();
      const sentProgress = Math.max(0, Math.min(1, t / Math.max(0.2, naturalLenSec * timeFitScale)));
      let f0 = style.baseF0 * detune;
      if (!style.robot) {
        const declination = 1.08 - 0.18 * sentProgress;
        const arch = Math.sin(sentProgress * Math.PI) * 0.07;
        const qLift = isQuestion && sentProgress > 0.72 ? (sentProgress - 0.72) * 0.95 : 0;
        const sylStress = seg.def.isVowel ? Math.sin(localU * Math.PI) * 0.045 : 0;
        const vib = Math.sin(2 * Math.PI * (style.melodyMode === "adlib" ? 6.1 : 5.4) * t) * style.vibratoDepth;
        const jitter = 1 + rawNoise * 0.0028;

        let melodySemi = 0;
        if (style.melodyMode === "rising") {
          melodySemi = -3 + 8 * sentProgress;
        } else if (style.melodyMode === "falling") {
          melodySemi = 4 - 8 * sentProgress;
        } else if (style.melodyMode === "arch") {
          melodySemi = Math.sin(sentProgress * Math.PI) * 6.5 - 1.0;
        } else if (style.melodyMode === "trap_chop") {
          const steps = [0, 3, 7, 5, 10, 7, 3, 0];
          const si = Math.min(steps.length - 1, Math.floor(sentProgress * steps.length));
          melodySemi = steps[si];
        } else if (style.melodyMode === "adlib") {
          melodySemi = 2.0 * Math.sin(sentProgress * Math.PI * 2.0) + 3.0 * Math.pow(sentProgress, 1.5);
        }

        const melodyMul = Math.pow(2, melodySemi / 12);
        f0 *= (declination + arch + qLift + sylStress + vib) * melodyMul * jitter;
      }

      if (style.autotune) {
        // Snap pitch to nearest semitone (minor pentatonic feel on trap_chop)
        const midi = 69 + 12 * Math.log2(Math.max(40, f0) / 440);
        f0 = 440 * Math.pow(2, (Math.round(midi) - 69) / 12);
      }

      // LF-like asymmetric glottal pulse (rich warm odd+even harmonics)
      phase += f0 / sampleRate;
      if (phase >= 1) phase -= 1;

      let glottal: number;
      if (style.robot) {
        // Crisp vocoder buzz saw + subtle pulse
        glottal = (phase < 0.35 ? 1 - phase * 2.4 : -0.35 + (phase - 0.35) * 0.45) * 0.95;
      } else {
        const openEnd = 0.62;
        if (phase < openEnd) {
          const u = phase / openEnd;
          glottal = Math.sin(u * Math.PI) * (0.65 + 0.35 * u);
        } else {
          const u = (phase - openEnd) / (1 - openEnd);
          glottal = -0.38 * Math.exp(-u * 6.5);
        }
        glottal *= 1 + rawNoise * 0.025;
        if (style.gritty) {
          glottal = Math.tanh(glottal * 2.4);
        }
      }

      const excitation = glottal * curVoiced + rawNoise * (style.whisper ? 0.22 * (0.35 + curVoiced) : style.breathAmt * 0.30 * curVoiced);

      // Parallel weighted 3-formant bank for intelligibility
      const y1 = tickBP(flt1, excitation) * 1.08;
      const y2 = tickBP(flt2, excitation) * 0.78;
      const y3 = tickBP(flt3, excitation) * 0.46;
      const voicedOut = y1 + y2 + y3 + (seg.def.isNasal ? tickBP(chestFlt, excitation) * 0.38 : 0);

      // Consonant frication & burst noise
      const consOut = tickBP(noiseFlt, rawNoise) * curNoise * 0.92;

      let sample = (voicedOut + consOut) * curAmp * voiceGain;

      // Subtle robotic ring modulation for cyber/vocoder texture
      if (style.robot) {
        sample = sample * 0.78 + sample * Math.sin(2 * Math.PI * (f0 * 0.5) * t) * 0.34;
      }
      out[i] += sample;
    }
  }

  // Global shaping: de-mud (~255 Hz), de-esser (~6.4 kHz), presence (~3.4 kHz), silky air (~9.2 kHz), soft compressor, radio band-limit, drive, lowpass
  const mudFlt = makeBP(sampleRate, 255, 210);
  const airFlt = makeBP(sampleRate, 3400, 2600);
  const sheenFlt = makeBP(sampleRate, Math.min(9200, sampleRate * 0.40), 4200);
  const sibFlt = makeBP(sampleRate, 6400, 2600);
  const mudCut = style.radio ? 0.1 : 0.16;
  const airBoost = style.radio ? 0.04 : (style.gritty ? 0.22 : 0.18);
  const sheenBoost = style.radio ? 0.0 : (style.gritty ? 0.10 : 0.14);
  let compEnv = 0;
  let sibEnv = 0;
  const compAtt = 1 - Math.exp(-1 / (sampleRate * 0.004));
  const compRel = 1 - Math.exp(-1 / (sampleRate * 0.095));
  const sibAtt = 1 - Math.exp(-1 / (sampleRate * 0.0015));
  const sibRel = 1 - Math.exp(-1 / (sampleRate * 0.045));

  const lpCutoff = style.radio
    ? Math.min(3400, Math.max(2200, params.lowpassCutoffHz))
    : Math.max(950, Math.min(12500, params.lowpassCutoffHz));
  const drive = 1.0 + Math.max(0, Math.min(1, params.driveAmount)) * 2.8 + style.satBoost * 2.2;
  const normDrive = Math.tanh(drive);
  const subWarmth = Math.max(0, Math.min(1, params.subHarmonicBoost)) * 0.25;

  let lpState = 0;
  let hpState = 0;
  const lpAlpha = 1 - Math.exp((-2 * Math.PI * lpCutoff) / sampleRate);
  const hpAlpha = Math.exp((-2 * Math.PI * (style.radio ? 380 : 65)) / sampleRate);
  let prevRaw = 0;
  let peak = 0;

  for (let i = 0; i < totalSamples; i++) {
    let s = out[i];
    const sibBand = tickBP(sibFlt, s);
    const absSib = Math.abs(sibBand);
    sibEnv += (absSib - sibEnv) * (absSib > sibEnv ? sibAtt : sibRel);
    if (sibEnv > 0.10) {
      const red = Math.max(0, Math.min(0.55, (sibEnv - 0.10) / (sibEnv + 1e-6)));
      s -= sibBand * red;
    }
    s = s - tickBP(mudFlt, s) * mudCut + tickBP(airFlt, s) * airBoost + tickBP(sheenFlt, s) * sheenBoost;
    const absS = Math.abs(s);
    compEnv += (absS - compEnv) * (absS > compEnv ? compAtt : compRel);
    if (compEnv > 0.28) {
      s *= Math.pow(compEnv / 0.28, -0.44);
    }
    if (subWarmth > 0.001) {
      s = s * (1 + subWarmth * 0.22);
    }
    // Highpass (DC kill or radio telephone cut)
    hpState = hpAlpha * (hpState + s - prevRaw);
    prevRaw = s;
    s = hpState;

    // Lowpass tone
    lpState += lpAlpha * (s - lpState);
    s = lpState;

    // Gentle soft saturation
    if (drive > 1.05) {
      s = Math.tanh(s * drive) / normDrive;
    }

    // Smooth fade-in / fade-out
    const fadeIn = Math.min(1, i / Math.floor(sampleRate * 0.008));
    const fadeOut = Math.min(1, (totalSamples - 1 - i) / Math.floor(sampleRate * 0.04));
    s *= fadeIn * fadeOut;

    out[i] = s;
    const abs = Math.abs(s);
    if (abs > peak) peak = abs;
  }

  if (peak > 1e-5) {
    const gain = 0.88 / peak;
    for (let i = 0; i < totalSamples; i++) {
      out[i] *= gain;
    }
  }

  return out;
}
