import React from "react";
import type { KickDspParams, SoundType, TailShape } from "../types/plugin";

interface ParameterRackProps {
  params: KickDspParams;
  soundType: SoundType;
  simpleStyleMode: boolean;
  onChange: (updated: KickDspParams) => void;
  onResetToAi: () => void;
  hasAiDiff: boolean;
}

interface SliderDef {
  key: keyof KickDspParams;
  label: string;
  min: number;
  max: number;
  step: number;
  unit: string;
  format?: (v: number) => string;
}

const SLIDERS: SliderDef[] = [
  { key: "startFreqHz", label: "Attaque Pitch", min: 110, max: 460, step: 2, unit: "Hz" },
  {
    key: "endFreqHz",
    label: "Sub Fondamental",
    min: 32,
    max: 78,
    step: 0.05,
    unit: "Hz",
    format: (v) => (Number.isInteger(v) ? `${v}` : v.toFixed(2)),
  },
  { key: "pitchDecayMs", label: "Pitch Decay", min: 14, max: 160, step: 1, unit: "ms" },
  { key: "bodyDecayMs", label: "Body Decay", min: 90, max: 1150, step: 5, unit: "ms" },
  {
    key: "transientClickGain",
    label: "Click Transitoire",
    min: 0,
    max: 1,
    step: 0.01,
    unit: "%",
    format: (v) => `${Math.round(v * 100)}`,
  },
  { key: "transientToneHz", label: "Timbre Click", min: 650, max: 6500, step: 50, unit: "Hz" },
  {
    key: "driveAmount",
    label: "Drive Saturation",
    min: 0,
    max: 1,
    step: 0.01,
    unit: "%",
    format: (v) => `${Math.round(v * 100)}`,
  },
  {
    key: "subHarmonicBoost",
    label: "Sub Harmonique",
    min: 0,
    max: 1,
    step: 0.01,
    unit: "%",
    format: (v) => `${Math.round(v * 100)}`,
  },
  { key: "lowpassCutoffHz", label: "Filtre Passe-Bas", min: 280, max: 10000, step: 20, unit: "Hz" },
  { key: "punchBoostDb", label: "Punch 105 Hz", min: 0, max: 9, step: 0.5, unit: "dB" },
];

const TAIL_SHAPES: { value: TailShape; label: string }[] = [
  { value: "tight", label: "Tight" },
  { value: "round", label: "Round" },
  { value: "boomy", label: "Boomy" },
  { value: "gated", label: "Gated" },
];

function getStyleLabels(soundType: SoundType): Record<keyof KickDspParams, string> | null {
  if (soundType === "snare") {
    return {
      startFreqHz: "Tension", endFreqHz: "Corps", pitchDecayMs: "Snap", bodyDecayMs: "Ressort",
      transientClickGain: "Baguette", transientToneHz: "Timbre", driveAmount: "Grain",
      subHarmonicBoost: "Caisse", lowpassCutoffHz: "Brillance", punchBoostDb: "Punch",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "hihat" || soundType === "openhat") {
    return {
      startFreqHz: "Attaque", endFreqHz: "Hauteur", pitchDecayMs: "Morsure", bodyDecayMs: "Ouverture",
      transientClickGain: "Baguette", transientToneHz: "Bronze", driveAmount: "Saturation",
      subHarmonicBoost: "Cloche", lowpassCutoffHz: "Air", punchBoostDb: "Présence",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "tom") {
    return {
      startFreqHz: "Attaque", endFreqHz: "Note", pitchDecayMs: "Chute", bodyDecayMs: "Résonance",
      transientClickGain: "Mailloche", transientToneHz: "Peau", driveAmount: "Chaleur",
      subHarmonicBoost: "Fût", lowpassCutoffHz: "Ouverture", punchBoostDb: "Impact",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "bass") {
    return {
      startFreqHz: "Morsure", endFreqHz: "Note", pitchDecayMs: "Glide", bodyDecayMs: "Tenue",
      transientClickGain: "Pluck", transientToneHz: "Caractère", driveAmount: "Drive",
      subHarmonicBoost: "Sub", lowpassCutoffHz: "Brillance", punchBoostDb: "Coffre",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  return {
    startFreqHz: "Attaque", endFreqHz: "Sub", pitchDecayMs: "Chute", bodyDecayMs: "Tenue",
    transientClickGain: "Clac", transientToneHz: "Grain", driveAmount: "Chaleur",
    subHarmonicBoost: "Rondeur", lowpassCutoffHz: "Ouverture", punchBoostDb: "Frappe",
    lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
  };
}

export const ParameterRack: React.FC<ParameterRackProps> = ({
  params,
  soundType,
  simpleStyleMode,
  onChange,
  onResetToAi,
  hasAiDiff,
}) => {
  const styleLabels = simpleStyleMode ? getStyleLabels(soundType) : null;

  const handleNumericChange = (key: keyof KickDspParams, value: number) => {
    onChange({
      ...params,
      [key]: value,
      ...(key === "endFreqHz" ? { lockedKeyId: "free" } : {}),
    });
  };

  return (
    <section aria-label="Réglages DSP">
      <div className="flex flex-wrap items-center justify-between gap-4 mb-4">
        <div>
          <h2 className="text-base font-semibold text-[#E6E9EF]">
            {simpleStyleMode
              ? `Style de Jeu & Micro-Contrôles (${soundType.toUpperCase()})`
              : "Synthèse DSP & Ajustements Temps Réel"}
          </h2>
          <p className="text-xs text-[#9AA3B2] mt-0.5">
            {simpleStyleMode
              ? "Mode simplifié contextuel adapté à l'instrument actif : chaque réglage agit sur la synthèse en temps réel."
              : "Affinez les paramètres extraits localement : chaque modification recalcule le sample instantanément."}
          </p>
        </div>

        <div className="flex items-center gap-3">
          <div className="flex items-center gap-1 p-1 bg-[#111419] border border-white/10 rounded-lg">
            {TAIL_SHAPES.map((shape) => {
              const active = params.tailShape === shape.value;
              return (
                <button
                  key={shape.value}
                  type="button"
                  onClick={() => onChange({ ...params, tailShape: shape.value })}
                  className={`px-3 py-1.5 text-xs font-medium rounded-md transition-colors whitespace-nowrap shrink-0 cursor-pointer ${
                    active
                      ? "bg-[#FF8C24] text-[#111419]"
                      : "text-[#9AA3B2] hover:text-[#E6E9EF]"
                  }`}
                >
                  {shape.label}
                </button>
              );
            })}
          </div>

          {hasAiDiff && (
            <button
              type="button"
              onClick={onResetToAi}
              className="px-3 py-1.5 text-xs font-medium text-[#E6E9EF] bg-[#242933] hover:bg-[#2D3340] border border-white/10 rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
            >
              Rétablir preset IA
            </button>
          )}
        </div>
      </div>

      <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-5 gap-3">
        {SLIDERS.map((s) => {
          const rawVal = Number(params[s.key]);
          const displayVal = s.format ? s.format(rawVal) : `${rawVal}`;
          return (
            <div
              key={s.key}
              className="bg-[#14171C] border border-white/[0.08] rounded-lg px-3.5 py-3 flex flex-col justify-between gap-2.5"
            >
              <div className="flex items-baseline justify-between gap-2">
                <label
                  htmlFor={`dsp-${s.key}`}
                  className={`text-xs font-medium truncate ${
                    simpleStyleMode ? "text-[#FFB36B]" : "text-[#B8C0CE]"
                  }`}
                >
                  {styleLabels?.[s.key] || s.label}
                  {s.key === "endFreqHz" && params.lockedKeyId !== "free"
                    ? ` (${params.lockedKeyId})`
                    : ""}
                </label>
                <span className="text-xs font-mono text-[#FF8C24] whitespace-nowrap shrink-0">
                  {displayVal} {s.unit}
                </span>
              </div>
              <input
                id={`dsp-${s.key}`}
                type="range"
                min={s.min}
                max={s.max}
                step={s.step}
                value={rawVal}
                onChange={(e) => handleNumericChange(s.key, Number(e.target.value))}
                className="studio-slider w-full"
              />
            </div>
          );
        })}
      </div>
    </section>
  );
};
