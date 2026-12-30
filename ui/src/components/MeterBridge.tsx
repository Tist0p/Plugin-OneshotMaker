import React, { useState } from "react";
import { evalTransferSample } from "../audio/postChain";

interface MeterBridgeProps {
  peakDb: number;
  rmsDb: number;
  gainReductionDb: number;
  isPlaying: boolean;
  onHoverInfo?: (text: string) => void;
}

const SEG_COUNT = 18;

function dbToNorm(db: number): number {
  return Math.max(0, Math.min(1, (db + 48) / 48));
}

export const MeterBridge: React.FC<MeterBridgeProps> = ({
  peakDb,
  rmsDb,
  gainReductionDb,
  isPlaying,
  onHoverInfo,
}) => {
  const [clipLatched, setClipLatched] = useState(false);

  const isClipping = peakDb >= -0.05;
  const activeClip = clipLatched || (isPlaying && isClipping);

  const pNorm = isPlaying ? dbToNorm(peakDb) : dbToNorm(peakDb) * 0.28;
  const rNorm = isPlaying ? dbToNorm(rmsDb) : dbToNorm(rmsDb) * 0.24;
  const grNorm = Math.max(0, Math.min(1, gainReductionDb / 12));

  const renderCol = (label: string, pk: number, rms: number, isGr = false) => (
    <div className="flex flex-col items-center gap-1 flex-1">
      <div className="flex flex-col gap-[2px] w-full flex-1 justify-end">
        {Array.from({ length: SEG_COUNT }, (_, idx) => {
          const fromBot = SEG_COUNT - 1 - idx;
          const normBot = fromBot / SEG_COUNT;
          const normTop = (fromBot + 1) / SEG_COUNT;

          if (isGr) {
            const normFromTop = idx / SEG_COUNT;
            const on = grNorm > normFromTop + 0.02;
            const col = on ? (normFromTop > 0.65 ? "var(--hw-clip)" : "var(--hw-warn)") : "var(--hw-led-off)";
            return (
              <span
                key={idx}
                className="block w-full h-[5px]"
                style={{ backgroundColor: col }}
              />
            );
          }

          const isRms = rms >= normBot + 0.02;
          const isPk = pk >= normBot + 0.02;
          let col = "var(--hw-led-off)";
          if (isRms || isPk) {
            const base = normTop > 0.9 ? "var(--hw-clip)" : normTop > 0.72 ? "var(--hw-warn)" : "var(--hw-ok)";
            col = isRms ? base : `color-mix(in srgb, ${base} 58%, var(--hw-led-off))`;
          }
          return (
            <span
              key={idx}
              className="block w-full h-[5px] transition-colors duration-[80ms]"
              style={{ backgroundColor: col }}
            />
          );
        })}
      </div>
      <span
        className="text-[8px] font-mono font-bold tracking-wider"
        style={{ color: isGr && gainReductionDb > 0.2 ? "var(--hw-warn)" : "#8592A3" }}
      >
        {label}
      </span>
    </div>
  );

  return (
    <button
      type="button"
      onClick={() => {
        if (isClipping) setClipLatched(false);
        else setClipLatched(false);
      }}
      onMouseEnter={() =>
        onHoverInfo?.("Crete-metre stereo LED (Peak / RMS) + Gain Reduction (GR) — clic reset CLIP")
      }
      onMouseLeave={() => onHoverInfo?.("")}
      className="hw-crt-screen w-[58px] shrink-0 p-1.5 flex flex-col gap-1 cursor-pointer select-none"
      aria-label="Crete-metre stereo LED et reduction de gain"
    >
      <div
        className="w-full py-[1px] text-[7.5px] font-mono font-bold text-center tracking-wider"
        style={{
          backgroundColor: activeClip ? "var(--hw-clip)" : "var(--hw-led-off)",
          color: activeClip ? "#fef2f2" : "#6c7788",
        }}
      >
        CLIP
      </div>
      <div className="flex items-stretch gap-[3px] flex-1 pt-0.5">
        {renderCol("L", pNorm, rNorm)}
        {renderCol("R", pNorm * 0.96, rNorm * 0.96)}
        {renderCol("GR", 0, 0, true)}
      </div>
    </button>
  );
};

interface TransferCurveProps {
  drive: number;
  ceilingDb: number;
  hardClip: boolean;
  gainReductionDb: number;
  accentColor: string;
  onHoverInfo?: (text: string) => void;
}

export const TransferCurve: React.FC<TransferCurveProps> = ({
  drive,
  ceilingDb,
  hardClip,
  gainReductionDb,
  accentColor,
  onHoverInfo,
}) => {
  const ceilLin = Math.pow(10, ceilingDb / 20);
  const w = 100;
  const h = 84;
  const pad = 6;
  const pw = w - pad * 2;
  const ph = h - pad * 2;
  const cy = h / 2;

  const pts: string[] = [];
  for (let i = 0; i <= 48; i++) {
    const t = i / 48;
    const xIn = t * 2 - 1;
    const yOut = evalTransferSample(xIn, drive, ceilLin, hardClip);
    const px = (pad + t * pw).toFixed(1);
    const py = (cy - yOut * (ph * 0.48)).toFixed(1);
    pts.push(`${i === 0 ? "M" : "L"}${px},${py}`);
  }

  const ceilYTop = cy - ceilLin * (ph * 0.48);
  const ceilYBot = cy + ceilLin * (ph * 0.48);

  return (
    <div
      className="hw-crt-screen w-[108px] h-[94px] shrink-0 p-1 relative select-none"
      onMouseEnter={() =>
        onHoverInfo?.(
          `Courbe de transfert (${hardClip ? "Hard" : "Soft tanh"}, plafond ${ceilingDb.toFixed(1)} dBTP)`
        )
      }
      onMouseLeave={() => onHoverInfo?.("")}
    >
      <svg viewBox={`0 0 ${w} ${h}`} className="w-full h-full">
        <line x1={pad} y1={cy} x2={w - pad} y2={cy} stroke="rgba(220,232,245,0.14)" strokeWidth="0.7" />
        <line x1={w / 2} y1={pad} x2={w / 2} y2={h - pad} stroke="rgba(220,232,245,0.14)" strokeWidth="0.7" />
        <line x1={pad} y1={h - pad} x2={w - pad} y2={pad} stroke="rgba(220,232,245,0.18)" strokeWidth="0.7" strokeDasharray="2 2" />
        <line x1={pad} y1={ceilYTop} x2={w - pad} y2={ceilYTop} stroke="rgba(224,161,62,0.5)" strokeWidth="0.8" />
        <line x1={pad} y1={ceilYBot} x2={w - pad} y2={ceilYBot} stroke="rgba(224,161,62,0.5)" strokeWidth="0.8" />
        <path d={pts.join(" ")} fill="none" stroke={accentColor} strokeWidth="1.7" strokeLinecap="round" strokeLinejoin="round" />
      </svg>
      <span className="absolute top-1 left-1.5 text-[7.5px] font-mono font-bold tracking-wider text-[#9aa7b8]">
        {hardClip ? "HARD" : "SOFT"}
      </span>
      {gainReductionDb > 0.1 && (
        <span className="absolute bottom-1 right-1.5 text-[7.5px] font-mono font-bold text-[#e0a13e]">
          -{gainReductionDb.toFixed(1)}
        </span>
      )}
    </div>
  );
};
