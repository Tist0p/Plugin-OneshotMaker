import React, { useEffect, useRef, useState } from "react";
import { evalAdsrCurve } from "../audio/postChain";
import { PostChainParams } from "../types/plugin";
import { MeterBridge } from "./MeterBridge";

interface WaveformDisplayProps {
  waveform: Float32Array | null;
  spectrum?: number[];
  durationMs: number;
  peakDb: number;
  rmsDb: number;
  gainReductionDb?: number;
  isPlaying: boolean;
  isGenerating?: boolean;
  playProgress: number; // 0..1
  filename: string;
  fileExt?: string;
  accentColor?: string;
  pitchDecayMs?: number;
  bodyDecayMs?: number;
  subFreqHz?: number;
  loopLabel?: string;
  isLooping?: boolean;
  postParams?: PostChainParams;
  onPostParamsChange?: (next: PostChainParams, commit: boolean) => void;
  onHoverInfo?: (text: string) => void;
  onTriggerPlay: () => void;
}

type DragHandle =
  | null
  | "trimStart"
  | "trimEnd"
  | "fadeIn"
  | "fadeOut"
  | "adsrA"
  | "adsrD"
  | "adsrS"
  | "adsrR";

const DB_MARKERS: { label: string; db: number }[] = [
  { label: "0 dB", db: 0 },
  { label: "-6 dB", db: -6 },
  { label: "-12 dB", db: -12 },
  { label: "-24 dB", db: -24 },
];

function hexToRgba(hex: string, alpha: number): string {
  const clean = hex.replace("#", "");
  if (clean.length !== 6) return `rgba(79, 168, 235, ${alpha})`;
  const r = Number.parseInt(clean.slice(0, 2), 16);
  const g = Number.parseInt(clean.slice(2, 4), 16);
  const b = Number.parseInt(clean.slice(4, 6), 16);
  if (Number.isNaN(r) || Number.isNaN(g) || Number.isNaN(b)) {
    return `rgba(79, 168, 235, ${alpha})`;
  }
  return `rgba(${r}, ${g}, ${b}, ${alpha})`;
}

export const WaveformDisplay: React.FC<WaveformDisplayProps> = ({
  waveform,
  spectrum = [],
  durationMs,
  peakDb,
  rmsDb,
  gainReductionDb = 0,
  isPlaying,
  isGenerating = false,
  playProgress,
  filename,
  fileExt = "wav",
  accentColor = "#4FA8EB",
  pitchDecayMs = 36,
  bodyDecayMs = 250,
  subFreqHz = 50,
  loopLabel = "",
  isLooping = false,
  postParams,
  onPostParamsChange,
  onHoverInfo,
  onTriggerPlay,
}) => {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const dragHandleRef = useRef<DragHandle>(null);
  const [hoverHandle, setHoverHandle] = useState<DragHandle>(null);
  const [sweepPhase, setSweepPhase] = useState(0);

  // Smooth generation sweep bar
  useEffect(() => {
    if (!isGenerating) {
      setSweepPhase(0);
      return;
    }
    let raf = 0;
    let last = performance.now();
    const tick = (now: number) => {
      const dt = Math.min(0.1, (now - last) / 1000);
      last = now;
      setSweepPhase((prev) => (prev + dt * 1.1) % 1);
      raf = requestAnimationFrame(tick);
    };
    raf = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(raf);
  }, [isGenerating]);

  const describeHandle = (h: DragHandle, p?: PostChainParams): string => {
    if (!p) return "Oscilloscope : clic pour auditionner";
    switch (h) {
      case "trimStart":
        return `Trim Debut : ${(p.trimStartNorm * 100).toFixed(1)}% (zero-crossing ${p.zeroCrossSnap ? "ON" : "OFF"})`;
      case "trimEnd":
        return `Trim Fin : ${(p.trimEndNorm * 100).toFixed(1)}% (zero-crossing ${p.zeroCrossSnap ? "ON" : "OFF"})`;
      case "fadeIn":
        return `Fade In : ${p.fadeInMs.toFixed(1)} ms (micro-fade cosinus)`;
      case "fadeOut":
        return `Fade Out : ${p.fadeOutMs.toFixed(1)} ms (anti-clic)`;
      case "adsrA":
        return `ADSR Attack : ${Math.round(p.adsrAttackMs)} ms`;
      case "adsrD":
        return `ADSR Decay : ${Math.round(p.adsrDecayMs)} ms  |  Sustain : ${Math.round(p.adsrSustain * 100)}%`;
      case "adsrS":
        return `ADSR Sustain : ${Math.round(p.adsrSustain * 100)}%`;
      case "adsrR":
        return `ADSR Release : ${Math.round(p.adsrReleaseMs)} ms`;
      default:
        return "Oscilloscope : clic pour ecouter | glisser les rails Debut/Fin, Fade ou noeuds ADSR";
    }
  };

  const getGeometry = (rect: DOMRect) => {
    const leftPad = 42;
    const rightPad = 8;
    const topPad = 8;
    const botPad = 8;
    const plotW = Math.max(80, rect.width - leftPad - rightPad);
    const plotH = Math.max(80, rect.height - topPad - botPad);
    return { leftPad, topPad, plotW, plotH, botY: topPad + plotH };
  };

  const hitTest = (clientX: number, clientY: number): DragHandle => {
    if (!postParams || !canvasRef.current) return null;
    const rect = canvasRef.current.getBoundingClientRect();
    const x = clientX - rect.left;
    const y = clientY - rect.top;
    const { leftPad, topPad, plotW, plotH, botY } = getGeometry(rect);

    const xStart = leftPad + postParams.trimStartNorm * plotW;
    const xEnd = leftPad + postParams.trimEndNorm * plotW;
    const trimW = Math.max(10, xEnd - xStart);
    const dur = Math.max(20, durationMs);

    if (postParams.adsrEnabled) {
      let aN = Math.max(0, Math.min(0.8, postParams.adsrAttackMs / dur));
      let dN = Math.max(0.01, Math.min(0.85, postParams.adsrDecayMs / dur));
      let rN = Math.max(0.01, Math.min(0.85, postParams.adsrReleaseMs / dur));
      const sum = aN + dN + rN;
      if (sum > 0.96) {
        const sc = 0.96 / sum;
        aN *= sc;
        dN *= sc;
        rN *= sc;
      }
      const xA = xStart + aN * trimW;
      const xD = xStart + (aN + dN) * trimW;
      const xR = xEnd - rN * trimW;
      const yS = botY - postParams.adsrSustain * plotH;
      if (Math.hypot(x - xA, y - (topPad + 3)) <= 10) return "adsrA";
      if (Math.hypot(x - xD, y - yS) <= 10) return "adsrD";
      if (Math.hypot(x - xR, y - yS) <= 10) return "adsrR";
      if (Math.abs(y - yS) <= 8 && x > xD + 8 && x < xR - 8) return "adsrS";
    }

    const xFi = Math.min(xEnd, xStart + (postParams.fadeInMs / dur) * trimW);
    const xFo = Math.max(xStart, xEnd - (postParams.fadeOutMs / dur) * trimW);
    if (Math.hypot(x - xFi, y - (topPad + 5)) <= 10) return "fadeIn";
    if (Math.hypot(x - xFo, y - (topPad + 5)) <= 10) return "fadeOut";
    if (Math.abs(x - xStart) <= 8) return "trimStart";
    if (Math.abs(x - xEnd) <= 8) return "trimEnd";
    return null;
  };

  const applyDrag = (handle: DragHandle, clientX: number, clientY: number, commit: boolean) => {
    if (!handle || !postParams || !onPostParamsChange || !canvasRef.current) return;
    const rect = canvasRef.current.getBoundingClientRect();
    const { leftPad, plotW, plotH, botY } = getGeometry(rect);
    const x = clientX - rect.left;
    const y = clientY - rect.top;
    const normX = Math.max(0, Math.min(1, (x - leftPad) / plotW));
    const normY = Math.max(0, Math.min(1, (botY - y) / plotH));
    const dur = Math.max(20, durationMs);
    const xStart = leftPad + postParams.trimStartNorm * plotW;
    const xEnd = leftPad + postParams.trimEndNorm * plotW;
    const trimW = Math.max(10, xEnd - xStart);
    const relTrim = Math.max(0, Math.min(1, (x - xStart) / trimW));

    const next: PostChainParams = { ...postParams };
    if (handle === "trimStart") {
      next.trimStartNorm = Math.max(0, Math.min(next.trimEndNorm - 0.05, normX));
      next.autoTrimSilence = false;
    } else if (handle === "trimEnd") {
      next.trimEndNorm = Math.max(next.trimStartNorm + 0.05, Math.min(1, normX));
      next.autoTrimSilence = false;
    } else if (handle === "fadeIn") {
      next.fadeInMs = Math.max(0, Math.min(120, relTrim * dur));
    } else if (handle === "fadeOut") {
      next.fadeOutMs = Math.max(0, Math.min(250, (1 - relTrim) * dur));
    } else if (handle === "adsrA") {
      next.adsrAttackMs = Math.max(0, Math.min(600, relTrim * dur));
    } else if (handle === "adsrD") {
      next.adsrDecayMs = Math.max(5, Math.min(1500, relTrim * dur - next.adsrAttackMs));
      next.adsrSustain = Math.max(0, Math.min(1, normY));
    } else if (handle === "adsrS") {
      next.adsrSustain = Math.max(0, Math.min(1, normY));
    } else if (handle === "adsrR") {
      next.adsrReleaseMs = Math.max(5, Math.min(1500, (1 - relTrim) * dur));
      next.adsrSustain = Math.max(0, Math.min(1, normY));
    }
    onHoverInfo?.(describeHandle(handle, next));
    onPostParamsChange(next, commit);
  };

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const ctx = canvas.getContext("2d");
    if (!ctx) return;

    const dpr = window.devicePixelRatio || 1;
    const rect = canvas.getBoundingClientRect();
    const width = Math.max(300, Math.floor(rect.width));
    const height = Math.max(130, Math.floor(rect.height));

    if (canvas.width !== width * dpr || canvas.height !== height * dpr) {
      canvas.width = width * dpr;
      canvas.height = height * dpr;
    }
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    // Classic dark OLED scope cavity (always crisp high-contrast in both themes)
    ctx.fillStyle = "#0B0E12";
    ctx.fillRect(0, 0, width, height);

    const { leftPad, topPad, plotW, plotH, botY } = getGeometry(rect);
    const midY = topPad + plotH / 2;
    const maxAmp = plotH * 0.44;

    // 1. Subtle 64-bin log-frequency FFT spectrum behind waveform
    if (spectrum.length > 4) {
      const n = spectrum.length;
      const bw = plotW / n;
      ctx.beginPath();
      ctx.moveTo(leftPad, botY);
      for (let i = 0; i < n; i++) {
        const x = leftPad + (i + 0.5) * bw;
        const y = botY - Math.max(0, Math.min(1, spectrum[i])) * (plotH * 0.62);
        ctx.lineTo(x, y);
      }
      ctx.lineTo(leftPad + plotW, botY);
      ctx.closePath();
      ctx.fillStyle = hexToRgba(accentColor, 0.11);
      ctx.fill();
      ctx.strokeStyle = hexToRgba(accentColor, 0.24);
      ctx.lineWidth = 0.85;
      ctx.stroke();
    }

    // 2. Calibrated graticule
    ctx.strokeStyle = "rgba(133, 146, 163, 0.12)";
    ctx.lineWidth = 1;
    for (let i = 0; i <= 8; i++) {
      const x = Math.round(leftPad + (plotW / 8) * i) + 0.5;
      ctx.beginPath();
      ctx.moveTo(x, topPad);
      ctx.lineTo(x, botY);
      ctx.stroke();
    }

    ctx.font = '9px "JetBrains Mono", monospace';
    ctx.textBaseline = "middle";
    ctx.textAlign = "right";
    for (const marker of DB_MARKERS) {
      const lin = Math.pow(10, marker.db / 20);
      const yTop = Math.round(midY - lin * maxAmp) + 0.5;
      const yBot = Math.round(midY + lin * maxAmp) + 0.5;
      ctx.strokeStyle = marker.db === 0 ? hexToRgba(accentColor, 0.22) : "rgba(133, 146, 163, 0.12)";
      ctx.beginPath();
      ctx.moveTo(leftPad, yTop);
      ctx.lineTo(leftPad + plotW, yTop);
      ctx.moveTo(leftPad, yBot);
      ctx.lineTo(leftPad + plotW, yBot);
      ctx.stroke();
      ctx.fillStyle = "rgba(198, 208, 222, 0.48)";
      ctx.fillText(marker.label, leftPad - 5, yTop);
    }

    ctx.strokeStyle = "rgba(220, 232, 245, 0.22)";
    ctx.beginPath();
    ctx.moveTo(leftPad, Math.round(midY) + 0.5);
    ctx.lineTo(leftPad + plotW, Math.round(midY) + 0.5);
    ctx.stroke();

    // 3. Waveform envelope
    if (waveform && waveform.length > 0) {
      const binCount = waveform.length;
      const stepX = plotW / Math.max(1, binCount - 1);

      ctx.fillStyle = hexToRgba(accentColor, 0.2);
      ctx.beginPath();
      ctx.moveTo(leftPad, midY);
      for (let i = 0; i < binCount; i++) {
        ctx.lineTo(leftPad + i * stepX, midY - Math.abs(waveform[i]) * maxAmp);
      }
      for (let i = binCount - 1; i >= 0; i--) {
        ctx.lineTo(leftPad + i * stepX, midY + Math.abs(waveform[i]) * maxAmp);
      }
      ctx.closePath();
      ctx.fill();

      const drawTrace = (sign: 1 | -1) => {
        ctx.beginPath();
        for (let i = 0; i < binCount; i++) {
          const x = leftPad + i * stepX;
          const y = midY + sign * Math.abs(waveform[i]) * maxAmp;
          if (i === 0) ctx.moveTo(x, y);
          else ctx.lineTo(x, y);
        }
        ctx.strokeStyle = accentColor;
        ctx.lineWidth = 1.25;
        ctx.stroke();
      };
      drawTrace(-1);
      drawTrace(1);
    }

    // 4. Trim regions, rails, and micro-fade handles
    if (postParams) {
      const xStart = leftPad + Math.max(0, Math.min(0.95, postParams.trimStartNorm)) * plotW;
      const xEnd = leftPad + Math.max(postParams.trimStartNorm + 0.04, Math.min(1, postParams.trimEndNorm)) * plotW;
      const trimW = Math.max(8, xEnd - xStart);
      const dur = Math.max(20, durationMs);

      if (postParams.trimStartNorm > 0.004) {
        ctx.fillStyle = "rgba(6, 8, 12, 0.62)";
        ctx.fillRect(leftPad, topPad, xStart - leftPad, plotH);
      }
      if (postParams.trimEndNorm < 0.996) {
        ctx.fillStyle = "rgba(6, 8, 12, 0.62)";
        ctx.fillRect(xEnd, topPad, leftPad + plotW - xEnd, plotH);
      }

      const xFi = Math.min(xEnd, xStart + (postParams.fadeInMs / dur) * trimW);
      const xFo = Math.max(xStart, xEnd - (postParams.fadeOutMs / dur) * trimW);

      ctx.strokeStyle = "rgba(224, 161, 62, 0.72)";
      ctx.lineWidth = 1.1;
      ctx.beginPath();
      ctx.moveTo(xStart, botY);
      ctx.quadraticCurveTo((xStart + xFi) / 2, topPad + plotH * 0.25, xFi, topPad + 3);
      ctx.moveTo(xFo, topPad + 3);
      ctx.quadraticCurveTo((xFo + xEnd) / 2, topPad + plotH * 0.25, xEnd, botY);
      ctx.stroke();

      const drawRail = (rx: number, isStart: boolean, active: boolean) => {
        ctx.fillStyle = active ? "#ffd479" : "rgba(224, 161, 62, 0.85)";
        ctx.fillRect(rx - 0.75, topPad, 1.5, plotH);
        ctx.beginPath();
        ctx.moveTo(rx, topPad);
        ctx.lineTo(rx + (isStart ? 7 : -7), topPad);
        ctx.lineTo(rx, topPad + 8);
        ctx.closePath();
        ctx.fill();
      };
      drawRail(xStart, true, hoverHandle === "trimStart" || dragHandleRef.current === "trimStart");
      drawRail(xEnd, false, hoverHandle === "trimEnd" || dragHandleRef.current === "trimEnd");

      const drawDot = (dx: number, dy: number, color: string, active: boolean) => {
        const r = active ? 4.5 : 3.2;
        ctx.fillStyle = "#0B0E12";
        ctx.beginPath();
        ctx.arc(dx, dy, r + 1.2, 0, Math.PI * 2);
        ctx.fill();
        ctx.fillStyle = color;
        ctx.beginPath();
        ctx.arc(dx, dy, r, 0, Math.PI * 2);
        ctx.fill();
      };

      drawDot(xFi, topPad + 5, "#e0a13e", hoverHandle === "fadeIn" || dragHandleRef.current === "fadeIn");
      drawDot(xFo, topPad + 5, "#e0a13e", hoverHandle === "fadeOut" || dragHandleRef.current === "fadeOut");

      // 5. Graphic ADSR Envelope Overlay (Exp / Lin / Log)
      if (postParams.adsrEnabled) {
        let aN = Math.max(0, Math.min(0.8, postParams.adsrAttackMs / dur));
        let dN = Math.max(0.01, Math.min(0.85, postParams.adsrDecayMs / dur));
        let rN = Math.max(0.01, Math.min(0.85, postParams.adsrReleaseMs / dur));
        const sum = aN + dN + rN;
        if (sum > 0.96) {
          const sc = 0.96 / sum;
          aN *= sc;
          dN *= sc;
          rN *= sc;
        }
        const sust = Math.max(0, Math.min(1, postParams.adsrSustain));
        const xA = xStart + aN * trimW;
        const xD = xStart + (aN + dN) * trimW;
        const xR = xEnd - rN * trimW;
        const yS = botY - sust * plotH;

        ctx.beginPath();
        ctx.moveTo(xStart, botY);
        const segs = 18;
        for (let i = 1; i <= segs; i++) {
          const u = i / segs;
          ctx.lineTo(xStart + u * (xA - xStart), botY - evalAdsrCurve(u, postParams.adsrCurveMode) * plotH);
        }
        for (let i = 1; i <= segs; i++) {
          const u = i / segs;
          const gv = 1 + (sust - 1) * evalAdsrCurve(u, postParams.adsrCurveMode);
          ctx.lineTo(xA + u * (xD - xA), botY - gv * plotH);
        }
        ctx.lineTo(xR, yS);
        for (let i = 1; i <= segs; i++) {
          const u = i / segs;
          const gv = sust * (1 - evalAdsrCurve(u, postParams.adsrCurveMode));
          ctx.lineTo(xR + u * (xEnd - xR), botY - gv * plotH);
        }
        ctx.strokeStyle = "#4ac48c";
        ctx.lineWidth = 1.8;
        ctx.stroke();

        drawDot(xA, topPad + 3, "#4ac48c", hoverHandle === "adsrA" || dragHandleRef.current === "adsrA");
        drawDot(xD, yS, "#4ac48c", hoverHandle === "adsrD" || dragHandleRef.current === "adsrD");
        drawDot(xR, yS, "#4ac48c", hoverHandle === "adsrR" || dragHandleRef.current === "adsrR");
      }
    }

    // Subtle structure readout
    if (pitchDecayMs > 0 || bodyDecayMs > 0 || loopLabel) {
      ctx.font = '8.5px "JetBrains Mono", monospace';
      ctx.textAlign = "left";
      ctx.textBaseline = "top";
      ctx.fillStyle = "rgba(180, 194, 212, 0.45)";
      ctx.fillText(`TR ${Math.round(pitchDecayMs)}ms  ·  PK ${Math.round(subFreqHz)}Hz`, leftPad + 6, topPad + 2);
      if (isLooping && loopLabel) {
        ctx.textAlign = "right";
        ctx.fillStyle = hexToRgba(accentColor, 0.8);
        ctx.fillText(`LOOP ${loopLabel.toUpperCase()}`, leftPad + plotW - 6, topPad + 2);
      }
    }

    // Playhead beam
    if (isPlaying && playProgress >= 0 && playProgress <= 1) {
      const px = Math.round(leftPad + playProgress * plotW) + 0.5;
      ctx.strokeStyle = "#e8eef6";
      ctx.lineWidth = 1.5;
      ctx.beginPath();
      ctx.moveTo(px, topPad);
      ctx.lineTo(px, botY);
      ctx.stroke();
    }

    // Generation sweep progress bar
    if (isGenerating) {
      const barY = height - 2.5;
      ctx.fillStyle = hexToRgba(accentColor, 0.22);
      ctx.fillRect(0, barY, width, 2.5);
      const sw = width * 0.28;
      const sx = sweepPhase * (width + sw) - sw;
      ctx.fillStyle = accentColor;
      ctx.fillRect(sx, barY, sw, 2.5);
    }
  }, [
    waveform,
    spectrum,
    isPlaying,
    isGenerating,
    sweepPhase,
    playProgress,
    accentColor,
    durationMs,
    pitchDecayMs,
    bodyDecayMs,
    subFreqHz,
    loopLabel,
    isLooping,
    postParams,
    hoverHandle,
  ]);

  const cursorClass =
    hoverHandle === "trimStart" || hoverHandle === "trimEnd"
      ? "cursor-ew-resize"
      : hoverHandle === "adsrS"
      ? "cursor-ns-resize"
      : hoverHandle
      ? "cursor-grab"
      : "cursor-crosshair";

  return (
    <div className="hw-crt-bezel p-2">
      {/* Compact calibrated readout strip */}
      <div className="flex flex-wrap items-center justify-between gap-2 px-1 pb-1.5 text-[10px] font-mono tabular-nums text-[var(--hw-text-muted)]">
        <div className="flex items-center gap-2 min-w-0">
          <span className="w-2 h-1.5 shrink-0" style={{ backgroundColor: "var(--hw-accent)" }} aria-hidden="true" />
          <span className="text-[var(--hw-text)] truncate text-[10.5px]">{filename}.{fileExt}</span>
          <span aria-hidden="true" className="opacity-40">|</span>
          <span className="whitespace-nowrap uppercase tracking-[0.06em]">44.1 kHz · {fileExt === "mp3" ? "320k" : "24b"}</span>
        </div>
        <div className="flex items-center gap-3.5 shrink-0 uppercase tracking-[0.06em]">
          <span>DUR <strong className="text-[var(--hw-text)] font-medium">{durationMs} ms</strong></span>
          <span>PK <strong className="text-[var(--hw-text)] font-medium">{peakDb.toFixed(1)} dB</strong></span>
          <span>RMS <strong className="text-[var(--hw-text)] font-medium">{rmsDb.toFixed(1)} dB</strong></span>
          {gainReductionDb > 0.1 && (
            <span style={{ color: "var(--hw-warn)" }}>
              GR <strong>-{gainReductionDb.toFixed(1)} dB</strong>
            </span>
          )}
        </div>
      </div>

      {/* Recessed OLED Waveform + Stereo LED Peak/RMS/GR Meter Bridge */}
      <div className="flex items-stretch gap-2">
        <div className="hw-crt-screen flex-1 min-w-0 overflow-hidden">
          <canvas
            ref={canvasRef}
            onPointerDown={(e) => {
              const h = hitTest(e.clientX, e.clientY);
              if (h) {
                e.preventDefault();
                e.currentTarget.setPointerCapture(e.pointerId);
                dragHandleRef.current = h;
                applyDrag(h, e.clientX, e.clientY, false);
                return;
              }
              onTriggerPlay();
            }}
            onPointerMove={(e) => {
              if (dragHandleRef.current) {
                applyDrag(dragHandleRef.current, e.clientX, e.clientY, false);
                return;
              }
              const h = hitTest(e.clientX, e.clientY);
              setHoverHandle(h);
              onHoverInfo?.(describeHandle(h, postParams));
            }}
            onPointerUp={(e) => {
              if (dragHandleRef.current) {
                const h = dragHandleRef.current;
                applyDrag(h, e.clientX, e.clientY, true);
                dragHandleRef.current = null;
                try {
                  e.currentTarget.releasePointerCapture(e.pointerId);
                } catch {
                  // Ignore
                }
              }
            }}
            onPointerLeave={() => {
              if (!dragHandleRef.current) {
                setHoverHandle(null);
                onHoverInfo?.("");
              }
            }}
            className={`w-full h-[186px] block touch-none ${cursorClass}`}
            aria-label="Oscilloscope interactif avec spectre FFT, Trim, Fades et enveloppe ADSR"
          />
        </div>

        <MeterBridge
          peakDb={peakDb}
          rmsDb={rmsDb}
          gainReductionDb={gainReductionDb}
          isPlaying={isPlaying}
          onHoverInfo={onHoverInfo}
        />
      </div>

      {/* Bottom calibrated time graduation */}
      <div className="flex items-center justify-between pl-[42px] pr-[66px] pt-1 text-[9.5px] font-mono tabular-nums text-[var(--hw-text-muted)] tracking-[0.06em]">
        <span>0 ms</span>
        <span>{Math.round(durationMs * 0.25)} ms</span>
        <span>{Math.round(durationMs * 0.5)} ms</span>
        <span>{Math.round(durationMs * 0.75)} ms</span>
        <span>{durationMs} ms</span>
      </div>
    </div>
  );
};
