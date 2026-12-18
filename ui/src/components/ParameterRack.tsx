import React, { useRef, useState } from "react";
import { RotateCcw } from "lucide-react";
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
  isPercent?: boolean;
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
    isPercent: true,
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
    isPercent: true,
    format: (v) => `${Math.round(v * 100)}`,
  },
  {
    key: "subHarmonicBoost",
    label: "Sub Harmonique",
    min: 0,
    max: 1,
    step: 0.01,
    unit: "%",
    isPercent: true,
    format: (v) => `${Math.round(v * 100)}`,
  },
  { key: "lowpassCutoffHz", label: "Filtre Passe-Bas", min: 280, max: 10000, step: 20, unit: "Hz" },
  { key: "punchBoostDb", label: "Punch 105 Hz", min: 0, max: 9, step: 0.5, unit: "dB" },
];

// Clockwise top-arc stops with HARD mechanical end stops (cannot pass underneath between Tight and Gated!)
const TAIL_ARC_STOPS: { value: TailShape; label: string; angleDeg: number }[] = [
  { value: "tight", label: "Tight", angleDeg: -124 }, // Stop 0: bottom-left
  { value: "round", label: "Round", angleDeg: -38 },  // Stop 1: top-left
  { value: "boomy", label: "Boomy", angleDeg: 38 },   // Stop 2: top-right
  { value: "gated", label: "Gated", angleDeg: 124 },  // Stop 3: bottom-right
];

function getStyleLabels(soundType: SoundType): Record<keyof KickDspParams, string> {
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

interface VerticalSynthFaderProps {
  id: string;
  label: string;
  value: number;
  min: number;
  max: number;
  step: number;
  displayValue: string;
  unit: string;
  isPercent?: boolean;
  highlightLabel: boolean;
  onChange: (nextVal: number) => void;
}

const TICK_INDICES = Array.from({ length: 13 }, (_, idx) => idx);

const VerticalSynthFader: React.FC<VerticalSynthFaderProps> = ({
  id,
  label,
  value,
  min,
  max,
  step,
  displayValue,
  unit,
  isPercent = false,
  highlightLabel,
  onChange,
}) => {
  const trackRef = useRef<HTMLDivElement | null>(null);
  const draggingRef = useRef(false);
  const [dragging, setDragging] = useState(false);
  const [editing, setEditing] = useState(false);
  const [draft, setDraft] = useState(displayValue);

  const ratio = Math.max(0, Math.min(1, (value - min) / Math.max(1e-6, max - min)));

  const commitDraft = (rawText: string) => {
    setEditing(false);
    const cleaned = rawText.trim().replace(",", ".").replace(/[^0-9.-]/g, "");
    const parsed = Number.parseFloat(cleaned);
    if (!Number.isFinite(parsed)) {
      setDraft(displayValue);
      return;
    }
    const numeric = isPercent ? parsed / 100 : parsed;
    const clamped = Math.max(min, Math.min(max, numeric));
    const snapped = Math.round(clamped / step) * step;
    const fixed = step < 1 ? Number(snapped.toFixed(2)) : Math.round(snapped);
    onChange(Math.max(min, Math.min(max, fixed)));
  };

  const updateFromClientY = (clientY: number) => {
    const el = trackRef.current;
    if (!el) return;
    const rect = el.getBoundingClientRect();
    const rawRatio = 1 - (clientY - rect.top) / Math.max(1, rect.height);
    const clamped = Math.max(0, Math.min(1, rawRatio));
    const rawValue = min + clamped * (max - min);
    const snapped = Math.round(rawValue / step) * step;
    const fixed = step < 1 ? Number(snapped.toFixed(2)) : Math.round(snapped);
    onChange(Math.max(min, Math.min(max, fixed)));
  };

  const stopDragging = (el?: HTMLDivElement | null, pointerId?: number) => {
    draggingRef.current = false;
    setDragging(false);
    if (el && pointerId !== undefined && el.hasPointerCapture(pointerId)) {
      try {
        el.releasePointerCapture(pointerId);
      } catch {
        // Ignore if capture was already released
      }
    }
  };

  const handlePointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    e.preventDefault();
    // Ensure any focused inline numeric readout blurs immediately so value stays live
    if (document.activeElement instanceof HTMLElement && document.activeElement !== e.currentTarget) {
      document.activeElement.blur();
    }
    setEditing(false);
    try {
      e.currentTarget.setPointerCapture(e.pointerId);
    } catch {
      // Ignore pointer capture errors on synthetic events
    }
    draggingRef.current = true;
    setDragging(true);
    updateFromClientY(e.clientY);
  };

  const handlePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!draggingRef.current) return;
    updateFromClientY(e.clientY);
  };

  const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!draggingRef.current) return;
    stopDragging(e.currentTarget, e.pointerId);
  };

  const handleLostPointerCapture = () => {
    if (draggingRef.current) {
      draggingRef.current = false;
      setDragging(false);
    }
  };

  const handleKeyDown = (e: React.KeyboardEvent<HTMLDivElement>) => {
    const fineStep = e.shiftKey ? step : step * 2;
    if (e.key === "ArrowUp" || e.key === "ArrowRight") {
      e.preventDefault();
      onChange(Math.min(max, Number((value + fineStep).toFixed(2))));
    } else if (e.key === "ArrowDown" || e.key === "ArrowLeft") {
      e.preventDefault();
      onChange(Math.max(min, Number((value - fineStep).toFixed(2))));
    } else if (e.key === "Home") {
      e.preventDefault();
      onChange(min);
    } else if (e.key === "End") {
      e.preventDefault();
      onChange(max);
    }
  };

  return (
    <div className="flex flex-col items-center gap-2 select-none px-1 py-2">
      <label
        htmlFor={id}
        title={label}
        className={`text-[10.5px] font-semibold tracking-tight text-center leading-tight h-7 flex items-center justify-center ${
          highlightLabel ? "text-[#7EE8FF]" : "text-[#B5BFC9]"
        }`}
      >
        {label}
      </label>

      {/* Physical vertical slot + silkscreen ticks on the right (boxy analog silhouette) */}
      <div className="flex items-center justify-center gap-2">
        <div
          id={id}
          ref={trackRef}
          role="slider"
          tabIndex={0}
          aria-label={label}
          aria-valuemin={min}
          aria-valuemax={max}
          aria-valuenow={value}
          onPointerDown={handlePointerDown}
          onPointerMove={handlePointerMove}
          onPointerUp={handlePointerUp}
          onPointerCancel={handlePointerUp}
          onLostPointerCapture={handleLostPointerCapture}
          onKeyDown={handleKeyDown}
          className="relative w-8 h-36 flex items-center justify-center cursor-ns-resize focus-visible:outline-2 focus-visible:outline-[#7EE8FF] focus-visible:outline-offset-2 rounded-[1px] touch-none"
        >
          {/* Deep recessed rectangular vertical slot */}
          <div className="w-[6px] h-full rounded-[1px] bg-[#040507] border border-[#2a313c] shadow-[inset_0_2px_6px_rgba(0,0,0,0.95)] relative overflow-hidden">
            <div
              className="absolute bottom-0 left-0 right-0 bg-[#4eb8cf]"
              style={{
                height: `${ratio * 100}%`,
                opacity: 0.58,
              }}
            />
          </div>

          {/* Boxy machined 3D ridged analog fader cap */}
          <div
            className="absolute left-1/2 w-[26px] h-[28px] -translate-x-1/2 translate-y-1/2 rounded-[1px] pointer-events-none flex flex-col items-stretch justify-center gap-[3px] px-[2px]"
            style={{
              bottom: `${Math.max(9, Math.min(91, ratio * 100))}%`,
              background:
                "linear-gradient(180deg, #353c47 0%, #191d23 22%, #0c0e12 50%, #1c2028 78%, #2d333d 100%)",
              border: dragging ? "1px solid #9ef0ff" : "1px solid #4c5664",
              boxShadow: dragging
                ? "inset 0 1px 0 rgba(255,255,255,0.22), 0 4px 8px rgba(0,0,0,0.95), 0 0 8px rgba(126,232,255,0.35)"
                : "inset 0 1px 0 rgba(255,255,255,0.18), 0 3px 7px rgba(0,0,0,0.92)",
            }}
          >
            <span className="h-[1px] bg-white/14 mx-0.5" />
            <span
              className="h-[2px] mx-[-1px]"
              style={{
                background: dragging ? "#c9f7ff" : "#7EE8FF",
                boxShadow: dragging ? "0 0 7px #7EE8FF" : "0 0 3px rgba(126,232,255,0.45)",
              }}
            />
            <span className="h-[1px] bg-white/10 mx-0.5" />
          </div>
        </div>

        {/* Right-side calibrated silkscreen scale ticks */}
        <div className="h-32 flex flex-col justify-between items-start py-0.5 pointer-events-none" aria-hidden="true">
          {TICK_INDICES.map((idx) => {
            const major = idx === 0 || idx === 6 || idx === 12;
            const mid = idx === 3 || idx === 9;
            return (
              <span
                key={idx}
                className="block"
                style={{
                  width: major ? "9px" : mid ? "7px" : "4px",
                  height: major ? "1.5px" : "1px",
                  backgroundColor: major
                    ? "rgba(220, 226, 234, 0.48)"
                    : "rgba(127, 138, 153, 0.34)",
                }}
              />
            );
          })}
        </div>
      </div>

      {/* Inline editable numeric readout directly underneath each fader */}
      <div className="flex items-center justify-center gap-1 min-w-[66px]">
        <input
          type="text"
          inputMode="decimal"
          aria-label={`Valeur exacte pour ${label} (${unit})`}
          title="Cliquer pour saisir une valeur exacte"
          value={editing ? draft : displayValue}
          onFocus={(e) => {
            setEditing(true);
            setDraft(displayValue);
            e.currentTarget.select();
          }}
          onChange={(e) => setDraft(e.target.value)}
          onBlur={() => commitDraft(draft)}
          onKeyDown={(e) => {
            if (e.key === "Enter") {
              e.currentTarget.blur();
            } else if (e.key === "Escape") {
              setDraft(displayValue);
              setEditing(false);
              e.currentTarget.blur();
            }
          }}
          className="hw-readout-input w-[46px] px-1 py-0.5 text-[10.5px] text-right"
        />
        <span className="text-[10px] font-mono text-[#6e7989] shrink-0">{unit}</span>
      </div>
    </div>
  );
};

interface TailRotaryKnobProps {
  value: TailShape;
  onChange: (next: TailShape) => void;
}

const TailRotaryKnob: React.FC<TailRotaryKnobProps> = ({ value, onChange }) => {
  const knobRef = useRef<HTMLDivElement | null>(null);
  const draggingRef = useRef(false);
  const movedRef = useRef(false);
  const startYRef = useRef(0);
  const startIndexRef = useRef(0);

  const currentIdx = Math.max(
    0,
    TAIL_ARC_STOPS.findIndex((t) => t.value === value)
  );
  const activeEntry = TAIL_ARC_STOPS[currentIdx];

  // Converts pointer position relative to knob center onto the TOP arc ONLY (-130°..+130°).
  // Bottom dead-zone clamps hard to Tight (0) on the left or Gated (3) on the right — NEVER wraps underneath!
  const setFromPointerAngle = (clientX: number, clientY: number) => {
    const el = knobRef.current;
    if (!el) return;
    const rect = el.getBoundingClientRect();
    const cx = rect.left + rect.width / 2;
    const cy = rect.top + rect.height / 2;
    const dx = clientX - cx;
    const dy = clientY - cy;

    // Angle in degrees where 0° is straight UP, -90° left, +90° right, ±180° straight DOWN
    const deg = (Math.atan2(dx, -dy) * 180) / Math.PI;

    // Clamp strictly inside the mechanical end stops
    if (deg <= -82) {
      onChange("tight");
    } else if (deg < 0) {
      onChange("round");
    } else if (deg <= 82) {
      onChange("boomy");
    } else {
      onChange("gated");
    }
  };

  const handlePointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    e.preventDefault();
    e.currentTarget.setPointerCapture(e.pointerId);
    draggingRef.current = true;
    movedRef.current = false;
    startYRef.current = e.clientY;
    startIndexRef.current = currentIdx;
  };

  const handlePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!draggingRef.current) return;
    const dy = startYRef.current - e.clientY;
    if (Math.abs(dy) >= 6) {
      movedRef.current = true;
    }
    if (!movedRef.current) return;

    const el = knobRef.current;
    if (el) {
      const rect = el.getBoundingClientRect();
      const dist = Math.hypot(
        e.clientX - (rect.left + rect.width / 2),
        e.clientY - (rect.top + rect.height / 2)
      );
      // Natural feel: angular sweep if dragging around knob, clamped vertical drag otherwise (never wraps!)
      if (dist >= 22) {
        setFromPointerAngle(e.clientX, e.clientY);
        return;
      }
    }

    const steps = Math.round(dy / 20);
    const clampedIdx = Math.max(0, Math.min(3, startIndexRef.current + steps));
    onChange(TAIL_ARC_STOPS[clampedIdx].value);
  };

  const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!draggingRef.current) return;
    draggingRef.current = false;
    e.currentTarget.releasePointerCapture(e.pointerId);

    // Single click on left half steps counter-clockwise (toward Tight); right half steps clockwise (toward Gated)
    // Hard stops at Tight (0) and Gated (3) — never jumps across the bottom!
    if (!movedRef.current) {
      const el = knobRef.current;
      if (el) {
        const rect = el.getBoundingClientRect();
        const clickedRight = e.clientX >= rect.left + rect.width / 2;
        const nextIdx = clickedRight
          ? Math.min(3, currentIdx + 1)
          : Math.max(0, currentIdx - 1);
        onChange(TAIL_ARC_STOPS[nextIdx].value);
      }
    }
  };

  const handleKeyDown = (e: React.KeyboardEvent<HTMLDivElement>) => {
    if (e.key === "ArrowRight" || e.key === "ArrowUp") {
      e.preventDefault();
      onChange(TAIL_ARC_STOPS[Math.min(3, currentIdx + 1)].value);
    } else if (e.key === "ArrowLeft" || e.key === "ArrowDown") {
      e.preventDefault();
      onChange(TAIL_ARC_STOPS[Math.max(0, currentIdx - 1)].value);
    }
  };

  const renderLabelBtn = (stop: (typeof TAIL_ARC_STOPS)[number]) => {
    const active = value === stop.value;
    return (
      <button
        key={stop.value}
        type="button"
        onClick={() => onChange(stop.value)}
        className={`hw-btn-3d px-2.5 py-1 text-[11px] font-semibold whitespace-nowrap ${
          active ? "hw-btn-3d-active" : ""
        }`}
      >
        <span className="hw-led-pip" aria-hidden="true" />
        <span>{stop.label}</span>
      </button>
    );
  };

  return (
    <div className="hw-subpanel px-4 py-2.5 flex flex-col items-center gap-1.5 shrink-0">
      {/* Upper row: Round (top-left) & Boomy (top-right) */}
      <div className="flex items-center justify-between gap-7 w-full min-w-[218px]">
        {renderLabelBtn(TAIL_ARC_STOPS[1])}
        {renderLabelBtn(TAIL_ARC_STOPS[2])}
      </div>

      {/* Central analog rotary knob with top-arc travel track & physical stop barrier below */}
      <div className="relative flex items-center justify-center w-[92px] h-[70px]">
        <svg
          viewBox="0 0 92 72"
          className="absolute inset-0 w-full h-full pointer-events-none"
          aria-hidden="true"
        >
          {/* Valid mechanical rotation arc (Tight -> Round -> Boomy -> Gated over the top) */}
          <path
            d="M 16.5 55 A 36 36 0 1 1 75.5 55"
            fill="none"
            stroke="#36404e"
            strokeWidth="2"
            strokeLinecap="butt"
          />
          {/* Left & right hard stop ticks */}
          <line x1="13" y1="57" x2="20" y2="52" stroke="#7ee8ff" strokeWidth="1.6" opacity="0.65" />
          <line x1="79" y1="57" x2="72" y2="52" stroke="#7ee8ff" strokeWidth="1.6" opacity="0.65" />
        </svg>

        <div
          ref={knobRef}
          role="slider"
          tabIndex={0}
          aria-label="Sélecteur rotatif Tail Shape (butée entre Tight et Gated)"
          aria-valuemin={0}
          aria-valuemax={3}
          aria-valuenow={currentIdx}
          aria-valuetext={activeEntry.label}
          title="Tourner dans le sens horaire ou anti-horaire (butée mécanique entre Tight et Gated)"
          onPointerDown={handlePointerDown}
          onPointerMove={handlePointerMove}
          onPointerUp={handlePointerUp}
          onPointerCancel={handlePointerUp}
          onKeyDown={handleKeyDown}
          className="hw-knob-body w-[56px] h-[56px] rounded-full cursor-grab active:cursor-grabbing relative focus-visible:outline-2 focus-visible:outline-[#7EE8FF] focus-visible:outline-offset-4 touch-none"
        >
          {/* Rotating white / pale neon indicator line */}
          <div
            className="absolute inset-0 transition-transform duration-150 ease-out pointer-events-none"
            style={{ transform: `rotate(${activeEntry.angleDeg}deg)` }}
          >
            <span
              className="block w-[3px] h-[17px] mx-auto mt-[4px]"
              style={{
                background: "#dcf9ff",
                boxShadow: "0 0 6px rgba(126,232,255,0.75)",
              }}
            />
          </div>
          <div className="w-4 h-4 rounded-full bg-[#12151a] border border-white/10 absolute inset-0 m-auto pointer-events-none" />
        </div>
      </div>

      {/* Lower row: Tight (bottom-left) & Gated (bottom-right) */}
      <div className="flex items-center justify-between gap-7 w-full min-w-[218px]">
        {renderLabelBtn(TAIL_ARC_STOPS[0])}
        {renderLabelBtn(TAIL_ARC_STOPS[3])}
      </div>
    </div>
  );
};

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

  const bankA = SLIDERS.slice(0, 5);
  const bankB = SLIDERS.slice(5, 10);

  const renderBank = (defs: SliderDef[], bankLabel: string) => (
    <div className="hw-subpanel p-3 flex-1 min-w-[300px]">
      <div className="flex items-center justify-between pb-2 mb-2 border-b border-white/[0.06] px-1">
        <span className="text-[10px] font-mono uppercase tracking-[0.18em] text-[#7F8A99]">
          {bankLabel}
        </span>
        <span className="text-[10px] font-mono text-[#4c5664]">5 CH</span>
      </div>
      <div className="grid grid-cols-5 gap-1">
        {defs.map((s) => {
          const rawVal = Number(params[s.key]);
          const displayVal = s.format ? s.format(rawVal) : `${rawVal}`;
          const labelText =
            (styleLabels?.[s.key] || s.label) +
            (s.key === "endFreqHz" && params.lockedKeyId !== "free"
              ? ` (${params.lockedKeyId})`
              : "");
          return (
            <VerticalSynthFader
              key={s.key}
              id={`dsp-${s.key}`}
              label={labelText}
              value={rawVal}
              min={s.min}
              max={s.max}
              step={s.step}
              displayValue={displayVal}
              unit={s.unit}
              isPercent={s.isPercent}
              highlightLabel={simpleStyleMode}
              onChange={(val) => handleNumericChange(s.key, val)}
            />
          );
        })}
      </div>
    </div>
  );

  return (
    <section aria-label="Réglages DSP" className="space-y-4">
      {/* Middle deck: 4-position Tail Knob + Section Label + flat matte panel space */}
      <div className="flex flex-col lg:flex-row lg:items-center justify-between gap-4">
        <div className="flex flex-wrap sm:flex-nowrap items-center gap-4 shrink-0">
          <TailRotaryKnob
            value={params.tailShape}
            onChange={(nextTail) => onChange({ ...params, tailShape: nextTail })}
          />

          <div className="space-y-1 max-w-[260px]">
            <h2 className="text-sm font-semibold text-[#DCE2EA] leading-snug">
              {simpleStyleMode
                ? `Style de Jeu (${soundType.toUpperCase()})`
                : "Synthèse DSP & Faders"}
            </h2>
            <p className="text-[11.5px] text-[#7F8A99] leading-relaxed">
              Cliquez sous un fader pour taper une valeur exacte. Le potar Tail possède une butée entre Tight et Gated.
            </p>
            {hasAiDiff && (
              <button
                type="button"
                onClick={onResetToAi}
                className="hw-btn-3d mt-2 px-3 py-1.5 text-[11px] font-semibold whitespace-nowrap"
              >
                <RotateCcw className="w-3 h-3 hw-led-icon" />
                <span>Rétablir preset IA</span>
              </button>
            )}
          </div>
        </div>
      </div>

      {/* Two banks of 5 vertical physical synth faders (5 | gap | 5) */}
      <div className="flex flex-col xl:flex-row gap-4">
        {renderBank(bankA, simpleStyleMode ? "Section Corps & Enveloppe" : "Oscillateur & Enveloppe")}
        {renderBank(bankB, simpleStyleMode ? "Section Timbre & Caractère" : "Saturation & Filtre")}
      </div>
    </section>
  );
};
