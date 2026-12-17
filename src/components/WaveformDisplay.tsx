import React, { useEffect, useRef } from "react";

interface WaveformDisplayProps {
  waveform: Float32Array | null;
  durationMs: number;
  peakDb: number;
  rmsDb: number;
  isPlaying: boolean;
  playProgress: number; // 0..1
  filename: string;
  onTriggerPlay: () => void;
}

export const WaveformDisplay: React.FC<WaveformDisplayProps> = ({
  waveform,
  durationMs,
  peakDb,
  rmsDb,
  isPlaying,
  playProgress,
  filename,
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
    const height = Math.max(140, Math.floor(rect.height));

    if (canvas.width !== width * dpr || canvas.height !== height * dpr) {
      canvas.width = width * dpr;
      canvas.height = height * dpr;
    }

    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    // Deep OLED background
    ctx.fillStyle = "#0B0D10";
    ctx.fillRect(0, 0, width, height);

    const midY = height / 2;

    // Subtle precision grid
    ctx.strokeStyle = "rgba(255, 255, 255, 0.05)";
    ctx.lineWidth = 1;
    const vLines = 8;
    for (let i = 1; i < vLines; i++) {
      const x = Math.round((width / vLines) * i) + 0.5;
      ctx.beginPath();
      ctx.moveTo(x, 0);
      ctx.lineTo(x, height);
      ctx.stroke();
    }

    const hLines = 4;
    for (let j = 1; j < hLines; j++) {
      const y = Math.round((height / hLines) * j) + 0.5;
      ctx.beginPath();
      ctx.moveTo(0, y);
      ctx.lineTo(width, y);
      ctx.stroke();
    }

    // Center 0 dB crossing line
    ctx.strokeStyle = "rgba(255, 255, 255, 0.12)";
    ctx.beginPath();
    ctx.moveTo(0, Math.round(midY) + 0.5);
    ctx.lineTo(width, Math.round(midY) + 0.5);
    ctx.stroke();

    if (!waveform || waveform.length === 0) {
      return;
    }

    const maxAmp = height * 0.43;
    const binCount = waveform.length;
    const barWidth = width / binCount;

    // Filled envelope area
    ctx.fillStyle = "rgba(255, 140, 36, 0.16)";
    ctx.beginPath();
    ctx.moveTo(0, midY);
    for (let i = 0; i < binCount; i++) {
      const x = i * barWidth;
      const y = midY - waveform[i] * maxAmp;
      ctx.lineTo(x, y);
    }
    for (let i = binCount - 1; i >= 0; i--) {
      const x = i * barWidth;
      const y = midY + waveform[i] * maxAmp;
      ctx.lineTo(x, y);
    }
    ctx.closePath();
    ctx.fill();

    // Crisp waveform outline bars
    ctx.fillStyle = "#FF8C24";
    for (let i = 0; i < binCount; i++) {
      const x = i * barWidth;
      const h = Math.max(1.5, waveform[i] * maxAmp * 2);
      const w = Math.max(1.2, barWidth - 1);
      ctx.fillRect(x, midY - h / 2, w, h);
    }

    // Playhead cursor during audition
    if (isPlaying && playProgress >= 0 && playProgress <= 1) {
      const px = Math.round(playProgress * width) + 0.5;
      ctx.strokeStyle = "#F8FAFC";
      ctx.lineWidth = 1.5;
      ctx.beginPath();
      ctx.moveTo(px, 0);
      ctx.lineTo(px, height);
      ctx.stroke();
    }
  }, [waveform, isPlaying, playProgress]);

  return (
    <div className="bg-[#0B0D10] border border-white/10 rounded-lg overflow-hidden">
      <div className="flex items-center justify-between px-4 py-2.5 border-b border-white/[0.07] bg-[#111419]">
        <div className="flex items-center gap-3 text-xs text-[#9AA3B2] min-w-0">
          <span className="font-mono text-[#E6E9EF] truncate">{filename}.mp3</span>
          <span aria-hidden="true">·</span>
          <span className="font-mono whitespace-nowrap">44.1 kHz / 320 kbps</span>
          <span aria-hidden="true">·</span>
          <span className="font-mono whitespace-nowrap">One-Shot</span>
        </div>
        <div className="flex items-center gap-4 text-xs font-mono text-[#9AA3B2] shrink-0">
          <span>
            Durée <strong className="text-[#E6E9EF] font-medium">{durationMs} ms</strong>
          </span>
          <span>
            Peak <strong className="text-[#E6E9EF] font-medium">{peakDb} dB</strong>
          </span>
          <span>
            RMS <strong className="text-[#E6E9EF] font-medium">{rmsDb} dB</strong>
          </span>
        </div>
      </div>

      <button
        type="button"
        onClick={onTriggerPlay}
        title="Cliquer pour auditionner le one-shot"
        className="block w-full text-left focus-visible:outline-2 focus-visible:outline-[#FF8C24] focus-visible:outline-offset-[-2px] cursor-pointer"
      >
        <canvas
          ref={canvasRef}
          className="w-full h-44 block"
          aria-label="Oscilloscope de la forme d'onde du kick généré"
        />
      </button>

      <div className="flex items-center justify-between px-4 py-1.5 border-t border-white/[0.07] bg-[#0F1216] text-[11px] font-mono text-[#737C8C]">
        <span>0 ms</span>
        <span>{Math.round(durationMs * 0.25)} ms</span>
        <span>{Math.round(durationMs * 0.5)} ms</span>
        <span>{Math.round(durationMs * 0.75)} ms</span>
        <span>{durationMs} ms</span>
      </div>
    </div>
  );
};
