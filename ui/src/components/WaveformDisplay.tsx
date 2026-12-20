import React, { useEffect, useRef } from "react";

interface WaveformDisplayProps {
  waveform: Float32Array | null;
  durationMs: number;
  peakDb: number;
  rmsDb: number;
  isPlaying: boolean;
  playProgress: number; // 0..1
  filename: string;
  accentColor?: string;
  onTriggerPlay: () => void;
}

const DB_MARKERS: { label: string; db: number }[] = [
  { label: "0 dB", db: 0 },
  { label: "-6 dB", db: -6 },
  { label: "-12 dB", db: -12 },
  { label: "-24 dB", db: -24 },
];

function hexToRgba(hex: string, alpha: number): string {
  const clean = hex.replace("#", "");
  if (clean.length !== 6) return `rgba(92, 184, 255, ${alpha})`;
  const r = Number.parseInt(clean.slice(0, 2), 16);
  const g = Number.parseInt(clean.slice(2, 4), 16);
  const b = Number.parseInt(clean.slice(4, 6), 16);
  if (Number.isNaN(r) || Number.isNaN(g) || Number.isNaN(b)) return `rgba(92, 184, 255, ${alpha})`;
  return `rgba(${r}, ${g}, ${b}, ${alpha})`;
}

export const WaveformDisplay: React.FC<WaveformDisplayProps> = ({
  waveform,
  durationMs,
  peakDb,
  rmsDb,
  isPlaying,
  playProgress,
  filename,
  accentColor = "#5CB8FF",
  onTriggerPlay,
}) => {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const ctx = canvas.getContext("2d");
    if (!ctx) return;

    const dpr = window.devicePixelRatio || 1;
    const rect = canvas.getBoundingClientRect();
    const width = Math.max(300, Math.floor(rect.width));
    const height = Math.max(120, Math.floor(rect.height));

    if (canvas.width !== width * dpr || canvas.height !== height * dpr) {
      canvas.width = width * dpr;
      canvas.height = height * dpr;
    }

    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    // Matte tinted scope background (zero pure black)
    ctx.fillStyle = "#0E1116";
    ctx.fillRect(0, 0, width, height);

    const midY = height / 2;
    const maxAmp = height * 0.44;
    const leftPad = 42;
    const plotW = Math.max(100, width - leftPad - 6);

    // Hairline vertical time divisions (10 segments)
    ctx.strokeStyle = "rgba(133, 146, 163, 0.12)";
    ctx.lineWidth = 1;
    for (let i = 0; i <= 10; i++) {
      const x = Math.round(leftPad + (plotW / 10) * i) + 0.5;
      ctx.beginPath();
      ctx.moveTo(x, 0);
      ctx.lineTo(x, height);
      ctx.stroke();
    }

    // Calibrated dB amplitude grid lines (0dB, -6dB, -12dB, -24dB)
    ctx.font = '10px "JetBrains Mono", monospace';
    ctx.textBaseline = "middle";
    ctx.textAlign = "right";
    for (const marker of DB_MARKERS) {
      const lin = Math.pow(10, marker.db / 20);
      const yTop = Math.round(midY - lin * maxAmp) + 0.5;
      const yBot = Math.round(midY + lin * maxAmp) + 0.5;

      ctx.strokeStyle =
        marker.db === 0
          ? hexToRgba(accentColor, 0.26)
          : "rgba(133, 146, 163, 0.14)";
      ctx.beginPath();
      ctx.moveTo(leftPad, yTop);
      ctx.lineTo(width, yTop);
      ctx.moveTo(leftPad, yBot);
      ctx.lineTo(width, yBot);
      ctx.stroke();

      ctx.fillStyle = "rgba(220, 228, 238, 0.52)";
      ctx.fillText(marker.label, leftPad - 6, yTop);
    }

    // Center 0-crossing axis with precision ticks
    ctx.strokeStyle = hexToRgba(accentColor, 0.3);
    ctx.beginPath();
    ctx.moveTo(leftPad, Math.round(midY) + 0.5);
    ctx.lineTo(width, Math.round(midY) + 0.5);
    ctx.stroke();

    for (let t = 1; t < 40; t++) {
      const tx = Math.round(leftPad + (plotW / 40) * t) + 0.5;
      const tickH = t % 4 === 0 ? 4 : 2;
      ctx.beginPath();
      ctx.moveTo(tx, midY - tickH);
      ctx.lineTo(tx, midY + tickH);
      ctx.stroke();
    }

    if (!waveform || waveform.length === 0) {
      return;
    }

    const binCount = waveform.length;
    const stepX = plotW / Math.max(1, binCount - 1);

    // Subtle crisp envelope fill (zero diffuse blur)
    ctx.fillStyle = hexToRgba(accentColor, 0.12);
    ctx.beginPath();
    ctx.moveTo(leftPad, midY);
    for (let i = 0; i < binCount; i++) {
      const x = leftPad + i * stepX;
      ctx.lineTo(x, midY - waveform[i] * maxAmp);
    }
    for (let i = binCount - 1; i >= 0; i--) {
      const x = leftPad + i * stepX;
      ctx.lineTo(x, midY + waveform[i] * maxAmp);
    }
    ctx.closePath();
    ctx.fill();

    // Inner transient density bars
    ctx.fillStyle = hexToRgba(accentColor, 0.22);
    for (let i = 0; i < binCount; i++) {
      const x = leftPad + i * stepX;
      const h = Math.max(1, waveform[i] * maxAmp * 2);
      ctx.fillRect(x, midY - h / 2, Math.max(1, stepX * 0.5), h);
    }

    // Crisp vector envelope trace (top & bottom, zero neon halo)
    const drawTrace = (sign: 1 | -1) => {
      ctx.beginPath();
      for (let i = 0; i < binCount; i++) {
        const x = leftPad + i * stepX;
        const y = midY + sign * waveform[i] * maxAmp;
        if (i === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      }
      ctx.strokeStyle = accentColor;
      ctx.lineWidth = 1.4;
      ctx.lineJoin = "round";
      ctx.stroke();
    };

    drawTrace(-1);
    drawTrace(1);

    // Crisp playhead cursor beam
    if (isPlaying && playProgress >= 0 && playProgress <= 1) {
      const px = Math.round(leftPad + playProgress * plotW) + 0.5;
      ctx.strokeStyle = "#DCE4EE";
      ctx.lineWidth = 1.5;
      ctx.beginPath();
      ctx.moveTo(px, 0);
      ctx.lineTo(px, height);
      ctx.stroke();
    }
  }, [waveform, isPlaying, playProgress, accentColor]);

  return (
    <div className="hw-crt-bezel p-2.5">
      {/* Top silkscreen readout strip */}
      <div className="flex flex-wrap items-center justify-between gap-2 px-1 pb-2 text-[10px] font-mono tabular-nums text-[#8592A3]">
        <div className="flex items-center gap-2 min-w-0">
          <span
            className="w-2 h-1.5 rounded-[1px] shrink-0"
            style={{ backgroundColor: "var(--hw-accent)" }}
            aria-hidden="true"
          />
          <span className="text-[#DCE4EE] truncate tracking-normal normal-case text-[11px]">{filename}.mp3</span>
          <span aria-hidden="true" className="text-[#3A4556]">·</span>
          <span className="whitespace-nowrap uppercase tracking-[0.08em]">44.1 kHz / 320 kbps</span>
          <span aria-hidden="true" className="text-[#3A4556]">·</span>
          <span className="whitespace-nowrap uppercase tracking-[0.08em]" style={{ color: "var(--hw-accent)" }}>Scope</span>
        </div>
        <div className="flex items-center gap-4 shrink-0 uppercase tracking-[0.08em]">
          <span>
            Dur <strong className="text-[#DCE4EE] font-medium tabular-nums">{durationMs} ms</strong>
          </span>
          <span>
            Peak <strong className="text-[#DCE4EE] font-medium tabular-nums">{peakDb.toFixed(1)} dB</strong>
          </span>
          <span>
            RMS <strong className="text-[#DCE4EE] font-medium tabular-nums">{rmsDb.toFixed(1)} dB</strong>
          </span>
        </div>
      </div>

      {/* Inset waveform scope display */}
      <div className="hw-crt-screen overflow-hidden">
        <button
          type="button"
          onClick={onTriggerPlay}
          title="Cliquer pour auditionner le one-shot"
          className="block w-full text-left focus-visible:outline-2 focus-visible:outline-[var(--hw-accent)] focus-visible:outline-offset-[-2px] cursor-pointer"
        >
          <canvas
            ref={canvasRef}
            className="w-full h-36 block"
            aria-label="Oscilloscope de la forme d'onde générée"
          />
        </button>
      </div>

      {/* Bottom calibrated time-base graduation */}
      <div className="flex items-center justify-between pl-[42px] pr-1 pt-1.5 text-[10px] font-mono tabular-nums text-[#8592A3] tracking-[0.06em]">
        <span>0 ms</span>
        <span>{Math.round(durationMs * 0.25)} ms</span>
        <span>{Math.round(durationMs * 0.5)} ms</span>
        <span>{Math.round(durationMs * 0.75)} ms</span>
        <span>{durationMs} ms</span>
      </div>
    </div>
  );
};
