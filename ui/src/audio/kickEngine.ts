import type { KickDspParams } from "../types/plugin";
import type { DrumSoundType } from "../types/plugin";

const SAMPLE_RATE = 44100;

export interface RenderedKickResult {
  audioBuffer: AudioBuffer;
  waveform: Float32Array;
  peakDb: number;
  rmsDb: number;
  durationSec: number;
}

/** Local procedural one-shot renderer for the V1 non-kick percussion set. */
export async function renderPercussionOneShot(type: Exclude<DrumSoundType, "kick">, params: KickDspParams): Promise<RenderedKickResult> {
  const durationSec = Math.max(0.15, Math.min(1.2, params.durationMs / 1000));
  const length = Math.floor(durationSec * SAMPLE_RATE);
  const buffer = new AudioBuffer({ length, numberOfChannels: 2, sampleRate: SAMPLE_RATE });
  let seed = Math.round(params.transientToneHz * 19 + params.durationMs * 31 + type.length * 7919);
  const random = () => { seed = (seed * 1664525 + 1013904223) >>> 0; return seed / 0xffffffff * 2 - 1; };
  let phase = 0;
  const mono = new Float32Array(length);
  const baseHz = type === "tom" ? Math.max(65, Math.min(260, params.endFreqHz * 2.2)) : 180;
  for (let i = 0; i < length; i++) {
    const t = i / SAMPLE_RATE;
    const tonal = type === "tom" || type === "snare";
    const tau = type === "openhat" ? 0.24 : type === "hihat" ? 0.055 : type === "snare" ? 0.12 : 0.2;
    const env = Math.exp(-t / tau) * (t < 0.0003 ? t / 0.0003 : 1);
    phase += 2 * Math.PI * (baseHz + (type === "tom" ? 100 * Math.exp(-t / 0.035) : 0)) / SAMPLE_RATE;
    const noise = random();
    const oscillator = Math.sin(phase) * (type === "tom" ? 0.9 : 0.35);
    let sample = tonal ? oscillator + noise * (type === "snare" ? 0.8 : 0.12) : noise;
    // Simple high-pass difference makes hats metallic and removes DC from noise.
    if (type === "hihat" || type === "openhat") sample = (sample - (i > 0 ? mono[i - 1] * 0.88 : 0)) * 0.9;
    mono[i] = sample * env;
  }
  let peak = 0;
  for (const v of mono) peak = Math.max(peak, Math.abs(v));
  const gain = peak > 1e-5 ? 0.955 / peak : 1;
  let squares = 0;
  for (let i = 0; i < length; i++) {
    const fade = i > length - SAMPLE_RATE * 0.008 ? Math.max(0, (length - 1 - i) / (SAMPLE_RATE * 0.008)) : 1;
    mono[i] *= gain * fade;
    squares += mono[i] * mono[i];
  }
  buffer.copyToChannel(mono, 0); buffer.copyToChannel(mono, 1);
  const rms = Math.sqrt(squares / length);
  return { audioBuffer: buffer, waveform: downsampleWaveform(mono, 160), peakDb: -0.4, rmsDb: rms ? 20 * Math.log10(rms) : -60, durationSec };
}

/**
 * Synthesizes a phase-locked, studio-grade ONE-SHOT kick drum AudioBuffer
 * using physical pitch-envelope synthesis + transient click layer + analog drive
 * + OfflineAudioContext mastering EQ/filtering.
 */
export async function renderKickOneShot(params: KickDspParams): Promise<RenderedKickResult> {
  const durationSec = Math.max(0.15, Math.min(1.25, params.durationMs / 1000));
  const totalSamples = Math.floor(durationSec * SAMPLE_RATE);

  const rawBody = new Float32Array(totalSamples);
  const rawClick = new Float32Array(totalSamples);

  const startHz = Math.max(90, Math.min(500, params.startFreqHz));
  const endHz = Math.max(28, Math.min(85, params.endFreqHz));
  const pitchTau = Math.max(0.004, params.pitchDecayMs / 1000 / 3.2);
  const bodyTau = Math.max(0.025, params.bodyDecayMs / 1000 / 2.6);
  const subHarmonic = Math.max(0, Math.min(1, params.subHarmonicBoost));

  // Deterministic pseudo-random generator for reproducible transient texture per parameter set
  let seed = Math.round(params.transientToneHz * 13 + params.startFreqHz * 7 + 101);
  const nextRand = () => {
    seed = (seed * 1664525 + 1013904223) >>> 0;
    return (seed / 0xffffffff) * 2 - 1;
  };

  let phase = 0;

  for (let i = 0; i < totalSamples; i++) {
    const t = i / SAMPLE_RATE;

    // Instantaneous frequency sweep (exponential pitch drop)
    const instFreq = endHz + (startHz - endHz) * Math.exp(-t / pitchTau);
    phase += (2 * Math.PI * instFreq) / SAMPLE_RATE;

    // Body oscillator: pure fundamental sine + subtle phase-aligned 2nd harmonic warmth
    const fundamental = Math.sin(phase);
    const secondHarmonic = Math.sin(phase * 2 + 0.12) * (subHarmonic * 0.26);
    const bodyOsc = fundamental + secondHarmonic;

    // Body amplitude envelope shaped by tailShape
    let ampEnv = 1;
    const progress = t / (params.bodyDecayMs / 1000);
    if (params.tailShape === "tight") {
      ampEnv = Math.exp(-t / (bodyTau * 0.78));
    } else if (params.tailShape === "round") {
      const hold = progress < 0.18 ? 1 : Math.exp(-(t - 0.18 * (params.bodyDecayMs / 1000)) / bodyTau);
      ampEnv = hold;
    } else if (params.tailShape === "boomy") {
      const hold = progress < 0.32 ? 1 : Math.exp(-(t - 0.32 * (params.bodyDecayMs / 1000)) / (bodyTau * 1.25));
      ampEnv = hold;
    } else {
      // gated
      const gateTime = (params.bodyDecayMs / 1000) * 0.92;
      if (t < gateTime) {
        ampEnv = 1 - 0.22 * (t / gateTime);
      } else {
        ampEnv = 0.78 * Math.exp(-(t - gateTime) / 0.008);
      }
    }

    // Ultra-fast 0.4ms attack anti-click ramp
    const attackEnv = t < 0.0004 ? t / 0.0004 : 1;

    // Smooth end-of-sample fade-out (last 10ms) to guarantee zero click in FL Studio
    const fadeOutSec = 0.01;
    const timeRemaining = durationSec - t;
    const endFade = timeRemaining < fadeOutSec ? Math.max(0, timeRemaining / fadeOutSec) : 1;

    rawBody[i] = bodyOsc * ampEnv * attackEnv * endFade;

    // Transient beater/click layer (0 to 16ms)
    if (t < 0.016) {
      const clickEnv = Math.exp(-t / 0.0028);
      const impulse = t < 0.0018 ? Math.sin((t / 0.0018) * Math.PI) * 0.85 : 0;
      const noise = nextRand() * 0.65;
      rawClick[i] = (impulse + noise) * clickEnv;
    }
  }

  // Build OfflineAudioContext DSP chain:
  // [Body] -> [Lowpass/Punch EQ] -> [Mix with Bandpassed Click] -> [Drive Shaper] -> [24Hz HPF] -> [Master LPF] -> [Out]
  const offline = new OfflineAudioContext(2, totalSamples, SAMPLE_RATE);

  const bodyBuf = offline.createBuffer(1, totalSamples, SAMPLE_RATE);
  bodyBuf.copyToChannel(rawBody, 0);
  const bodySrc = offline.createBufferSource();
  bodySrc.buffer = bodyBuf;

  const clickBuf = offline.createBuffer(1, totalSamples, SAMPLE_RATE);
  clickBuf.copyToChannel(rawClick, 0);
  const clickSrc = offline.createBufferSource();
  clickSrc.buffer = clickBuf;

  // Bandpass filter for transient click character
  const clickFilter = offline.createBiquadFilter();
  clickFilter.type = "bandpass";
  clickFilter.frequency.value = Math.max(800, Math.min(7000, params.transientToneHz));
  clickFilter.Q.value = 1.1;

  const clickGainNode = offline.createGain();
  clickGainNode.gain.value = Math.max(0, Math.min(1, params.transientClickGain)) * 0.75;

  // Mid-punch peaking EQ at 105 Hz
  const punchEq = offline.createBiquadFilter();
  punchEq.type = "peaking";
  punchEq.frequency.value = 105;
  punchEq.Q.value = 1.35;
  punchEq.gain.value = Math.max(0, Math.min(9, params.punchBoostDb));

  // Analog/digital saturation waveshaper
  const shaper = offline.createWaveShaper();
  const drive = Math.max(0, Math.min(1, params.driveAmount));
  shaper.curve = createSaturationCurve(drive);
  shaper.oversample = "4x";

  // Sub-rumble DC blocker highpass at 24Hz
  const dcHpf = offline.createBiquadFilter();
  dcHpf.type = "highpass";
  dcHpf.frequency.value = 24;
  dcHpf.Q.value = 0.707;

  // Master tone lowpass filter
  const masterLpf = offline.createBiquadFilter();
  masterLpf.type = "lowpass";
  masterLpf.frequency.value = Math.max(400, Math.min(18000, params.lowpassCutoffHz));
  masterLpf.Q.value = 0.85;

  bodySrc.connect(punchEq);
  punchEq.connect(shaper);

  clickSrc.connect(clickFilter);
  clickFilter.connect(clickGainNode);
  clickGainNode.connect(shaper);

  shaper.connect(dcHpf);
  dcHpf.connect(masterLpf);
  masterLpf.connect(offline.destination);

  bodySrc.start(0);
  clickSrc.start(0);

  const rendered = await offline.startRendering();

  // Normalize to -0.4 dBFS (~0.955 peak) and enforce crisp zero-crossing end fade
  const left = rendered.getChannelData(0);
  const right = rendered.getChannelData(1);

  let maxAbs = 0;
  for (let i = 0; i < rendered.length; i++) {
    const a = Math.abs(left[i]);
    if (a > maxAbs) maxAbs = a;
  }

  const targetPeak = 0.955; // -0.4 dBFS
  const normGain = maxAbs > 0.0001 ? targetPeak / maxAbs : 1;
  const fadeSamples = Math.min(Math.floor(0.008 * SAMPLE_RATE), rendered.length);

  let sumSquares = 0;
  let finalPeak = 0;

  for (let i = 0; i < rendered.length; i++) {
    const distFromEnd = rendered.length - 1 - i;
    const tailScale = distFromEnd < fadeSamples ? distFromEnd / fadeSamples : 1;
    const sample = left[i] * normGain * tailScale;
    left[i] = sample;
    right[i] = sample;

    const abs = Math.abs(sample);
    if (abs > finalPeak) finalPeak = abs;
    sumSquares += sample * sample;
  }

  const rms = Math.sqrt(sumSquares / Math.max(1, rendered.length));
  const peakDb = finalPeak > 0 ? Number((20 * Math.log10(finalPeak)).toFixed(1)) : -60;
  const rmsDb = rms > 0 ? Number((20 * Math.log10(rms)).toFixed(1)) : -60;

  const waveform = downsampleWaveform(left, 160);

  return {
    audioBuffer: rendered,
    waveform,
    peakDb,
    rmsDb,
    durationSec,
  };
}

function createSaturationCurve(driveAmount: number): Float32Array<ArrayBuffer> {
  const n = 2048;
  const buffer = new ArrayBuffer(n * 4);
  const curve = new Float32Array(buffer);
  const drive = 1 + driveAmount * 6.5;
  const asymBias = driveAmount * 0.08;

  for (let i = 0; i < n; i++) {
    const x = (i * 2) / n - 1;
    if (driveAmount <= 0.02) {
      curve[i] = x;
    } else {
      const shaped = Math.tanh((x + asymBias) * drive) - Math.tanh(asymBias * drive);
      const norm = Math.tanh(drive);
      curve[i] = shaped / Math.max(0.1, norm);
    }
  }
  return curve;
}

function downsampleWaveform(samples: Float32Array, bins: number): Float32Array {
  const out = new Float32Array(bins);
  const step = Math.max(1, Math.floor(samples.length / bins));
  for (let b = 0; b < bins; b++) {
    const start = b * step;
    const end = Math.min(samples.length, start + step);
    let peak = 0;
    for (let i = start; i < end; i++) {
      const abs = Math.abs(samples[i]);
      if (abs > peak) peak = abs;
    }
    out[b] = peak;
  }
  return out;
}

let sharedCtx: AudioContext | null = null;

export function getPlaybackAudioContext(): AudioContext {
  if (!sharedCtx || sharedCtx.state === "closed") {
    sharedCtx = new AudioContext({ sampleRate: SAMPLE_RATE });
  }
  if (sharedCtx.state === "suspended") {
    void sharedCtx.resume();
  }
  return sharedCtx;
}

export function playAudioBuffer(buffer: AudioBuffer, gain = 0.92): AudioBufferSourceNode {
  const ctx = getPlaybackAudioContext();
  const src = ctx.createBufferSource();
  src.buffer = buffer;

  const gainNode = ctx.createGain();
  gainNode.gain.value = gain;

  src.connect(gainNode);
  gainNode.connect(ctx.destination);
  src.start(0);
  return src;
}
