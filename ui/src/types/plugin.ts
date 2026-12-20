export type PluginCategory = "drums" | "bass" | "strings" | "wind" | "keys" | "synth" | "vocals" | "vfx";

export type DrumSoundType = "kick" | "snare" | "hihat" | "openhat" | "tom";
export type BassSoundType = "bass";
export type StringSoundType = "harp" | "violin" | "guitar";
export type WindSoundType = "flute" | "accordion";
export type KeysSoundType = "piano" | "bell";
export type MelodicSoundType =
  | BassSoundType
  | StringSoundType
  | WindSoundType
  | KeysSoundType
  | "synth"
  | "vocal"
  | "vfx";
export type SoundType = DrumSoundType | MelodicSoundType;

export type TailShape = "tight" | "round" | "boomy" | "gated";
export type NormTargetDb = -0.1 | -3 | -6;
export type OutputChannelMode = "mono" | "stereo";

export type LockableParamKey =
  | "startFreqHz"
  | "endFreqHz"
  | "pitchDecayMs"
  | "bodyDecayMs"
  | "transientClickGain"
  | "transientToneHz"
  | "driveAmount"
  | "subHarmonicBoost"
  | "lowpassCutoffHz"
  | "punchBoostDb"
  | "tailShape";

export type LockedParams = Partial<Record<LockableParamKey, boolean>>;

export interface MusicalKeyOption {
  id: string;
  label: string;
  freqHz: number | null; // null = Libre
}

export interface KickDspParams {
  startFreqHz: number;
  endFreqHz: number;
  lockedKeyId: string; // "free" or e.g. "F1"
  pitchDecayMs: number;
  bodyDecayMs: number;
  transientClickGain: number;
  transientToneHz: number;
  driveAmount: number;
  subHarmonicBoost: number;
  lowpassCutoffHz: number;
  punchBoostDb: number;
  tailShape: TailShape;
  suggestedFilename: string;
  soundDesignNotes: string;
  durationMs: number;
}

export interface GeneratedSample {
  id: string;
  createdAt: number;
  prompt: string;
  genre: string;
  category: PluginCategory;
  soundType: SoundType;
  params: KickDspParams;
  aiBaseParams?: KickDspParams;
  peakDb: number;
  rmsDb: number;
  rating?: number;
  feedbackSubmitted?: boolean;
  feedbackSubmitting?: boolean;
  feedbackSubmittedAt?: number;
}
