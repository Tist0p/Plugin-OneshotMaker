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

    // Deep phosphor CRT glass gradient (Crotech 3132 / Tektronix 567 inspired)
    const bgGrad = ctx.createRadialGradient(
      width * 0.5,
      height * 0.5,
      10,
      width * 0.5,
      height * 0.5,
      Math.max(width, height) * 0.65
    );
    bgGrad.addColorStop(0, "#0b1a24");
    bgGrad.addColorStop(0.58, "#071018");
    bgGrad.addColorStop(1, "#04080d");
    ctx.fillStyle = bgGrad;
    ctx.fillRect(0, 0, width, height);

    const midY = height / 2;

    // Fine CRT graticule grid
    ctx.strokeStyle = "rgba(126, 232, 255, 0.085)";
    ctx.lineWidth = 1;
    const vLines = 10;
    for (let i = 1; i < vLines; i++) {
      const x = Math.round((width / vLines) * i) + 0.5;
      ctx.beginPath();
      ctx.moveTo(x, 0);
      ctx.lineTo(x, height);
      ctx.stroke();
    }

    const hLines = 6;
    for (let j = 1; j < hLines; j++) {
      const y = Math.round((height / hLines) * j) + 0.5;
      ctx.beginPath();
      ctx.moveTo(0, y);
      ctx.lineTo(width, y);
      ctx.stroke();
    }

    // Center axis with fine Tektronix-style subdivision ticks
    ctx.strokeStyle = "rgba(126, 232, 255, 0.22)";
    ctx.beginPath();
    ctx.moveTo(0, Math.round(midY) + 0.5);
    ctx.lineTo(width, Math.round(midY) + 0.5);
    ctx.stroke();

    const subTicks = 50;
    ctx.strokeStyle = "rgba(126, 232, 255, 0.2)";
    for (let t = 1; t < subTicks; t++) {
      const tx = Math.round((width / subTicks) * t) + 0.5;
      const tickH = t % 5 === 0 ? 4 : 2;
      ctx.beginPath();
      ctx.moveTo(tx, midY - tickH);
      ctx.lineTo(tx, midY + tickH);
      ctx.stroke();
    }

    if (!waveform || waveform.length === 0) {
      return;
    }

    const maxAmp = height * 0.42;
    const binCount = waveform.length;
    const stepX = width / Math.max(1, binCount - 1);

    // Subtle phosphor envelope bloom fill
    ctx.fillStyle = "rgba(126, 232, 255, 0.10)";
    ctx.beginPath();
    ctx.moveTo(0, midY);
    for (let i = 0; i < binCount; i++) {
      const x = i * stepX;
      ctx.lineTo(x, midY - waveform[i] * maxAmp);
    }
    for (let i = binCount - 1; i >= 0; i--) {
      const x = i * stepX;
      ctx.lineTo(x, midY + waveform[i] * maxAmp);
    }
    ctx.closePath();
    ctx.fill();

    // Inner precision vertical bars (faint) for transient density legibility
    ctx.fillStyle = "rgba(126, 232, 255, 0.22)";
    for (let i = 0; i < binCount; i++) {
      const x = i * stepX;
      const h = Math.max(1.2, waveform[i] * maxAmp * 2);
      ctx.fillRect(x, midY - h / 2, Math.max(1, stepX * 0.55), h);
    }

    // Glowing dual-pass CRT phosphor contour trace (top & bottom envelope)
    const drawTrace = (sign: 1 | -1) => {
      ctx.beginPath();
      for (let i = 0; i < binCount; i++) {
        const x = i * stepX;
        const y = midY + sign * waveform[i] * maxAmp;
        if (i === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      }

      // Outer phosphor halo
      ctx.save();
      ctx.strokeStyle = "rgba(95, 224, 255, 0.45)";
      ctx.lineWidth = 4.2;
      ctx.shadowColor = "#7EE8FF";
      ctx.shadowBlur = 12;
      ctx.lineJoin = "round";
      ctx.stroke();

      // Hot pale-neon electron beam core
      ctx.strokeStyle = "#CFF8FF";
      ctx.lineWidth = 1.65;
      ctx.shadowColor = "#7EE8FF";
      ctx.shadowBlur = 5;
      ctx.stroke();
      ctx.restore();
    };

    drawTrace(-1);
    drawTrace(1);

    // Triggered playhead cursor beam
    if (isPlaying && playProgress >= 0 && playProgress <= 1) {
      const px = Math.round(playProgress * width) + 0.5;
      ctx.save();
      ctx.strokeStyle = "#FFFFFF";
      ctx.lineWidth = 1.5;
      ctx.shadowColor = "#7EE8FF";
      ctx.shadowBlur = 10;
      ctx.beginPath();
      ctx.moveTo(px, 0);
      ctx.lineTo(px, height);
      ctx.stroke();
      ctx.restore();
    }
  }, [waveform, isPlaying, playProgress]);

  return (
    <div className="hw-crt-bezel p-3 relative">
      {/* Four corner chassis mounting screws */}
      <span className="hw-screw absolute top-2 left-2" aria-hidden="true" />
      <span className="hw-screw absolute top-2 right-2" aria-hidden="true" />
      <span className="hw-screw absolute bottom-2 left-2" aria-hidden="true" />
      <span className="hw-screw absolute bottom-2 right-2" aria-hidden="true" />

      {/* Top silkscreen readout strip */}
      <div className="flex flex-wrap items-center justify-between gap-2 px-5 pb-2 text-[11px] font-mono text-[#7F8A99]">
        <div className="flex items-center gap-2.5 min-w-0">
          <span
            className="w-2.5 h-1.5 rounded-[1px] bg-[#B8F5FF] shrink-0"
            style={{ boxShadow: "0 0 6px #7EE8FF" }}
            aria-hidden="true"
          />
          <span className="text-[#DCE2EA] truncate">{filename}.mp3</span>
          <span aria-hidden="true" className="text-[#3C4656]">·</span>
          <span className="whitespace-nowrap">44.1 kHz / 320 kbps</span>
          <span aria-hidden="true" className="text-[#3C4656]">·</span>
          <span className="whitespace-nowrap text-[#7EE8FF]">CRT SCOPE</span>
        </div>
        <div className="flex items-center gap-4 shrink-0">
          <span>
            DUR <strong className="text-[#B8F5FF] font-medium">{durationMs} ms</strong>
          </span>
          <span>
            PEAK <strong className="text-[#B8F5FF] font-medium">{peakDb} dB</strong>
          </span>
          <span>
            RMS <strong className="text-[#B8F5FF] font-medium">{rmsDb} dB</strong>
          </span>
        </div>
      </div>

      {/* Inset glass CRT display */}
      <div className="hw-crt-screen overflow-hidden mx-3">
        <button
          type="button"
          onClick={onTriggerPlay}
          title="Cliquer pour auditionner le one-shot"
          className="block w-full text-left focus-visible:outline-2 focus-visible:outline-[#7EE8FF] focus-visible:outline-offset-[-2px] cursor-pointer"
        >
          <canvas
            ref={canvasRef}
            className="w-full h-44 block"
            aria-label="Oscilloscope CRT de la forme d'onde générée"
          />
        </button>
      </div>

      {/* Bottom calibrated time-base graduation */}
      <div className="flex items-center justify-between px-5 pt-2 text-[10px] font-mono text-[#6F7E93] tracking-wider">
        <span>0 ms</span>
        <span>{Math.round(durationMs * 0.25)} ms</span>
        <span>{Math.round(durationMs * 0.5)} ms</span>
        <span>{Math.round(durationMs * 0.75)} ms</span>
        <span>{durationMs} ms</span>
      </div>
    </div>
  );
};
