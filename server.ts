import express from "express";
import dotenv from "dotenv";
import path from "path";
import { fileURLToPath } from "url";
import { createServer as createViteServer } from "vite";
import { GoogleGenAI } from "@google/genai";

dotenv.config();

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);

const app = express();
app.use(express.json({ limit: "1mb" }));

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
