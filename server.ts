import express from "express";
import dotenv from "dotenv";
import fs from "fs/promises";
import path from "path";
import { fileURLToPath } from "url";
import { createServer as createViteServer } from "vite";
import { GoogleGenAI } from "@google/genai";

dotenv.config();

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);

const app = express();
app.use(express.json({ limit: "2mb" }));

const FEEDBACK_DIR = path.resolve(__dirname, "model", "data", "human_feedback");
const FEEDBACK_AUDIO_DIR = path.resolve(FEEDBACK_DIR, "audio");
const FEEDBACK_JSONL_PATH = path.resolve(FEEDBACK_DIR, "feedback.jsonl");
const BATCH_PREF_JSONL_PATH = path.resolve(FEEDBACK_DIR, "batch_preferences.jsonl");

const SOUND_TYPE_MAP: Record<string, number> = {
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

const ai = new GoogleGenAI({
  apiKey: process.env.GEMINI_API_KEY,
  httpOptions: { headers: { "User-Agent": "aistudio-build" } },
});

const KICK_PARAM_SCHEMA = {
  type: "object",
  properties: {
    startFreqHz: {
      type: "number",
      description: "Initial pitch sweep frequency in Hz (110 to 460). Higher gives a sharper knock/laser attack.",
    },
    endFreqHz: {
      type: "number",
      description: "Fundamental sub/body resting frequency in Hz (32 to 78). 38-45Hz for deep Trap/808, 48-55Hz for Techno/House, 58-72Hz for Acoustic/BoomBap.",
    },
    pitchDecayMs: {
      type: "number",
      description: "Pitch sweep decay time in ms (14 to 160). Short (18-35ms) is tight/dry, medium (40-70ms) is punchy, long (80-150ms) is resonant/psy.",
    },
    bodyDecayMs: {
      type: "number",
      description: "Sub/body amplitude decay in ms (90 to 1150). Must fit cleanly inside the requested target duration.",
    },
    transientClickGain: {
      type: "number",
      description: "Beater/click transient amount from 0.0 (soft/muffled) to 1.0 (sharp/clicky).",
    },
    transientToneHz: {
      type: "number",
      description: "Bandpass center frequency for the click transient in Hz (900 to 6500).",
    },
    driveAmount: {
      type: "number",
      description: "Analog/digital saturation amount from 0.0 (clean sine) to 1.0 (heavy industrial/hardstyle distortion).",
    },
    subHarmonicBoost: {
      type: "number",
      description: "2nd harmonic / sub warmth level from 0.0 to 1.0.",
    },
    lowpassCutoffHz: {
      type: "number",
      description: "Master lowpass filter cutoff in Hz (450 to 16000). Lower for lo-fi/warm, higher for bright/modern.",
    },
    punchBoostDb: {
      type: "number",
      description: "Mid-bass punch boost around 105Hz in dB (0 to 9).",
    },
    tailShape: {
      type: "string",
      enum: ["tight", "round", "boomy", "gated"],
      description: "Amplitude decay envelope shape.",
    },
    suggestedFilename: {
      type: "string",
      description: "Lowercase snake_case filename without extension, e.g. kick_techno_indus_50hz.",
    },
    soundDesignNotes: {
      type: "string",
      description: "Short explanation in French (1-2 sentences) of how the prompt words, genre, and duration shaped the synthesis parameters.",
    },
  },
  required: [
    "startFreqHz",
    "endFreqHz",
    "pitchDecayMs",
    "bodyDecayMs",
    "transientClickGain",
    "transientToneHz",
    "driveAmount",
    "subHarmonicBoost",
    "lowpassCutoffHz",
    "punchBoostDb",
    "tailShape",
    "suggestedFilename",
    "soundDesignNotes",
  ],
};

function clamp(val: number, min: number, max: number): number {
  return Math.min(max, Math.max(min, val));
}

app.post("/api/generate-kick", async (req, res) => {
  try {
    const { prompt, genre, durationMs, category, soundType } = req.body ?? {};

    if (!process.env.GEMINI_API_KEY) {
      res.status(500).json({
        error: "Clé API Gemini absente côté serveur. Vérifiez Settings > Secrets.",
      });
      return;
    }

    const cleanPrompt = typeof prompt === "string" ? prompt.trim() : "";
    const cleanGenre = typeof genre === "string" && genre.trim() ? genre.trim() : "Techno";
    const targetDuration = clamp(Number(durationMs) || 420, 150, 1200);

    if (!cleanPrompt) {
      res.status(400).json({
        error: "Veuillez saisir une description textuelle (prompt) pour générer le one-shot.",
      });
      return;
    }

    const userMessage = [
      `Catégorie : ${category || "Drums"}`,
      `Type de son : ${soundType || "Kick"} (Prototype V.0 dédié au Kick one-shot)`,
      `Genre musical : ${cleanGenre}`,
      `Durée cible du one-shot : ${targetDuration} ms`,
      `Description utilisateur : "${cleanPrompt}"`,
    ].join("\n");

    const interaction = await ai.interactions.create({
      model: "gemini-4-hydrogen",
      input: userMessage,
      store: false,
      generation_config: {
        thinking_level: "low",
      },
      system_instruction:
        "Tu es un sound designer expert en synthèse percussive pour DAW (FL Studio). " +
        "Ta mission est de convertir une description textuelle, un genre musical et une durée cible en paramètres DSP précis pour un synthétiseur de KICK ONE-SHOT (jamais une boucle, jamais de la musique complète). " +
        "Analyse chaque mot-clé du prompt : " +
        "- 'sec', 'tight', 'court', 'punchy' => bodyDecayMs court (120-260ms), tailShape 'tight' ou 'gated', pitchDecayMs rapide. " +
        "- 'gras', 'lourd', 'sub', '808', 'profond', 'boomy' => endFreqHz bas (36-46Hz), subHarmonicBoost élevé, bodyDecayMs long (adapté à la durée cible), tailShape 'boomy' ou 'round'. " +
        "- 'distordu', 'saturé', 'industriel', 'hard', 'raw', 'agressif' => driveAmount élevé (0.45-0.95), lowpassCutoffHz ouvert (4500-14000Hz), transientClickGain marqué. " +
        "- 'lo-fi', 'vintage', 'chaud', 'feutré', 'analogique' => lowpassCutoffHz bas/moyen (900-2800Hz), driveAmount modéré (0.2-0.45), transientToneHz bas (1000-2200Hz). " +
        "- 'cliquant', 'click', 'attaque', 'tranchant' => transientClickGain élevé (0.6-0.95), transientToneHz haut (3200-5800Hz), startFreqHz élevé (240-420Hz). " +
        "Assure-toi que bodyDecayMs reste cohérent avec la durée cible demandée (environ 55% à 85% de durationMs pour laisser une extinction propre sans clic).",
      response_format: {
        type: "text",
        mime_type: "application/json",
        schema: KICK_PARAM_SCHEMA,
      },
    });

    const rawText = interaction.output_text?.trim();
    if (!rawText) {
      res.status(502).json({ error: "Le modèle IA n'a retourné aucun paramètre exploitable." });
      return;
    }

    const parsed = JSON.parse(rawText);

    const normalized = {
      startFreqHz: Math.round(clamp(Number(parsed.startFreqHz) || 210, 110, 460)),
      endFreqHz: Math.round(clamp(Number(parsed.endFreqHz) || 50, 32, 78)),
      pitchDecayMs: Math.round(clamp(Number(parsed.pitchDecayMs) || 42, 14, 160)),
      bodyDecayMs: Math.round(clamp(Number(parsed.bodyDecayMs) || targetDuration * 0.72, 90, 1150)),
      transientClickGain: Number(clamp(Number(parsed.transientClickGain) ?? 0.45, 0, 1).toFixed(2)),
      transientToneHz: Math.round(clamp(Number(parsed.transientToneHz) || 2800, 900, 6500)),
      driveAmount: Number(clamp(Number(parsed.driveAmount) ?? 0.25, 0, 1).toFixed(2)),
      subHarmonicBoost: Number(clamp(Number(parsed.subHarmonicBoost) ?? 0.35, 0, 1).toFixed(2)),
      lowpassCutoffHz: Math.round(clamp(Number(parsed.lowpassCutoffHz) || 6500, 450, 16000)),
      punchBoostDb: Number(clamp(Number(parsed.punchBoostDb) ?? 3, 0, 9).toFixed(1)),
      tailShape: ["tight", "round", "boomy", "gated"].includes(parsed.tailShape)
        ? parsed.tailShape
        : "round",
      suggestedFilename:
        typeof parsed.suggestedFilename === "string" && parsed.suggestedFilename.trim()
          ? parsed.suggestedFilename
              .toLowerCase()
              .replace(/[^a-z0-9_-]+/g, "_")
              .replace(/^_+|_+$/g, "")
              .slice(0, 48)
          : `kick_${cleanGenre.toLowerCase().replace(/[^a-z0-9]+/g, "_")}`,
      soundDesignNotes:
        typeof parsed.soundDesignNotes === "string" && parsed.soundDesignNotes.trim()
          ? parsed.soundDesignNotes.trim()
          : "Paramètres calibrés à partir de votre description et du genre sélectionné.",
      durationMs: targetDuration,
    };

    res.json({ params: normalized });
  } catch (err: unknown) {
    const message = err instanceof Error ? err.message : "Erreur inconnue lors de l'appel Gemini.";
    console.error("[/api/generate-kick] Error:", message);
    res.status(500).json({
      error: `Impossible d'analyser le prompt via l'IA : ${message}`,
    });
  }
});

function sanitizeDspPayload(raw: unknown) {
  const src = (raw && typeof raw === "object" ? raw : {}) as Record<string, unknown>;
  const tailRaw = typeof src.tailShape === "string" ? src.tailShape : typeof src.tail_shape === "string" ? src.tail_shape : "tight";
  const tailShape = ["tight", "round", "boomy", "gated"].includes(tailRaw) ? tailRaw : "tight";

  return {
    duration_ms: Math.round(clamp(Number(src.durationMs ?? src.duration_ms) || 360, 150, 1200)),
    start_freq_hz: Number(clamp(Number(src.startFreqHz ?? src.start_freq_hz) || 220, 110, 460).toFixed(2)),
    end_freq_hz: Number(clamp(Number(src.endFreqHz ?? src.end_freq_hz) || 50, 32, 78).toFixed(2)),
    pitch_decay_ms: Math.round(clamp(Number(src.pitchDecayMs ?? src.pitch_decay_ms) || 38, 14, 160)),
    body_decay_ms: Math.round(clamp(Number(src.bodyDecayMs ?? src.body_decay_ms) || 250, 90, 1150)),
    transient_click_gain: Number(clamp(Number(src.transientClickGain ?? src.transient_click_gain) ?? 0.45, 0, 1).toFixed(3)),
    transient_tone_hz: Math.round(clamp(Number(src.transientToneHz ?? src.transient_tone_hz) || 1800, 650, 6500)),
    drive_amount: Number(clamp(Number(src.driveAmount ?? src.drive_amount) ?? 0.3, 0, 1).toFixed(3)),
    sub_harmonic_boost: Number(clamp(Number(src.subHarmonicBoost ?? src.sub_harmonic_boost) ?? 0.3, 0, 1).toFixed(3)),
    lowpass_cutoff_hz: Math.round(clamp(Number(src.lowpassCutoffHz ?? src.lowpass_cutoff_hz) || 2500, 280, 16000)),
    punch_boost_db: Number(clamp(Number(src.punchBoostDb ?? src.punch_boost_db) ?? 3, 0, 9).toFixed(2)),
    tail_shape: tailShape,
  };
}

app.get("/api/feedback", async (_req, res) => {
  try {
    const content = await fs.readFile(FEEDBACK_JSONL_PATH, "utf8").catch(() => "");
    const lines = content
      .split("\n")
      .map((l) => l.trim())
      .filter(Boolean);
    res.json({ count: lines.length });
  } catch {
    res.status(500).json({ error: "Impossible de lire les statistiques de feedback." });
  }
});

app.post("/api/feedback", async (req, res) => {
  try {
    const body = (req.body && typeof req.body === "object" ? req.body : {}) as Record<string, unknown>;
    const rating = Number(body.rating);
    if (!Number.isInteger(rating) || rating < 1 || rating > 5) {
      res.status(400).json({ error: "La note doit être un entier entre 1 et 5 étoiles." });
      return;
    }

    const prompt = typeof body.prompt === "string" ? body.prompt.trim().slice(0, 1000) : "";
    const genre = typeof body.genre === "string" && body.genre.trim() ? body.genre.trim().slice(0, 64) : "Techno";
    const soundTypeName = typeof body.soundType === "string" ? body.soundType.trim().toLowerCase() : "";
    if (!prompt || !(soundTypeName in SOUND_TYPE_MAP)) {
      res.status(400).json({ error: "Prompt ou type de son V.1 invalide." });
      return;
    }

    const wavBase64 = typeof body.wavBase64 === "string" ? body.wavBase64.trim() : "";
    if (!wavBase64 || wavBase64.length > 1_600_000 || !/^[A-Za-z0-9+/=]+$/.test(wavBase64)) {
      res.status(400).json({ error: "Données audio WAV encodées invalides ou trop volumineuses." });
      return;
    }

    const wavBuffer = Buffer.from(wavBase64, "base64");
    if (
      wavBuffer.length < 44 ||
      wavBuffer.length > 1_200_000 ||
      wavBuffer.toString("ascii", 0, 4) !== "RIFF" ||
      wavBuffer.toString("ascii", 8, 12) !== "WAVE"
    ) {
      res.status(400).json({ error: "Le fichier audio transmis n'est pas un WAV valide." });
      return;
    }

    const rawId = typeof body.id === "string" ? body.id : `${Date.now()}`;
    const safeSlug = rawId.replace(/[^a-zA-Z0-9_-]+/g, "_").replace(/^_+|_+$/g, "").slice(0, 48) || "web_sample";
    const uid = `web_${Date.now()}_${safeSlug}`;
    const fileName = `${uid}.wav`;

    await fs.mkdir(FEEDBACK_AUDIO_DIR, { recursive: true });
    const resolvedWavPath = path.resolve(FEEDBACK_AUDIO_DIR, fileName);
    const resolvedJsonlPath = path.resolve(FEEDBACK_DIR, "feedback.jsonl");

    if (
      !resolvedWavPath.startsWith(FEEDBACK_AUDIO_DIR + path.sep) ||
      !resolvedJsonlPath.startsWith(FEEDBACK_DIR + path.sep)
    ) {
      res.status(400).json({ error: "Chemin de destination non autorisé." });
      return;
    }

    await fs.writeFile(resolvedWavPath, wavBuffer);

    const dspParams = sanitizeDspPayload(body.params);
    const aiBaselineParams = body.aiBaseParams ? sanitizeDspPayload(body.aiBaseParams) : dspParams;
    const peakDb = Number.isFinite(Number(body.peakDb)) ? Number(clamp(Number(body.peakDb), -60, 6).toFixed(2)) : -0.4;
    const rmsDb = Number.isFinite(Number(body.rmsDb)) ? Number(clamp(Number(body.rmsDb), -60, 6).toFixed(2)) : -10.0;
    const lockedKeyId = typeof body.lockedKeyId === "string" ? body.lockedKeyId.slice(0, 16) : "free";

    const record = {
      id: uid,
      timestamp: new Date().toISOString(),
      source: "web",
      rating,
      rating_norm: Number(((rating - 1) / 4).toFixed(4)),
      prompt,
      genre,
      sound_type: SOUND_TYPE_MAP[soundTypeName],
      sound_type_name: soundTypeName,
      duration_ms: dspParams.duration_ms,
      locked_key_id: lockedKeyId,
      sub_hz: dspParams.end_freq_hz,
      file: resolvedWavPath,
      audio_file: `audio/${fileName}`,
      peak_db: peakDb,
      rms_db: rmsDb,
      used_onnx: false,
      model_name: "web_dsp_v1",
      dsp_params: dspParams,
      ai_baseline_dsp_params: aiBaselineParams,
    };

    await fs.appendFile(resolvedJsonlPath, JSON.stringify(record) + "\n", "utf8");

    res.status(201).json({
      ok: true,
      id: uid,
      rating,
      audioFile: record.audio_file,
    });
  } catch (err) {
    console.error("[/api/feedback] Error:", err instanceof Error ? err.message : "unknown");
    res.status(500).json({ error: "Impossible d'enregistrer le feedback localement." });
  }
});

app.get("/api/batch-preference", async (_req, res) => {
  try {
    const content = await fs.readFile(BATCH_PREF_JSONL_PATH, "utf8").catch(() => "");
    const lines = content
      .split("\n")
      .map((l) => l.trim())
      .filter(Boolean);
    res.json({ count: lines.length });
  } catch {
    res.status(500).json({ error: "Impossible de lire les préférences batch." });
  }
});

app.post("/api/batch-preference", async (req, res) => {
  try {
    const body = (req.body && typeof req.body === "object" ? req.body : {}) as Record<string, unknown>;
    const batchIdRaw = typeof body.batchId === "string" ? body.batchId : `batch_${Date.now()}`;
    const batchId = batchIdRaw.replace(/[^a-zA-Z0-9_-]+/g, "_").slice(0, 64) || `batch_${Date.now()}`;

    const soundTypeName = typeof body.soundType === "string" ? body.soundType.trim().toLowerCase() : "kick";
    if (!(soundTypeName in SOUND_TYPE_MAP)) {
      res.status(400).json({ error: "Type de son invalide." });
      return;
    }

    const chosenIndex = Number(body.chosenIndex);
    if (!Number.isInteger(chosenIndex) || chosenIndex < 0 || chosenIndex > 3) {
      res.status(400).json({ error: "Index choisi invalide (0..3)." });
      return;
    }

    const labels = ["A", "B", "C", "D"];
    const candidatesRaw = Array.isArray(body.candidates) ? body.candidates.slice(0, 4) : [];
    const candidates = candidatesRaw.map((c, idx) => {
      const obj = (c && typeof c === "object" ? c : {}) as Record<string, unknown>;
      const seed = Number.isFinite(Number(obj.seed)) ? Math.max(0, Math.floor(Number(obj.seed))) : idx + 1;
      const peakDb = Number.isFinite(Number(obj.peakDb)) ? Number(clamp(Number(obj.peakDb), -60, 6).toFixed(2)) : -0.1;
      const rmsDb = Number.isFinite(Number(obj.rmsDb)) ? Number(clamp(Number(obj.rmsDb), -60, 6).toFixed(2)) : -10;
      return {
        label: labels[idx] ?? String(idx),
        seed,
        peak_db: peakDb,
        rms_db: rmsDb,
      };
    });

    if (candidates.length < 2) {
      res.status(400).json({ error: "Au moins 2 variantes candidates sont requises." });
      return;
    }

    const prompt = typeof body.prompt === "string" ? body.prompt.trim().slice(0, 1000) : "";
    const vocalText = typeof body.vocalText === "string" ? body.vocalText.trim().slice(0, 500) : "";
    const vocalGender = body.vocalGender === "male" ? "male" : "female";
    const vocalMelodyMode = typeof body.vocalMelodyMode === "string" ? body.vocalMelodyMode.slice(0, 24) : "spoken";
    const vocalFormantShift = Number.isFinite(Number(body.vocalFormantShift))
      ? Number(clamp(Number(body.vocalFormantShift), -1, 1).toFixed(3))
      : 0;
    const genre = typeof body.genre === "string" && body.genre.trim() ? body.genre.trim().slice(0, 64) : "Techno";
    const category = typeof body.category === "string" ? body.category.trim().slice(0, 32) : "drums";
    const lockedKeyId = typeof body.lockedKeyId === "string" ? body.lockedKeyId.slice(0, 16) : "free";
    const chosenCandidate = candidates[chosenIndex] ?? candidates[0];
    const rejectedSeeds = candidates
      .filter((_, idx) => idx !== chosenIndex)
      .map((c) => c.seed);

    await fs.mkdir(FEEDBACK_DIR, { recursive: true });
    const resolvedJsonl = path.resolve(FEEDBACK_DIR, "batch_preferences.jsonl");
    if (!resolvedJsonl.startsWith(FEEDBACK_DIR + path.sep)) {
      res.status(400).json({ error: "Chemin non autorisé." });
      return;
    }

    const record = {
      id: `${batchId}_${chosenCandidate.label}`,
      batch_id: batchId,
      timestamp: new Date().toISOString(),
      source: "web_batch_abcd",
      category,
      sound_type: SOUND_TYPE_MAP[soundTypeName],
      sound_type_name: soundTypeName,
      genre,
      locked_key_id: lockedKeyId,
      prompt,
      vocal_text: vocalText || undefined,
      vocal_gender: category === "vocals" ? vocalGender : undefined,
      vocal_formant_shift: category === "vocals" ? vocalFormantShift : undefined,
      vocal_melody_mode: category === "vocals" ? vocalMelodyMode : undefined,
      chosen_index: chosenIndex,
      chosen_label: labels[chosenIndex],
      chosen_seed: chosenCandidate.seed,
      rejected_seeds: rejectedSeeds,
      candidates,
      dsp_params: sanitizeDspPayload(body.params),
    };

    await fs.appendFile(resolvedJsonl, JSON.stringify(record) + "\n", "utf8");
    res.status(201).json({ ok: true, id: record.id, chosenLabel: record.chosen_label });
  } catch (err) {
    console.error("[/api/batch-preference] Error:", err instanceof Error ? err.message : "unknown");
    res.status(500).json({ error: "Impossible d'enregistrer la préférence batch." });
  }
});

async function startServer() {
  const PORT = 3000;

  if (process.env.NODE_ENV !== "production") {
    const hmrEnabled =
      process.env.ENABLE_HMR === "true" && process.env.DISABLE_HMR !== "true";
    const vite = await createViteServer({
      server: {
        middlewareMode: true,
        hmr: hmrEnabled,
        ws: hmrEnabled ? undefined : false,
      },
      appType: "spa",
    });
    if (!hmrEnabled) {
      app.get("/@vite/client", async (_req, res, next) => {
        try {
          const result = await vite.transformRequest("/@vite/client");
          if (result && typeof result.code === "string") {
            const patched = result.code.replace(
              "transport.connect(createHMRHandler(handleMessage));",
              "/* HMR disabled: WebSocket transport skipped */"
            );
            res.type("application/javascript").send(patched);
            return;
          }
        } catch {
          // Fallback to vite.middlewares
        }
        next();
      });
    }
    app.use(vite.middlewares);
  } else {
    const distPath = path.resolve(__dirname, "dist");
    app.use(express.static(distPath));
    app.get("*", (_req, res) => {
      res.sendFile(path.join(distPath, "index.html"));
    });
  }

  app.listen(PORT, "0.0.0.0", () => {
    console.log(`OneShot Forge server running on http://localhost:${PORT}`);
  });
}

startServer();
