import React, { useRef, useState } from "react";
import { Lock, Redo2, RotateCcw, Undo2, Unlock } from "lucide-react";
import type {
  AdsrCurveMode,
  KickDspParams,
  LimiterCeilingDb,
  LockableParamKey,
  LockedParams,
  OversamplingFactor,
  PostChainParams,
  SoundType,
  TailShape,
  TempoSyncDiv,
} from "../types/plugin";
import { getExtendedStyleLabels } from "../audio/extendedMeta";
import {
  LIMITER_CEILINGS,
  OVERSAMPLING_FACTORS,
  TEMPO_SYNC_OPTIONS,
} from "../audio/postChain";
import { TransferCurve } from "./MeterBridge";

interface ParameterRackProps {
  params: KickDspParams;
  soundType: SoundType;
  simpleStyleMode: boolean;
  lockedParams: LockedParams;
  onToggleLock: (key: LockableParamKey) => void;
  xyPos: { x: number; y: number };
  onXyChange: (x: number, y: number, isStart?: boolean) => void;
  onXyReset: () => void;
  canUndo: boolean;
  canRedo: boolean;
  onUndo: () => void;
  onRedo: () => void;
  onChange: (updated: KickDspParams) => void;
  onResetToAi: () => void;
  hasAiDiff: boolean;
  postParams: PostChainParams;
  onPostParamsChange: (next: PostChainParams) => void;
  onResetTrim: () => void;
  gainReductionDb: number;
  accentColor: string;
  onHoverInfo?: (text: string) => void;
}

interface SliderDef {
  key: keyof KickDspParams;
  label: string;
  min: number;
  max: number;
  step: number;
  defaultValue: number;
  unit: string;
  isPercent?: boolean;
  format?: (v: number) => string;
}

const SLIDERS: SliderDef[] = [
  { key: "startFreqHz", label: "Attaque", min: 110, max: 460, step: 2, defaultValue: 245, unit: "Hz" },
  {
    key: "endFreqHz",
    label: "Sub",
    min: 32,
    max: 78,
    step: 0.05,
    defaultValue: 50,
    unit: "Hz",
    format: (v) => (Number.isInteger(v) ? `${v}` : v.toFixed(2)),
  },
  { key: "pitchDecayMs", label: "P. Decay", min: 14, max: 160, step: 1, defaultValue: 38, unit: "ms" },
  { key: "bodyDecayMs", label: "B. Decay", min: 90, max: 3200, step: 10, defaultValue: 255, unit: "ms" },
  {
    key: "transientClickGain",
    label: "Click",
    min: 0,
    max: 1,
    step: 0.01,
    defaultValue: 0.54,
    unit: "%",
    isPercent: true,
    format: (v) => `${Math.round(v * 100)}`,
  },
  { key: "transientToneHz", label: "Timbre", min: 650, max: 6500, step: 50, defaultValue: 3200, unit: "Hz" },
  {
    key: "driveAmount",
    label: "Drive",
    min: 0,
    max: 1,
    step: 0.01,
    defaultValue: 0.34,
    unit: "%",
    isPercent: true,
    format: (v) => `${Math.round(v * 100)}`,
  },
  {
    key: "subHarmonicBoost",
    label: "Sub Harm.",
    min: 0,
    max: 1,
    step: 0.01,
    defaultValue: 0.32,
    unit: "%",
    isPercent: true,
    format: (v) => `${Math.round(v * 100)}`,
  },
  { key: "lowpassCutoffHz", label: "Lowpass", min: 280, max: 10000, step: 20, defaultValue: 7800, unit: "Hz" },
  { key: "punchBoostDb", label: "Punch", min: 0, max: 9, step: 0.5, defaultValue: 3.5, unit: "dB" },
];

const TAIL_ARC_STOPS: { value: TailShape; label: string; angleDeg: number }[] = [
  { value: "tight", label: "Tight", angleDeg: -124 },
  { value: "round", label: "Round", angleDeg: -38 },
  { value: "boomy", label: "Boomy", angleDeg: 38 },
  { value: "gated", label: "Gated", angleDeg: 124 },
];

function getStyleLabels(soundType: SoundType): Partial<Record<keyof KickDspParams, string>> {
  const extLabels = getExtendedStyleLabels(soundType);
  if (extLabels) return extLabels;
  if (soundType === "snare") {
    return {
      startFreqHz: "Tension", endFreqHz: "Corps", pitchDecayMs: "Snap", bodyDecayMs: "Ressort",
      transientClickGain: "Baguette", transientToneHz: "Timbre", driveAmount: "Grain",
      subHarmonicBoost: "Caisse", lowpassCutoffHz: "Brillance", punchBoostDb: "Punch",
    };
  }
  if (soundType === "hihat" || soundType === "openhat") {
    return {
      startFreqHz: "Attaque", endFreqHz: "Hauteur", pitchDecayMs: "Morsure", bodyDecayMs: "Ouverture",
      transientClickGain: "Baguette", transientToneHz: "Bronze", driveAmount: "Saturation",
      subHarmonicBoost: "Cloche", lowpassCutoffHz: "Air", punchBoostDb: "Presence",
    };
  }
  if (soundType === "bass") {
    return {
      startFreqHz: "Morsure", endFreqHz: "Note", pitchDecayMs: "Glide", bodyDecayMs: "Tenue",
      transientClickGain: "Pluck", transientToneHz: "Caractere", driveAmount: "Drive",
      subHarmonicBoost: "Sub", lowpassCutoffHz: "Brillance", punchBoostDb: "Coffre",
    };
  }
  return {
    startFreqHz: "Attaque", endFreqHz: "Sub", pitchDecayMs: "Chute", bodyDecayMs: "Tenue",
    transientClickGain: "Clac", transientToneHz: "Grain", driveAmount: "Chaleur",
    subHarmonicBoost: "Rondeur", lowpassCutoffHz: "Ouverture", punchBoostDb: "Frappe",
  };
}

interface VerticalFaderProps {
  id: string;
  label: string;
  value: number;
  defaultValue: number;
  min: number;
  max: number;
  step: number;
  displayValue: string;
  unit: string;
  isPercent?: boolean;
  highlightLabel: boolean;
  locked: boolean;
  accentColor: string;
  onToggleLock: () => void;
  onChange: (nextVal: number) => void;
  onHoverInfo?: (text: string) => void;
}

const FADER_TICKS = [0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1];

const VerticalStudioFader: React.FC<VerticalFaderProps> = ({
  id,
  label,
  value,
  defaultValue,
  min,
  max,
  step,
  displayValue,
  unit,
  isPercent = false,
  highlightLabel,
  locked,
  accentColor,
  onToggleLock,
  onChange,
  onHoverInfo,
}) => {
  const trackRef = useRef<HTMLDivElement | null>(null);
  const dragRef = useRef(false);
  const lastYRef = useRef(0);
  const accRef = useRef(value);
  const [dragging, setDragging] = useState(false);
  const [editing, setEditing] = useState(false);
  const [draft, setDraft] = useState(displayValue);

  const ratio = Math.max(0, Math.min(1, (value - min) / Math.max(1e-6, max - min)));
  const activeCol = locked ? "var(--hw-warn)" : accentColor;

  const snapClamp = (raw: number) => {
    const clamped = Math.max(min, Math.min(max, raw));
    const snapped = Math.round(clamped / step) * step;
    return step < 1 ? Number(snapped.toFixed(2)) : Math.round(snapped);
  };

  const commitDraft = (rawText: string) => {
    setEditing(false);
    const cleaned = rawText.trim().replace(",", ".").replace(/[^0-9.-]/g, "");
    const parsed = Number.parseFloat(cleaned);
    if (!Number.isFinite(parsed)) {
      setDraft(displayValue);
      return;
    }
    onChange(snapClamp(isPercent ? parsed / 100 : parsed));
  };

  const setFromClientY = (clientY: number) => {
    const el = trackRef.current;
    if (!el) return;
    const rect = el.getBoundingClientRect();
    const usable = Math.max(1, rect.height - 14);
    const rel = 1 - Math.max(0, Math.min(1, (clientY - rect.top - 7) / usable));
    const nextVal = snapClamp(min + rel * (max - min));
    accRef.current = nextVal;
    onChange(nextVal);
    onHoverInfo?.(`${label} : ${isPercent ? Math.round(nextVal * 100) : nextVal} ${unit}`);
  };

  return (
    <div
      className="flex flex-col items-center gap-1 select-none px-0.5 py-1"
      onMouseEnter={() =>
        onHoverInfo?.(`${label} : ${displayValue} ${unit}  (Shift+drag fin, double-clic reset, clic valeur)`)
      }
      onMouseLeave={() => onHoverInfo?.("")}
    >
      <div className="flex items-center justify-center gap-1 max-w-full">
        <label
          htmlFor={id}
          className={`text-[10px] font-display font-bold uppercase tracking-[0.06em] truncate ${
            locked
              ? "text-[var(--hw-warn)]"
              : highlightLabel
              ? "text-[var(--hw-accent)]"
              : "text-[var(--hw-text-secondary)]"
          }`}
        >
          {label}
        </label>
        <button
          type="button"
          onClick={onToggleLock}
          aria-pressed={locked}
          aria-label={locked ? `Déverrouiller ${label}` : `Verrouiller ${label}`}
          className={`w-[14px] h-[14px] rounded-[1px] flex items-center justify-center shrink-0 border cursor-pointer transition-colors ${
            locked
              ? "bg-[color-mix(in_srgb,var(--hw-warn)_20%,var(--hw-surface-1))] border-[var(--hw-warn)] text-[var(--hw-warn)]"
              : "bg-transparent border-[var(--hw-border)] text-[var(--hw-text-muted)] hover:border-[var(--hw-text-secondary)]"
          }`}
        >
          {locked ? <Lock className="w-2.5 h-2.5" strokeWidth={1.6} /> : <Unlock className="w-2.5 h-2.5" strokeWidth={1.4} />}
        </button>
      </div>

      {/* Hardware Vertical Studio Fader */}
      <div
        ref={trackRef}
        id={id}
        role="slider"
        tabIndex={0}
        aria-orientation="vertical"
        aria-label={label}
        aria-valuemin={min}
        aria-valuemax={max}
        aria-valuenow={value}
        onDoubleClick={() => onChange(snapClamp(defaultValue))}
        onPointerDown={(e) => {
          e.preventDefault();
          setEditing(false);
          e.currentTarget.setPointerCapture(e.pointerId);
          dragRef.current = true;
          lastYRef.current = e.clientY;
          accRef.current = value;
          setDragging(true);
          if (!e.shiftKey) {
            setFromClientY(e.clientY);
          }
        }}
        onPointerMove={(e) => {
          if (!dragRef.current) return;
          if (e.shiftKey) {
            const dy = lastYRef.current - e.clientY;
            lastYRef.current = e.clientY;
            accRef.current = Math.max(min, Math.min(max, accRef.current + (dy / 220) * (max - min) * 0.35));
            const next = snapClamp(accRef.current);
            onChange(next);
            onHoverInfo?.(`${label} : ${isPercent ? Math.round(next * 100) : next} ${unit}`);
          } else {
            lastYRef.current = e.clientY;
            setFromClientY(e.clientY);
          }
        }}
        onPointerUp={(e) => {
          dragRef.current = false;
          setDragging(false);
          try {
            e.currentTarget.releasePointerCapture(e.pointerId);
          } catch {
            // Ignore
          }
        }}
        onKeyDown={(e) => {
          const s = e.shiftKey ? step : step * 2;
          if (e.key === "ArrowUp" || e.key === "ArrowRight") {
            e.preventDefault();
            onChange(snapClamp(value + s));
          } else if (e.key === "ArrowDown" || e.key === "ArrowLeft") {
            e.preventDefault();
            onChange(snapClamp(value - s));
          }
        }}
        className="relative w-[48px] h-[188px] flex items-center justify-center cursor-ns-resize touch-none rounded-[2px] focus-visible:outline-2 focus-visible:outline-[var(--hw-accent)]"
      >
        {/* Silkscreen calibrated ticks on both sides */}
        {FADER_TICKS.map((t) => {
          const major = t === 0 || t === 0.5 || t === 1;
          const pct = 8 + (1 - t) * 172;
          return (
            <React.Fragment key={t}>
              <span
                className="absolute pointer-events-none"
                style={{
                  top: `${pct}px`,
                  left: major ? "4px" : "8px",
                  width: major ? "9px" : "5px",
                  height: "1px",
                  backgroundColor: "var(--hw-text-muted)",
                  opacity: major ? 0.78 : 0.36,
                }}
              />
              <span
                className="absolute pointer-events-none"
                style={{
                  top: `${pct}px`,
                  right: major ? "4px" : "8px",
                  width: major ? "9px" : "5px",
                  height: "1px",
                  backgroundColor: "var(--hw-text-muted)",
                  opacity: major ? 0.78 : 0.36,
                }}
              />
            </React.Fragment>
          );
        })}

        {/* Recessed fader slot */}
        <div
          className="relative w-[6px] h-[172px] rounded-[1px] overflow-hidden border border-[var(--hw-border-strong)]"
          style={{ backgroundColor: "var(--hw-well)" }}
        >
          <div
            className="absolute bottom-0 left-0 right-0 transition-[height] duration-[30ms]"
            style={{
              height: `${Math.round(ratio * 100)}%`,
              backgroundColor: activeCol,
              opacity: dragging ? 0.95 : 0.78,
            }}
          />
        </div>

        {/* Tactile 3D horizontal-slit fader cap */}
        <div
          className="absolute left-1/2 -translate-x-1/2 w-[26px] h-[14px] rounded-[1.5px] pointer-events-none flex items-center justify-center border"
          style={{
            bottom: `${Math.round(ratio * 164) + 5}px`,
            backgroundColor: "var(--hw-btn-bg)",
            borderColor: dragging ? activeCol : "var(--hw-border-strong)",
            boxShadow: "0 2px 3px rgba(0, 0, 0, 0.42)",
          }}
        >
          <span
            className="block w-[16px] h-[2px]"
            style={{ backgroundColor: activeCol }}
          />
        </div>
      </div>

      {/* Click-to-edit numeric readout */}
      <div className="flex items-center justify-center gap-1 min-w-[60px]">
        <input
          type="text"
          inputMode="decimal"
          aria-label={`Valeur exacte pour ${label} (${unit})`}
          value={editing ? draft : displayValue}
          onFocus={(e) => {
            setEditing(true);
            setDraft(displayValue);
            e.currentTarget.select();
          }}
          onChange={(e) => setDraft(e.target.value)}
          onBlur={() => commitDraft(draft)}
          onKeyDown={(e) => {
            if (e.key === "Enter") e.currentTarget.blur();
            else if (e.key === "Escape") {
              setDraft(displayValue);
              setEditing(false);
              e.currentTarget.blur();
            }
          }}
          className="hw-readout-input w-[42px] px-1 py-[1px] text-[10px] text-right tabular-nums"
        />
        <span className="text-[9.5px] font-mono text-[var(--hw-text-muted)] shrink-0">{unit}</span>
      </div>
    </div>
  );
};

interface TailRotaryKnobProps {
  value: TailShape;
  locked: boolean;
  onToggleLock: () => void;
  onChange: (next: TailShape) => void;
}

const TailRotaryKnob: React.FC<TailRotaryKnobProps> = ({ value, locked, onToggleLock, onChange }) => {
  const knobRef = useRef<HTMLDivElement | null>(null);
  const draggingRef = useRef(false);
  const startYRef = useRef(0);
  const startIdxRef = useRef(0);
  const currentIdx = Math.max(0, TAIL_ARC_STOPS.findIndex((t) => t.value === value));
  const activeEntry = TAIL_ARC_STOPS[currentIdx];

  return (
    <div className="hw-subpanel px-3 py-2 flex flex-col items-center gap-1 shrink-0 relative">
      <button
        type="button"
        onClick={onToggleLock}
        aria-pressed={locked}
        aria-label={locked ? "Deverrouiller la courbe Tail" : "Verrouiller la courbe Tail"}
        className={`absolute top-1.5 left-1/2 -translate-x-1/2 w-[15px] h-[15px] rounded-[1px] flex items-center justify-center border cursor-pointer ${
          locked
            ? "bg-[color-mix(in_srgb,var(--hw-warn)_20%,var(--hw-surface-1))] border-[var(--hw-warn)] text-[var(--hw-warn)]"
            : "border-[var(--hw-border)] text-[var(--hw-text-muted)]"
        }`}
      >
        {locked ? <Lock className="w-2.5 h-2.5" strokeWidth={1.6} /> : <Unlock className="w-2.5 h-2.5" strokeWidth={1.4} />}
      </button>

      <div className="flex items-center justify-between gap-4 w-full min-w-[186px]">
        {[TAIL_ARC_STOPS[1], TAIL_ARC_STOPS[2]].map((stop) => (
          <button
            key={stop.value}
            type="button"
            onClick={() => onChange(stop.value)}
            className={`hw-btn-3d px-2 py-0.5 text-[10px] font-display font-bold uppercase ${
              value === stop.value ? "hw-btn-3d-active" : ""
            }`}
          >
            {stop.label}
          </button>
        ))}
      </div>

      <div
        ref={knobRef}
        role="slider"
        tabIndex={0}
        aria-label="Selecteur rotatif Tail Shape"
        aria-valuemin={0}
        aria-valuemax={3}
        aria-valuenow={currentIdx}
        aria-valuetext={activeEntry.label}
        onDoubleClick={() => onChange("tight")}
        onPointerDown={(e) => {
          e.preventDefault();
          e.currentTarget.setPointerCapture(e.pointerId);
          draggingRef.current = true;
          startYRef.current = e.clientY;
          startIdxRef.current = currentIdx;
        }}
        onPointerMove={(e) => {
          if (!draggingRef.current) return;
          const dy = startYRef.current - e.clientY;
          const steps = Math.round(dy / (e.shiftKey ? 30 : 18));
          onChange(TAIL_ARC_STOPS[Math.max(0, Math.min(3, startIdxRef.current + steps))].value);
        }}
        onPointerUp={(e) => {
          draggingRef.current = false;
          try {
            e.currentTarget.releasePointerCapture(e.pointerId);
          } catch {
            // Ignore
          }
        }}
        className="w-[46px] h-[46px] rounded-full bg-[#1d222b] border border-[var(--hw-border-strong)] relative cursor-ns-resize touch-none shadow-[0_2px_4px_rgba(0,0,0,0.4)]"
      >
        <div
          className="absolute inset-0 transition-transform duration-[100ms]"
          style={{ transform: `rotate(${activeEntry.angleDeg}deg)` }}
        >
          <span className="block w-[2.5px] h-[13px] mx-auto mt-[3px]" style={{ backgroundColor: "var(--hw-accent)" }} />
        </div>
        <div className="w-2.5 h-2.5 rounded-full bg-[#12161d] border border-[#3a4454] absolute inset-0 m-auto" />
      </div>

      <div className="flex items-center justify-between gap-4 w-full min-w-[186px]">
        {[TAIL_ARC_STOPS[0], TAIL_ARC_STOPS[3]].map((stop) => (
          <button
            key={stop.value}
            type="button"
            onClick={() => onChange(stop.value)}
            className={`hw-btn-3d px-2 py-0.5 text-[10px] font-display font-bold uppercase ${
              value === stop.value ? "hw-btn-3d-active" : ""
            }`}
          >
            {stop.label}
          </button>
        ))}
      </div>
    </div>
  );
};

interface MacroXyPadProps {
  x: number;
  y: number;
  onChange: (x: number, y: number, isStart?: boolean) => void;
  onReset: () => void;
}

const MacroXyPad: React.FC<MacroXyPadProps> = ({ x, y, onChange, onReset }) => {
  const padRef = useRef<HTMLDivElement | null>(null);
  const draggingRef = useRef(false);

  const update = (cx: number, cy: number, start = false) => {
    const el = padRef.current;
    if (!el) return;
    const rect = el.getBoundingClientRect();
    const nx = Math.max(0, Math.min(1, (cx - rect.left) / Math.max(1, rect.width)));
    const ny = Math.max(0, Math.min(1, 1 - (cy - rect.top) / Math.max(1, rect.height)));
    onChange(nx, ny, start);
  };

  return (
    <div className="hw-subpanel p-2 flex flex-col gap-1 shrink-0 w-full sm:w-[238px]">
      <div className="flex items-center justify-between">
        <span className="hw-micro-label">Macro XY</span>
        <button
          type="button"
          onClick={onReset}
          className="text-[9.5px] font-mono text-[var(--hw-text-muted)] hover:text-[var(--hw-accent)] flex items-center gap-1 cursor-pointer"
        >
          <RotateCcw className="w-2.5 h-2.5" strokeWidth={1.5} />
          <span>CTR</span>
        </button>
      </div>
      <div
        ref={padRef}
        role="application"
        aria-label="Macro Pad XY"
        onDoubleClick={onReset}
        onPointerDown={(e) => {
          e.preventDefault();
          e.currentTarget.setPointerCapture(e.pointerId);
          draggingRef.current = true;
          update(e.clientX, e.clientY, true);
        }}
        onPointerMove={(e) => {
          if (draggingRef.current) update(e.clientX, e.clientY, false);
        }}
        onPointerUp={(e) => {
          draggingRef.current = false;
          try {
            e.currentTarget.releasePointerCapture(e.pointerId);
          } catch {
            // Ignore
          }
        }}
        className="hw-crt-screen relative h-[76px] cursor-crosshair overflow-hidden touch-none"
      >
        <div className="absolute left-1/2 top-0 bottom-0 w-px opacity-30" style={{ backgroundColor: "var(--hw-accent)" }} />
        <div className="absolute top-1/2 left-0 right-0 h-px opacity-30" style={{ backgroundColor: "var(--hw-accent)" }} />
        <div
          className="absolute w-3 h-3 rounded-full border border-[#0b0e12] pointer-events-none -translate-x-1/2 translate-y-1/2"
          style={{ left: `${x * 100}%`, bottom: `${y * 100}%`, backgroundColor: "var(--hw-accent)" }}
        />
      </div>
      <div className="flex items-center justify-between text-[8.5px] font-mono uppercase text-[var(--hw-text-muted)]">
        <span>Sombre</span>
        <span style={{ color: "var(--hw-accent)" }}>
          {Math.round((x - 0.5) * 200)} / {Math.round((y - 0.5) * 200)}
        </span>
        <span>Brillant</span>
      </div>
    </div>
  );
};

export const ParameterRack: React.FC<ParameterRackProps> = ({
  params,
  soundType,
  simpleStyleMode,
  lockedParams,
  onToggleLock,
  xyPos,
  onXyChange,
  onXyReset,
  canUndo,
  canRedo,
  onUndo,
  onRedo,
  onChange,
  onResetToAi,
  hasAiDiff,
  postParams,
  onPostParamsChange,
  onResetTrim,
  gainReductionDb,
  accentColor,
  onHoverInfo,
}) => {
  const styleLabels = simpleStyleMode ? getStyleLabels(soundType) : null;

  const handleNumericChange = (key: keyof KickDspParams, value: number) => {
    onChange({
      ...params,
      [key]: value,
      ...(key === "endFreqHz" ? { lockedKeyId: "free" } : {}),
    });
  };

  const renderBank = (defs: SliderDef[], bankLabel: string) => (
    <div className="hw-subpanel p-2 flex-1 min-w-[290px]">
      <div className="flex items-center justify-between pb-1 mb-1 border-b border-[var(--hw-border)] px-1">
        <span className="hw-micro-label">{bankLabel}</span>
        <span className="text-[9.5px] font-mono text-[var(--hw-text-muted)]">5 CH</span>
      </div>
      <div className="grid grid-cols-5 gap-1">
        {defs.map((s) => {
          const rawVal = Number(params[s.key]);
          const displayVal = s.format ? s.format(rawVal) : `${rawVal}`;
          const lockKey = s.key as LockableParamKey;
          const isLocked = Boolean(lockedParams[lockKey]);
          const labelText =
            (styleLabels?.[s.key] || s.label) +
            (s.key === "endFreqHz" && params.lockedKeyId !== "free" ? ` (${params.lockedKeyId})` : "");
          return (
            <VerticalStudioFader
              key={s.key}
              id={`dsp-${s.key}`}
              label={labelText}
              value={rawVal}
              defaultValue={s.defaultValue}
              min={s.min}
              max={s.max}
              step={s.step}
              displayValue={displayVal}
              unit={s.unit}
              isPercent={s.isPercent}
              highlightLabel={simpleStyleMode}
              locked={isLocked}
              accentColor={accentColor}
              onToggleLock={() => onToggleLock(lockKey)}
              onChange={(val) => handleNumericChange(s.key, val)}
              onHoverInfo={onHoverInfo}
            />
          );
        })}
      </div>
    </div>
  );

  return (
    <section aria-label="DSP et Mastering" className="space-y-2.5">
      {/* Top deck: Tail Knob + Macro XY + Transfer Curve + Actions */}
      <div className="flex flex-wrap items-center justify-between gap-2.5">
        <div className="flex flex-wrap sm:flex-nowrap items-center gap-2.5">
          <TailRotaryKnob
            value={params.tailShape}
            locked={Boolean(lockedParams.tailShape)}
            onToggleLock={() => onToggleLock("tailShape")}
            onChange={(nextTail) => onChange({ ...params, tailShape: nextTail })}
          />

          <MacroXyPad x={xyPos.x} y={xyPos.y} onChange={onXyChange} onReset={onXyReset} />

          <TransferCurve
            drive={postParams.clipperDrive}
            ceilingDb={postParams.limiterCeilingDb}
            hardClip={postParams.limiterHardClip}
            gainReductionDb={gainReductionDb}
            accentColor={accentColor}
            onHoverInfo={onHoverInfo}
          />
        </div>

        <div className="flex flex-col gap-1.5 min-w-[200px]">
          <h2 className="text-sm font-display font-bold uppercase tracking-[0.06em] text-[var(--hw-text)]">
            {simpleStyleMode ? `Style (${soundType})` : "DSP & Mastering"}
          </h2>
          <p className="text-[10px] font-mono text-[var(--hw-text-muted)]">
            Shift+drag fin · Double-clic reset
          </p>
          <div className="flex items-center gap-1.5">
            <button
              type="button"
              onClick={onUndo}
              disabled={!canUndo}
              title="Annuler (Ctrl+Z)"
              className="hw-btn-3d px-2 py-1 text-[10.5px]"
              aria-label="Annuler"
            >
              <Undo2 className="w-3.5 h-3.5 hw-led-icon" strokeWidth={1.6} />
            </button>
            <button
              type="button"
              onClick={onRedo}
              disabled={!canRedo}
              title="Retablir (Ctrl+Y)"
              className="hw-btn-3d px-2 py-1 text-[10.5px]"
              aria-label="Retablir"
            >
              <Redo2 className="w-3.5 h-3.5 hw-led-icon" strokeWidth={1.6} />
            </button>
            {hasAiDiff && (
              <button
                type="button"
                onClick={onResetToAi}
                className="hw-btn-3d px-2.5 py-1 text-[10.5px] font-display font-bold uppercase"
              >
                <RotateCcw className="w-3 h-3 hw-led-icon" strokeWidth={1.6} />
                <span>Preset IA</span>
              </button>
            )}
          </div>
        </div>
      </div>

      {/* Master Post-Chain strip: Oversampling, Limiter/Clipper, ADSR Curve, Tempo Sync */}
      <div className="hw-subpanel px-2.5 py-1.5 flex flex-wrap items-center gap-2 text-[10px] font-mono">
        <span className="hw-micro-label mr-1">Master & Sync</span>

        <div className="flex items-center gap-0.5" role="group" aria-label="Oversampling">
          {OVERSAMPLING_FACTORS.map((os: OversamplingFactor) => (
            <button
              key={os}
              type="button"
              onClick={() => onPostParamsChange({ ...postParams, oversamplingFactor: os })}
              onMouseEnter={() => onHoverInfo?.(`Oversampling anti-aliasing ${os}x`)}
              onMouseLeave={() => onHoverInfo?.("")}
              className={`hw-btn-3d px-2 py-0.5 text-[10px] font-bold ${
                postParams.oversamplingFactor === os ? "hw-btn-3d-active" : ""
              }`}
            >
              {os}x
            </button>
          ))}
        </div>

        <span className="h-4 w-px bg-[var(--hw-border)]" aria-hidden="true" />

        <div className="flex items-center gap-0.5" role="group" aria-label="Plafond limiteur dBTP">
          {LIMITER_CEILINGS.map((ceil: LimiterCeilingDb) => (
            <button
              key={ceil}
              type="button"
              onClick={() => onPostParamsChange({ ...postParams, limiterCeilingDb: ceil })}
              onMouseEnter={() => onHoverInfo?.(`Plafond limiteur master ${ceil.toFixed(1)} dBTP`)}
              onMouseLeave={() => onHoverInfo?.("")}
              className={`hw-btn-3d px-2 py-0.5 text-[10px] font-bold tabular-nums ${
                postParams.limiterCeilingDb === ceil ? "hw-btn-3d-active" : ""
              }`}
            >
              {ceil.toFixed(1)}
            </button>
          ))}
          <button
            type="button"
            onClick={() =>
              onPostParamsChange({ ...postParams, limiterHardClip: !postParams.limiterHardClip })
            }
            className={`hw-btn-3d px-2 py-0.5 text-[10px] font-bold ml-0.5 ${
              postParams.limiterHardClip ? "hw-btn-3d-active" : ""
            }`}
          >
            {postParams.limiterHardClip ? "HARD" : "SOFT"}
          </button>
        </div>

        <label className="flex items-center gap-1.5 ml-1">
          <span className="text-[var(--hw-text-muted)]">CLIP</span>
          <input
            type="range"
            min={0}
            max={1}
            step={0.01}
            value={postParams.clipperDrive}
            onChange={(e) =>
              onPostParamsChange({ ...postParams, clipperDrive: Number(e.target.value) })
            }
            className="studio-slider w-20"
            aria-label="Drive clipper master"
          />
          <span className="w-7 text-right tabular-nums text-[var(--hw-text)]">
            {Math.round(postParams.clipperDrive * 100)}%
          </span>
        </label>

        <span className="h-4 w-px bg-[var(--hw-border)]" aria-hidden="true" />

        <select
          value={postParams.adsrCurveMode}
          onChange={(e) =>
            onPostParamsChange({
              ...postParams,
              adsrCurveMode: e.target.value as AdsrCurveMode,
            })
          }
          aria-label="Courbe ADSR"
          className="hw-input px-1.5 py-0.5 text-[10px] font-mono uppercase"
        >
          <option value="exp">ADSR Exp</option>
          <option value="lin">ADSR Lin</option>
          <option value="log">ADSR Log</option>
        </select>

        <select
          value={postParams.tempoSyncDiv}
          onChange={(e) =>
            onPostParamsChange({
              ...postParams,
              tempoSyncDiv: e.target.value as TempoSyncDiv,
            })
          }
          aria-label="Synchronisation tempo"
          className="hw-input px-1.5 py-0.5 text-[10px] font-mono uppercase"
        >
          {TEMPO_SYNC_OPTIONS.map((opt) => (
            <option key={opt.value} value={opt.value}>
              Sync: {opt.label}
            </option>
          ))}
        </select>

        <button
          type="button"
          onClick={onResetTrim}
          onMouseEnter={() => onHoverInfo?.("Réinitialiser cuts, fades, ADSR, clipper, OS, sync et reverse.")}
          onMouseLeave={() => onHoverInfo?.("")}
          className="hw-btn-3d px-2.5 py-0.5 text-[10px] ml-auto"
        >
          <RotateCcw className="w-2.5 h-2.5 hw-led-icon" strokeWidth={1.6} />
          <span>Reset Edit</span>
        </button>
      </div>

      {/* 2 banks of 5 vertical studio sliders */}
      <div className="flex flex-col xl:flex-row gap-2.5">
        {renderBank(SLIDERS.slice(0, 5), simpleStyleMode ? "Corps & Enveloppe" : "Oscillateur & Enveloppe")}
        {renderBank(SLIDERS.slice(5, 10), simpleStyleMode ? "Timbre & Caractere" : "Saturation & Filtre")}
      </div>
    </section>
  );
};
