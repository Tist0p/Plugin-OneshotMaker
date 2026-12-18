export type PluginCategory = "drums" | "melodic";

export type DrumSoundType = "kick" | "snare" | "hihat" | "openhat" | "tom";
export type MelodicSoundType = "synth" | "vocal" | "bass";
export type SoundType = DrumSoundType | MelodicSoundType;

export type TailShape = "tight" | "round" | "boomy" | "gated";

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
