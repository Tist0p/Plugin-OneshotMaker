import React, { useRef, useState } from "react";
import { Lock, Redo2, RotateCcw, Undo2, Unlock } from "lucide-react";
import type {
  KickDspParams,
  LockableParamKey,
  LockedParams,
  SoundType,
  TailShape,
} from "../types/plugin";
import { getExtendedStyleLabels } from "../audio/extendedMeta";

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
  { key: "startFreqHz", label: "Attaque Pitch", min: 110, max: 460, step: 2, defaultValue: 245, unit: "Hz" },
  {
    key: "endFreqHz",
    label: "Sub Fondamental",
    min: 32,
    max: 78,
    step: 0.05,
    defaultValue: 50,
    unit: "Hz",
    format: (v) => (Number.isInteger(v) ? `${v}` : v.toFixed(2)),
  },
  { key: "pitchDecayMs", label: "Pitch Decay", min: 14, max: 160, step: 1, defaultValue: 38, unit: "ms" },
  { key: "bodyDecayMs", label: "Body Decay", min: 90, max: 3200, step: 10, defaultValue: 255, unit: "ms" },
  {
    key: "transientClickGain",
    label: "Click Transitoire",
    min: 0,
    max: 1,
    step: 0.01,
    defaultValue: 0.54,
    unit: "%",
    isPercent: true,
    format: (v) => `${Math.round(v * 100)}`,
  },
  { key: "transientToneHz", label: "Timbre Click", min: 650, max: 6500, step: 50, defaultValue: 3200, unit: "Hz" },
  {
    key: "driveAmount",
    label: "Drive Saturation",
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
    label: "Sub Harmonique",
    min: 0,
    max: 1,
    step: 0.01,
    defaultValue: 0.32,
    unit: "%",
    isPercent: true,
    format: (v) => `${Math.round(v * 100)}`,
  },
  { key: "lowpassCutoffHz", label: "Filtre Passe-Bas", min: 280, max: 10000, step: 20, defaultValue: 7800, unit: "Hz" },
  { key: "punchBoostDb", label: "Punch 105 Hz", min: 0, max: 9, step: 0.5, defaultValue: 3.5, unit: "dB" },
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
  if (soundType === "bell") {
    return {
      startFreqHz: "Éclat", endFreqHz: "Note", pitchDecayMs: "Scintille", bodyDecayMs: "Résonance",
      transientClickGain: "Battant", transientToneHz: "Métal", driveAmount: "Chaleur",
      subHarmonicBoost: "Partiels", lowpassCutoffHz: "Cristal", punchBoostDb: "Corps",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "flute") {
    return {
      startFreqHz: "Souffle", endFreqHz: "Note", pitchDecayMs: "Vibrato", bodyDecayMs: "Tenue",
      transientClickGain: "Chiff", transientToneHz: "Air", driveAmount: "Grain",
      subHarmonicBoost: "Chaleur", lowpassCutoffHz: "Clarté", punchBoostDb: "Présence",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "trumpet") {
    return {
      startFreqHz: "Pression", endFreqHz: "Note", pitchDecayMs: "Vibrato", bodyDecayMs: "Tenue",
      transientClickGain: "Langue", transientToneHz: "Cuivre", driveAmount: "Éclat",
      subHarmonicBoost: "Pavillon", lowpassCutoffHz: "Ouverture", punchBoostDb: "Projection",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "harp") {
    return {
      startFreqHz: "Tension", endFreqHz: "Note", pitchDecayMs: "Élan", bodyDecayMs: "Résonance",
      transientClickGain: "Pincement", transientToneHz: "Nylon", driveAmount: "Chaleur",
      subHarmonicBoost: "Table", lowpassCutoffHz: "Brillance", punchBoostDb: "Corps",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "violin") {
    return {
      startFreqHz: "Archet", endFreqHz: "Note", pitchDecayMs: "Vibrato", bodyDecayMs: "Tenue",
      transientClickGain: "Colophane", transientToneHz: "Chevalet", driveAmount: "Grain",
      subHarmonicBoost: "Caisse", lowpassCutoffHz: "Ouverture", punchBoostDb: "Présence",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "piano") {
    return {
      startFreqHz: "Attaque", endFreqHz: "Note", pitchDecayMs: "Vitesse", bodyDecayMs: "Étouffoir",
      transientClickGain: "Marteau", transientToneHz: "Feutre", driveAmount: "Vintage",
      subHarmonicBoost: "Cordes", lowpassCutoffHz: "Brillance", punchBoostDb: "Coffre",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "guitar") {
    return {
      startFreqHz: "Tension", endFreqHz: "Note", pitchDecayMs: "Bend", bodyDecayMs: "Résonance",
      transientClickGain: "Médiator", transientToneHz: "Position", driveAmount: "Drive",
      subHarmonicBoost: "Caisse", lowpassCutoffHz: "Brillance", punchBoostDb: "Corps",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "accordion") {
    return {
      startFreqHz: "Soufflet", endFreqHz: "Note", pitchDecayMs: "Expression", bodyDecayMs: "Tenue",
      transientClickGain: "Air", transientToneHz: "Anche", driveAmount: "Chaleur",
      subHarmonicBoost: "Musette", lowpassCutoffHz: "Ouverture", punchBoostDb: "Présence",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "riser") {
    return {
      startFreqHz: "Hauteur", endFreqHz: "Base", pitchDecayMs: "Courbe", bodyDecayMs: "Montée",
      transientClickGain: "Tension", transientToneHz: "Bruit", driveAmount: "Saturation",
      subHarmonicBoost: "Largeur", lowpassCutoffHz: "Ouverture", punchBoostDb: "Résonance",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "noise_texture") {
    return {
      startFreqHz: "Mouvement", endFreqHz: "Fond", pitchDecayMs: "Vitesse", bodyDecayMs: "Tenue",
      transientClickGain: "Grain", transientToneHz: "Centre", driveAmount: "Tape",
      subHarmonicBoost: "Résonance", lowpassCutoffHz: "Couleur", punchBoostDb: "Densité",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "pluck") {
    return {
      startFreqHz: "Attaque", endFreqHz: "Note", pitchDecayMs: "Snap", bodyDecayMs: "Chute",
      transientClickGain: "Tine", transientToneHz: "Timbre", driveAmount: "Grain",
      subHarmonicBoost: "Detune", lowpassCutoffHz: "Filtre", punchBoostDb: "Résonance",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "synth_lead") {
    return {
      startFreqHz: "Scoop", endFreqHz: "Note", pitchDecayMs: "Vibrato", bodyDecayMs: "Tenue",
      transientClickGain: "Morsure", transientToneHz: "Présence", driveAmount: "Drive",
      subHarmonicBoost: "Unison", lowpassCutoffHz: "Filtre", punchBoostDb: "Résonance",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "synth_pad") {
    return {
      startFreqHz: "Ouverture", endFreqHz: "Note", pitchDecayMs: "LFO", bodyDecayMs: "Tenue",
      transientClickGain: "Attaque", transientToneHz: "Air", driveAmount: "Chaleur",
      subHarmonicBoost: "Chorus", lowpassCutoffHz: "Filtre", punchBoostDb: "Densité",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "synth_stab") {
    return {
      startFreqHz: "Impact", endFreqHz: "Accord", pitchDecayMs: "Snap", bodyDecayMs: "Chute",
      transientClickGain: "Bite", transientToneHz: "Timbre", driveAmount: "Drive",
      subHarmonicBoost: "Detune", lowpassCutoffHz: "Filtre", punchBoostDb: "Résonance",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "synth_acid") {
    return {
      startFreqHz: "Accent", endFreqHz: "Note", pitchDecayMs: "Slide", bodyDecayMs: "Env",
      transientClickGain: "Squelch", transientToneHz: "Sweep", driveAmount: "Overdrive",
      subHarmonicBoost: "Square", lowpassCutoffHz: "Cutoff", punchBoostDb: "Résonance",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "synth_brass") {
    return {
      startFreqHz: "Scoop", endFreqHz: "Note", pitchDecayMs: "Bloom", bodyDecayMs: "Tenue",
      transientClickGain: "Attaque", transientToneHz: "Cuivre", driveAmount: "Chaleur",
      subHarmonicBoost: "Detune", lowpassCutoffHz: "Filtre", punchBoostDb: "Résonance",
      lockedKeyId: "", tailShape: "", suggestedFilename: "", soundDesignNotes: "", durationMs: "",
    };
  }
  if (soundType === "vocal_en" || soundType === "vocal_fr") {
    return {
      startFreqHz: "Intonation", endFreqHz: "Hauteur", pitchDecayMs: "Prosodie", bodyDecayMs: "Débit",
      transientClickGain: "Souffle", transientToneHz: "Articul.", driveAmount: "Grain",
      subHarmonicBoost: "Poitrine", lowpassCutoffHz: "Clarté", punchBoostDb: "Présence",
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
  defaultValue: number;
  min: number;
  max: number;
  step: number;
  displayValue: string;
  unit: string;
  isPercent?: boolean;
  highlightLabel: boolean;
  locked: boolean;
  onToggleLock: () => void;
  onChange: (nextVal: number) => void;
}

const TICK_INDICES = Array.from({ length: 13 }, (_, idx) => idx);

const VerticalSynthFader: React.FC<VerticalSynthFaderProps> = ({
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
  onToggleLock,
  onChange,
}) => {
  const trackRef = useRef<HTMLDivElement | null>(null);
  const draggingRef = useRef(false);
  const lastYRef = useRef(0);
  const accValRef = useRef(value);
  const [dragging, setDragging] = useState(false);
  const [editing, setEditing] = useState(false);
  const [draft, setDraft] = useState(displayValue);

  const ratio = Math.max(0, Math.min(1, (value - min) / Math.max(1e-6, max - min)));

  const snapAndClamp = (rawVal: number) => {
    const clamped = Math.max(min, Math.min(max, rawVal));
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
    const numeric = isPercent ? parsed / 100 : parsed;
    onChange(snapAndClamp(numeric));
  };

  const updateFromClientY = (clientY: number, fineShift: boolean) => {
    const el = trackRef.current;
    if (!el) return;
    const rect = el.getBoundingClientRect();
    if (fineShift) {
      const dy = lastYRef.current - clientY;
      lastYRef.current = clientY;
      const fineDelta = (dy / Math.max(1, rect.height)) * (max - min) * 0.2;
      accValRef.current = Math.max(min, Math.min(max, accValRef.current + fineDelta));
      onChange(snapAndClamp(accValRef.current));
      return;
    }
    lastYRef.current = clientY;
    const rawRatio = 1 - (clientY - rect.top) / Math.max(1, rect.height);
    const nextRaw = min + Math.max(0, Math.min(1, rawRatio)) * (max - min);
    accValRef.current = nextRaw;
    onChange(snapAndClamp(nextRaw));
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
    if (document.activeElement instanceof HTMLElement && document.activeElement !== e.currentTarget) {
      document.activeElement.blur();
    }
    setEditing(false);
    try {
      e.currentTarget.setPointerCapture(e.pointerId);
    } catch {
      // Ignore synthetic events
    }
    draggingRef.current = true;
    accValRef.current = value;
    lastYRef.current = e.clientY;
    setDragging(true);
    if (!e.shiftKey) {
      updateFromClientY(e.clientY, false);
    }
  };

  const handlePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!draggingRef.current) return;
    updateFromClientY(e.clientY, e.shiftKey);
  };

  const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!draggingRef.current) return;
    stopDragging(e.currentTarget, e.pointerId);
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
    <div className="flex flex-col items-center gap-1.5 select-none px-0.5 py-1">
      <div className="flex items-center justify-center gap-1 h-6 max-w-full">
        <label
          htmlFor={id}
          title={`${label} (Shift+drag fin, double-clic reset)`}
          className={`text-[10px] font-mono uppercase tracking-[0.06em] text-center leading-tight truncate ${
            locked
              ? "text-[var(--hw-accent-bright)]"
              : highlightLabel
              ? "text-[var(--hw-accent)]"
              : "text-[#8592A3]"
          }`}
        >
          {label}
        </label>
        <button
          type="button"
          onClick={onToggleLock}
          aria-pressed={locked}
          aria-label={locked ? `Déverrouiller ${label}` : `Verrouiller ${label}`}
          title={locked ? `${label} verrouillé` : `Verrouiller ${label}`}
          className={`w-[15px] h-[15px] rounded-[2px] flex items-center justify-center shrink-0 border transition-colors duration-[140ms] cursor-pointer ${
            locked
              ? "bg-[color-mix(in_srgb,var(--hw-accent)_16%,#141921)] border-[var(--hw-accent)] text-[var(--hw-accent-bright)]"
              : "bg-[#101318] border-[#2B3340] text-[#616F83] hover:text-[#B5C1D0] hover:border-[#49576B]"
          }`}
        >
          {locked ? (
            <Lock className="w-2.5 h-2.5" strokeWidth={1.5} />
          ) : (
            <Unlock className="w-2.5 h-2.5" strokeWidth={1.5} />
          )}
        </button>
      </div>

      {/* Physical vertical slot + hairline calibration ticks */}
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
          title="Glisser (Shift = fin, double-clic = reset)"
          onDoubleClick={() => onChange(snapAndClamp(defaultValue))}
          onPointerDown={handlePointerDown}
          onPointerMove={handlePointerMove}
          onPointerUp={handlePointerUp}
          onPointerCancel={handlePointerUp}
          onLostPointerCapture={() => {
            draggingRef.current = false;
            setDragging(false);
          }}
          onKeyDown={handleKeyDown}
          className="relative w-7 h-28 flex items-center justify-center cursor-ns-resize focus-visible:outline-2 focus-visible:outline-[var(--hw-accent)] focus-visible:outline-offset-2 rounded-[2px] touch-none"
        >
          {/* Recessed vertical slot */}
          <div className="w-[5px] h-full rounded-[1px] bg-[#0E1116] border border-[#2B3340] relative overflow-hidden">
            <div
              className="absolute bottom-0 left-0 right-0"
              style={{ height: `${ratio * 100}%`, backgroundColor: "var(--hw-accent-dim)" }}
            />
          </div>

          {/* Machined flat-matte fader cap */}
          <div
            className="absolute left-1/2 w-[24px] h-[22px] -translate-x-1/2 translate-y-1/2 rounded-[2px] pointer-events-none flex flex-col items-stretch justify-center gap-[3px] px-[2px]"
            style={{
              bottom: `${Math.max(10, Math.min(90, ratio * 100))}%`,
              backgroundColor: "#252C38",
              border: dragging ? "1px solid var(--hw-accent)" : "1px solid #49576B",
              borderTopColor: dragging ? "var(--hw-accent-bright)" : "rgba(218, 232, 245, 0.22)",
              boxShadow: "0 2px 4px rgba(10, 12, 16, 0.56)",
            }}
          >
            <span
              className="h-[2px] mx-[-1px]"
              style={{ backgroundColor: dragging ? "var(--hw-accent-bright)" : "var(--hw-accent)" }}
            />
          </div>
        </div>

        <div
          className="h-24 flex flex-col justify-between items-start py-0.5 pointer-events-none"
          aria-hidden="true"
        >
          {TICK_INDICES.map((idx) => {
            const major = idx === 0 || idx === 6 || idx === 12;
            const mid = idx === 3 || idx === 9;
            return (
              <span
                key={idx}
                className="block"
                style={{
                  width: major ? "8px" : mid ? "6px" : "4px",
                  height: "1px",
                  backgroundColor: major
                    ? "rgba(220, 228, 238, 0.44)"
                    : "rgba(133, 146, 163, 0.28)",
                }}
              />
            );
          })}
        </div>
      </div>

      {/* Inline editable numeric readout */}
      <div className="flex items-center justify-center gap-1 min-w-[62px]">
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
            if (e.key === "Enter") e.currentTarget.blur();
            else if (e.key === "Escape") {
              setDraft(displayValue);
              setEditing(false);
              e.currentTarget.blur();
            }
          }}
          className="hw-readout-input w-[44px] px-1 py-0.5 text-[10.5px] text-right tabular-nums"
        />
        <span className="text-[10px] font-mono text-[#8592A3] shrink-0">{unit}</span>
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

const TailRotaryKnob: React.FC<TailRotaryKnobProps> = ({
  value,
  locked,
  onToggleLock,
  onChange,
}) => {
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

  const setFromPointerAngle = (clientX: number, clientY: number) => {
    const el = knobRef.current;
    if (!el) return;
    const rect = el.getBoundingClientRect();
    const dx = clientX - (rect.left + rect.width / 2);
    const dy = clientY - (rect.top + rect.height / 2);
    const deg = (Math.atan2(dx, -dy) * 180) / Math.PI;
    if (deg <= -82) onChange("tight");
    else if (deg < 0) onChange("round");
    else if (deg <= 82) onChange("boomy");
    else onChange("gated");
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
    if (Math.abs(dy) >= 6) movedRef.current = true;
    if (!movedRef.current) return;

    const el = knobRef.current;
    if (el) {
      const rect = el.getBoundingClientRect();
      const dist = Math.hypot(
        e.clientX - (rect.left + rect.width / 2),
        e.clientY - (rect.top + rect.height / 2)
      );
      if (dist >= 22) {
        setFromPointerAngle(e.clientX, e.clientY);
        return;
      }
    }

    const steps = Math.round(dy / (e.shiftKey ? 34 : 20));
    onChange(TAIL_ARC_STOPS[Math.max(0, Math.min(3, startIndexRef.current + steps))].value);
  };

  const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!draggingRef.current) return;
    draggingRef.current = false;
    e.currentTarget.releasePointerCapture(e.pointerId);
    if (!movedRef.current) {
      const el = knobRef.current;
      if (el) {
        const rect = el.getBoundingClientRect();
        const clickedRight = e.clientX >= rect.left + rect.width / 2;
        onChange(
          TAIL_ARC_STOPS[clickedRight ? Math.min(3, currentIdx + 1) : Math.max(0, currentIdx - 1)].value
        );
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
        className={`hw-btn-3d px-2 py-0.5 text-[10.5px] font-semibold whitespace-nowrap ${
          active ? "hw-btn-3d-active" : ""
        }`}
      >
        <span className="hw-led-pip" aria-hidden="true" />
        <span>{stop.label}</span>
      </button>
    );
  };

  return (
    <div className="hw-subpanel px-3.5 py-2 flex flex-col items-center gap-1 shrink-0 relative">
      <button
        type="button"
        onClick={onToggleLock}
        aria-pressed={locked}
        aria-label={locked ? "Déverrouiller la courbe Tail" : "Verrouiller la courbe Tail"}
        title={locked ? "Courbe Tail verrouillée" : "Verrouiller la courbe Tail"}
        className={`absolute top-1.5 left-1/2 -translate-x-1/2 w-[16px] h-[16px] rounded-[2px] flex items-center justify-center border transition-colors duration-[140ms] cursor-pointer ${
          locked
            ? "bg-[color-mix(in_srgb,var(--hw-accent)_16%,#141921)] border-[var(--hw-accent)] text-[var(--hw-accent-bright)]"
            : "bg-[#101318] border-[#2B3340] text-[#616F83] hover:text-[#B5C1D0] hover:border-[#49576B]"
        }`}
      >
        {locked ? (
          <Lock className="w-2.5 h-2.5" strokeWidth={1.5} />
        ) : (
          <Unlock className="w-2.5 h-2.5" strokeWidth={1.5} />
        )}
      </button>

      <div className="flex items-center justify-between gap-6 w-full min-w-[206px]">
        {renderLabelBtn(TAIL_ARC_STOPS[1])}
        {renderLabelBtn(TAIL_ARC_STOPS[2])}
      </div>

      <div className="relative flex items-center justify-center w-[86px] h-[60px]">
        <svg
          viewBox="0 0 92 72"
          className="absolute inset-0 w-full h-full pointer-events-none"
          aria-hidden="true"
        >
          <path
            d="M 16.5 55 A 36 36 0 1 1 75.5 55"
            fill="none"
            stroke="#36404F"
            strokeWidth="1.8"
            strokeLinecap="butt"
          />
          <line x1="13" y1="57" x2="20" y2="52" stroke="var(--hw-accent)" strokeWidth="1.5" opacity="0.75" />
          <line x1="79" y1="57" x2="72" y2="52" stroke="var(--hw-accent)" strokeWidth="1.5" opacity="0.75" />
        </svg>

        <div
          ref={knobRef}
          role="slider"
          tabIndex={0}
          aria-label="Sélecteur rotatif Tail Shape"
          aria-valuemin={0}
          aria-valuemax={3}
          aria-valuenow={currentIdx}
          aria-valuetext={activeEntry.label}
          title="Glisser (double-clic = Tight)"
          onDoubleClick={() => onChange("tight")}
          onPointerDown={handlePointerDown}
          onPointerMove={handlePointerMove}
          onPointerUp={handlePointerUp}
          onPointerCancel={handlePointerUp}
          onKeyDown={handleKeyDown}
          className="hw-knob-body w-[48px] h-[48px] rounded-full cursor-grab active:cursor-grabbing relative focus-visible:outline-2 focus-visible:outline-[var(--hw-accent)] focus-visible:outline-offset-2 touch-none"
        >
          <div
            className="absolute inset-0 transition-transform duration-[140ms] pointer-events-none"
            style={{ transform: `rotate(${activeEntry.angleDeg}deg)` }}
          >
            <span className="block w-[2.5px] h-[14px] mx-auto mt-[4px] bg-[var(--hw-accent-bright)]" />
          </div>
          <div className="w-3 h-3 rounded-full bg-[#13171E] border border-[#36404F] absolute inset-0 m-auto pointer-events-none" />
        </div>
      </div>

      <div className="flex items-center justify-between gap-6 w-full min-w-[206px]">
        {renderLabelBtn(TAIL_ARC_STOPS[0])}
        {renderLabelBtn(TAIL_ARC_STOPS[3])}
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

  const updateFromPointer = (clientX: number, clientY: number, isStart = false) => {
    const el = padRef.current;
    if (!el) return;
    const rect = el.getBoundingClientRect();
    const nx = Math.max(0, Math.min(1, (clientX - rect.left) / Math.max(1, rect.width)));
    const ny = Math.max(0, Math.min(1, 1 - (clientY - rect.top) / Math.max(1, rect.height)));
    onChange(nx, ny, isStart);
  };

  return (
    <div className="hw-subpanel p-2.5 flex flex-col gap-1.5 shrink-0 w-full sm:w-[258px]">
      <div className="flex items-center justify-between gap-2">
        <span className="hw-micro-label">Macro Pad XY</span>
        <button
          type="button"
          onClick={onReset}
          title="Recentrer le pad XY"
          className="text-[10px] font-mono text-[#8592A3] hover:text-[var(--hw-accent)] flex items-center gap-1 cursor-pointer transition-colors duration-[140ms]"
        >
          <RotateCcw className="w-2.5 h-2.5" strokeWidth={1.5} />
          <span>Centre</span>
        </button>
      </div>

      <div className="flex items-center gap-2">
        <div className="flex flex-col justify-between h-[84px] text-[9.5px] font-mono tracking-[0.06em] text-[#8592A3] uppercase select-none shrink-0 text-right w-8">
          <span>Long</span>
          <span>Sec</span>
        </div>

        <div
          ref={padRef}
          role="application"
          aria-label="Macro Pad XY : Sombre à Brillant (X), Sec à Long (Y)"
          title="Glisser le point (double-clic pour recentrer)"
          onDoubleClick={onReset}
          onPointerDown={(e) => {
            e.preventDefault();
            try {
              e.currentTarget.setPointerCapture(e.pointerId);
            } catch {
              // Ignore synthetic events
            }
            draggingRef.current = true;
            updateFromPointer(e.clientX, e.clientY, true);
          }}
          onPointerMove={(e) => {
            if (!draggingRef.current) return;
            updateFromPointer(e.clientX, e.clientY, false);
          }}
          onPointerUp={(e) => {
            if (!draggingRef.current) return;
            draggingRef.current = false;
            if (e.currentTarget.hasPointerCapture(e.pointerId)) {
              try {
                e.currentTarget.releasePointerCapture(e.pointerId);
              } catch {
                // Ignore
              }
            }
          }}
          onLostPointerCapture={() => {
            draggingRef.current = false;
          }}
          className="relative flex-1 h-[84px] bg-[#0E1116] border border-[#2B3340] rounded-[2px] cursor-crosshair overflow-hidden touch-none"
        >
          <div className="absolute inset-0 pointer-events-none" aria-hidden="true">
            <div className="absolute left-1/2 top-0 bottom-0 w-px opacity-30" style={{ backgroundColor: "var(--hw-accent)" }} />
            <div className="absolute top-1/2 left-0 right-0 h-px opacity-30" style={{ backgroundColor: "var(--hw-accent)" }} />
            <div className="absolute left-1/4 top-0 bottom-0 w-px bg-[#2B3340]/60" />
            <div className="absolute left-3/4 top-0 bottom-0 w-px bg-[#2B3340]/60" />
            <div className="absolute top-1/4 left-0 right-0 h-px bg-[#2B3340]/60" />
            <div className="absolute top-3/4 left-0 right-0 h-px bg-[#2B3340]/60" />
          </div>

          <div
            className="absolute w-3 h-3 rounded-full border border-[#161A21] pointer-events-none -translate-x-1/2 translate-y-1/2"
            style={{
              left: `${x * 100}%`,
              bottom: `${y * 100}%`,
              backgroundColor: "var(--hw-accent-bright)",
            }}
          />
        </div>
      </div>

      <div className="flex items-center justify-between text-[9.5px] font-mono tracking-[0.06em] text-[#8592A3] uppercase pl-10 pr-0.5 select-none">
        <span>Sombre</span>
        <span className="tabular-nums" style={{ color: "var(--hw-accent)" }}>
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
    <div className="hw-subpanel p-2.5 flex-1 min-w-[290px]">
      <div className="flex items-center justify-between pb-1.5 mb-1.5 border-b border-[#2B3340] px-1">
        <span className="hw-micro-label">{bankLabel}</span>
        <span className="text-[10px] font-mono text-[#616F83] tabular-nums">5 CH</span>
      </div>
      <div className="grid grid-cols-5 gap-1">
        {defs.map((s) => {
          const rawVal = Number(params[s.key]);
          const displayVal = s.format ? s.format(rawVal) : `${rawVal}`;
          const lockKey = s.key as LockableParamKey;
          const isLocked = Boolean(lockedParams[lockKey]);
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
              defaultValue={s.defaultValue}
              min={s.min}
              max={s.max}
              step={s.step}
              displayValue={displayVal}
              unit={s.unit}
              isPercent={s.isPercent}
              highlightLabel={simpleStyleMode}
              locked={isLocked}
              onToggleLock={() => onToggleLock(lockKey)}
              onChange={(val) => handleNumericChange(s.key, val)}
            />
          );
        })}
      </div>
    </div>
  );

  return (
    <section aria-label="Modification audio" className="space-y-3">
      <div className="flex flex-col lg:flex-row lg:items-center justify-between gap-3">
        <div className="flex flex-wrap sm:flex-nowrap items-center gap-3 shrink-0">
          <TailRotaryKnob
            value={params.tailShape}
            locked={Boolean(lockedParams.tailShape)}
            onToggleLock={() => onToggleLock("tailShape")}
            onChange={(nextTail) => onChange({ ...params, tailShape: nextTail })}
          />

          <div className="space-y-1.5 max-w-[270px]">
            <h2 className="text-sm font-semibold text-[#DCE4EE] tracking-[-0.02em] leading-snug">
              {simpleStyleMode
                ? `Style de Jeu (${soundType.toUpperCase()})`
                : "Modification audio"}
            </h2>
            <p className="text-[11px] text-[#8592A3] leading-relaxed">
              Shift + glisser pour un réglage fin, double-clic pour réinitialiser. Cadenas pour verrouiller (Ctrl+Z / Ctrl+Y).
            </p>
            <div className="flex flex-wrap items-center gap-1.5 pt-0.5">
              <button
                type="button"
                onClick={onUndo}
                disabled={!canUndo}
                title="Annuler (Ctrl+Z)"
                className="hw-btn-3d px-2.5 py-1 text-[11px] font-semibold"
              >
                <Undo2 className="w-3 h-3 hw-led-icon" strokeWidth={1.5} />
                <span>Undo</span>
              </button>
              <button
                type="button"
                onClick={onRedo}
                disabled={!canRedo}
                title="Rétablir (Ctrl+Y)"
                className="hw-btn-3d px-2.5 py-1 text-[11px] font-semibold"
              >
                <Redo2 className="w-3 h-3 hw-led-icon" strokeWidth={1.5} />
                <span>Redo</span>
              </button>
              {hasAiDiff && (
                <button
                  type="button"
                  onClick={onResetToAi}
                  className="hw-btn-3d px-2.5 py-1 text-[11px] font-semibold whitespace-nowrap"
                >
                  <RotateCcw className="w-3 h-3 hw-led-icon" strokeWidth={1.5} />
                  <span>Preset IA</span>
                </button>
              )}
            </div>
          </div>
        </div>

        <MacroXyPad x={xyPos.x} y={xyPos.y} onChange={onXyChange} onReset={onXyReset} />
      </div>

      <div className="flex flex-col xl:flex-row gap-3">
        {renderBank(bankA, simpleStyleMode ? "Section Corps & Enveloppe" : "Oscillateur & Enveloppe")}
        {renderBank(bankB, simpleStyleMode ? "Section Timbre & Caractère" : "Saturation & Filtre")}
      </div>
    </section>
  );
};
