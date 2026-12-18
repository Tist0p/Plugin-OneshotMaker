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
    <div className="min-h-screen text-[#E2E9F2] flex flex-col">
      {/* Top Bar Contract: 3 clean zones separated by gap-8 */}
      <header className="border-b border-[#252d39] bg-[#0e1116]/95 backdrop-blur-sm">
        <div className="max-w-6xl mx-auto px-6 py-3.5 flex items-center justify-between gap-8">
          <a
            href="#plugin-studio"
            className="font-display text-lg font-bold tracking-tight text-[#E2E9F2] flex items-center gap-2.5 whitespace-nowrap shrink-0"
          >
            <span
              className="w-2.5 h-2.5 rounded-full bg-[#B8F5FF]"
              style={{ boxShadow: "0 0 10px #7EE8FF" }}
              aria-hidden="true"
            />
            <span>OneShot Forge</span>
          </a>

          <nav className="hidden md:flex items-center gap-6 text-sm font-medium text-[#7F8C9F]">
            <a
              href="#plugin-studio"
              className="hover:text-[#7EE8FF] transition-colors whitespace-nowrap shrink-0"
            >
              Générateur
            </a>
            <a
              href="#dsp-rack"
              className="hover:text-[#7EE8FF] transition-colors whitespace-nowrap shrink-0"
            >
              Synthèse DSP
            </a>
            <a
              href="#sample-rack"
              className="hover:text-[#7EE8FF] transition-colors whitespace-nowrap shrink-0"
            >
              Rack Samples
            </a>
          </nav>

          <div className="flex items-center gap-3 shrink-0">
            <button
              type="button"
              onClick={handleExportMp3}
              disabled={!audioBuffer}
              className="hw-btn-3d hw-btn-3d-primary px-4 py-2 text-xs font-semibold whitespace-nowrap shrink-0"
            >
              <Download className="w-3.5 h-3.5 hw-led-icon" />
              <span>Exporter MP3</span>
            </button>
          </div>
        </div>
      </header>

      <main id="plugin-studio" className="flex-1 max-w-6xl w-full mx-auto px-6 py-8 space-y-8">
        {/* Main Hardware Rack Chassis */}
        <section
          aria-label="Interface du Plugin VST One-Shot"
          className="hw-chassis overflow-hidden"
        >
          {/* Corner hardware mounting screws */}
          <span className="hw-screw absolute top-2.5 left-2.5 z-10" aria-hidden="true" />
          <span className="hw-screw absolute top-2.5 right-2.5 z-10" aria-hidden="true" />
          <span className="hw-screw absolute bottom-2.5 left-2.5 z-10" aria-hidden="true" />
          <span className="hw-screw absolute bottom-2.5 right-2.5 z-10" aria-hidden="true" />

          {/* Plugin Top Control Bar:
              Left: Fixed-width recessed analog slide switch (Pro/Style — ZERO shift!) -> Drums / Mélodies
              Right: Row 1 [Son | Genre | Tonalité Sub], Row 2 [Horizontal physical fader Durée with editable readout] */}
          <div className="hw-header-plate px-7 py-4 flex flex-wrap items-center justify-between gap-4 relative">
            <div className="flex items-center gap-4 shrink-0">
              {/* Fixed-width heavy-duty analog vertical slide switch */}
              <button
                type="button"
                role="switch"
                aria-checked={simpleStyleMode}
                aria-label={simpleStyleMode ? "Passer en mode technique Pro" : "Passer en mode Style de jeu"}
                title={simpleStyleMode ? "Revenir aux termes techniques (Pro)" : "Afficher les contrôles Style de Jeu contextuels"}
                onClick={() => setSimpleStyleMode((prev) => !prev)}
                className="w-[50px] flex flex-col items-center justify-center gap-1 cursor-pointer shrink-0 select-none focus-visible:outline-2 focus-visible:outline-[#7EE8FF] focus-visible:outline-offset-2 rounded-[2px]"
              >
                <span className="hw-slide-switch">
                  <span
                    className={`hw-slide-actuator ${
                      simpleStyleMode ? "hw-slide-actuator-bot" : "hw-slide-actuator-top"
                    }`}
                  />
                </span>
                <span className="w-[50px] h-[14px] flex items-center justify-center gap-1 bg-[#07090d] border border-[#2a313c] rounded-[1px] text-[9px] font-mono font-bold tracking-[0.06em] text-[#7EE8FF]">
                  <span
                    className="w-1.5 h-1.5 rounded-[1px] shrink-0"
                    style={{
                      backgroundColor: simpleStyleMode ? "#B8F5FF" : "#161d26",
                      border: "1px solid rgba(126,232,255,0.45)",
                      boxShadow: simpleStyleMode ? "0 0 5px #7EE8FF" : "none",
                    }}
                    aria-hidden="true"
                  />
                  <span className="w-[30px] text-center">{simpleStyleMode ? "STYLE" : "PRO"}</span>
                </span>
              </button>

              {/* Category Tabs (Drums / Mélodies) as boxy analog LED keycaps */}
              <div
                role="tablist"
                aria-label="Catégorie sonore"
                className="hw-subpanel flex items-center gap-1.5 p-1.5 shrink-0"
              >
                <button
                  type="button"
                  role="tab"
                  aria-selected={category === "drums"}
                  onClick={() => handleCategorySwitch("drums")}
                  className={`hw-btn-3d px-4 py-2 text-xs font-semibold whitespace-nowrap shrink-0 ${
                    category === "drums" ? "hw-btn-3d-active" : ""
                  }`}
                >
                  <span className="hw-led-pip" aria-hidden="true" />
                  <span>Drums</span>
                </button>
                <button
                  type="button"
                  role="tab"
                  aria-selected={category === "melodic"}
                  onClick={() => handleCategorySwitch("melodic")}
                  className={`hw-btn-3d px-4 py-2 text-xs font-semibold whitespace-nowrap shrink-0 ${
                    category === "melodic" ? "hw-btn-3d-active" : ""
                  }`}
                >
                  <span className="hw-led-pip" aria-hidden="true" />
                  <span>Mélodies</span>
                </button>
              </div>
            </div>

            {/* Right controls stack: Dropdowns top line + physical horizontal Durée fader underneath */}
            <div className="flex flex-col items-end gap-2.5 flex-1 min-w-[280px]">
              <div className="flex flex-wrap items-center justify-end gap-3">
                <div className="flex items-center gap-2">
                  <label
                    htmlFor="sound-type-select"
                    className="text-[11px] font-mono uppercase tracking-wider text-[#7F8A99] whitespace-nowrap"
                  >
                    Son
                  </label>
                  <select
                    id="sound-type-select"
                    value={soundType}
                    onChange={(e) => setSoundType(e.target.value as SoundType)}
                    className="hw-input text-xs font-medium px-2.5 py-1.5 cursor-pointer"
                  >
                    {currentDropdownOptions.map((opt) => (
                      <option key={opt.value} value={opt.value} className="bg-[#0e1116]">
                        {opt.label}
                      </option>
                    ))}
                  </select>
                </div>

                <div className="flex items-center gap-2">
                  <label
                    htmlFor="genre-select"
                    className="text-[11px] font-mono uppercase tracking-wider text-[#7F8A99] whitespace-nowrap"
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
                      <option key={g} value={g} className="bg-[#0e1116]">
                        {g}
                      </option>
                    ))}
                  </select>
                </div>

                <div className="flex items-center gap-2">
                  <label
                    htmlFor="key-lock-select"
                    className="text-[11px] font-mono uppercase tracking-wider text-[#7F8A99] whitespace-nowrap"
                  >
                    Tonalité Sub
                  </label>
                  <select
                    id="key-lock-select"
                    value={lockedKeyId}
                    onChange={(e) => handleKeyLockChange(e.target.value)}
                    className={`hw-input text-xs font-mono px-2.5 py-1.5 cursor-pointer ${
                      lockedKeyId !== "free" ? "border-[#7EE8FF]/65 text-[#B8F5FF]" : ""
                    }`}
                  >
                    {MUSICAL_KEYS.map((k) => (
                      <option key={k.id} value={k.id} className="bg-[#0e1116]">
                        {k.label}
                      </option>
                    ))}
                  </select>
                </div>
              </div>

              {/* Horizontal physical synth fader for Durée with inline editable numeric input */}
              <div className="hw-subpanel px-3.5 py-1.5 flex items-center gap-3">
                <label
                  htmlFor="duration-range"
                  className="text-[11px] font-mono uppercase tracking-wider text-[#7F8A99] whitespace-nowrap"
                >
                  Durée
                </label>
                <div className="hw-h-fader-wrap">
                  <input
                    id="duration-range"
                    type="range"
                    min={150}
                    max={1200}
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
                        handleDurationSliderChange(Math.max(150, Math.min(1200, Math.round(v / 10) * 10)));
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
                  <span className="text-[10.5px] font-mono text-[#6e7989]">ms</span>
                </div>
              </div>
            </div>
          </div>

          {/* Plugin Body */}
          <div className="p-6 space-y-6">
            {/* V.2 Scope Notice when user previews Melodies */}
            {!canGenerate && (
              <div className="bg-[#0e1b24] border border-[#7EE8FF]/35 rounded-lg px-5 py-4 flex flex-wrap items-center justify-between gap-4">
                <div>
                  <h2 className="text-sm font-semibold text-[#B8F5FF]">
                    Synth et Vocal réservés à la V.2
                  </h2>
                  <p className="text-xs text-[#9AB3C4] mt-1">
                    La Bass est déjà disponible dans Mélodies, et toutes les percussions Drums (Kick, Snare, Hi-Hat, OpenHat, Tom) sont actives. Le module {soundType.toUpperCase()} sera intégré ensuite.
                  </p>
                </div>
                <button
                  type="button"
                  onClick={() => {
                    setCategory("melodic");
                    setSoundType("bass");
                  }}
                  className="hw-btn-3d hw-btn-3d-primary px-4 py-2 text-xs font-semibold whitespace-nowrap shrink-0"
                >
                  <span className="hw-led-pip" aria-hidden="true" />
                  <span>Essayer la Bass</span>
                </button>
              </div>
            )}

            {/* Prompt Input & 3D LED Action Buttons */}
            <form onSubmit={handleGenerate} className="hw-subpanel p-4 space-y-3">
              <div className="flex flex-wrap items-center justify-between gap-2">
                <label
                  htmlFor="kick-prompt-input"
                  className="text-xs font-mono uppercase tracking-[0.14em] text-[#B5BFC9]"
                >
                  Prompt de Sound Design (100 % local, sans API)
                </label>
                <span className="text-[11px] font-mono text-[#6e7989]">
                  Mots-clés : sec, gras, 808, distordu, cliquant, chaud, lo-fi, punchy, gated…
                </span>
              </div>

              <div className="flex flex-col lg:flex-row gap-3 items-stretch">
                <textarea
                  id="kick-prompt-input"
                  rows={3}
                  value={prompt}
                  onChange={(e) => setPrompt(e.target.value)}
                  placeholder="Ex : Kick techno industriel très sec avec sub accordé en F1, attaque claquante et saturation analogique..."
                  className="hw-input flex-1 px-4 py-3 text-sm placeholder:text-[#4e5766] resize-none"
                />
                <div className="flex flex-col gap-2.5 shrink-0 min-w-[215px]">
                  <button
                    type="submit"
                    disabled={!canGenerate || isGenerating || !prompt.trim()}
                    className="hw-btn-3d hw-btn-3d-primary flex-1 px-6 py-2.5 font-semibold text-sm whitespace-nowrap"
                  >
                    {isGenerating ? (
                      <>
                        <Loader2 className="w-4 h-4 animate-spin hw-led-icon" />
                        <span>Synthèse locale…</span>
                      </>
                    ) : (
                      <>
                        <Wand2 className="w-4 h-4 hw-led-icon" />
                        <span>Générer le One-Shot</span>
                      </>
                    )}
                  </button>
                  <button
                    type="button"
                    onClick={handleRandomPrompt}
                    className="hw-btn-3d px-5 py-2 font-semibold text-xs whitespace-nowrap"
                  >
                    <Shuffle className="w-3.5 h-3.5 hw-led-icon" />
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

              <div className="flex flex-wrap items-start justify-between gap-3 pt-1">
                {/* Left Transport Group: Arrow-only Play button + 4-Beat Loop with editable Tempo fader directly underneath */}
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
                          <span>Stopper Boucle ({loopBpm} BPM)</span>
                        </>
                      ) : (
                        <>
                          <Repeat className="w-3.5 h-3.5 hw-led-icon" />
                          <span>Boucle 4 Temps ({loopBpm} BPM)</span>
                        </>
                      )}
                    </button>

                    {/* Tempo horizontal physical synth fader with inline editable input */}
                    <div className="hw-subpanel px-3 py-1.5 flex items-center gap-2.5">
                      <label
                        htmlFor="loop-bpm-slider"
                        className="text-[10.5px] font-mono uppercase tracking-wider text-[#7F8A99] whitespace-nowrap"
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
                        <span className="text-[10px] font-mono text-[#6e7989]">BPM</span>
                      </div>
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
                    className="hw-btn-3d px-4 py-2.5 text-xs font-semibold whitespace-nowrap cursor-grab active:cursor-grabbing"
                  >
                    <GripVertical className="w-3.5 h-3.5 hw-led-icon" />
                    <span>Glisser-Déposer vers FL Studio</span>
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

            {/* Local AI Interpretation Summary + Quick 5-Star Rating for Active Sample */}
            <div className="hw-subpanel px-4 py-3 flex flex-col lg:flex-row lg:items-center justify-between gap-3">
              <div className="min-w-0">
                <p className="text-[11px] font-mono uppercase tracking-[0.12em] text-[#B5BFC9]">
                  Compréhension locale du prompt (hors-ligne, sans API)
                </p>
                <p className="text-xs text-[#7F8C9F] mt-0.5 leading-relaxed">
                  {params.soundDesignNotes}
                </p>
              </div>
              <div className="flex flex-wrap items-center gap-3 text-xs font-mono text-[#7F8C9F] shrink-0">
                <span>
                  Sub <strong className="text-[#7EE8FF] font-normal">{Number.isInteger(params.endFreqHz) ? params.endFreqHz : params.endFreqHz.toFixed(2)} Hz</strong>
                  {params.lockedKeyId !== "free" ? ` (${params.lockedKeyId})` : ""}
                </span>
                <span aria-hidden="true" className="text-[#3C4656]">·</span>
                <span>Drive <strong className="text-[#7EE8FF] font-normal">{Math.round(params.driveAmount * 100)}%</strong></span>
                <span aria-hidden="true" className="text-[#3C4656]">·</span>
                <span>Tail <strong className="text-[#7EE8FF] font-normal uppercase">{params.tailShape}</strong></span>

                {activeSample && (
                  <div className="flex items-center gap-2 bg-[#06090d] border border-[#242c38] rounded-md px-2.5 py-1 font-sans shadow-[inset_0_1px_4px_rgba(0,0,0,0.85)]">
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
                                active
                                  ? "text-[#7EE8FF] fill-[#7EE8FF] drop-shadow-[0_0_5px_rgba(126,232,255,0.7)]"
                                  : "text-[#424d5e] hover:text-[#7F8C9F]"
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
                        <Loader2 className="w-3 h-3 animate-spin hw-led-icon" />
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
              <h2 className="text-base font-semibold text-[#E2E9F2]">
                Rack de Samples de la Session
              </h2>
              <p className="text-xs text-[#7F8C9F] mt-0.5">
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
                  <Download className="w-3.5 h-3.5 hw-led-icon" />
                  <span>Exporter feedback (.jsonl)</span>
                </button>
              )}
              <span className="text-xs font-mono text-[#7EE8FF]">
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
