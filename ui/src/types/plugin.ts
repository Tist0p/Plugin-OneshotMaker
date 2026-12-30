export type PluginCategory = "drums" | "bass" | "strings" | "wind" | "keys" | "synth" | "vocals" | "vfx";

export type DrumSoundType =
  | "kick" | "snare" | "hihat" | "openhat" | "tom"
  | "clap" | "shaker" | "crash" | "ride" | "cowbell";
export type BassSoundType =
  | "bass"
  | "sub_808" | "spinz_808" | "reese_bass" | "upright_bass" | "fm_growl";
export type StringSoundType =
  | "harp" | "violin" | "guitar"
  | "koto" | "banjo" | "cello";
export type WindSoundType =
  | "flute" | "accordion" | "trumpet"
  | "saxophone" | "pan_flute" | "ocarina";
export type KeysSoundType =
  | "piano" | "bell" | "pluck"
  | "rhodes" | "marimba" | "vibraphone";
export type SynthSoundType = "synth_lead" | "synth_pad" | "synth_stab" | "synth_acid" | "synth_brass";
export type VocalSoundType = "vocal_en" | "vocal_fr" | "vocal_chop";
export type VfxSoundType =
  | "riser" | "noise_texture"
  | "downlifter" | "impact" | "sub_drop" | "whoosh" | "braam"
  | "glitch" | "laser" | "tape_stop" | "vinyl_crackle" | "ambience"
  | "alarm" | "radio_static" | "camera_shutter" | "heartbeat"
  | "thunder" | "rain";
export type MelodicSoundType =
  | BassSoundType
  | StringSoundType
  | WindSoundType
  | KeysSoundType
  | SynthSoundType
  | VocalSoundType
  | VfxSoundType;
export type SoundType = DrumSoundType | MelodicSoundType;

export type TailShape = "tight" | "round" | "boomy" | "gated";
export type NormTargetDb = -0.1 | -3 | -6;
export type OutputChannelMode = "mono" | "stereo";
export type VocalGender = "female" | "male";
export type VocalMelodyMode = "spoken" | "rising" | "falling" | "arch" | "trap_chop" | "adlib";
export type DragExportFormat = "wav" | "mp3";
export type ThemeMode = "dark" | "light";
export type AdsrCurveMode = "exp" | "lin" | "log";
export type OversamplingFactor = 1 | 2 | 4;
export type LimiterCeilingDb = -0.1 | -0.3 | -1.0;
export type TempoSyncDiv = "free" | "1/16" | "1/8" | "1/4" | "1/2" | "1bar";

export interface PostChainParams {
  trimStartNorm: number;
  trimEndNorm: number;
  fadeInMs: number;
  fadeOutMs: number;
  autoTrimSilence: boolean;
  zeroCrossSnap: boolean;
  adsrEnabled: boolean;
  adsrAttackMs: number;
  adsrDecayMs: number;
  adsrSustain: number;
  adsrReleaseMs: number;
  adsrCurveMode: AdsrCurveMode;
  oversamplingFactor: OversamplingFactor;
  clipperDrive: number;
  limiterCeilingDb: LimiterCeilingDb;
  limiterHardClip: boolean;
  tempoSyncDiv: TempoSyncDiv;
  tempoBpm: number;
}

export interface PostChainMetrics {
  peakDb: number;
  truePeakDb: number;
  rmsDb: number;
  dcOffsetBefore: number;
  dcOffsetAfter: number;
  gainReductionDb: number;
  effectiveTrimStart: number;
  effectiveTrimEnd: number;
  trimmedMs: number;
}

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
  vocalGender?: VocalGender;
  vocalFormantShift?: number; // -1..+1 (independent from pitch)
  vocalMelodyMode?: VocalMelodyMode;
}

export interface GeneratedSample {
  id: string;
  createdAt: number;
  prompt: string;
  vocalText?: string;
  vocalGender?: VocalGender;
  vocalFormantShift?: number;
  vocalMelodyMode?: VocalMelodyMode;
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

export interface CategoryAccent {
  accent: string;
  bright: string;
  dim: string;
}

/** Left-to-right blue -> green accent gradient assigned to the 8 instrument categories. */
export const CATEGORY_ACCENTS: Record<PluginCategory, CategoryAccent> = {
  drums:   { accent: "#5CB8FF", bright: "#B3DDFF", dim: "#2D6C99" },
  bass:    { accent: "#4ED0F5", bright: "#AEEBFF", dim: "#277991" },
  strings: { accent: "#45DFDF", bright: "#AEF5F5", dim: "#248080" },
  wind:    { accent: "#45E6C4", bright: "#B0F7E8", dim: "#248570" },
  keys:    { accent: "#4EE6A3", bright: "#B4F7DA", dim: "#27855C" },
  synth:   { accent: "#5EE384", bright: "#BBF5CB", dim: "#308048" },
  vocals:  { accent: "#74E067", bright: "#C5F5BF", dim: "#3D7F36" },
  vfx:     { accent: "#8CE053", bright: "#D0F5B8", dim: "#4D822A" },
};

