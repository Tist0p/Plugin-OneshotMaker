import React, { useCallback, useEffect, useMemo, useRef, useState } from "react";
import {
  Activity,
  ArrowLeftRight,
  BookOpen,
  Check,
  Download,
  GripVertical,
  Layers,
  Loader2,
  Moon,
  Play,
  Repeat,
  Scissors,
  Settings,
  Shuffle,
  Square,
  Star,
  Sun,
  Wand2,
} from "lucide-react";
import { blobToBase64, encodeMp3Blob, encodeWavBlob, triggerDownload } from "./audio/exporters";
import {
  playAudioBuffer,
  renderKickOneShot,
  renderPercussionOneShot,
} from "./audio/kickEngine";
import {
  applyFullPostChain,
  computeTempoSyncMs,
  DEFAULT_POST_CHAIN_PARAMS,
  detectAutoTrimBounds,
} from "./audio/postChain";
import { generateLocalKickParams, generateRandomPrompt, MUSICAL_KEYS } from "./audio/localPromptEngine";
import {
  EXTENDED_BASE_PROFILES,
  EXTENDED_SOUND_ID_MAP,
  getExtendedLoopSteps,
} from "./audio/extendedMeta";
import { ParameterRack } from "./components/ParameterRack";
import { SampleHistoryRack } from "./components/SampleHistoryRack";
import { WaveformDisplay } from "./components/WaveformDisplay";
import {
  CATEGORY_ACCENTS,
  type DragExportFormat,
  type GeneratedSample,
  type KickDspParams,
  type LockableParamKey,
  type LockedParams,
  type NormTargetDb,
  type OutputChannelMode,
  type PluginCategory,
  type PostChainMetrics,
  type PostChainParams,
  type SoundType,
  type ThemeMode,
  type VocalGender,
  type VocalMelodyMode,
} from "./types/plugin";

const STORAGE_KEY = "oneshot_forge_samples_v0";

const GENRES = [
  "Techno",
  "Trap / Hip-Hop",
  "House",
  "Hardstyle / Raw",
  "Drum & Bass",
  "Afro / Dancehall",
  "Boom Bap / Lo-Fi",
  "EDM / Big Room",
  "Rock / Acoustique",
];

const STYLE_MODE_STORAGE_KEY = "oneshot_forge_style_mode_v1";
const CHANNEL_MODE_STORAGE_KEY = "oneshot_forge_channel_mode_v1";
const FILENAME_TEMPLATE_STORAGE_KEY = "oneshot_forge_filename_template_v1";
const DRAG_FORMAT_STORAGE_KEY = "oneshot_forge_drag_format_v1";
const BATCH_PREF_STORAGE_KEY = "oneshot_forge_batch_prefs_v1";

const DEFAULT_FILENAME_TEMPLATE = "{sound}_{genre}_{key}_{bpm}_{date}";

const VOCAL_MELODY_OPTIONS: { value: VocalMelodyMode; label: string }[] = [
  { value: "spoken", label: "Parlé" },
  { value: "rising", label: "Montant" },
  { value: "falling", label: "Descendant" },
  { value: "arch", label: "Arche" },
  { value: "trap_chop", label: "Trap Chop" },
  { value: "adlib", label: "Ad-lib Vibrato" },
];

interface BatchTakeItem {
  label: "A" | "B" | "C" | "D";
  seed: number;
  params: KickDspParams;
  audioBuffer: AudioBuffer;
  waveform: Float32Array;
  peakDb: number;
  rmsDb: number;
  wavUrl: string;
}

function sanitizeFilenameSlug(raw: string): string {
  return raw
    .normalize("NFD")
    .replace(/[\u0300-\u036f]/g, "")
    .toLowerCase()
    .replace(/[^a-z0-9_-]+/g, "_")
    .replace(/_+/g, "_")
    .replace(/^_+|_+$/g, "");
}

function formatSmartFilename(
  template: string,
  meta: {
    cat: string;
    sound: string;
    genre: string;
    keyId: string;
    bpm: number;
    seed: number;
  }
): string {
  const now = new Date();
  const y = now.getFullYear();
  const m = String(now.getMonth() + 1).padStart(2, "0");
  const d = String(now.getDate()).padStart(2, "0");
  const dateStr = `${y}${m}${d}`;
  const keyClean = meta.keyId && meta.keyId !== "free" ? meta.keyId : "free";
  const raw = (template || DEFAULT_FILENAME_TEMPLATE)
    .replace(/\{cat\}/gi, sanitizeFilenameSlug(meta.cat))
    .replace(/\{sound\}/gi, sanitizeFilenameSlug(meta.sound))
    .replace(/\{genre\}/gi, sanitizeFilenameSlug(meta.genre))
    .replace(/\{key\}/gi, sanitizeFilenameSlug(keyClean))
    .replace(/\{bpm\}/gi, String(Math.round(meta.bpm)))
    .replace(/\{date\}/gi, dateStr)
    .replace(/\{seed\}/gi, String(Math.abs(meta.seed) % 10000));
  const cleaned = sanitizeFilenameSlug(raw).slice(0, 80);
  return cleaned || "oneshot_forge";
}

const CATEGORY_TABS: { id: PluginCategory; label: string }[] = [
  { id: "drums", label: "Drums" },
  { id: "bass", label: "Basse" },
  { id: "strings", label: "Cordes" },
  { id: "wind", label: "Vent" },
  { id: "keys", label: "Claviers" },
  { id: "synth", label: "Synth" },
  { id: "vocals", label: "Vocals" },
  { id: "vfx", label: "VFX" },
];

const CATEGORY_OPTIONS: Record<PluginCategory, { value: SoundType; label: string }[]> = {
  drums: [
    { value: "kick", label: "Kick" },
    { value: "snare", label: "Snare" },
    { value: "hihat", label: "Hi-Hat" },
    { value: "openhat", label: "OpenHat" },
    { value: "tom", label: "Tom" },
    { value: "clap", label: "Clap" },
    { value: "shaker", label: "Shaker" },
    { value: "crash", label: "Crash" },
    { value: "ride", label: "Ride" },
    { value: "cowbell", label: "Cowbell" },
  ],
  bass: [
    { value: "bass", label: "Bass" },
    { value: "sub_808", label: "808 Sub" },
    { value: "spinz_808", label: "808 Spinz" },
    { value: "reese_bass", label: "Reese Bass" },
    { value: "upright_bass", label: "Contrebasse" },
    { value: "fm_growl", label: "FM Growl Bass" },
  ],
  strings: [
    { value: "harp", label: "Harpe" },
    { value: "violin", label: "Violon" },
    { value: "guitar", label: "Guitare" },
    { value: "koto", label: "Koto" },
    { value: "banjo", label: "Banjo" },
    { value: "cello", label: "Violoncelle" },
  ],
  wind: [
    { value: "flute", label: "Flûte traversière" },
    { value: "accordion", label: "Accordéon" },
    { value: "trumpet", label: "Trompette" },
    { value: "saxophone", label: "Saxophone" },
    { value: "pan_flute", label: "Flûte de Pan" },
    { value: "ocarina", label: "Ocarina" },
  ],
  keys: [
    { value: "piano", label: "Piano" },
    { value: "bell", label: "Bell" },
    { value: "pluck", label: "Pluck" },
    { value: "rhodes", label: "Rhodes" },
    { value: "marimba", label: "Marimba" },
    { value: "vibraphone", label: "Vibraphone" },
  ],
  synth: [
    { value: "synth_lead", label: "Lead" },
    { value: "synth_pad", label: "Pad" },
    { value: "synth_stab", label: "Stab" },
    { value: "synth_acid", label: "Acid 303" },
    { value: "synth_brass", label: "Brass" },
  ],
  vocals: [
    { value: "vocal_en", label: "English" },
    { value: "vocal_fr", label: "Français" },
    { value: "vocal_chop", label: "Vocal Chop / Choir" },
  ],
  vfx: [
    { value: "riser", label: "Riser" },
    { value: "noise_texture", label: "Noise / Texture" },
    { value: "downlifter", label: "Downlifter / Fall" },
    { value: "impact", label: "Impact / Boom" },
    { value: "sub_drop", label: "Sub Drop" },
    { value: "whoosh", label: "Whoosh" },
    { value: "braam", label: "Braam" },
    { value: "glitch", label: "Glitch / Stutter" },
    { value: "laser", label: "Laser / Zap" },
    { value: "tape_stop", label: "Tape Stop" },
    { value: "vinyl_crackle", label: "Vinyl Crackle" },
    { value: "ambience", label: "Ambience / Drone" },
    { value: "alarm", label: "Alarm / Siren" },
    { value: "radio_static", label: "Radio Static / Sweep" },
    { value: "camera_shutter", label: "Camera Shutter / Click" },
    { value: "heartbeat", label: "Heartbeat" },
    { value: "thunder", label: "Thunder / Storm" },
    { value: "rain", label: "Rain / Water Drop" },
  ],
};

const DEFAULT_INITIAL_PROMPT =
  "Kick techno industriel très sec et percutant, sub propre à 50Hz, attaque claquante et saturation analogique mordante.";

const INITIAL_PARAMS: KickDspParams = {
  startFreqHz: 245,
  endFreqHz: 50,
  lockedKeyId: "free",
  pitchDecayMs: 38,
  bodyDecayMs: 255,
  transientClickGain: 0.54,
  transientToneHz: 3200,
  driveAmount: 0.34,
  subHarmonicBoost: 0.32,
  lowpassCutoffHz: 7800,
  punchBoostDb: 3.5,
  tailShape: "tight",
  suggestedFilename: "kick_techno_50hz",
  soundDesignNotes:
    "Analyse locale calibrée pour un kick Techno sec : attaque à 245 Hz descendant vers un sub tendu à 50 Hz avec saturation modérée.",
  durationMs: 360,
};

const MAX_UNDO_STEPS = 20;
const NORM_OPTIONS: NormTargetDb[] = [-0.1, -3, -6];

const DEFAULT_DURATION_BY_SOUND: Record<SoundType, number> = {
  kick: 360,
  snare: 240,
  hihat: 150,
  openhat: 420,
  tom: 320,
  bass: 520,
  bell: 400,
  pluck: 340,
  flute: 780,
  harp: 760,
  violin: 950,
  piano: 650,
  guitar: 460,
  accordion: 680,
  trumpet: 620,
  synth_lead: 680,
  synth_pad: 2200,
  synth_stab: 380,
  synth_acid: 460,
  synth_brass: 780,
  vocal_en: 2200,
  vocal_fr: 2400,
  riser: 1800,
  noise_texture: 2400,
  ...(Object.fromEntries(
    Object.entries(EXTENDED_BASE_PROFILES).map(([k, v]) => [k, v?.defaultDurationMs ?? 600])
  ) as Partial<Record<SoundType, number>>),
} as Record<SoundType, number>;

interface LoopStep {
  step: number; // 0..15 (16th notes over 1 bar of 4 beats)
  gain: number;
  semitones: number;
}

function getContextualLoopConfig(soundType: SoundType): { label: string; steps: LoopStep[] } {
  const extLoop = getExtendedLoopSteps(soundType);
  if (extLoop) return extLoop;

  switch (soundType) {
    case "snare":
      return {
        label: "Backbeat Snare",
        steps: [
          { step: 4, gain: 0.96, semitones: 0 },
          { step: 12, gain: 0.94, semitones: 0 },
        ],
      };
    case "hihat":
      return {
        label: "Groove Hi-Hat",
        steps: [
          { step: 0, gain: 0.92, semitones: 0 },
          { step: 2, gain: 0.56, semitones: 0 },
          { step: 4, gain: 0.88, semitones: 0 },
          { step: 6, gain: 0.58, semitones: 0 },
          { step: 8, gain: 0.92, semitones: 0 },
          { step: 10, gain: 0.56, semitones: 0 },
          { step: 12, gain: 0.88, semitones: 0 },
          { step: 14, gain: 0.72, semitones: 0 },
        ],
      };
    case "openhat":
      return {
        label: "Off-Beat OpenHat",
        steps: [
          { step: 2, gain: 0.86, semitones: 0 },
          { step: 6, gain: 0.82, semitones: 0 },
          { step: 10, gain: 0.88, semitones: 0 },
          { step: 14, gain: 0.82, semitones: 0 },
        ],
      };
    case "tom":
      return {
        label: "Pattern Tom",
        steps: [
          { step: 0, gain: 0.94, semitones: 0 },
          { step: 6, gain: 0.76, semitones: 2 },
          { step: 10, gain: 0.84, semitones: -2 },
          { step: 14, gain: 0.74, semitones: 0 },
        ],
      };
    case "bass":
      return {
        label: "Ligne de Basse",
        steps: [
          { step: 0, gain: 0.95, semitones: 0 },
          { step: 3, gain: 0.82, semitones: 0 },
          { step: 6, gain: 0.9, semitones: 3 },
          { step: 10, gain: 0.86, semitones: 5 },
          { step: 12, gain: 0.92, semitones: 0 },
          { step: 14, gain: 0.8, semitones: -2 },
        ],
      };
    case "harp":
    case "piano":
    case "guitar":
    case "bell":
    case "pluck":
      return {
        label: `Arpège ${soundType.charAt(0).toUpperCase() + soundType.slice(1)}`,
        steps: [
          { step: 0, gain: 0.9, semitones: 0 },
          { step: 2, gain: 0.78, semitones: 3 },
          { step: 4, gain: 0.84, semitones: 7 },
          { step: 6, gain: 0.82, semitones: 12 },
          { step: 8, gain: 0.88, semitones: 7 },
          { step: 10, gain: 0.76, semitones: 5 },
          { step: 12, gain: 0.82, semitones: 3 },
          { step: 14, gain: 0.74, semitones: 0 },
        ],
      };
    case "synth_lead":
    case "synth_brass":
      return {
        label: soundType === "synth_lead" ? "Mélodie Lead" : "Accord Brass",
        steps: [
          { step: 0, gain: 0.9, semitones: 0 },
          { step: 4, gain: 0.86, semitones: 3 },
          { step: 8, gain: 0.9, semitones: 7 },
          { step: 12, gain: 0.84, semitones: 5 },
        ],
      };
    case "synth_stab":
      return {
        label: "Groove Stab",
        steps: [
          { step: 0, gain: 0.92, semitones: 0 },
          { step: 3, gain: 0.84, semitones: 0 },
          { step: 6, gain: 0.86, semitones: 3 },
          { step: 10, gain: 0.88, semitones: 5 },
          { step: 14, gain: 0.8, semitones: -2 },
        ],
      };
    case "synth_acid":
      return {
        label: "Séquence Acid 303",
        steps: [
          { step: 0, gain: 0.92, semitones: 0 },
          { step: 2, gain: 0.78, semitones: 0 },
          { step: 4, gain: 0.9, semitones: 3 },
          { step: 6, gain: 0.84, semitones: 12 },
          { step: 8, gain: 0.9, semitones: 7 },
          { step: 10, gain: 0.78, semitones: 5 },
          { step: 12, gain: 0.88, semitones: 3 },
          { step: 14, gain: 0.82, semitones: -2 },
        ],
      };
    case "synth_pad":
      return {
        label: "Nappe Pad",
        steps: [
          { step: 0, gain: 0.84, semitones: 0 },
          { step: 8, gain: 0.8, semitones: 5 },
        ],
      };
    case "vocal_en":
    case "vocal_fr":
      return {
        label: soundType === "vocal_fr" ? "Boucle Voix FR" : "Boucle Voix EN",
        steps: [{ step: 0, gain: 0.9, semitones: 0 }],
      };
    case "violin":
    case "flute":
    case "accordion":
    case "trumpet":
      return {
        label: `Mélodie ${
          soundType === "flute"
            ? "Flûte"
            : soundType === "violin"
            ? "Violon"
            : soundType === "trumpet"
            ? "Trompette"
            : "Accordéon"
        }`,
        steps: [
          { step: 0, gain: 0.9, semitones: 0 },
          { step: 4, gain: 0.84, semitones: 3 },
          { step: 8, gain: 0.88, semitones: 7 },
          { step: 12, gain: 0.82, semitones: 5 },
        ],
      };
    case "riser":
      return {
        label: "Build-up Riser",
        steps: [{ step: 0, gain: 0.9, semitones: 0 }],
      };
    case "noise_texture":
      return {
        label: "Nappe Texture",
        steps: [
          { step: 0, gain: 0.84, semitones: 0 },
          { step: 8, gain: 0.78, semitones: 0 },
        ],
      };
    default:
      return {
        label: "Boucle Kick",
        steps: [
          { step: 0, gain: 0.95, semitones: 0 },
          { step: 4, gain: 0.92, semitones: 0 },
          { step: 8, gain: 0.95, semitones: 0 },
          { step: 12, gain: 0.92, semitones: 0 },
        ],
      };
  }
}

interface UndoSnapshot {
  params: KickDspParams;
  reverse: boolean;
  normDb: NormTargetDb;
  channelMode: OutputChannelMode;
}

function loadSavedSamples(): GeneratedSample[] {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw);
    return Array.isArray(parsed) ? parsed : [];
  } catch {
    return [];
  }
}

export default function App() {
  // Plugin top controls
  const [category, setCategory] = useState<PluginCategory>("drums");
  const [soundType, setSoundType] = useState<SoundType>("kick");
  const [genre, setGenre] = useState<string>("Techno");
  const [lockedKeyId, setLockedKeyId] = useState<string>("free");
  const [durationMs, setDurationMs] = useState<number>(360);
  const [prompt, setPrompt] = useState<string>(DEFAULT_INITIAL_PROMPT);
  const [vocalText, setVocalText] = useState<string>("");
  const [vocalGender, setVocalGender] = useState<VocalGender>("female");
  const [vocalFormantShift, setVocalFormantShift] = useState<number>(0);
  const [vocalMelodyMode, setVocalMelodyMode] = useState<VocalMelodyMode>("spoken");
  const [simpleStyleMode, setSimpleStyleMode] = useState<boolean>(() => {
    try {
      return localStorage.getItem(STYLE_MODE_STORAGE_KEY) === "1";
    } catch {
      return false;
    }
  });

  // Synthesis & local AI state
  const [aiBaseParams, setAiBaseParams] = useState<KickDspParams>(INITIAL_PARAMS);
  const [params, setParams] = useState<KickDspParams>(INITIAL_PARAMS);
  const [renderSeed, setRenderSeed] = useState<number>(1);
  const [isGenerating, setIsGenerating] = useState<boolean>(false);
  const [generationError, setGenerationError] = useState<string | null>(null);
  const [exportStatus, setExportStatus] = useState<string | null>(null);

  // New V.2 features: Locks, XY Macro Pad, Undo/Redo (20 steps), Reverse & Normalize
  const [lockedParams, setLockedParams] = useState<LockedParams>({});
  const [xyPos, setXyPos] = useState<{ x: number; y: number }>({ x: 0.5, y: 0.5 });
  const xyBaseParamsRef = useRef<KickDspParams>(INITIAL_PARAMS);
  const [reverseEnabled, setReverseEnabled] = useState<boolean>(false);
  const [normTargetDb, setNormTargetDb] = useState<NormTargetDb>(-0.1);
  const [channelMode, setChannelMode] = useState<OutputChannelMode>(() => {
    try {
      return localStorage.getItem(CHANNEL_MODE_STORAGE_KEY) === "mono" ? "mono" : "stereo";
    } catch {
      return "stereo";
    }
  });
  const [undoStack, setUndoStack] = useState<UndoSnapshot[]>([]);
  const [redoStack, setRedoStack] = useState<UndoSnapshot[]>([]);
  const undoTimerRef = useRef<number | null>(null);
  const pendingUndoBaseRef = useRef<UndoSnapshot | null>(null);

  // Rendered AudioBuffer & metering + cached WAV ObjectURL for synchronous Drag & Drop
  const [audioBuffer, setAudioBuffer] = useState<AudioBuffer | null>(null);
  const [waveform, setWaveform] = useState<Float32Array | null>(null);
  const [peakDb, setPeakDb] = useState<number>(-0.1);
  const [rmsDb, setRmsDb] = useState<number>(-9.2);
  const [cachedWavUrl, setCachedWavUrl] = useState<string | null>(null);
  const [cachedMp3Url, setCachedMp3Url] = useState<string | null>(null);

  // Batch Generate x4 (A/B/C/D) state
  const [batchTakes, setBatchTakes] = useState<BatchTakeItem[]>([]);
  const [activeBatchIdx, setActiveBatchIdx] = useState<number | null>(null);
  const [batchPrefSaved, setBatchPrefSaved] = useState<boolean>(false);
  const batchIdRef = useRef<string>("");
  const batchUrlsRef = useRef<string[]>([]);

  // Export format & smart filename template
  const [filenameTemplate, setFilenameTemplate] = useState<string>(() => {
    try {
      return localStorage.getItem(FILENAME_TEMPLATE_STORAGE_KEY) || DEFAULT_FILENAME_TEMPLATE;
    } catch {
      return DEFAULT_FILENAME_TEMPLATE;
    }
  });
  const [dragExportFormat, setDragExportFormat] = useState<DragExportFormat>(() => {
    try {
      return localStorage.getItem(DRAG_FORMAT_STORAGE_KEY) === "mp3" ? "mp3" : "wav";
    } catch {
      return "wav";
    }
  });

  // Playback & Contextual Loop state
  const [isPlaying, setIsPlaying] = useState<boolean>(false);
  const [playProgress, setPlayProgress] = useState<number>(0);
  const [isLooping, setIsLooping] = useState<boolean>(false);
  const [loopBpm, setLoopBpm] = useState<number>(128);
  const [durationDraft, setDurationDraft] = useState<string>("360");
  const [bpmDraft, setBpmDraft] = useState<string>("128");
  const [editingDuration, setEditingDuration] = useState<boolean>(false);
  const [editingBpm, setEditingBpm] = useState<boolean>(false);

  // Session rack
  const [samples, setSamples] = useState<GeneratedSample[]>(() => loadSavedSamples());
  const [activeSampleId, setActiveSampleId] = useState<string | null>(null);

  const audioBufferRef = useRef<AudioBuffer | null>(null);
  const rafRef = useRef<number | null>(null);
  const loopTimerRef = useRef<number | null>(null);
  const loopStepRef = useRef<number>(0);
  const cachedWavUrlRef = useRef<string | null>(null);
  const cachedMp3UrlRef = useRef<string | null>(null);

  const [showModLayer, setShowModLayer] = useState<boolean>(false);
  const [showManualLayer, setShowManualLayer] = useState<boolean>(false);

  // Dual studio theme (Sombre Mat / Clair Labo) + hardware post-chain state
  const [themeMode, setThemeMode] = useState<ThemeMode>(() => {
    try {
      return localStorage.getItem("osf_theme") === "light" ? "light" : "dark";
    } catch {
      return "dark";
    }
  });
  const [postParams, setPostParams] = useState<PostChainParams>(DEFAULT_POST_CHAIN_PARAMS);
  const [spectrumBins, setSpectrumBins] = useState<number[]>([]);
  const [postMetrics, setPostMetrics] = useState<PostChainMetrics | null>(null);
  const [infoHover, setInfoHover] = useState<string>("");

  const isKickMode = soundType === "kick";
  const isVocalMode = soundType === "vocal_en" || soundType === "vocal_fr";
  const canGenerate = true;
  const loopConfig = useMemo(() => getContextualLoopConfig(soundType), [soundType]);

  useEffect(() => {
    document.documentElement.classList.toggle("dark", themeMode === "dark");
    try {
      localStorage.setItem("osf_theme", themeMode);
    } catch {
      // Ignore storage quota errors
    }
  }, [themeMode]);

  useEffect(() => {
    try {
      localStorage.setItem(STYLE_MODE_STORAGE_KEY, simpleStyleMode ? "1" : "0");
    } catch {
      // Ignore storage quota errors
    }
  }, [simpleStyleMode]);

  useEffect(() => {
    try {
      localStorage.setItem(CHANNEL_MODE_STORAGE_KEY, channelMode);
    } catch {
      // Ignore storage quota errors
    }
  }, [channelMode]);

  useEffect(() => {
    try {
      localStorage.setItem(FILENAME_TEMPLATE_STORAGE_KEY, filenameTemplate);
    } catch {
      // Ignore storage quota errors
    }
  }, [filenameTemplate]);

  useEffect(() => {
    try {
      localStorage.setItem(DRAG_FORMAT_STORAGE_KEY, dragExportFormat);
    } catch {
      // Ignore storage quota errors
    }
  }, [dragExportFormat]);

  // Sync localStorage
  useEffect(() => {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(samples.slice(0, 24)));
    } catch {
      // Ignore storage quota errors
    }
  }, [samples]);

  // Keep lockedKeyId dropdown synced if user edits Sub Fondamental slider directly
  useEffect(() => {
    if (params.lockedKeyId !== lockedKeyId) {
      setLockedKeyId(params.lockedKeyId);
    }
  }, [params.lockedKeyId, lockedKeyId]);

  // Re-render audio & apply Reverse / Normalize + cache WAV ObjectURL
  useEffect(() => {
    let cancelled = false;
    if (!canGenerate) return;
    const renderPromise =
      soundType === "kick"
        ? renderKickOneShot(params, renderSeed)
        : renderPercussionOneShot(
            soundType,
            params,
            renderSeed,
            prompt,
            vocalText
          );

    renderPromise
      .then((res) => {
        if (cancelled) return;
        const post = applyFullPostChain(
          res.audioBuffer,
          reverseEnabled,
          normTargetDb,
          channelMode,
          { ...postParams, tempoBpm: loopBpm }
        );
        audioBufferRef.current = post.audioBuffer;
        setAudioBuffer(post.audioBuffer);
        setWaveform(new Float32Array(post.waveform));
        setSpectrumBins(post.spectrum);
        setPostMetrics(post.metrics);
        setPeakDb(post.peakDb);
        setRmsDb(post.rmsDb);

        const wavBlob = encodeWavBlob(post.audioBuffer);
        const nextUrl = URL.createObjectURL(wavBlob);
        if (cachedWavUrlRef.current) {
          URL.revokeObjectURL(cachedWavUrlRef.current);
        }
        cachedWavUrlRef.current = nextUrl;
        setCachedWavUrl(nextUrl);

        if (dragExportFormat === "mp3") {
          const mp3Blob = encodeMp3Blob(post.audioBuffer, 320);
          const nextMp3Url = URL.createObjectURL(mp3Blob);
          if (cachedMp3UrlRef.current) {
            URL.revokeObjectURL(cachedMp3UrlRef.current);
          }
          cachedMp3UrlRef.current = nextMp3Url;
          setCachedMp3Url(nextMp3Url);
        }
      })
      .catch((err) => {
        console.error("Erreur synthèse Web Audio:", err);
      });
    return () => {
      cancelled = true;
    };
  }, [params, category, soundType, renderSeed, canGenerate, reverseEnabled, normTargetDb, channelMode, dragExportFormat, postParams, loopBpm]);

  const stopPlayheadAnim = useCallback(() => {
    if (rafRef.current !== null) {
      cancelAnimationFrame(rafRef.current);
      rafRef.current = null;
    }
  }, []);

  const triggerSingleAudition = useCallback(
    (bufferOverride?: AudioBuffer, gain = 0.92, semitones = 0) => {
      const target = bufferOverride ?? audioBufferRef.current;
      if (!target) return;

      const rate = semitones === 0 ? 1.0 : Math.pow(2, semitones / 12);
      playAudioBuffer(target, gain, rate);
      stopPlayheadAnim();
      setIsPlaying(true);
      setPlayProgress(0);

      const startTime = performance.now();
      const totalMs = Math.max(110, (target.duration * 1000) / rate);

      const tick = (now: number) => {
        const elapsed = now - startTime;
        const p = Math.min(1, elapsed / totalMs);
        setPlayProgress(p);
        if (p < 1) {
          rafRef.current = requestAnimationFrame(tick);
        } else {
          setIsPlaying(false);
          setPlayProgress(0);
          rafRef.current = null;
        }
      };

      rafRef.current = requestAnimationFrame(tick);
    },
    [stopPlayheadAnim]
  );

  // Contextual 16-step loop sequencer adapted to active instrument family
  useEffect(() => {
    if (!isLooping) {
      if (loopTimerRef.current !== null) {
        window.clearInterval(loopTimerRef.current);
        loopTimerRef.current = null;
      }
      return;
    }

    loopStepRef.current = 0;
    const playStep = () => {
      const curStep = loopStepRef.current % 16;
      const hit = loopConfig.steps.find((s) => s.step === curStep);
      if (hit) {
        triggerSingleAudition(undefined, hit.gain, hit.semitones);
      }
      loopStepRef.current = (curStep + 1) % 16;
    };

    playStep();
    const sixteenthMs = Math.round(60000 / Math.max(60, Math.min(180, loopBpm)) / 4);
    loopTimerRef.current = window.setInterval(playStep, sixteenthMs);

    return () => {
      if (loopTimerRef.current !== null) {
        window.clearInterval(loopTimerRef.current);
        loopTimerRef.current = null;
      }
    };
  }, [isLooping, loopBpm, loopConfig, triggerSingleAudition]);

  // Cleanup on unmount
  useEffect(() => {
    return () => {
      stopPlayheadAnim();
      if (loopTimerRef.current !== null) {
        window.clearInterval(loopTimerRef.current);
      }
      if (cachedWavUrlRef.current) {
        URL.revokeObjectURL(cachedWavUrlRef.current);
      }
      if (cachedMp3UrlRef.current) {
        URL.revokeObjectURL(cachedMp3UrlRef.current);
      }
      batchUrlsRef.current.forEach((u) => URL.revokeObjectURL(u));
    };
  }, [stopPlayheadAnim]);

  // Undo/Redo helpers (strictly capped at 20 actions)
  const pushUndoSnapshot = useCallback((snapshot: UndoSnapshot) => {
    setUndoStack((prev) => [...prev.slice(-(MAX_UNDO_STEPS - 1)), snapshot]);
    setRedoStack([]);
  }, []);

  const commitParamsWithUndo = useCallback(
    (next: KickDspParams, coalesce = false) => {
      const currentSnap: UndoSnapshot = {
        params,
        reverse: reverseEnabled,
        normDb: normTargetDb,
        channelMode,
      };
      if (!coalesce) {
        if (undoTimerRef.current !== null) {
          window.clearTimeout(undoTimerRef.current);
          undoTimerRef.current = null;
          pendingUndoBaseRef.current = null;
        }
        pushUndoSnapshot(currentSnap);
      } else {
        if (!pendingUndoBaseRef.current) {
          pendingUndoBaseRef.current = currentSnap;
        }
        if (undoTimerRef.current !== null) {
          window.clearTimeout(undoTimerRef.current);
        }
        undoTimerRef.current = window.setTimeout(() => {
          if (pendingUndoBaseRef.current) {
            pushUndoSnapshot(pendingUndoBaseRef.current);
            pendingUndoBaseRef.current = null;
          }
          undoTimerRef.current = null;
        }, 260);
      }
      setParams(next);
    },
    [params, reverseEnabled, normTargetDb, channelMode, pushUndoSnapshot]
  );

  const handleUndo = useCallback(() => {
    setUndoStack((prev) => {
      if (prev.length === 0) return prev;
      const last = prev[prev.length - 1];
      setRedoStack((rPrev) => [
        ...rPrev.slice(-(MAX_UNDO_STEPS - 1)),
        { params, reverse: reverseEnabled, normDb: normTargetDb, channelMode },
      ]);
      setParams(last.params);
      setDurationMs(last.params.durationMs);
      setReverseEnabled(last.reverse);
      setNormTargetDb(last.normDb);
      setChannelMode(last.channelMode);
      return prev.slice(0, -1);
    });
  }, [params, reverseEnabled, normTargetDb, channelMode]);

  const handleRedo = useCallback(() => {
    setRedoStack((prev) => {
      if (prev.length === 0) return prev;
      const next = prev[prev.length - 1];
      setUndoStack((uPrev) => [
        ...uPrev.slice(-(MAX_UNDO_STEPS - 1)),
        { params, reverse: reverseEnabled, normDb: normTargetDb, channelMode },
      ]);
      setParams(next.params);
      setDurationMs(next.params.durationMs);
      setReverseEnabled(next.reverse);
      setNormTargetDb(next.normDb);
      setChannelMode(next.channelMode);
      return prev.slice(0, -1);
    });
  }, [params, reverseEnabled, normTargetDb, channelMode]);

  // Global keyboard shortcuts (Space, G, R, M, Ctrl+Z/Y, Escape — disabled while typing)
  const shortcutHandlersRef = useRef({
    play: () => {},
    generate: () => {},
    random: () => {},
  });
  useEffect(() => {
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.key === "Escape") {
        if (showManualLayer) {
          e.preventDefault();
          setShowManualLayer(false);
          return;
        }
        if (showModLayer) {
          e.preventDefault();
          setShowModLayer(false);
          return;
        }
      }
      const target = e.target as HTMLElement | null;
      if (
        target &&
        (target.tagName === "TEXTAREA" ||
          target.tagName === "INPUT" ||
          target.tagName === "SELECT" ||
          target.isContentEditable)
      ) {
        return;
      }
      const mod = e.ctrlKey || e.metaKey;
      const keyLower = e.key.toLowerCase();
      if (mod) {
        if (keyLower === "z" && !e.shiftKey) {
          e.preventDefault();
          handleUndo();
        } else if (keyLower === "y" || (keyLower === "z" && e.shiftKey)) {
          e.preventDefault();
          handleRedo();
        }
        return;
      }
      if (e.altKey) return;
      if (e.code === "Space") {
        e.preventDefault();
        shortcutHandlersRef.current.play();
      } else if (keyLower === "g") {
        e.preventDefault();
        shortcutHandlersRef.current.generate();
      } else if (keyLower === "r") {
        e.preventDefault();
        shortcutHandlersRef.current.random();
      } else if (keyLower === "m") {
        e.preventDefault();
        setShowManualLayer(false);
        setShowModLayer((prev) => !prev);
      } else if (keyLower === "t") {
        e.preventDefault();
        setThemeMode((prev) => (prev === "dark" ? "light" : "dark"));
      }
    };
    window.addEventListener("keydown", onKeyDown);
    return () => window.removeEventListener("keydown", onKeyDown);
  }, [handleUndo, handleRedo, showModLayer, showManualLayer]);

  const handleToggleLock = useCallback((key: LockableParamKey) => {
    setLockedParams((prev) => ({ ...prev, [key]: !prev[key] }));
  }, []);

  const mergeWithLocks = useCallback(
    (incoming: KickDspParams, current: KickDspParams): KickDspParams => {
      const merged: KickDspParams = { ...incoming };
      (Object.keys(lockedParams) as LockableParamKey[]).forEach((k) => {
        if (!lockedParams[k]) return;
        if (k === "tailShape") merged.tailShape = current.tailShape;
        else {
          (merged as unknown as Record<string, number>)[k] = current[k];
          if (k === "endFreqHz") merged.lockedKeyId = current.lockedKeyId;
        }
      });
      return merged;
    },
    [lockedParams]
  );

  const handleXyChange = useCallback(
    (nx: number, ny: number, isStart = false) => {
      if (isStart) {
        xyBaseParamsRef.current = params;
      }
      setXyPos({ x: nx, y: ny });
      const base = xyBaseParamsRef.current;
      const dx = (nx - 0.5) * 2; // -1 (Sombre) .. +1 (Brillant)
      const dy = (ny - 0.5) * 2; // -1 (Sec) .. +1 (Long)
      const clamp = (v: number, lo: number, hi: number) => Math.max(lo, Math.min(hi, v));

      const next: KickDspParams = {
        ...params,
        lowpassCutoffHz: lockedParams.lowpassCutoffHz
          ? params.lowpassCutoffHz
          : Math.round(clamp(base.lowpassCutoffHz * Math.pow(2.4, dx), 280, 10000) / 20) * 20,
        transientToneHz: lockedParams.transientToneHz
          ? params.transientToneHz
          : Math.round(clamp(base.transientToneHz + dx * 1800, 650, 6500) / 50) * 50,
        driveAmount: lockedParams.driveAmount
          ? params.driveAmount
          : Number(clamp(base.driveAmount + dx * 0.25, 0, 1).toFixed(2)),
        bodyDecayMs: lockedParams.bodyDecayMs
          ? params.bodyDecayMs
          : Math.round(clamp(base.bodyDecayMs * Math.pow(1.9, dy), 90, 1150) / 5) * 5,
        pitchDecayMs: lockedParams.pitchDecayMs
          ? params.pitchDecayMs
          : Math.round(clamp(base.pitchDecayMs + dy * 35, 14, 160)),
        subHarmonicBoost: lockedParams.subHarmonicBoost
          ? params.subHarmonicBoost
          : Number(clamp(base.subHarmonicBoost + dy * 0.22, 0, 1).toFixed(2)),
      };
      commitParamsWithUndo(next, true);
    },
    [params, lockedParams, commitParamsWithUndo]
  );

  const handleXyReset = useCallback(() => {
    setXyPos({ x: 0.5, y: 0.5 });
    const base = xyBaseParamsRef.current;
    commitParamsWithUndo(mergeWithLocks(base, params), false);
  }, [params, commitParamsWithUndo, mergeWithLocks]);

  const handleToggleReverse = useCallback(() => {
    pushUndoSnapshot({ params, reverse: reverseEnabled, normDb: normTargetDb, channelMode });
    setReverseEnabled((prev) => !prev);
  }, [params, reverseEnabled, normTargetDb, channelMode, pushUndoSnapshot]);

  const handleSetNormDb = useCallback(
    (nextDb: NormTargetDb) => {
      if (nextDb === normTargetDb) return;
      pushUndoSnapshot({ params, reverse: reverseEnabled, normDb: normTargetDb, channelMode });
      setNormTargetDb(nextDb);
    },
    [params, reverseEnabled, normTargetDb, channelMode, pushUndoSnapshot]
  );

  const handleToggleChannelMode = useCallback(() => {
    pushUndoSnapshot({ params, reverse: reverseEnabled, normDb: normTargetDb, channelMode });
    setChannelMode((prev) => (prev === "stereo" ? "mono" : "stereo"));
  }, [params, reverseEnabled, normTargetDb, channelMode, pushUndoSnapshot]);

  const applySoundTypeDefaults = (nextSound: SoundType) => {
    setSoundType(nextSound);
    setPrompt("");
    setVocalText("");
    setGenerationError(null);
    batchUrlsRef.current.forEach((u) => URL.revokeObjectURL(u));
    batchUrlsRef.current = [];
    setBatchTakes([]);
    setActiveBatchIdx(null);
    setBatchPrefSaved(false);
    const defaultDur = DEFAULT_DURATION_BY_SOUND[nextSound] ?? 420;
    setDurationMs(defaultDur);
    setXyPos({ x: 0.5, y: 0.5 });
    const autoParams = generateLocalKickParams({
      prompt: "",
      genre,
      durationMs: defaultDur,
      lockedKeyId,
      soundType: nextSound,
    });
    const merged: KickDspParams = {
      ...mergeWithLocks(autoParams, params),
      vocalGender,
      vocalFormantShift,
      vocalMelodyMode,
    };
    xyBaseParamsRef.current = merged;
    setAiBaseParams(merged);
    setParams(merged);
  };

  const handleVocalGenderChange = (nextGender: VocalGender) => {
    setVocalGender(nextGender);
    setParams((prev) => ({ ...prev, vocalGender: nextGender }));
  };

  const handleVocalFormantChange = (nextShift: number) => {
    const clamped = Math.max(-1, Math.min(1, Number(nextShift.toFixed(2))));
    setVocalFormantShift(clamped);
    commitParamsWithUndo({ ...params, vocalFormantShift: clamped }, true);
  };

  const handleVocalMelodyChange = (nextMode: VocalMelodyMode) => {
    setVocalMelodyMode(nextMode);
    commitParamsWithUndo({ ...params, vocalMelodyMode: nextMode }, false);
  };

  const handleCategorySwitch = (nextCat: PluginCategory) => {
    setCategory(nextCat);
    const firstOpt = CATEGORY_OPTIONS[nextCat][0];
    if (firstOpt) {
      applySoundTypeDefaults(firstOpt.value);
    }
  };

  const handleKeyLockChange = (nextKeyId: string) => {
    setLockedKeyId(nextKeyId);
    const keyObj = MUSICAL_KEYS.find((k) => k.id === nextKeyId);
    if (keyObj && keyObj.freqHz !== null) {
      commitParamsWithUndo({ ...params, lockedKeyId: keyObj.id, endFreqHz: keyObj.freqHz! }, false);
    } else {
      commitParamsWithUndo({ ...params, lockedKeyId: "free" }, false);
    }
  };

  const handleDurationSliderChange = (nextDuration: number) => {
    setDurationMs(nextDuration);
    commitParamsWithUndo(
      {
        ...params,
        durationMs: nextDuration,
        bodyDecayMs: lockedParams.bodyDecayMs
          ? params.bodyDecayMs
          : Math.min(params.bodyDecayMs, Math.round(nextDuration * 0.92)),
      },
      true
    );
  };

  const handleRandomPrompt = () => {
    setPrompt(generateRandomPrompt(soundType));
    if (isVocalMode && !vocalText.trim()) {
      setVocalText(soundType === "vocal_fr" ? "le gâteau est un mensonge" : "the cake is a lie");
    }
  };

  const handleGenerate = async (e?: React.FormEvent) => {
    if (e) e.preventDefault();
    if (!canGenerate || isGenerating) return;

    if (isVocalMode) {
      if (!vocalText.trim() && !prompt.trim()) {
        setGenerationError("Veuillez saisir une description de voix ou le texte à prononcer.");
        return;
      }
    } else if (!prompt.trim()) {
      setGenerationError("Veuillez saisir une description textuelle pour générer le one-shot.");
      return;
    }

    setGenerationError(null);
    setIsGenerating(true);

    try {
      const syncedMs =
        postParams.tempoSyncDiv !== "free"
          ? Math.max(80, Math.min(2500, Math.round(computeTempoSyncMs(postParams.tempoSyncDiv, loopBpm))))
          : durationMs;
      const rawGenerated = generateLocalKickParams({
        prompt,
        genre,
        durationMs: syncedMs,
        lockedKeyId,
        soundType,
      });
      const generatedParams: KickDspParams = {
        ...mergeWithLocks(rawGenerated, params),
        vocalGender,
        vocalFormantShift,
        vocalMelodyMode,
      };

      pushUndoSnapshot({ params, reverse: reverseEnabled, normDb: normTargetDb, channelMode });
      const nextSeed = Math.floor(Math.random() * 0x7ffffffe) + 1;
      setRenderSeed(nextSeed);
      setXyPos({ x: 0.5, y: 0.5 });
      xyBaseParamsRef.current = generatedParams;
      setAiBaseParams(generatedParams);
      setParams(generatedParams);
      setDurationMs(generatedParams.durationMs);
      setActiveBatchIdx(null);
      setBatchPrefSaved(false);

      const effectiveVocalText = isVocalMode ? vocalText.trim() : "";
      const rendered = isKickMode
        ? await renderKickOneShot(generatedParams, nextSeed)
        : await renderPercussionOneShot(
            soundType,
            generatedParams,
            nextSeed,
            prompt,
            effectiveVocalText
          );
      const post = applyFullPostChain(
        rendered.audioBuffer,
        reverseEnabled,
        normTargetDb,
        channelMode,
        { ...postParams, tempoBpm: loopBpm }
      );
      audioBufferRef.current = post.audioBuffer;
      setAudioBuffer(post.audioBuffer);
      setWaveform(new Float32Array(post.waveform));
      setSpectrumBins(post.spectrum);
      setPostMetrics(post.metrics);
      setPeakDb(post.peakDb);
      setRmsDb(post.rmsDb);

      const newSample: GeneratedSample = {
        id: `${Date.now()}_${Math.random().toString(36).slice(2, 7)}`,
        createdAt: Date.now(),
        prompt: prompt.trim(),
        vocalText: isVocalMode ? effectiveVocalText : undefined,
        vocalGender: isVocalMode ? vocalGender : undefined,
        vocalFormantShift: isVocalMode ? vocalFormantShift : undefined,
        vocalMelodyMode: isVocalMode ? vocalMelodyMode : undefined,
        genre,
        category,
        soundType,
        params: generatedParams,
        aiBaseParams: generatedParams,
        peakDb: post.peakDb,
        rmsDb: post.rmsDb,
        rating: 0,
        feedbackSubmitted: false,
      };

      setSamples((prev) => [newSample, ...prev].slice(0, 24));
      setActiveSampleId(newSample.id);
      triggerSingleAudition(post.audioBuffer);
    } catch (err: unknown) {
      const msg =
        err instanceof Error ? err.message : "Erreur inattendue lors de la synthèse locale.";
      setGenerationError(msg);
    } finally {
      setIsGenerating(false);
    }
  };

  const handleBatchGenerate = async () => {
    if (!canGenerate || isGenerating) return;
    if (isVocalMode) {
      if (!vocalText.trim() && !prompt.trim()) {
        setGenerationError("Veuillez saisir une description de voix ou le texte à prononcer.");
        return;
      }
    } else if (!prompt.trim()) {
      setGenerationError("Veuillez saisir une description textuelle pour générer 4 variantes.");
      return;
    }

    setGenerationError(null);
    setIsGenerating(true);
    setBatchPrefSaved(false);
    const labels: ("A" | "B" | "C" | "D")[] = ["A", "B", "C", "D"];

    try {
      const rawBase = generateLocalKickParams({
        prompt,
        genre,
        durationMs,
        lockedKeyId,
        soundType,
      });
      const baseParams: KickDspParams = {
        ...mergeWithLocks(rawBase, params),
        vocalGender,
        vocalFormantShift,
        vocalMelodyMode,
      };
      const effectiveVocalText = isVocalMode ? vocalText.trim() : "";

      const takes: BatchTakeItem[] = [];
      const newUrls: string[] = [];
      for (let i = 0; i < 4; i++) {
        const seed = Math.floor(Math.random() * 0x7ffffffe) + 1;
        const jitter = (factor: number, lo: number, hi: number, v: number) =>
          Math.max(lo, Math.min(hi, v * (1 + (i - 1.5) * factor)));
        const variantParams: KickDspParams = {
          ...baseParams,
          driveAmount: lockedParams.driveAmount
            ? baseParams.driveAmount
            : Number(jitter(0.08, 0.02, 0.96, baseParams.driveAmount).toFixed(2)),
          lowpassCutoffHz: lockedParams.lowpassCutoffHz
            ? baseParams.lowpassCutoffHz
            : Math.round(jitter(0.07, 320, 14000, baseParams.lowpassCutoffHz)),
        };
        const rendered = isKickMode
          ? await renderKickOneShot(variantParams, seed)
          : await renderPercussionOneShot(
              soundType,
              variantParams,
              seed,
              prompt,
              effectiveVocalText
            );
        const post = applyFullPostChain(
          rendered.audioBuffer,
          reverseEnabled,
          normTargetDb,
          channelMode,
          { ...postParams, tempoBpm: loopBpm }
        );
        const wavUrl = URL.createObjectURL(encodeWavBlob(post.audioBuffer));
        newUrls.push(wavUrl);
        takes.push({
          label: labels[i],
          seed,
          params: variantParams,
          audioBuffer: post.audioBuffer,
          waveform: new Float32Array(post.waveform),
          peakDb: post.peakDb,
          rmsDb: post.rmsDb,
          wavUrl,
        });
      }

      batchUrlsRef.current.forEach((u) => URL.revokeObjectURL(u));
      batchUrlsRef.current = newUrls;
      batchIdRef.current = `batch_${Date.now()}_${Math.random().toString(36).slice(2, 6)}`;
      setBatchTakes(takes);
      setActiveBatchIdx(0);
      setRenderSeed(takes[0].seed);
      setParams(takes[0].params);
      setAiBaseParams(takes[0].params);
      xyBaseParamsRef.current = takes[0].params;
      audioBufferRef.current = takes[0].audioBuffer;
      setAudioBuffer(takes[0].audioBuffer);
      setWaveform(takes[0].waveform);
      setPeakDb(takes[0].peakDb);
      setRmsDb(takes[0].rmsDb);
      setExportStatus("4 variantes générées — cliquez A / B / C / D pour écouter et mémoriser la meilleure prise.");
      triggerSingleAudition(takes[0].audioBuffer);
    } catch (err: unknown) {
      setGenerationError(err instanceof Error ? err.message : "Erreur lors de la génération Batch ×4.");
    } finally {
      setIsGenerating(false);
    }
  };

  const handleSelectBatchTake = async (idx: number) => {
    const take = batchTakes[idx];
    if (!take) return;
    setActiveBatchIdx(idx);
    setRenderSeed(take.seed);
    setParams(take.params);
    audioBufferRef.current = take.audioBuffer;
    setAudioBuffer(take.audioBuffer);
    setWaveform(take.waveform);
    setPeakDb(take.peakDb);
    setRmsDb(take.rmsDb);
    triggerSingleAudition(take.audioBuffer);

    const payload = {
      batchId: batchIdRef.current || `batch_${Date.now()}`,
      category,
      soundType,
      genre,
      lockedKeyId: take.params.lockedKeyId || "free",
      prompt: prompt.trim(),
      vocalText: isVocalMode ? vocalText.trim() : "",
      vocalGender,
      vocalFormantShift,
      vocalMelodyMode,
      chosenIndex: idx,
      candidates: batchTakes.map((t) => ({
        label: t.label,
        seed: t.seed,
        peakDb: t.peakDb,
        rmsDb: t.rmsDb,
      })),
      params: take.params,
    };

    try {
      const existingRaw = localStorage.getItem(BATCH_PREF_STORAGE_KEY);
      const existing = existingRaw ? (JSON.parse(existingRaw) as unknown[]) : [];
      localStorage.setItem(
        BATCH_PREF_STORAGE_KEY,
        JSON.stringify([{ ...payload, timestamp: new Date().toISOString() }, ...existing].slice(0, 120))
      );
    } catch {
      // Ignore storage quota errors
    }

    try {
      const resp = await fetch("/api/batch-preference", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(payload),
      });
      if (resp.ok) {
        setBatchPrefSaved(true);
        setExportStatus(`Prise ${take.label} mémorisée pour l'entraînement IA (batch_preferences.jsonl).`);
        window.setTimeout(() => setExportStatus(null), 3500);
      } else {
        setExportStatus(`Prise ${take.label} sélectionnée et stockée localement.`);
      }
    } catch {
      setExportStatus(`Prise ${take.label} sélectionnée (stockée en local dans le navigateur).`);
    }
  };

  shortcutHandlersRef.current = {
    play: () => {
      if (isLooping) setIsLooping(false);
      else triggerSingleAudition();
    },
    generate: () => {
      void handleGenerate();
    },
    random: () => {
      handleRandomPrompt();
    },
  };

  const smartExportBaseName = useMemo(
    () =>
      formatSmartFilename(filenameTemplate, {
        cat: category,
        sound: soundType,
        genre,
        keyId: lockedKeyId,
        bpm: loopBpm,
        seed: renderSeed,
      }),
    [filenameTemplate, category, soundType, genre, lockedKeyId, loopBpm, renderSeed]
  );

  const handleExportMp3 = () => {
    if (!audioBuffer) return;
    const blob = encodeMp3Blob(audioBuffer, 320);
    const filename = `${smartExportBaseName}.mp3`;
    triggerDownload(blob, filename);
    setExportStatus(`Exporté : ${filename} (320 kbps prêt pour FL Studio)`);
    window.setTimeout(() => setExportStatus(null), 4500);
  };

  const handleExportWav = () => {
    if (!audioBuffer) return;
    const blob = encodeWavBlob(audioBuffer);
    const filename = `${smartExportBaseName}.wav`;
    triggerDownload(blob, filename);
    setExportStatus(`Exporté : ${filename} (PCM 16-bit prêt pour FL Studio)`);
    window.setTimeout(() => setExportStatus(null), 4500);
  };

  const handleDragToFlStart = (e: React.DragEvent<HTMLButtonElement>) => {
    const activeUrl = dragExportFormat === "mp3" ? cachedMp3Url : cachedWavUrl;
    if (!activeUrl) {
      e.preventDefault();
      return;
    }
    const ext = dragExportFormat;
    const mime = ext === "mp3" ? "audio/mpeg" : "audio/wav";
    const filename = `${smartExportBaseName}.${ext}`;
    e.dataTransfer.effectAllowed = "copy";
    e.dataTransfer.setData("DownloadURL", `${mime}:${filename}:${activeUrl}`);
    e.dataTransfer.setData("text/plain", filename);
    setExportStatus(
      `Glissement actif pour ${filename} — relâchez sur votre bureau ou dans FL Studio (via hôte VST3/Electron).`
    );
  };

  const handleDragToFlClick = () => {
    if (!audioBuffer) return;
    if (dragExportFormat === "mp3") handleExportMp3();
    else handleExportWav();
    setExportStatus(
      `Maintenez le bouton enfoncé et glissez vers votre dossier/DAW (${dragExportFormat.toUpperCase()} : ${smartExportBaseName}.${dragExportFormat}).`
    );
  };

  const handleLoadSample = (sample: GeneratedSample) => {
    setCategory(sample.category);
    setSoundType(sample.soundType);
    setGenre(sample.genre);
    setPrompt(sample.prompt);
    setVocalText(sample.vocalText ?? "");
    const nextGender: VocalGender = sample.vocalGender ?? sample.params.vocalGender ?? "female";
    setVocalGender(nextGender);
    setDurationMs(sample.params.durationMs);
    setLockedKeyId(sample.params.lockedKeyId || "free");
    setAiBaseParams(sample.aiBaseParams ?? sample.params);
    setParams({ ...sample.params, vocalGender: nextGender });
    setActiveSampleId(sample.id);
  };

  const handlePlaySample = async (sample: GeneratedSample) => {
    handleLoadSample(sample);
    const rendered =
      sample.soundType === "kick"
        ? await renderKickOneShot(sample.params)
        : await renderPercussionOneShot(
            sample.soundType,
            sample.params,
            0,
            sample.prompt,
            sample.vocalText ?? ""
          );
    const post = applyFullPostChain(
      rendered.audioBuffer,
      reverseEnabled,
      normTargetDb,
      channelMode,
      { ...postParams, tempoBpm: loopBpm }
    );
    triggerSingleAudition(post.audioBuffer);
  };

  const handleDeleteSample = (id: string) => {
    setSamples((prev) => prev.filter((s) => s.id !== id));
    if (activeSampleId === id) {
      setActiveSampleId(null);
    }
  };

  const handleRateSample = (id: string, rating: number) => {
    setSamples((prev) =>
      prev.map((s) =>
        s.id === id
          ? {
              ...s,
              rating,
              feedbackSubmitted: s.feedbackSubmitted && s.rating === rating,
            }
          : s
      )
    );
  };

  const handleSubmitSampleFeedback = async (sample: GeneratedSample) => {
    const rating = sample.rating ?? 0;
    if (rating < 1 || rating > 5 || sample.feedbackSubmitting) return;

    // Si le sample évalué est celui en cours d'édition, on sauvegarde aussi les derniers réglages DSP écoutés
    const effectiveParams = sample.id === activeSampleId ? params : sample.params;
    const effectiveAiBase = sample.aiBaseParams ?? (sample.id === activeSampleId ? aiBaseParams : sample.params);

    setSamples((prev) =>
      prev.map((s) => (s.id === sample.id ? { ...s, feedbackSubmitting: true } : s))
    );

    try {
      const rendered =
        sample.soundType === "kick"
          ? await renderKickOneShot(effectiveParams)
          : await renderPercussionOneShot(
              sample.soundType,
              effectiveParams,
              0,
              sample.prompt,
              sample.vocalText ?? ""
            );

      const wavBlob = encodeWavBlob(rendered.audioBuffer);
      const wavBase64 = await blobToBase64(wavBlob);

      const response = await fetch("/api/feedback", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          id: sample.id,
          rating,
          prompt: sample.prompt,
          genre: sample.genre,
          soundType: sample.soundType,
          lockedKeyId: effectiveParams.lockedKeyId || "free",
          params: effectiveParams,
          aiBaseParams: effectiveAiBase,
          peakDb: rendered.peakDb,
          rmsDb: rendered.rmsDb,
          wavBase64,
        }),
      });

      const payload = await response.json().catch(() => ({}));
      if (!response.ok) {
        throw new Error(typeof payload.error === "string" ? payload.error : "Erreur serveur /api/feedback");
      }

      setSamples((prev) =>
        prev.map((s) =>
          s.id === sample.id
            ? {
                ...s,
                params: effectiveParams,
                aiBaseParams: effectiveAiBase,
                peakDb: rendered.peakDb,
                rmsDb: rendered.rmsDb,
                rating,
                feedbackSubmitted: true,
                feedbackSubmitting: false,
                feedbackSubmittedAt: Date.now(),
              }
            : s
        )
      );
      setExportStatus(
        `Feedback ${rating}/5 enregistré (${payload.audioFile || "model/data/human_feedback/feedback.jsonl"})`
      );
      window.setTimeout(() => setExportStatus(null), 5000);
    } catch (err: unknown) {
      const msg = err instanceof Error ? err.message : "Erreur lors de l'envoi du feedback.";
      setSamples((prev) =>
        prev.map((s) => (s.id === sample.id ? { ...s, feedbackSubmitting: false } : s))
      );
      setGenerationError(
        `${msg} Vous pouvez toujours exporter vos notes en JSONL via « Exporter feedback (.jsonl) ».`
      );
    }
  };

  const handleExportFeedbackJsonl = () => {
    const rated = samples.filter((s) => (s.rating ?? 0) >= 1);
    if (rated.length === 0) return;

    const soundMap: Record<string, number> = {
      kick: 0,
      snare: 1,
      hihat: 2,
      synth_lead: 3,
      vocal_en: 4,
      bass: 5,
      openhat: 6,
      tom: 7,
      bell: 8,
      flute: 9,
      harp: 10,
      violin: 11,
      piano: 12,
      guitar: 13,
      accordion: 14,
      riser: 15,
      trumpet: 16,
      noise_texture: 17,
      synth_pad: 18,
      synth_stab: 19,
      synth_acid: 20,
      synth_brass: 21,
      pluck: 22,
      vocal_fr: 23,
      ...EXTENDED_SOUND_ID_MAP,
    };

    const lines = rated.map((s) =>
      JSON.stringify({
        id: s.id,
        timestamp: new Date(s.feedbackSubmittedAt ?? s.createdAt).toISOString(),
        source: "web_export",
        rating: s.rating,
        rating_norm: Number((((s.rating ?? 1) - 1) / 4).toFixed(4)),
        prompt: s.prompt,
        genre: s.genre,
        sound_type: soundMap[s.soundType] ?? 0,
        sound_type_name: s.soundType,
        duration_ms: s.params.durationMs,
        locked_key_id: s.params.lockedKeyId,
        sub_hz: s.params.endFreqHz,
        peak_db: s.peakDb,
        rms_db: s.rmsDb,
        dsp_params: s.params,
        ai_baseline_dsp_params: s.aiBaseParams ?? s.params,
      })
    );
    const blob = new Blob([lines.join("\n") + "\n"], { type: "application/x-ndjson" });
    triggerDownload(blob, "oneshot_feedback_web.jsonl");
    setExportStatus(`${rated.length} évaluation(s) exportée(s) vers oneshot_feedback_web.jsonl`);
    window.setTimeout(() => setExportStatus(null), 4500);
  };

  const activeSample = useMemo(
    () => samples.find((s) => s.id === activeSampleId) ?? null,
    [samples, activeSampleId]
  );

  const hasAiDiff = useMemo(() => {
    return (
      params.startFreqHz !== aiBaseParams.startFreqHz ||
      params.endFreqHz !== aiBaseParams.endFreqHz ||
      params.lockedKeyId !== aiBaseParams.lockedKeyId ||
      params.pitchDecayMs !== aiBaseParams.pitchDecayMs ||
      params.bodyDecayMs !== aiBaseParams.bodyDecayMs ||
      params.transientClickGain !== aiBaseParams.transientClickGain ||
      params.transientToneHz !== aiBaseParams.transientToneHz ||
      params.driveAmount !== aiBaseParams.driveAmount ||
      params.subHarmonicBoost !== aiBaseParams.subHarmonicBoost ||
      params.lowpassCutoffHz !== aiBaseParams.lowpassCutoffHz ||
      params.punchBoostDb !== aiBaseParams.punchBoostDb ||
      params.tailShape !== aiBaseParams.tailShape
    );
  }, [params, aiBaseParams]);

  const currentDropdownOptions = CATEGORY_OPTIONS[category] ?? CATEGORY_OPTIONS.drums;
  const activeAccent = CATEGORY_ACCENTS[category] ?? CATEGORY_ACCENTS.drums;
  const rootAccentStyle = {
    "--hw-accent": activeAccent.accent,
    "--hw-accent-bright": activeAccent.bright,
    "--hw-accent-dim": activeAccent.dim,
  } as React.CSSProperties;

  return (
    <div className="min-h-screen text-[var(--hw-text)] flex flex-col" style={rootAccentStyle}>
      {/* Top Bar */}
      <header className="border-b border-[var(--hw-border-strong)] bg-[var(--hw-surface-header)]">
        <div className="max-w-6xl mx-auto px-6 py-2.5 flex items-center justify-between gap-8">
          <a
            href="#plugin-studio"
            className="font-display text-lg font-bold tracking-[0.06em] uppercase text-[var(--hw-text)] flex items-center gap-2.5 whitespace-nowrap shrink-0"
          >
            <svg width="20" height="20" viewBox="0 0 24 24" fill="none" aria-hidden="true">
              <rect x="2" y="2" width="20" height="20" rx="2" stroke="var(--hw-accent)" strokeWidth="1.6" />
              <path d="M5 13H8L10 7L12.5 17L15 10L16.5 13H19" stroke="var(--hw-accent)" strokeWidth="1.7" strokeLinecap="round" strokeLinejoin="round" />
            </svg>
            <span>OneShot Forge</span>
          </a>

          <nav className="hidden md:flex items-center gap-6 text-[11px] font-mono uppercase tracking-[0.1em] text-[var(--hw-text-muted)]">
            <a href="#plugin-studio" className="hover:text-[var(--hw-accent)] transition-colors whitespace-nowrap shrink-0">
              Générateur
            </a>
            <button
              type="button"
              onClick={() => setShowModLayer((v) => !v)}
              className={`hover:text-[var(--hw-accent)] transition-colors whitespace-nowrap shrink-0 cursor-pointer uppercase tracking-[0.1em] ${
                showModLayer ? "text-[var(--hw-accent)]" : ""
              }`}
            >
              DSP &amp; Master
            </button>
            <a href="#sample-rack" className="hover:text-[var(--hw-accent)] transition-colors whitespace-nowrap shrink-0">
              Rack Samples
            </a>
          </nav>

          <div className="flex items-center gap-2 shrink-0">
            <button
              type="button"
              onClick={() => setThemeMode((prev) => (prev === "dark" ? "light" : "dark"))}
              onMouseEnter={() => setInfoHover("Thème d'affichage (touche T) — Sombre Mat / Clair Labo.")}
              onMouseLeave={() => setInfoHover("")}
              aria-label="Changer le thème (touche T)"
              title="Thème Sombre Mat / Clair Labo (T)"
              className="hw-btn-3d w-8 h-8"
            >
              {themeMode === "dark" ? (
                <Sun className="w-3.5 h-3.5 hw-led-icon" strokeWidth={1.6} />
              ) : (
                <Moon className="w-3.5 h-3.5 hw-led-icon" strokeWidth={1.6} />
              )}
            </button>
            <button
              type="button"
              onClick={handleExportMp3}
              disabled={!audioBuffer}
              className="hw-btn-3d hw-btn-3d-primary px-3.5 py-1.5 text-xs font-semibold whitespace-nowrap shrink-0"
            >
              <Download className="w-3.5 h-3.5 hw-led-icon" strokeWidth={1.5} />
              <span>Exporter MP3</span>
            </button>
          </div>
        </div>
      </header>

      <main id="plugin-studio" className="flex-1 max-w-6xl w-full mx-auto px-6 py-6 space-y-6">
        {/* Compact Main Hardware Rack Chassis */}
        <section
          aria-label="Interface du Plugin VST One-Shot"
          className="hw-chassis overflow-hidden relative"
        >
          {/* Corner hardware mounting screws */}
          <span className="hw-screw absolute top-2 left-2 z-20" aria-hidden="true" />
          <span className="hw-screw absolute top-2 right-2 z-20" aria-hidden="true" />
          <span className="hw-screw absolute bottom-2 left-2 z-20" aria-hidden="true" />
          <span className="hw-screw absolute bottom-2 right-2 z-20" aria-hidden="true" />

          {/* Plugin Top Control Bar */}
          <div className="hw-header-plate px-6 py-3 flex flex-col gap-2.5 relative">
            <div className="flex items-center gap-3.5 min-w-0">
              <button
                type="button"
                role="switch"
                aria-checked={simpleStyleMode}
                aria-label={simpleStyleMode ? "Passer en mode technique Pro" : "Passer en mode Style de jeu"}
                title={simpleStyleMode ? "Revenir aux termes techniques (Pro)" : "Afficher les contrôles Style de Jeu contextuels"}
                onClick={() => setSimpleStyleMode((prev) => !prev)}
                className="w-[50px] flex flex-col items-center justify-center gap-1 cursor-pointer shrink-0 select-none rounded-[2px]"
              >
                <span className="hw-slide-switch">
                  <span
                    className={`hw-slide-actuator ${
                      simpleStyleMode ? "hw-slide-actuator-bot" : "hw-slide-actuator-top"
                    }`}
                  />
                </span>
                <span className="w-[50px] h-[14px] flex items-center justify-center gap-1 bg-[#0E1116] border border-[#2B3340] rounded-[2px] text-[9px] font-mono font-semibold tracking-[0.06em]" style={{ color: "var(--hw-accent)" }}>
                  <span
                    className="w-1.5 h-1.5 rounded-[1px] shrink-0"
                    style={{
                      backgroundColor: simpleStyleMode ? "var(--hw-accent-bright)" : "#181E27",
                      border: "1px solid var(--hw-accent)",
                    }}
                    aria-hidden="true"
                  />
                  <span className="w-[30px] text-center">{simpleStyleMode ? "STYLE" : "PRO"}</span>
                </span>
              </button>

              <div
                role="tablist"
                aria-label="Catégorie d'instrument"
                className="hw-subpanel flex-1 flex flex-wrap items-center gap-1 p-1"
              >
                {CATEGORY_TABS.map((tab) => {
                  const active = category === tab.id;
                  const tabAccent = CATEGORY_ACCENTS[tab.id];
                  return (
                    <button
                      key={tab.id}
                      type="button"
                      role="tab"
                      aria-selected={active}
                      onClick={() => handleCategorySwitch(tab.id)}
                      className={`hw-btn-3d flex-1 min-w-[78px] justify-center px-2 py-1.5 text-[11px] font-semibold whitespace-nowrap shrink-0 ${
                        active ? "hw-btn-3d-active" : ""
                      }`}
                      style={
                        active
                          ? {
                              borderColor: tabAccent.accent,
                              color: tabAccent.bright,
                            }
                          : undefined
                      }
                    >
                      <span
                        className="hw-led-pip"
                        aria-hidden="true"
                        style={{
                          backgroundColor: active ? tabAccent.accent : `color-mix(in srgb, ${tabAccent.accent} 58%, #151921)`,
                          borderColor: active ? tabAccent.bright : tabAccent.accent,
                        }}
                      />
                      <span>{tab.label}</span>
                    </button>
                  );
                })}
              </div>
            </div>

            {/* Bottom header row: Dropdowns + physical horizontal Durée fader */}
            <div className="flex flex-wrap items-center justify-between gap-3">
              <div className="flex flex-wrap items-center gap-3">
                <div className="flex items-center gap-2">
                  <label
                    htmlFor="sound-type-select"
                    className="text-[11px] font-mono uppercase tracking-wider text-[#8592A3] whitespace-nowrap"
                  >
                    {category === "vocals" ? "Langue" : "Son"}
                  </label>
                  <select
                    id="sound-type-select"
                    value={soundType}
                    onChange={(e) => applySoundTypeDefaults(e.target.value as SoundType)}
                    className="hw-input text-xs font-medium px-2.5 py-1.5 cursor-pointer"
                  >
                    {currentDropdownOptions.map((opt) => (
                      <option key={opt.value} value={opt.value} className="bg-[#0E1116]">
                        {opt.label}
                      </option>
                    ))}
                  </select>
                </div>

                {category === "vocals" && (
                  <div className="flex items-center gap-2">
                    <label
                      htmlFor="vocal-gender-select"
                      className="text-[11px] font-mono uppercase tracking-wider text-[#8592A3] whitespace-nowrap"
                    >
                      Voix
                    </label>
                    <select
                      id="vocal-gender-select"
                      value={vocalGender}
                      onChange={(e) => handleVocalGenderChange(e.target.value as VocalGender)}
                      title="Sélection du timbre vocal (Femme / Homme) actif sur les 4 combinaisons EN/FR via Kokoro-82M."
                      className="hw-input text-xs font-medium px-2.5 py-1.5 cursor-pointer"
                    >
                      <option value="female" className="bg-[#0E1116]">
                        Femme
                      </option>
                      <option value="male" className="bg-[#0E1116]">
                        Homme
                      </option>
                    </select>
                  </div>
                )}

                {category === "vocals" && (
                  <div className="flex items-center gap-2">
                    <label
                      htmlFor="vocal-melody-select"
                      className="text-[11px] font-mono uppercase tracking-wider text-[#8592A3] whitespace-nowrap"
                    >
                      Prosodie
                    </label>
                    <select
                      id="vocal-melody-select"
                      value={vocalMelodyMode}
                      onChange={(e) => handleVocalMelodyChange(e.target.value as VocalMelodyMode)}
                      title="Contour mélodique appliqué uniquement aux voix : parlé, montant, descendant, arche, vocal chop trap ou ad-lib vibrato."
                      className="hw-input text-xs font-medium px-2.5 py-1.5 cursor-pointer"
                    >
                      {VOCAL_MELODY_OPTIONS.map((opt) => (
                        <option key={opt.value} value={opt.value} className="bg-[#0E1116]">
                          {opt.label}
                        </option>
                      ))}
                    </select>
                  </div>
                )}

                {category === "vocals" && (
                  <div className="hw-subpanel px-2.5 py-1 flex items-center gap-2">
                    <label
                      htmlFor="vocal-formant-slider"
                      className="text-[10.5px] font-mono uppercase tracking-wider text-[#8592A3] whitespace-nowrap"
                    >
                      Formant
                    </label>
                    <div className="hw-h-fader-wrap">
                      <input
                        id="vocal-formant-slider"
                        type="range"
                        min={-1}
                        max={1}
                        step={0.05}
                        value={vocalFormantShift}
                        onChange={(e) => handleVocalFormantChange(Number(e.target.value))}
                        title="Décalage de formants indépendant du pitch : épaissir (<0) ou éclaircir (>0) sans effet chipmunk."
                        className="studio-slider w-20"
                      />
                    </div>
                    <span className="text-[10.5px] font-mono tabular-nums text-[#DCE4EE] w-10 text-right">
                      {vocalFormantShift > 0 ? "+" : ""}
                      {Math.round(vocalFormantShift * 100)}%
                    </span>
                  </div>
                )}

                <div className="flex items-center gap-2">
                  <label
                    htmlFor="genre-select"
                    className="text-[11px] font-mono uppercase tracking-wider text-[#8592A3] whitespace-nowrap"
                  >
                    Genre
                  </label>
                  <select
                    id="genre-select"
                    value={genre}
                    onChange={(e) => setGenre(e.target.value)}
                    className="hw-input text-xs font-medium px-2.5 py-1.5 cursor-pointer"
                  >
                    {GENRES.map((g) => (
                      <option key={g} value={g} className="bg-[#0E1116]">
                        {g}
                      </option>
                    ))}
                  </select>
                </div>

                <div className="flex items-center gap-2">
                  <label
                    htmlFor="key-lock-select"
                    className="text-[11px] font-mono uppercase tracking-wider text-[#8592A3] whitespace-nowrap"
                  >
                    Tonalité Sub
                  </label>
                  <select
                    id="key-lock-select"
                    value={lockedKeyId}
                    onChange={(e) => handleKeyLockChange(e.target.value)}
                    className={`hw-input text-xs font-mono px-2.5 py-1.5 cursor-pointer ${
                      lockedKeyId !== "free" ? "border-[var(--hw-accent)] text-[var(--hw-accent-bright)]" : ""
                    }`}
                  >
                    {MUSICAL_KEYS.map((k) => (
                      <option key={k.id} value={k.id} className="bg-[#0E1116]">
                        {k.label}
                      </option>
                    ))}
                  </select>
                </div>
              </div>

              {/* Fixed-width vertical analog slide switch for Mono / Stéréo between Tonalité Sub and Durée */}
              <button
                type="button"
                role="switch"
                aria-checked={channelMode === "stereo"}
                aria-label={
                  channelMode === "stereo"
                    ? "Sortie Stéréo active — cliquer pour passer en Mono"
                    : "Sortie Mono active — cliquer pour passer en Stéréo"
                }
                title={
                  channelMode === "stereo"
                    ? "Sortie STÉRÉO (sub centré, élargissement > 180 Hz) — cliquer pour MONO"
                    : "Sortie MONO (L=R centré) — cliquer pour STÉRÉO"
                }
                onClick={handleToggleChannelMode}
                className="w-[56px] flex flex-col items-center justify-center gap-1 cursor-pointer shrink-0 select-none focus-visible:outline-2 focus-visible:outline-[var(--hw-accent)] focus-visible:outline-offset-2 rounded-[2px]"
              >
                <span className="hw-slide-switch">
                  <span
                    className={`hw-slide-actuator ${
                      channelMode === "stereo" ? "hw-slide-actuator-bot" : "hw-slide-actuator-top"
                    }`}
                  />
                </span>
                <span className="w-[56px] h-[14px] flex items-center justify-center gap-1 bg-[#0E1116] border border-[#2B3340] rounded-[2px] text-[8.5px] font-mono font-semibold tracking-[0.04em]" style={{ color: "var(--hw-accent)" }}>
                  <span
                    className="w-1.5 h-1.5 rounded-[1px] shrink-0"
                    style={{
                      backgroundColor: channelMode === "stereo" ? "var(--hw-accent-bright)" : "#181E27",
                      border: "1px solid var(--hw-accent)",
                    }}
                    aria-hidden="true"
                  />
                  <span className="w-[38px] text-center">
                    {channelMode === "stereo" ? "STÉRÉO" : "MONO"}
                  </span>
                </span>
              </button>

              {/* Horizontal physical synth fader for Durée with inline editable numeric input */}
              <div className="hw-subpanel px-3.5 py-1.5 flex items-center gap-3">
                <label
                  htmlFor="duration-range"
                  className="text-[11px] font-mono uppercase tracking-wider text-[#8592A3] whitespace-nowrap"
                >
                  Durée
                </label>
                <div className="hw-h-fader-wrap">
                  <input
                    id="duration-range"
                    type="range"
                    min={150}
                    max={3500}
                    step={10}
                    value={durationMs}
                    onPointerDown={() => setEditingDuration(false)}
                    onChange={(e) => {
                      setEditingDuration(false);
                      handleDurationSliderChange(Number(e.target.value));
                    }}
                    className="studio-slider w-40"
                  />
                </div>
                <div className="flex items-center gap-1 shrink-0">
                  <input
                    type="text"
                    inputMode="numeric"
                    aria-label="Durée exacte en millisecondes"
                    value={editingDuration ? durationDraft : String(durationMs)}
                    onFocus={(e) => {
                      setEditingDuration(true);
                      setDurationDraft(String(durationMs));
                      e.currentTarget.select();
                    }}
                    onChange={(e) => setDurationDraft(e.target.value)}
                    onBlur={() => {
                      setEditingDuration(false);
                      const v = Number.parseInt(durationDraft.replace(/[^0-9]/g, ""), 10);
                      if (Number.isFinite(v)) {
                        handleDurationSliderChange(Math.max(150, Math.min(3500, Math.round(v / 10) * 10)));
                      } else {
                        setDurationDraft(String(durationMs));
                      }
                    }}
                    onKeyDown={(e) => {
                      if (e.key === "Enter") e.currentTarget.blur();
                      if (e.key === "Escape") {
                        setDurationDraft(String(durationMs));
                        setEditingDuration(false);
                        e.currentTarget.blur();
                      }
                    }}
                    className="hw-readout-input w-[46px] px-1 py-0.5 text-[11px] text-right"
                  />
                  <span className="text-[10.5px] font-mono text-[#8592A3]">ms</span>
                </div>
              </div>
            </div>
          </div>

          {/* Compact Plugin Body (Modification audio opens as an overlay layer above) */}
          <div className="p-5 space-y-4 relative min-h-[430px]">
            {/* Prompt Input & 3D LED Action Buttons */}
            <form onSubmit={handleGenerate} className="hw-subpanel p-4 space-y-3">
              <div className="flex items-center justify-between gap-2">
                <label
                  htmlFor="kick-prompt-input"
                  className="hw-micro-label"
                >
                  {isVocalMode ? "SYNTHÈSE VOCALE" : "PROMPT"}
                </label>
                <span className="text-[10px] font-mono text-[var(--hw-text-muted)] uppercase tracking-[0.08em]">
                  {postParams.tempoSyncDiv !== "free"
                    ? `SYNC ${postParams.tempoSyncDiv} · ${loopBpm} BPM`
                    : "LOCAL DSP"}
                </span>
              </div>

              <div className="flex flex-col lg:flex-row gap-3 items-stretch">
                {isVocalMode ? (
                  <div className="flex-1 grid grid-cols-1 md:grid-cols-2 gap-3">
                    <div className="flex flex-col gap-1">
                      <label htmlFor="kick-prompt-input" className="hw-micro-label">
                        Description de la voix
                      </label>
                      <textarea
                        id="kick-prompt-input"
                        rows={3}
                        value={prompt}
                        onChange={(e) => setPrompt(e.target.value)}
                        placeholder={
                          soundType === "vocal_fr"
                            ? "Ex : Voix d'homme grave et robotique, vocoder net..."
                            : "Ex : Deep male robot vocoder voice, crisp tone..."
                        }
                        className="hw-input flex-1 px-3.5 py-2 text-sm placeholder:text-[#5C697D] resize-none"
                      />
                    </div>
                    <div className="flex flex-col gap-1">
                      <label htmlFor="vocal-text-input" className="hw-micro-label">
                        Texte à prononcer ({soundType === "vocal_fr" ? "Français" : "English"})
                      </label>
                      <textarea
                        id="vocal-text-input"
                        rows={3}
                        value={vocalText}
                        onChange={(e) => setVocalText(e.target.value)}
                        placeholder={
                          soundType === "vocal_fr"
                            ? "Ex : le gâteau est un mensonge"
                            : "Ex : the cake is a lie"
                        }
                        className="hw-input flex-1 px-3.5 py-2 text-sm placeholder:text-[#5C697D] resize-none"
                      />
                    </div>
                  </div>
                ) : (
                  <textarea
                    id="kick-prompt-input"
                    rows={3}
                    value={prompt}
                    onChange={(e) => setPrompt(e.target.value)}
                    placeholder="Ex : Décrivez le timbre, l'attaque, le filtre et la durée souhaités..."
                    className="hw-input flex-1 px-4 py-2.5 text-sm placeholder:text-[#5C697D] resize-none"
                  />
                )}
                <div className="flex flex-col gap-2 shrink-0 min-w-[225px]">
                  <button
                    type="submit"
                    disabled={isGenerating || (isVocalMode ? !vocalText.trim() && !prompt.trim() : !prompt.trim())}
                    className="hw-btn-3d hw-btn-3d-primary flex-1 px-5 py-2 font-semibold text-sm whitespace-nowrap"
                  >
                    {isGenerating ? (
                      <>
                        <Loader2 className="w-4 h-4 animate-spin hw-led-icon" />
                        <span>Synthèse locale…</span>
                      </>
                    ) : (
                      <>
                        <Wand2 className="w-4 h-4 hw-led-icon" />
                        <span>Générer</span>
                      </>
                    )}
                  </button>
                  <div className="flex items-center gap-2">
                    <button
                      type="button"
                      onClick={() => void handleBatchGenerate()}
                      disabled={isGenerating || (isVocalMode ? !vocalText.trim() && !prompt.trim() : !prompt.trim())}
                      title="Générer 4 variantes A/B/C/D en une fois et mémoriser votre préférée dans le JSONL pour l'IA"
                      className="hw-btn-3d flex-1 px-3 py-1.5 font-semibold text-[11px] whitespace-nowrap"
                    >
                      <Layers className="w-3.5 h-3.5 hw-led-icon" />
                      <span>Batch ×4</span>
                    </button>
                    <button
                      type="button"
                      onClick={handleRandomPrompt}
                      title="Prompt aléatoire (touche R)"
                      className="hw-btn-3d px-3 py-1.5 font-semibold text-[11px] whitespace-nowrap"
                    >
                      <Shuffle className="w-3.5 h-3.5 hw-led-icon" />
                      <span>Random</span>
                    </button>
                  </div>
                </div>
              </div>

              {batchTakes.length > 0 && (
                <div className="flex flex-wrap items-center justify-between gap-2 pt-2 border-t border-[#262E3A]">
                  <div className="flex items-center gap-1.5" role="group" aria-label="Sélection Batch A B C D">
                    <span className="text-[10px] font-mono uppercase tracking-[0.08em] text-[#8592A3] mr-1">
                      Prises A/B/C/D
                    </span>
                    {batchTakes.map((take, idx) => {
                      const active = activeBatchIdx === idx;
                      return (
                        <button
                          key={`${take.label}_${take.seed}`}
                          type="button"
                          onClick={() => void handleSelectBatchTake(idx)}
                          aria-pressed={active}
                          className={`hw-btn-3d px-3 py-1 text-[11px] font-mono font-semibold ${
                            active ? "hw-btn-3d-active" : ""
                          }`}
                        >
                          {take.label}
                        </button>
                      );
                    })}
                  </div>
                  <span className="text-[10.5px] font-mono text-[#8592A3]">
                    {batchPrefSaved
                      ? "Préférence enregistrée dans batch_preferences.jsonl"
                      : "Cliquez la meilleure prise pour l'enregistrer (retour IA)"}
                  </span>
                </div>
              )}
            </form>

            {/* Error Display */}
            {generationError && (
              <div
                role="alert"
                className="bg-[#26171B] border border-[#9E464C] text-[#E9A9AE] text-xs rounded-[2px] px-4 py-2.5"
              >
                {generationError}
              </div>
            )}

            {/* Export / Drag Feedback */}
            {exportStatus && (
              <div
                role="status"
                className="bg-[#162620] border border-[#3E8568] text-[#9EDDC1] text-xs rounded-[2px] px-4 py-2"
              >
                {exportStatus}
              </div>
            )}

            {/* Focal Anchor: OLED Oscilloscope + Transport & Export Strip */}
            <div className="space-y-3">
              <WaveformDisplay
                waveform={waveform}
                spectrum={spectrumBins}
                durationMs={postMetrics?.trimmedMs ?? params.durationMs}
                peakDb={peakDb}
                rmsDb={rmsDb}
                gainReductionDb={postMetrics?.gainReductionDb ?? 0}
                isPlaying={isPlaying}
                isGenerating={isGenerating}
                playProgress={playProgress}
                filename={smartExportBaseName}
                fileExt={dragExportFormat}
                pitchDecayMs={params.pitchDecayMs}
                bodyDecayMs={params.bodyDecayMs}
                subFreqHz={params.endFreqHz}
                loopLabel={`${loopConfig.label} · ${loopBpm} BPM`}
                isLooping={isLooping}
                accentColor={activeAccent.accent}
                postParams={postParams}
                onPostParamsChange={(next) => setPostParams(next)}
                onHoverInfo={setInfoHover}
                onTriggerPlay={() => triggerSingleAudition()}
              />

              <div className="flex flex-wrap items-start justify-between gap-3 pt-1">
                {/* Left Transport Group: Arrow-only Play + Contextual Loop + Reverse/Normalize directly under waveform */}
                <div className="flex flex-wrap items-start gap-2.5">
                  <button
                    type="button"
                    onClick={() => triggerSingleAudition()}
                    disabled={!audioBuffer}
                    aria-label="Écouter One-Shot"
                    title="Écouter One-Shot"
                    className={`hw-btn-3d w-12 h-10 shrink-0 ${
                      isPlaying ? "hw-btn-3d-active" : ""
                    }`}
                  >
                    <Play className="w-4 h-4 fill-current hw-led-icon ml-0.5" />
                  </button>

                  <div className="flex flex-col gap-2">
                    <div className="flex flex-wrap items-center gap-2">
                      <button
                        type="button"
                        onClick={() => setIsLooping((prev) => !prev)}
                        disabled={!audioBuffer}
                        className={`hw-btn-3d px-4 py-2.5 text-xs font-semibold whitespace-nowrap ${
                          isLooping ? "hw-btn-3d-active" : ""
                        }`}
                      >
                        {isLooping ? (
                          <>
                            <Square className="w-3.5 h-3.5 fill-current hw-led-icon" />
                            <span>Stopper {loopConfig.label} ({loopBpm} BPM)</span>
                          </>
                        ) : (
                          <>
                            <Repeat className="w-3.5 h-3.5 hw-led-icon" />
                            <span>{loopConfig.label} ({loopBpm} BPM)</span>
                          </>
                        )}
                      </button>

                      {/* Quick Reverse & Peak Normalization controls directly under waveform */}
                      <button
                        type="button"
                        onClick={handleToggleReverse}
                        disabled={!audioBuffer}
                        aria-pressed={reverseEnabled}
                        onMouseEnter={() => setInfoHover("Inverser la forme d'onde (risers, snares aspirées).")}
                        onMouseLeave={() => setInfoHover("")}
                        className={`hw-btn-3d px-3 py-2.5 text-xs font-semibold whitespace-nowrap ${
                          reverseEnabled ? "hw-btn-3d-active" : ""
                        }`}
                      >
                        <ArrowLeftRight className="w-3.5 h-3.5 hw-led-icon" />
                        <span>Reverse</span>
                      </button>

                      <button
                        type="button"
                        onClick={() => {
                          if (!audioBuffer) return;
                          const chL = audioBuffer.getChannelData(0);
                          const chR = audioBuffer.numberOfChannels > 1 ? audioBuffer.getChannelData(1) : chL;
                          const bounds = detectAutoTrimBounds(chL, chR, true, -52);
                          setPostParams((prev) => ({
                            ...prev,
                            autoTrimSilence: false,
                            zeroCrossSnap: true,
                            trimStartNorm: bounds.startNorm,
                            trimEndNorm: bounds.endNorm,
                          }));
                          setInfoHover(
                            `Auto-Trim zéro-crossing : ${Math.round(bounds.startNorm * 100)}% → ${Math.round(bounds.endNorm * 100)}%.`
                          );
                        }}
                        disabled={!audioBuffer}
                        onMouseEnter={() => setInfoHover("Auto-Trim silence (-52 dB) avec alignement zéro-crossing.")}
                        onMouseLeave={() => setInfoHover("")}
                        className="hw-btn-3d px-3 py-2.5 text-xs font-semibold whitespace-nowrap"
                      >
                        <Scissors className="w-3.5 h-3.5 hw-led-icon" />
                        <span>Trim</span>
                      </button>

                      <button
                        type="button"
                        onClick={() => setPostParams((prev) => ({ ...prev, adsrEnabled: !prev.adsrEnabled }))}
                        aria-pressed={postParams.adsrEnabled}
                        onMouseEnter={() => setInfoHover("Activer l'éditeur d'enveloppe ADSR graphique sur la forme d'onde.")}
                        onMouseLeave={() => setInfoHover("")}
                        className={`hw-btn-3d px-3 py-2.5 text-xs font-semibold whitespace-nowrap ${
                          postParams.adsrEnabled ? "hw-btn-3d-active" : ""
                        }`}
                      >
                        <Activity className="w-3.5 h-3.5 hw-led-icon" />
                        <span>ADSR</span>
                      </button>

                      <div
                        className="hw-subpanel flex items-center gap-1 p-1"
                        role="group"
                        aria-label="Normalisation crête"
                      >
                        <span className="text-[9.5px] font-mono uppercase text-[#8592A3] px-1.5">Norm</span>
                        {NORM_OPTIONS.map((db) => {
                          const active = normTargetDb === db;
                          return (
                            <button
                              key={db}
                              type="button"
                              onClick={() => handleSetNormDb(db)}
                              aria-pressed={active}
                              className={`hw-btn-3d px-2 py-1 text-[10.5px] font-mono font-semibold whitespace-nowrap ${
                                active ? "hw-btn-3d-active" : ""
                              }`}
                            >
                              {db} dB
                            </button>
                          );
                        })}
                      </div>
                    </div>

                    {/* Tempo horizontal physical synth fader with inline editable input */}
                    <div className="hw-subpanel px-3 py-1.5 flex items-center gap-2.5">
                      <label
                        htmlFor="loop-bpm-slider"
                        className="text-[10.5px] font-mono uppercase tracking-wider text-[#8592A3] whitespace-nowrap"
                      >
                        Tempo
                      </label>
                      <div className="hw-h-fader-wrap">
                        <input
                          id="loop-bpm-slider"
                          type="range"
                          min={60}
                          max={180}
                          step={1}
                          value={loopBpm}
                          onPointerDown={() => setEditingBpm(false)}
                          onChange={(e) => {
                            setEditingBpm(false);
                            setLoopBpm(Number(e.target.value));
                          }}
                          className="studio-slider w-28"
                        />
                      </div>
                      <div className="flex items-center gap-1 shrink-0">
                        <input
                          type="text"
                          inputMode="numeric"
                          aria-label="Tempo exact en BPM"
                          value={editingBpm ? bpmDraft : String(loopBpm)}
                          onFocus={(e) => {
                            setEditingBpm(true);
                            setBpmDraft(String(loopBpm));
                            e.currentTarget.select();
                          }}
                          onChange={(e) => setBpmDraft(e.target.value)}
                          onBlur={() => {
                            setEditingBpm(false);
                            const v = Number.parseInt(bpmDraft.replace(/[^0-9]/g, ""), 10);
                            if (Number.isFinite(v)) {
                              setLoopBpm(Math.max(60, Math.min(180, v)));
                            } else {
                              setBpmDraft(String(loopBpm));
                            }
                          }}
                          onKeyDown={(e) => {
                            if (e.key === "Enter") e.currentTarget.blur();
                            if (e.key === "Escape") {
                              setBpmDraft(String(loopBpm));
                              setEditingBpm(false);
                              e.currentTarget.blur();
                            }
                          }}
                          className="hw-readout-input w-[38px] px-1 py-0.5 text-[11px] text-right"
                        />
                        <span className="text-[10px] font-mono text-[#8592A3]">BPM</span>
                      </div>
                    </div>
                  </div>
                </div>

                {/* Right Export & FL Studio Drag-Drop Group */}
                <div className="flex flex-col items-end gap-2">
                  <div className="flex flex-wrap items-center gap-2">
                    <div className="hw-subpanel px-2 py-1 flex items-center gap-1.5">
                      <label htmlFor="filename-template-input" className="text-[9.5px] font-mono uppercase text-[#8592A3] whitespace-nowrap">
                        Nom
                      </label>
                      <input
                        id="filename-template-input"
                        type="text"
                        value={filenameTemplate}
                        onChange={(e) => setFilenameTemplate(e.target.value)}
                        title="Tokens disponibles : {cat}, {sound}, {genre}, {key}, {bpm}, {date}, {seed}"
                        className="hw-readout-input w-[170px] px-1.5 py-0.5 text-[10.5px] font-mono"
                      />
                    </div>
                    <select
                      aria-label="Format du glisser-déposer"
                      value={dragExportFormat}
                      onChange={(e) => setDragExportFormat(e.target.value as DragExportFormat)}
                      className="hw-input text-[10.5px] font-mono px-2 py-1 cursor-pointer"
                    >
                      <option value="wav" className="bg-[#0E1116]">Drag WAV</option>
                      <option value="mp3" className="bg-[#0E1116]">Drag MP3</option>
                    </select>
                  </div>

                  <div className="flex flex-wrap items-center gap-2.5">
                    <button
                      type="button"
                      draggable={Boolean(dragExportFormat === "mp3" ? cachedMp3Url : cachedWavUrl)}
                      onDragStart={handleDragToFlStart}
                      onClick={handleDragToFlClick}
                      disabled={!audioBuffer}
                      title={`Glissez ce bouton vers FL Studio pour exposer ${smartExportBaseName}.${dragExportFormat}`}
                      className="hw-btn-3d px-4 py-2.5 text-xs font-semibold whitespace-nowrap cursor-grab active:cursor-grabbing"
                    >
                      <GripVertical className="w-3.5 h-3.5 hw-led-icon" />
                      <span>Glisser {dragExportFormat.toUpperCase()} → FL Studio</span>
                    </button>

                    <button
                      type="button"
                      onClick={handleExportWav}
                      disabled={!audioBuffer}
                      className="hw-btn-3d px-4 py-2.5 text-xs font-semibold whitespace-nowrap"
                    >
                      <Download className="w-3.5 h-3.5 hw-led-icon" />
                      <span>Exporter WAV</span>
                    </button>

                    <button
                      type="button"
                      onClick={handleExportMp3}
                      disabled={!audioBuffer}
                      className="hw-btn-3d hw-btn-3d-primary px-4 py-2.5 text-xs font-semibold whitespace-nowrap"
                    >
                      <Download className="w-3.5 h-3.5 hw-led-icon" />
                      <span>Exporter MP3</span>
                    </button>
                  </div>
                </div>
              </div>
            </div>

            {/* Compact Telemetry Strip + Quick 5-Star Rating + Settings Gear slot */}
            <div className="hw-subpanel px-4 py-2 pr-20 flex flex-wrap items-center justify-between gap-3">
              <div className="flex flex-wrap items-center gap-3 text-[11px] font-mono tabular-nums text-[var(--hw-text-muted)] shrink-0">
                <span>
                  SUB <strong className="font-medium" style={{ color: "var(--hw-accent)" }}>{Number.isInteger(params.endFreqHz) ? params.endFreqHz : params.endFreqHz.toFixed(2)} Hz</strong>
                  {params.lockedKeyId !== "free" ? ` (${params.lockedKeyId})` : ""}
                </span>
                <span aria-hidden="true" className="opacity-40">·</span>
                <span>DRIVE <strong className="font-medium" style={{ color: "var(--hw-accent)" }}>{Math.round(params.driveAmount * 100)}%</strong></span>
                <span aria-hidden="true" className="opacity-40">·</span>
                <span>TAIL <strong className="font-medium uppercase" style={{ color: "var(--hw-accent)" }}>{params.tailShape}</strong></span>
                <span aria-hidden="true" className="opacity-40">·</span>
                <span>TRIM <strong className="font-medium text-[var(--hw-text)]">{postMetrics?.trimmedMs ?? params.durationMs} ms</strong></span>
              </div>
              <div className="flex flex-wrap items-center gap-3 text-xs font-mono tabular-nums text-[var(--hw-text-muted)] shrink-0">

                {activeSample && (
                  <div className="flex items-center gap-2 bg-[#0E1116] border border-[#2B3340] rounded-[2px] px-2 py-1 font-sans">
                    <div className="flex items-center gap-0.5" aria-label="Noter le sample actif sur 5">
                      {[1, 2, 3, 4, 5].map((starValue) => {
                        const active = starValue <= (activeSample.rating ?? 0);
                        return (
                          <button
                            key={starValue}
                            type="button"
                            onClick={() => handleRateSample(activeSample.id, starValue)}
                            aria-label={`Noter ${starValue} sur 5`}
                            className="p-0.5 cursor-pointer"
                          >
                            <Star
                              strokeWidth={1.5}
                              className={`w-3.5 h-3.5 transition-colors duration-[120ms] ${
                                active
                                  ? "text-[var(--hw-accent)] fill-[var(--hw-accent)]"
                                  : "text-[#424F63] hover:text-[#8592A3]"
                              }`}
                            />
                          </button>
                        );
                      })}
                    </div>
                    <button
                      type="button"
                      disabled={!(activeSample.rating && activeSample.rating >= 1) || activeSample.feedbackSubmitting}
                      onClick={() => handleSubmitSampleFeedback(activeSample)}
                      className={`hw-btn-3d px-2.5 py-1 text-[11px] font-semibold ${
                        activeSample.feedbackSubmitted
                          ? "hw-btn-3d-ok"
                          : (activeSample.rating ?? 0) >= 1
                          ? "hw-btn-3d-primary"
                          : ""
                      }`}
                    >
                      {activeSample.feedbackSubmitting ? (
                        <Loader2 className="w-3 h-3 animate-spin hw-led-icon" strokeWidth={1.5} />
                      ) : activeSample.feedbackSubmitted ? (
                        <>
                          <Check className="w-3 h-3" strokeWidth={1.5} />
                          <span>Envoyé</span>
                        </>
                      ) : (
                        <span>Submit</span>
                      )}
                    </button>
                  </div>
                )}
              </div>
            </div>

            {/* Collapsible "Modification audio" overlay layer (covers the compact body when toggled) */}
            {showModLayer && (
              <div
                id="dsp-rack"
                role="dialog"
                aria-modal="false"
                aria-label="Modification audio"
                className="hw-mod-overlay absolute inset-0 z-30 p-5 pb-16 overflow-y-auto flex flex-col justify-center"
              >
                <ParameterRack
                  params={params}
                  soundType={soundType}
                  simpleStyleMode={simpleStyleMode}
                  lockedParams={lockedParams}
                  onToggleLock={handleToggleLock}
                  xyPos={xyPos}
                  onXyChange={handleXyChange}
                  onXyReset={handleXyReset}
                  canUndo={undoStack.length > 0}
                  canRedo={redoStack.length > 0}
                  onUndo={handleUndo}
                  onRedo={handleRedo}
                  onChange={(next) => commitParamsWithUndo(next, true)}
                  onResetToAi={() => {
                    setXyPos({ x: 0.5, y: 0.5 });
                    xyBaseParamsRef.current = aiBaseParams;
                    commitParamsWithUndo(aiBaseParams, false);
                  }}
                  hasAiDiff={hasAiDiff}
                  postParams={postParams}
                  onPostParamsChange={(next) => setPostParams(next)}
                  onResetTrim={() => {
                    setPostParams({
                      ...DEFAULT_POST_CHAIN_PARAMS,
                      tempoBpm: loopBpm,
                    });
                    setReverseEnabled(false);
                    setInfoHover("Édition réinitialisée (cuts, fades, ADSR, clipper, sync, reverse).");
                  }}
                  gainReductionDb={postMetrics?.gainReductionDb ?? 0}
                  accentColor={activeAccent.accent}
                  onHoverInfo={setInfoHover}
                />
              </div>
            )}

            {/* Manual Overlay Layer (mutually exclusive with Modification audio) */}
            {showManualLayer && (
              <div
                id="manual-layer"
                role="dialog"
                aria-modal="false"
                aria-label="Manuel d'utilisation OneShot Forge"
                className="hw-mod-overlay absolute inset-0 z-30 p-5 pb-16 overflow-y-auto"
              >
                <div className="max-w-4xl mx-auto space-y-4">
                  <div className="flex items-center justify-between border-b border-[var(--hw-border-strong)] pb-2.5">
                    <div>
                      <p className="hw-micro-label">Documentation embarquée</p>
                      <h2 className="font-display text-base font-bold uppercase tracking-[0.04em] text-[var(--hw-text)]">
                        Manuel OneShot Forge
                      </h2>
                    </div>
                    <span className="text-[10.5px] font-mono text-[var(--hw-text-muted)]">
                      Échap pour fermer · 100 % hors-ligne
                    </span>
                  </div>

                  <div className="grid grid-cols-1 md:grid-cols-2 gap-3 text-xs leading-relaxed text-[var(--hw-text-secondary)]">
                    <div className="hw-subpanel p-3.5 space-y-1.5">
                      <h3 className="font-mono text-[11px] uppercase tracking-[0.08em]" style={{ color: "var(--hw-accent)" }}>
                        1. Génération (60 Sons) &amp; Batch ×4
                      </h3>
                      <p>Choisissez une catégorie (Drums, Basse, Cordes, Vent, Claviers, Synth, Vocals, VFX), le son, le genre et la tonalité Sub. Changer d&apos;instrument vide le prompt.</p>
                      <p><strong>Random (R)</strong> crée un prompt combinatoire unique. <strong>Batch ×4</strong> génère 4 prises <strong>A / B / C / D</strong> et enregistre votre préférence dans <code>batch_preferences.jsonl</code>.</p>
                    </div>

                    <div className="hw-subpanel p-3.5 space-y-1.5">
                      <h3 className="font-mono text-[11px] uppercase tracking-[0.08em]" style={{ color: "var(--hw-accent)" }}>
                        2. Sliders DSP, ADSR &amp; Trim Zéro-Cross
                      </h3>
                      <p>Ouvrez <strong>DSP &amp; Master (M)</strong> pour régler les <strong>10 sliders verticaux</strong> (verrouillage cadenas, <strong>Shift+drag</strong> fin, double-clic reset, clic sur la valeur), le sélecteur <strong>Tail</strong> et le pad <strong>Macro XY</strong>.</p>
                      <p>Sur la forme d&apos;onde : déplacez les poignées <strong>Trim / Fades</strong>, cliquez <strong>Trim</strong> pour couper le silence (-52 dB, snap zéro-crossing) ou activez <strong>ADSR</strong> (courbe Exp / Lin / Log).</p>
                    </div>

                    <div className="hw-subpanel p-3.5 space-y-1.5">
                      <h3 className="font-mono text-[11px] uppercase tracking-[0.08em]" style={{ color: "var(--hw-accent)" }}>
                        3. Master, Sync Tempo &amp; Voix
                      </h3>
                      <p>Bandeau <strong>Master &amp; Sync</strong> : oversampling <strong>1× / 2× / 4×</strong>, limiteur/clipper <strong>SOFT / HARD</strong> (plafonds -0.1, -0.3, -1.0 dBTP, réduction de gain GR mesurée) et suppression automatique du DC offset. <strong>Sync</strong> cale la durée sur le BPM (1/16 à 1B).</p>
                      <p>En mode <strong>Vocals</strong> : décrivez le timbre à gauche et la phrase à droite (Formant &amp; Prosodie). <em>Vocal Chop / Choir</em> reste instrumental sans texte.</p>
                    </div>

                    <div className="hw-subpanel p-3.5 space-y-1.5">
                      <h3 className="font-mono text-[11px] uppercase tracking-[0.08em]" style={{ color: "var(--hw-accent)" }}>
                        4. Raccourcis &amp; Export
                      </h3>
                      <div className="grid grid-cols-[94px_1fr] gap-y-0.5 font-mono text-[10.5px]">
                        <span className="text-[var(--hw-text)]">Espace</span><span>Écouter / Stopper</span>
                        <span className="text-[var(--hw-text)]">G / R</span><span>Générer / Random</span>
                        <span className="text-[var(--hw-text)]">M / T</span><span>Sliders DSP / Thème Sombre-Clair</span>
                        <span className="text-[var(--hw-text)]">Ctrl + Z / Y</span><span>Annuler / Rétablir (20 étapes)</span>
                        <span className="text-[var(--hw-text)]">Échap</span><span>Fermer le panneau actif</span>
                      </div>
                      <p className="text-[11px] text-[var(--hw-text-muted)] pt-0.5">
                        Drag <strong>WAV / MP3</strong> vers FL Studio · Tokens : <code>&#123;cat&#125; &#123;sound&#125; &#123;genre&#125; &#123;key&#125; &#123;bpm&#125; &#123;date&#125; &#123;seed&#125;</code>
                      </p>
                    </div>
                  </div>
                </div>
              </div>
            )}

            {/* Bottom-right corner controls: Manual button (left) + Settings Gear button (right) */}
            <div className="absolute bottom-5 right-5 z-40 flex items-center gap-2">
              <button
                type="button"
                onClick={() => {
                  setShowModLayer(false);
                  setShowManualLayer((prev) => !prev);
                }}
                aria-expanded={showManualLayer}
                aria-controls="manual-layer"
                aria-label={showManualLayer ? "Fermer le manuel" : "Ouvrir le manuel"}
                title={showManualLayer ? "Fermer le manuel (Échap)" : "Ouvrir le manuel d'utilisation"}
                className={`hw-btn-3d w-9 h-9 ${
                  showManualLayer ? "hw-btn-3d-active" : ""
                }`}
              >
                <BookOpen strokeWidth={1.5} className="w-4 h-4 hw-led-icon" />
              </button>

              <button
                type="button"
                onClick={() => {
                  setShowManualLayer(false);
                  setShowModLayer((prev) => !prev);
                }}
                aria-expanded={showModLayer}
                aria-controls="dsp-rack"
                aria-label={showModLayer ? "Fermer Modification audio" : "Ouvrir Modification audio"}
                title={showModLayer ? "Fermer Modification audio (M / Échap)" : "Ouvrir Modification audio (M)"}
                className={`hw-btn-3d w-9 h-9 ${
                  showModLayer ? "hw-btn-3d-active" : ""
                }`}
              >
                <Settings
                  strokeWidth={1.5}
                  className={`w-4 h-4 hw-led-icon transition-transform duration-[160ms] ${
                    showModLayer ? "rotate-90" : ""
                  }`}
                />
              </button>
            </div>
          </div>

          {/* 24px Engineer Footer Bar with Ableton-style Info View */}
          <footer className="hw-engineer-footer">
            <span className="truncate">
              {infoHover || "Survol d'un contrôle pour info · Espace: lire · G: générer · R: random · M: sliders · T: thème"}
            </span>
            <span className="shrink-0 tabular-nums opacity-85">
              44.1 kHz · OS {postParams.oversamplingFactor}× · DC {((postMetrics?.dcOffsetAfter ?? 0) * 100).toFixed(2)}% · GR -{(postMetrics?.gainReductionDb ?? 0).toFixed(1)} dB · {postParams.tempoSyncDiv !== "free" ? postParams.tempoSyncDiv.toUpperCase() : "FREE"}
            </span>
          </footer>
        </section>

        {/* Session Sample Rack */}
        <section id="sample-rack" className="space-y-3">
          <div className="flex flex-wrap items-baseline justify-between gap-4">
            <div>
              <h2 className="text-base font-semibold text-[#DCE4EE] tracking-[-0.02em]">
                Rack de Samples de la Session
              </h2>
              <p className="text-xs text-[#8592A3] mt-0.5">
                Notez chaque génération sur 5 étoiles puis cliquez sur Submit pour sauvegarder la demande, le WAV et les réglages pour ré-entraîner l&apos;IA.
              </p>
            </div>
            <div className="flex items-center gap-3">
              {samples.some((s) => (s.rating ?? 0) >= 1) && (
                <button
                  type="button"
                  onClick={handleExportFeedbackJsonl}
                  className="hw-btn-3d px-3 py-1.5 text-xs font-semibold"
                >
                  <Download className="w-3.5 h-3.5 hw-led-icon" strokeWidth={1.5} />
                  <span>Exporter feedback (.jsonl)</span>
                </button>
              )}
              <span className="text-xs font-mono tabular-nums" style={{ color: "var(--hw-accent)" }}>
                {samples.length} {samples.length > 1 ? "samples" : "sample"}
              </span>
            </div>
          </div>

          <SampleHistoryRack
            samples={samples}
            activeId={activeSampleId}
            onSelect={handleLoadSample}
            onPlaySample={handlePlaySample}
            onDelete={handleDeleteSample}
            onRateSample={handleRateSample}
            onSubmitFeedback={handleSubmitSampleFeedback}
          />
        </section>
      </main>
    </div>
  );
}
