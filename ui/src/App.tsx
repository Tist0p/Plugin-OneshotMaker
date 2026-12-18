import React, { useCallback, useEffect, useMemo, useRef, useState } from "react";
import { Check, Download, GripVertical, Loader2, Play, Repeat, Shuffle, Square, Star, Wand2 } from "lucide-react";
import { blobToBase64, encodeMp3Blob, encodeWavBlob, triggerDownload } from "./audio/exporters";
import { playAudioBuffer, renderKickOneShot, renderPercussionOneShot } from "./audio/kickEngine";
import { generateLocalKickParams, generateRandomPrompt, MUSICAL_KEYS } from "./audio/localPromptEngine";
import { ParameterRack } from "./components/ParameterRack";
import { SampleHistoryRack } from "./components/SampleHistoryRack";
import { WaveformDisplay } from "./components/WaveformDisplay";
import type {
  DrumSoundType,
  GeneratedSample,
  KickDspParams,
  MelodicSoundType,
  PluginCategory,
  SoundType,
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

const DRUM_OPTIONS: { value: DrumSoundType; label: string; available: boolean }[] = [
  { value: "kick", label: "Kick", available: true },
  { value: "snare", label: "Snare", available: true },
  { value: "hihat", label: "Hi-Hat", available: true },
  { value: "openhat", label: "OpenHat", available: true },
  { value: "tom", label: "Tom", available: true },
];

const STYLE_MODE_STORAGE_KEY = "oneshot_forge_style_mode_v1";

const MELODIC_OPTIONS: { value: MelodicSoundType; label: string; available: boolean }[] = [
  { value: "bass", label: "Bass", available: true },
  { value: "synth", label: "Synth (V.2)", available: false },
  { value: "vocal", label: "Vocal (V.2)", available: false },
];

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

  // Rendered AudioBuffer & metering + cached WAV ObjectURL for synchronous Drag & Drop
  const [audioBuffer, setAudioBuffer] = useState<AudioBuffer | null>(null);
  const [waveform, setWaveform] = useState<Float32Array | null>(null);
  const [peakDb, setPeakDb] = useState<number>(-0.4);
  const [rmsDb, setRmsDb] = useState<number>(-9.2);
  const [cachedWavUrl, setCachedWavUrl] = useState<string | null>(null);

  // Playback & 4-beat Loop state
  const [isPlaying, setIsPlaying] = useState<boolean>(false);
  const [playProgress, setPlayProgress] = useState<number>(0);
  const [isLooping, setIsLooping] = useState<boolean>(false);
  const [loopBpm, setLoopBpm] = useState<number>(128);

  // Session rack
  const [samples, setSamples] = useState<GeneratedSample[]>(() => loadSavedSamples());
  const [activeSampleId, setActiveSampleId] = useState<string | null>(null);

  const audioBufferRef = useRef<AudioBuffer | null>(null);
  const rafRef = useRef<number | null>(null);
  const loopTimerRef = useRef<number | null>(null);
  const cachedWavUrlRef = useRef<string | null>(null);

  const isKickMode = category === "drums" && soundType === "kick";
  const isV1Percussion = category === "drums" && soundType !== "kick";
  const isBassMode = category === "melodic" && soundType === "bass";
  const canGenerate = isKickMode || isV1Percussion || isBassMode;

  useEffect(() => {
    try {
      localStorage.setItem(STYLE_MODE_STORAGE_KEY, simpleStyleMode ? "1" : "0");
    } catch {
      // Ignore storage quota errors
    }
  }, [simpleStyleMode]);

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

  // Re-render audio & pre-build temporary WAV URL whenever DSP params or supported soundType change
  useEffect(() => {
    let cancelled = false;
    if (category !== "drums" && soundType !== "bass") return;
    const renderPromise =
      soundType === "kick"
        ? renderKickOneShot(params, renderSeed)
        : renderPercussionOneShot(
            soundType as Exclude<SoundType, "kick" | "synth" | "vocal">,
            params,
            renderSeed
          );

    renderPromise
      .then((res) => {
        if (cancelled) return;
        audioBufferRef.current = res.audioBuffer;
        setAudioBuffer(res.audioBuffer);
        setWaveform(res.waveform);
        setPeakDb(res.peakDb);
        setRmsDb(res.rmsDb);

        const wavBlob = encodeWavBlob(res.audioBuffer);
        const nextUrl = URL.createObjectURL(wavBlob);
        if (cachedWavUrlRef.current) {
          URL.revokeObjectURL(cachedWavUrlRef.current);
        }
        cachedWavUrlRef.current = nextUrl;
        setCachedWavUrl(nextUrl);
      })
      .catch((err) => {
        console.error("Erreur synthèse Web Audio:", err);
      });
    return () => {
      cancelled = true;
    };
  }, [params, category, soundType, renderSeed]);

  const stopPlayheadAnim = useCallback(() => {
    if (rafRef.current !== null) {
      cancelAnimationFrame(rafRef.current);
      rafRef.current = null;
    }
  }, []);

  const triggerSingleAudition = useCallback(
    (bufferOverride?: AudioBuffer) => {
      const target = bufferOverride ?? audioBufferRef.current;
      if (!target) return;

      playAudioBuffer(target);
      stopPlayheadAnim();
      setIsPlaying(true);
      setPlayProgress(0);

      const startTime = performance.now();
      const totalMs = Math.max(120, target.duration * 1000);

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

  // Loop 4-on-the-floor driven by dynamic loopBpm slider
  useEffect(() => {
    if (!isLooping) {
      if (loopTimerRef.current !== null) {
        window.clearInterval(loopTimerRef.current);
        loopTimerRef.current = null;
      }
      return;
    }

    triggerSingleAudition();
    const beatMs = Math.round(60000 / Math.max(60, Math.min(180, loopBpm)));
    loopTimerRef.current = window.setInterval(() => {
      triggerSingleAudition();
    }, beatMs);

    return () => {
      if (loopTimerRef.current !== null) {
        window.clearInterval(loopTimerRef.current);
        loopTimerRef.current = null;
      }
    };
  }, [isLooping, loopBpm, triggerSingleAudition]);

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
    };
  }, [stopPlayheadAnim]);

  const handleCategorySwitch = (nextCat: PluginCategory) => {
    setCategory(nextCat);
    if (nextCat === "drums") {
      setSoundType("kick");
    } else {
      setSoundType("bass");
    }
  };

  const handleKeyLockChange = (nextKeyId: string) => {
    setLockedKeyId(nextKeyId);
    const keyObj = MUSICAL_KEYS.find((k) => k.id === nextKeyId);
    if (keyObj && keyObj.freqHz !== null) {
      setParams((prev) => ({
        ...prev,
        lockedKeyId: keyObj.id,
        endFreqHz: keyObj.freqHz!,
      }));
    } else {
      setParams((prev) => ({
        ...prev,
        lockedKeyId: "free",
      }));
    }
  };

  const handleDurationSliderChange = (nextDuration: number) => {
    setDurationMs(nextDuration);
    setParams((prev) => ({
      ...prev,
      durationMs: nextDuration,
      bodyDecayMs: Math.min(prev.bodyDecayMs, Math.round(nextDuration * 0.88)),
    }));
  };

  const handleRandomPrompt = () => {
    const targetType: SoundType = category === "drums" || soundType === "bass" ? soundType : "kick";
    setPrompt(generateRandomPrompt(targetType));
  };

  const handleGenerate = async (e?: React.FormEvent) => {
    if (e) e.preventDefault();
    if (!canGenerate || isGenerating) return;

    if (!prompt.trim()) {
      setGenerationError("Veuillez saisir une description textuelle pour générer le one-shot.");
      return;
    }

    setGenerationError(null);
    setIsGenerating(true);

    try {
      // 100% local zero-API prompt understanding & parameter generation
      const generatedParams = generateLocalKickParams({
        prompt,
        genre,
        durationMs,
        lockedKeyId,
        soundType,
      });

      const nextSeed = Math.floor(Math.random() * 0x7ffffffe) + 1;
      setRenderSeed(nextSeed);
      setAiBaseParams(generatedParams);
      setParams(generatedParams);
      setDurationMs(generatedParams.durationMs);

      const rendered = isKickMode
        ? await renderKickOneShot(generatedParams, nextSeed)
        : await renderPercussionOneShot(
            soundType as Exclude<SoundType, "kick" | "synth" | "vocal">,
            generatedParams,
            nextSeed
          );
      audioBufferRef.current = rendered.audioBuffer;
      setAudioBuffer(rendered.audioBuffer);
      setWaveform(rendered.waveform);
      setPeakDb(rendered.peakDb);
      setRmsDb(rendered.rmsDb);

      const newSample: GeneratedSample = {
        id: `${Date.now()}_${Math.random().toString(36).slice(2, 7)}`,
        createdAt: Date.now(),
        prompt: prompt.trim(),
        genre,
        category,
        soundType,
        params: generatedParams,
        aiBaseParams: generatedParams,
        peakDb: rendered.peakDb,
        rmsDb: rendered.rmsDb,
        rating: 0,
        feedbackSubmitted: false,
      };

      setSamples((prev) => [newSample, ...prev].slice(0, 24));
      setActiveSampleId(newSample.id);
      triggerSingleAudition(rendered.audioBuffer);
    } catch (err: unknown) {
      const msg =
        err instanceof Error ? err.message : "Erreur inattendue lors de la synthèse locale.";
      setGenerationError(msg);
    } finally {
      setIsGenerating(false);
    }
  };

  const handleExportMp3 = () => {
    if (!audioBuffer) return;
    const blob = encodeMp3Blob(audioBuffer, 320);
    const filename = `${params.suggestedFilename || "oneshot"}.mp3`;
    triggerDownload(blob, filename);
    setExportStatus(`Exporté : ${filename} (320 kbps prêt pour FL Studio)`);
    window.setTimeout(() => setExportStatus(null), 4500);
  };

  const handleExportWav = () => {
    if (!audioBuffer) return;
    const blob = encodeWavBlob(audioBuffer);
    const filename = `${params.suggestedFilename || "oneshot"}.wav`;
    triggerDownload(blob, filename);
    setExportStatus(`Exporté : ${filename} (PCM 16-bit prêt pour FL Studio)`);
    window.setTimeout(() => setExportStatus(null), 4500);
  };

  const handleDragToFlStart = (e: React.DragEvent<HTMLButtonElement>) => {
    if (!cachedWavUrl) {
      e.preventDefault();
      return;
    }
    const filename = `${params.suggestedFilename || "oneshot"}.wav`;
    e.dataTransfer.effectAllowed = "copy";
    // Chromium / Electron / WebView2 Drag-Out file protocol
    e.dataTransfer.setData("DownloadURL", `audio/wav:${filename}:${cachedWavUrl}`);
    e.dataTransfer.setData("text/plain", filename);
    setExportStatus(
      `Glissement actif pour ${filename} — relâchez sur votre bureau ou dans FL Studio (via hôte VST3/Electron).`
    );
  };

  const handleDragToFlClick = () => {
    if (!audioBuffer) return;
    handleExportWav();
    setExportStatus(
      `Maintenez le bouton enfoncé et glissez vers votre dossier/DAW (ou utilisez le fichier WAV téléchargé dans le Channel Rack de FL Studio).`
    );
  };

  const handleLoadSample = (sample: GeneratedSample) => {
    setCategory(sample.category);
    setSoundType(sample.soundType);
    setGenre(sample.genre);
    setPrompt(sample.prompt);
    setDurationMs(sample.params.durationMs);
    setLockedKeyId(sample.params.lockedKeyId || "free");
    setAiBaseParams(sample.aiBaseParams ?? sample.params);
    setParams(sample.params);
    setActiveSampleId(sample.id);
  };

  const handlePlaySample = async (sample: GeneratedSample) => {
    handleLoadSample(sample);
    const rendered =
      sample.soundType === "kick" || (sample.category !== "drums" && sample.soundType !== "bass")
        ? await renderKickOneShot(sample.params)
        : await renderPercussionOneShot(
            sample.soundType as Exclude<SoundType, "kick" | "synth" | "vocal">,
            sample.params
          );
    triggerSingleAudition(rendered.audioBuffer);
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
        sample.soundType === "kick" || (sample.category !== "drums" && sample.soundType !== "bass")
          ? await renderKickOneShot(effectiveParams)
          : await renderPercussionOneShot(
              sample.soundType as Exclude<SoundType, "kick" | "synth" | "vocal">,
              effectiveParams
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
      bass: 5,
      openhat: 6,
      tom: 7,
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

  const currentDropdownOptions =
    category === "drums" ? DRUM_OPTIONS : MELODIC_OPTIONS;

  return (
    <div className="min-h-screen bg-[#121417] text-[#E6E9EF] flex flex-col">
      {/* Top Bar Contract: 3 clean zones separated by gap-8 */}
      <header className="border-b border-white/[0.08] bg-[#16191E]">
        <div className="max-w-6xl mx-auto px-6 py-3.5 flex items-center justify-between gap-8">
          <a
            href="#plugin-studio"
            className="font-display text-lg font-bold tracking-tight text-[#E6E9EF] whitespace-nowrap shrink-0"
          >
            OneShot Forge
          </a>

          <nav className="hidden md:flex items-center gap-6 text-sm font-medium text-[#9AA3B2]">
            <a
              href="#plugin-studio"
              className="hover:text-[#E6E9EF] transition-colors whitespace-nowrap shrink-0"
            >
              Générateur
            </a>
            <a
              href="#dsp-rack"
              className="hover:text-[#E6E9EF] transition-colors whitespace-nowrap shrink-0"
            >
              Synthèse DSP
            </a>
            <a
              href="#sample-rack"
              className="hover:text-[#E6E9EF] transition-colors whitespace-nowrap shrink-0"
            >
              Rack Samples
            </a>
          </nav>

          <div className="flex items-center gap-3 shrink-0">
            <button
              type="button"
              onClick={handleExportMp3}
              disabled={!audioBuffer}
              className="px-4 py-2 text-xs font-semibold text-[#111419] bg-[#FF8C24] hover:bg-[#FFA048] disabled:opacity-40 rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
            >
              Exporter MP3
            </button>
          </div>
        </div>
      </header>

      <main id="plugin-studio" className="flex-1 max-w-6xl w-full mx-auto px-6 py-8 space-y-8">
        {/* Main DAW Plugin Window Chassis */}
        <section
          aria-label="Interface du Plugin VST One-Shot"
          className="bg-[#181B20] border border-white/10 rounded-xl overflow-hidden shadow-2xl"
        >
          {/* Plugin Top Control Bar: Vertical Style/Pro Toggle + Drums/Mélodies Tabs + Sound Type + Genre + Key Lock + Duration */}
          <div className="px-6 py-3.5 bg-[#1D2128] border-b border-white/[0.08] flex flex-wrap items-center justify-between gap-4">
            <div className="flex items-center gap-3 shrink-0">
              {/* Vertical elongated orange toggle at very top-left before Drums and Mélodies */}
              <button
                type="button"
                role="switch"
                aria-checked={simpleStyleMode}
                aria-label={simpleStyleMode ? "Passer en mode technique Pro" : "Passer en mode Style de jeu"}
                title={simpleStyleMode ? "Revenir aux termes techniques (Pro)" : "Afficher les contrôles Style de Jeu contextuels"}
                onClick={() => setSimpleStyleMode((prev) => !prev)}
                className="flex flex-col items-center justify-center gap-1 cursor-pointer group shrink-0"
              >
                <span
                  className={`relative w-4 h-9 rounded-full transition-colors border ${
                    simpleStyleMode
                      ? "bg-[#FF8C24] border-[#FFB36B]"
                      : "bg-[#111419] border-[#FF8C24]"
                  }`}
                >
                  <span
                    className={`absolute left-1/2 -translate-x-1/2 w-2.5 h-2.5 rounded-full transition-all ${
                      simpleStyleMode
                        ? "bottom-1 bg-[#111419]"
                        : "top-1 bg-[#FF8C24]"
                    }`}
                  />
                </span>
                <span className="text-[10px] font-bold leading-none text-[#FF8C24] tracking-wide">
                  {simpleStyleMode ? "Style" : "Pro"}
                </span>
              </button>

              {/* Category Tabs (Drums / Mélodies) */}
              <div
                role="tablist"
                aria-label="Catégorie sonore"
                className="flex items-center gap-1 p-1 bg-[#111419] border border-white/10 rounded-lg shrink-0"
              >
              <button
                type="button"
                role="tab"
                aria-selected={category === "drums"}
                onClick={() => handleCategorySwitch("drums")}
                className={`px-4 py-2 text-xs font-semibold rounded-md transition-colors whitespace-nowrap shrink-0 cursor-pointer ${
                  category === "drums"
                    ? "bg-[#FF8C24] text-[#111419]"
                    : "text-[#9AA3B2] hover:text-[#E6E9EF]"
                }`}
              >
                Drums
              </button>
              <button
                type="button"
                role="tab"
                aria-selected={category === "melodic"}
                onClick={() => handleCategorySwitch("melodic")}
                className={`px-4 py-2 text-xs font-semibold rounded-md transition-colors whitespace-nowrap shrink-0 cursor-pointer ${
                  category === "melodic"
                    ? "bg-[#FF8C24] text-[#111419]"
                    : "text-[#9AA3B2] hover:text-[#E6E9EF]"
                }`}
              >
                Mélodies
              </button>
            </div>
            </div>

            {/* Specific Sound Type + Musical Genre + Key Lock + Target Duration */}
            <div className="flex flex-wrap items-center gap-3 flex-1 justify-end">
              <div className="flex items-center gap-2">
                <label
                  htmlFor="sound-type-select"
                  className="text-xs font-medium text-[#9AA3B2] whitespace-nowrap"
                >
                  Son
                </label>
                <select
                  id="sound-type-select"
                  value={soundType}
                  onChange={(e) => setSoundType(e.target.value as SoundType)}
                  className="bg-[#111419] border border-white/10 text-[#E6E9EF] text-xs font-medium rounded-lg px-2.5 py-2 focus:outline-none focus:border-[#FF8C24] cursor-pointer"
                >
                  {currentDropdownOptions.map((opt) => (
                    <option key={opt.value} value={opt.value}>
                      {opt.label}
                    </option>
                  ))}
                </select>
              </div>

              <div className="flex items-center gap-2">
                <label
                  htmlFor="genre-select"
                  className="text-xs font-medium text-[#9AA3B2] whitespace-nowrap"
                >
                  Genre
                </label>
                <select
                  id="genre-select"
                  value={genre}
                  onChange={(e) => setGenre(e.target.value)}
                  className="bg-[#111419] border border-white/10 text-[#E6E9EF] text-xs font-medium rounded-lg px-2.5 py-2 focus:outline-none focus:border-[#FF8C24] cursor-pointer"
                >
                  {GENRES.map((g) => (
                    <option key={g} value={g}>
                      {g}
                    </option>
                  ))}
                </select>
              </div>

              <div className="flex items-center gap-2">
                <label
                  htmlFor="key-lock-select"
                  className="text-xs font-medium text-[#9AA3B2] whitespace-nowrap"
                >
                  Tonalité Sub
                </label>
                <select
                  id="key-lock-select"
                  value={lockedKeyId}
                  onChange={(e) => handleKeyLockChange(e.target.value)}
                  className={`bg-[#111419] border text-xs font-mono rounded-lg px-2.5 py-2 focus:outline-none cursor-pointer ${
                    lockedKeyId !== "free"
                      ? "border-[#FF8C24]/60 text-[#FFB36B]"
                      : "border-white/10 text-[#E6E9EF] focus:border-[#FF8C24]"
                  }`}
                >
                  {MUSICAL_KEYS.map((k) => (
                    <option key={k.id} value={k.id}>
                      {k.label}
                    </option>
                  ))}
                </select>
              </div>

              <div className="flex items-center gap-2.5 bg-[#111419] border border-white/10 rounded-lg px-3 py-1.5">
                <label
                  htmlFor="duration-range"
                  className="text-xs font-medium text-[#9AA3B2] whitespace-nowrap"
                >
                  Durée
                </label>
                <input
                  id="duration-range"
                  type="range"
                  min={150}
                  max={1200}
                  step={10}
                  value={durationMs}
                  onChange={(e) => handleDurationSliderChange(Number(e.target.value))}
                  className="studio-slider w-20"
                />
                <span className="text-xs font-mono text-[#FF8C24] w-14 text-right whitespace-nowrap">
                  {durationMs} ms
                </span>
              </div>
            </div>
          </div>

          {/* Plugin Body */}
          <div className="p-6 space-y-6">
            {/* V.2 Scope Notice when user previews Melodies */}
            {!canGenerate && (
              <div className="bg-[#231D15] border border-[#FF8C24]/30 rounded-lg px-5 py-4 flex flex-wrap items-center justify-between gap-4">
                <div>
                  <h2 className="text-sm font-semibold text-[#FFB36B]">
                    Synth et Vocal réservés à la V.2
                  </h2>
                  <p className="text-xs text-[#D6C7B2] mt-1">
                    La Bass est déjà disponible dans Mélodies, et toutes les percussions Drums (Kick, Snare, Hi-Hat, OpenHat, Tom) sont actives. Le module {soundType.toUpperCase()} sera intégré ensuite.
                  </p>
                </div>
                <button
                  type="button"
                  onClick={() => {
                    setCategory("melodic");
                    setSoundType("bass");
                  }}
                  className="px-4 py-2 text-xs font-semibold bg-[#FF8C24] hover:bg-[#FFA048] text-[#111419] rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
                >
                  Essayer la Bass
                </button>
              </div>
            )}

            {/* Prompt Input & Quick Preset Triggers */}
            <form onSubmit={handleGenerate} className="space-y-3">
              <div className="flex flex-wrap items-center justify-between gap-2">
                <label
                  htmlFor="kick-prompt-input"
                  className="text-sm font-semibold text-[#E6E9EF]"
                >
                  Prompt de Sound Design (100 % local, sans API)
                </label>
                <span className="text-xs text-[#9AA3B2]">
                  Mots-clés locaux : sec, gras, 808, distordu, cliquant, chaud, lo-fi, punchy, gated…
                </span>
              </div>

              <div className="flex flex-col lg:flex-row gap-3 items-stretch">
                <textarea
                  id="kick-prompt-input"
                  rows={3}
                  value={prompt}
                  onChange={(e) => setPrompt(e.target.value)}
                  placeholder="Ex : Kick techno industriel très sec avec sub accordé en F1, attaque claquante et saturation analogique..."
                  className="flex-1 bg-[#111419] border border-white/10 focus:border-[#FF8C24] rounded-lg px-4 py-3 text-sm text-[#E6E9EF] placeholder:text-[#667082] focus:outline-none resize-none"
                />
                <div className="flex flex-col gap-2 shrink-0 min-w-[205px]">
                  <button
                    type="submit"
                    disabled={!canGenerate || isGenerating || !prompt.trim()}
                    className="flex-1 px-6 py-2.5 bg-[#FF8C24] hover:bg-[#FFA048] disabled:opacity-45 text-[#111419] font-semibold text-sm rounded-lg transition-colors flex items-center justify-center gap-2 whitespace-nowrap cursor-pointer"
                  >
                    {isGenerating ? (
                      <>
                        <Loader2 className="w-4 h-4 animate-spin" />
                        <span>Synthèse locale…</span>
                      </>
                    ) : (
                      <>
                        <Wand2 className="w-4 h-4" />
                        <span>Générer le One-Shot</span>
                      </>
                    )}
                  </button>
                  <button
                    type="button"
                    onClick={handleRandomPrompt}
                    className="px-5 py-2 bg-[#1F242C] hover:bg-[#282E38] text-[#E6E9EF] border border-white/10 font-medium text-xs rounded-lg transition-colors flex items-center justify-center gap-2 whitespace-nowrap cursor-pointer"
                  >
                    <Shuffle className="w-3.5 h-3.5 text-[#FF8C24]" />
                    <span>Random</span>
                  </button>
                </div>
              </div>
            </form>

            {/* Error Display */}
            {generationError && (
              <div
                role="alert"
                className="bg-[#2B1618] border border-[#EF4444]/40 text-[#FCA5A5] text-xs rounded-lg px-4 py-3"
              >
                {generationError}
              </div>
            )}

            {/* Export / Drag Feedback */}
            {exportStatus && (
              <div
                role="status"
                className="bg-[#15251C] border border-[#22C55E]/35 text-[#86EFAC] text-xs rounded-lg px-4 py-2.5"
              >
                {exportStatus}
              </div>
            )}

            {/* Focal Anchor: OLED Oscilloscope + Transport & Export Strip */}
            <div className="space-y-3">
              <WaveformDisplay
                waveform={waveform}
                durationMs={params.durationMs}
                peakDb={peakDb}
                rmsDb={rmsDb}
                isPlaying={isPlaying}
                playProgress={playProgress}
                filename={params.suggestedFilename}
                onTriggerPlay={() => triggerSingleAudition()}
              />

              <div className="flex flex-wrap items-start justify-between gap-4 pt-1">
                {/* Left Transport Group: One-Shot + 4-Beat Loop with BPM slider directly underneath */}
                <div className="flex flex-wrap items-start gap-2.5">
                  <button
                    type="button"
                    onClick={() => triggerSingleAudition()}
                    disabled={!audioBuffer}
                    className="px-4 py-2.5 bg-[#242933] hover:bg-[#2E3542] text-[#E6E9EF] text-xs font-semibold rounded-lg border border-white/10 flex items-center gap-2 transition-colors whitespace-nowrap cursor-pointer"
                  >
                    <Play className="w-3.5 h-3.5 fill-current text-[#FF8C24]" />
                    <span>Écouter One-Shot</span>
                  </button>

                  <div className="flex flex-col gap-2">
                    <button
                      type="button"
                      onClick={() => setIsLooping((prev) => !prev)}
                      disabled={!audioBuffer}
                      className={`px-4 py-2.5 text-xs font-semibold rounded-lg border flex items-center justify-center gap-2 transition-colors whitespace-nowrap cursor-pointer ${
                        isLooping
                          ? "bg-[#FF8C24]/15 border-[#FF8C24]/50 text-[#FFB36B]"
                          : "bg-[#242933] hover:bg-[#2E3542] border-white/10 text-[#E6E9EF]"
                      }`}
                    >
                      {isLooping ? (
                        <>
                          <Square className="w-3.5 h-3.5 fill-current" />
                          <span>Stopper Boucle ({loopBpm} BPM)</span>
                        </>
                      ) : (
                        <>
                          <Repeat className="w-3.5 h-3.5" />
                          <span>Boucle 4 Temps ({loopBpm} BPM)</span>
                        </>
                      )}
                    </button>

                    {/* BPM Slider directly under the 4-beat loop button */}
                    <div className="flex items-center gap-2.5 bg-[#12151A] border border-white/[0.08] rounded-lg px-3 py-1.5">
                      <label
                        htmlFor="loop-bpm-slider"
                        className="text-[11px] font-medium text-[#9AA3B2] whitespace-nowrap"
                      >
                        Tempo
                      </label>
                      <input
                        id="loop-bpm-slider"
                        type="range"
                        min={60}
                        max={180}
                        step={1}
                        value={loopBpm}
                        onChange={(e) => setLoopBpm(Number(e.target.value))}
                        className="studio-slider w-28"
                      />
                      <span className="text-[11px] font-mono text-[#FF8C24] w-14 text-right whitespace-nowrap">
                        {loopBpm} BPM
                      </span>
                    </div>
                  </div>
                </div>

                {/* Right Export & FL Studio Drag-Drop Group */}
                <div className="flex flex-wrap items-center gap-2.5">
                  <button
                    type="button"
                    draggable={Boolean(cachedWavUrl)}
                    onDragStart={handleDragToFlStart}
                    onClick={handleDragToFlClick}
                    disabled={!cachedWavUrl}
                    title="Glissez ce bouton directement vers le Channel Rack / la Playlist FL Studio (ou votre explorateur) pour exposer le WAV temporaire."
                    className="px-4 py-2.5 bg-[#202631] hover:bg-[#2A3240] text-[#E6E9EF] text-xs font-semibold rounded-lg border border-[#FF8C24]/35 flex items-center gap-2 transition-colors whitespace-nowrap cursor-grab active:cursor-grabbing"
                  >
                    <GripVertical className="w-3.5 h-3.5 text-[#FF8C24]" />
                    <span>Glisser-Déposer vers FL Studio</span>
                  </button>

                  <button
                    type="button"
                    onClick={handleExportWav}
                    disabled={!audioBuffer}
                    className="px-4 py-2.5 bg-[#242933] hover:bg-[#2E3542] text-[#E6E9EF] text-xs font-semibold rounded-lg border border-white/10 flex items-center gap-2 transition-colors whitespace-nowrap cursor-pointer"
                  >
                    <Download className="w-3.5 h-3.5" />
                    <span>Exporter WAV</span>
                  </button>

                  <button
                    type="button"
                    onClick={handleExportMp3}
                    disabled={!audioBuffer}
                    className="px-4 py-2.5 bg-[#FF8C24] hover:bg-[#FFA048] text-[#111419] text-xs font-semibold rounded-lg flex items-center gap-2 transition-colors whitespace-nowrap cursor-pointer"
                  >
                    <Download className="w-3.5 h-3.5" />
                    <span>Exporter MP3</span>
                  </button>
                </div>
              </div>
            </div>

            {/* Local AI Interpretation Summary + Quick 5-Star Rating for Active Sample */}
            <div className="bg-[#13161B] border border-white/[0.07] rounded-lg px-4 py-3 flex flex-col lg:flex-row lg:items-center justify-between gap-3">
              <div className="min-w-0">
                <p className="text-xs font-semibold text-[#CBD2DE]">
                  Compréhension locale du prompt (hors-ligne, sans API)
                </p>
                <p className="text-xs text-[#9AA3B2] mt-0.5 leading-relaxed">
                  {params.soundDesignNotes}
                </p>
              </div>
              <div className="flex flex-wrap items-center gap-3 text-xs font-mono text-[#9AA3B2] shrink-0">
                <span>
                  Sub {Number.isInteger(params.endFreqHz) ? params.endFreqHz : params.endFreqHz.toFixed(2)} Hz
                  {params.lockedKeyId !== "free" ? ` (${params.lockedKeyId})` : ""}
                </span>
                <span aria-hidden="true">·</span>
                <span>Drive {Math.round(params.driveAmount * 100)}%</span>
                <span aria-hidden="true">·</span>
                <span>Tail {params.tailShape}</span>

                {activeSample && (
                  <div className="flex items-center gap-2 bg-[#0F1217] border border-white/[0.08] rounded-md px-2.5 py-1 font-sans">
                    <div className="flex items-center gap-0.5" aria-label="Noter le sample actif sur 5">
                      {[1, 2, 3, 4, 5].map((starValue) => {
                        const active = starValue <= (activeSample.rating ?? 0);
                        return (
                          <button
                            key={starValue}
                            type="button"
                            onClick={() => handleRateSample(activeSample.id, starValue)}
                            aria-label={`Noter ${starValue} sur 5`}
                            className="p-0.5 cursor-pointer hover:scale-110 transition-transform"
                          >
                            <Star
                              className={`w-3.5 h-3.5 ${
                                active ? "text-[#FF8C24] fill-[#FF8C24]" : "text-[#586274] hover:text-[#9AA3B2]"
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
                      className={`px-2.5 py-1 text-[11px] font-semibold rounded transition-colors flex items-center gap-1 cursor-pointer disabled:opacity-40 disabled:cursor-not-allowed ${
                        activeSample.feedbackSubmitted
                          ? "bg-[#193326] text-[#6EE7B7] border border-[#22C55E]/35"
                          : (activeSample.rating ?? 0) >= 1
                          ? "bg-[#FF8C24] hover:bg-[#FFA048] text-[#111419]"
                          : "bg-[#222730] text-[#9AA3B2]"
                      }`}
                    >
                      {activeSample.feedbackSubmitting ? (
                        <Loader2 className="w-3 h-3 animate-spin" />
                      ) : activeSample.feedbackSubmitted ? (
                        <>
                          <Check className="w-3 h-3" />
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

            {/* Divider */}
            <div className="border-t border-white/[0.08]" />

            {/* Live DSP Tuning Section */}
            <div id="dsp-rack">
              <ParameterRack
                params={params}
                soundType={soundType}
                simpleStyleMode={simpleStyleMode}
                onChange={setParams}
                onResetToAi={() => setParams(aiBaseParams)}
                hasAiDiff={hasAiDiff}
              />
            </div>
          </div>
        </section>

        {/* Session Sample Rack */}
        <section id="sample-rack" className="space-y-3">
          <div className="flex flex-wrap items-baseline justify-between gap-4">
            <div>
              <h2 className="text-base font-semibold text-[#E6E9EF]">
                Rack de Samples de la Session
              </h2>
              <p className="text-xs text-[#9AA3B2] mt-0.5">
                Notez chaque génération sur 5 étoiles puis cliquez sur Submit pour sauvegarder la demande, le WAV et les réglages pour ré-entraîner l&apos;IA.
              </p>
            </div>
            <div className="flex items-center gap-3">
              {samples.some((s) => (s.rating ?? 0) >= 1) && (
                <button
                  type="button"
                  onClick={handleExportFeedbackJsonl}
                  className="px-3 py-1.5 text-xs font-medium bg-[#1F242C] hover:bg-[#282E38] text-[#CBD2DE] border border-white/10 rounded-md transition-colors cursor-pointer"
                >
                  Exporter feedback (.jsonl)
                </button>
              )}
              <span className="text-xs font-mono text-[#9AA3B2]">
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
