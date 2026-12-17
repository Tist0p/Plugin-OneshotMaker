import React from "react";
import type { KickDspParams, TailShape } from "../types/plugin";

interface ParameterRackProps {
  params: KickDspParams;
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
  { key: "transientToneHz", label: "Timbre Click", min: 900, max: 6500, step: 50, unit: "Hz" },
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
  { key: "lowpassCutoffHz", label: "Filtre Passe-Bas", min: 450, max: 16000, step: 50, unit: "Hz" },
  { key: "punchBoostDb", label: "Punch 105 Hz", min: 0, max: 9, step: 0.5, unit: "dB" },
];

const TAIL_SHAPES: { value: TailShape; label: string }[] = [
  { value: "tight", label: "Tight" },
  { value: "round", label: "Round" },
  { value: "boomy", label: "Boomy" },
  { value: "gated", label: "Gated" },
];

export const ParameterRack: React.FC<ParameterRackProps> = ({
  params,
  onChange,
  onResetToAi,
  hasAiDiff,
}) => {
  const handleNumericChange = (key: keyof KickDspParams, value: number) => {
    onChange({
      ...params,
      [key]: value,
      ...(key === "endFreqHz" ? { lockedKeyId: "free" } : {}),
    });
  };

  return (
    <section aria-label="Réglages DSP du Kick">
      <div className="flex flex-wrap items-center justify-between gap-4 mb-4">
        <div>
          <h2 className="text-base font-semibold text-[#E6E9EF]">
            Synthèse DSP & Ajustements Temps Réel
          </h2>
          <p className="text-xs text-[#9AA3B2] mt-0.5">
            Affinez les paramètres extraits localement : chaque modification recalcule le sample instantanément.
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
                  className="text-xs font-medium text-[#B8C0CE] truncate"
                >
                  {s.label}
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
