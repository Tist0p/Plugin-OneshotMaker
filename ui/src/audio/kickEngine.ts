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

/** Local procedural one-shot renderer for the V1 non-kick percussion set (Snare, Hi-Hat, OpenHat, Tom). */
export async function renderPercussionOneShot(
  type: Exclude<DrumSoundType, "kick">,
  params: KickDspParams
): Promise<RenderedKickResult> {
  const durationSec = Math.max(0.15, Math.min(1.25, params.durationMs / 1000));
  const length = Math.floor(durationSec * SAMPLE_RATE);

  let seed = Math.round(params.transientToneHz * 19 + params.durationMs * 31 + type.length * 7919);
  const nextRand = () => {
    seed = (seed * 1664525 + 1013904223) >>> 0;
    return (seed / 0xffffffff) * 2 - 1;
  };

  const bodySec = Math.max(0.06, Math.min(1.15, params.bodyDecayMs / 1000));
  const clickGain = Math.max(0, Math.min(1, params.transientClickGain));
  const harmLevel = Math.max(0, Math.min(1, params.subHarmonicBoost));
  const drive = Math.max(0, Math.min(1, params.driveAmount));
  const shapeFactor =
    params.tailShape === "tight" ? 0.74 : params.tailShape === "round" ? 1.1 : params.tailShape === "boomy" ? 1.32 : 1.0;

  const offline = new OfflineAudioContext(2, length, SAMPLE_RATE);

  if (type === "snare") {
    const rawShell = new Float32Array(length);
    const rawWires = new Float32Array(length);
    const shellHz = Math.max(110, Math.min(330, params.startFreqHz * 0.72));
    const pitchTau = Math.max(0.004, Math.min(0.08, params.pitchDecayMs / 1000));
    const wireTau = Math.max(0.032, Math.min(0.55, bodySec * (0.32 + clickGain * 0.56) * shapeFactor));

    let phase = 0;
    for (let i = 0; i < length; i++) {
      const t = i / SAMPLE_RATE;
      const shellEnv = Math.exp(-t / (bodySec * 0.52 * shapeFactor));
      let wireEnv = Math.exp(-t / wireTau);
      if (params.tailShape === "gated" && t > bodySec * 0.72) {
        wireEnv *= Math.exp(-(t - bodySec * 0.72) / 0.006);
      }
      const attackSec = 0.0015 + (0.00008 - 0.0015) * clickGain;
      const attack = t < attackSec ? t / attackSec : 1;

      const pitch = shellHz + 0.34 * shellHz * Math.exp(-t / pitchTau);
      phase += (2 * Math.PI * pitch) / SAMPLE_RATE;
      rawShell[i] = Math.sin(phase) * shellEnv * attack;
      rawWires[i] = nextRand() * wireEnv * attack;
    }

    const shellBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    shellBuf.copyToChannel(rawShell, 0);
    const shellSrc = offline.createBufferSource();
    shellSrc.buffer = shellBuf;

    const wiresBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    wiresBuf.copyToChannel(rawWires, 0);
    const wiresSrc = offline.createBufferSource();
    wiresSrc.buffer = wiresBuf;

    const shellBp = offline.createBiquadFilter();
    shellBp.type = "bandpass";
    shellBp.frequency.value = shellHz;
    shellBp.Q.value = 0.75;

    const shellGain = offline.createGain();
    const punchGain = Math.pow(10, Math.max(0, Math.min(9, params.punchBoostDb)) / 20);
    shellGain.gain.value = (0.045 + harmLevel * 0.25) * punchGain;

    const wireHp = offline.createBiquadFilter();
    wireHp.type = "highpass";
    wireHp.frequency.value = Math.max(1800, Math.min(10500, 1800 + params.transientToneHz * 1.15));
    wireHp.Q.value = 0.707;

    const wireGain = offline.createGain();
    wireGain.gain.value = Math.max(0.08, Math.min(1.4, clickGain * 1.35));

    const shaper = offline.createWaveShaper();
    shaper.curve = createSaturationCurve(drive);
    shaper.oversample = "4x";

    const dcHpf = offline.createBiquadFilter();
    dcHpf.type = "highpass";
    dcHpf.frequency.value = 28;

    const masterLpf = offline.createBiquadFilter();
    masterLpf.type = "lowpass";
    masterLpf.frequency.value = Math.max(1200, Math.min(18000, params.lowpassCutoffHz));
    masterLpf.Q.value = 0.707;

    shellSrc.connect(shellBp);
    shellBp.connect(shellGain);
    shellGain.connect(shaper);

    wiresSrc.connect(wireHp);
    wireHp.connect(wireGain);
    wireGain.connect(shaper);

    shaper.connect(dcHpf);
    dcHpf.connect(masterLpf);
    masterLpf.connect(offline.destination);

    shellSrc.start(0);
    wiresSrc.start(0);
  } else if (type === "hihat" || type === "openhat") {
    const isOpen = type === "openhat";
    const rawMetal = new Float32Array(length);
    const ratios = [1.0, 1.4827, 1.8003, 2.546, 2.6303, 3.8967];
    const baseMetalHz = 215 + Math.max(650, Math.min(6500, params.transientToneHz)) * 0.048;
    const phases = new Float64Array(6);
    const pitchTau = Math.max(0.004, Math.min(0.06, params.pitchDecayMs / 1000));
    const baseTau = isOpen
      ? Math.max(0.085, Math.min(0.72, bodySec * 0.62 * shapeFactor))
      : Math.max(0.018, Math.min(0.16, bodySec * 0.24 * shapeFactor));
    const metalMix = 0.42 + harmLevel * 0.35;
    const noiseMix = 0.58 + clickGain * 0.38;

    for (let i = 0; i < length; i++) {
      const t = i / SAMPLE_RATE;
      const pitchBend = 1 + 0.08 * Math.exp(-t / pitchTau);
      let metalSum = 0;
      for (let k = 0; k < ratios.length; k++) {
        phases[k] += (2 * Math.PI * baseMetalHz * ratios[k] * pitchBend) / SAMPLE_RATE;
        metalSum += Math.sin(phases[k]) >= 0 ? 1 : -1;
      }
      metalSum /= ratios.length;

      let env = Math.exp(-t / baseTau);
      if (params.tailShape === "gated") {
        const gateAt = isOpen ? bodySec * 0.68 : Math.min(0.095, bodySec * 0.35);
        if (t > gateAt) env *= Math.exp(-(t - gateAt) / (isOpen ? 0.007 : 0.004));
      }
      const attack = t < 0.00018 ? t / 0.00018 : 1;
      const white = nextRand();
      const clickSpike = t < 0.006 ? clickGain * 0.45 * Math.exp(-t / 0.0014) * white : 0;
      rawMetal[i] = (metalMix * metalSum + noiseMix * white + clickSpike) * env * attack;
    }

    const metalBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    metalBuf.copyToChannel(rawMetal, 0);
    const metalSrc = offline.createBufferSource();
    metalSrc.buffer = metalBuf;

    const hpf1 = offline.createBiquadFilter();
    hpf1.type = "highpass";
    hpf1.frequency.value = Math.max(2600, Math.min(9500, 2200 + params.transientToneHz * 0.92));
    hpf1.Q.value = 0.707;

    const metalPeak = offline.createBiquadFilter();
    metalPeak.type = "peaking";
    metalPeak.frequency.value = Math.max(3800, Math.min(12500, 3200 + params.transientToneHz * 1.15));
    metalPeak.Q.value = 1.2;
    metalPeak.gain.value = 3.5;

    const shaper = offline.createWaveShaper();
    shaper.curve = createSaturationCurve(drive * 0.75);
    shaper.oversample = "4x";

    const masterLpf = offline.createBiquadFilter();
    masterLpf.type = "lowpass";
    masterLpf.frequency.value = Math.max(2600, Math.min(18000, params.lowpassCutoffHz));
    masterLpf.Q.value = 0.707;

    metalSrc.connect(hpf1);
    hpf1.connect(metalPeak);
    metalPeak.connect(shaper);
    shaper.connect(masterLpf);
    masterLpf.connect(offline.destination);
    metalSrc.start(0);
  } else {
    // Tuned Tom
    const rawBody = new Float32Array(length);
    const rawStick = new Float32Array(length);
    const tomEndHz = Math.max(64, Math.min(175, params.endFreqHz * 2.0));
    const tomStartHz = Math.max(tomEndHz * 1.45, Math.max(110, Math.min(420, params.startFreqHz * 0.85)));
    const pitchTau = Math.max(0.008, params.pitchDecayMs / 1000 / 2.6);
    const bodyTau = Math.max(0.04, bodySec / 2.5);

    let phase = 0;
    for (let i = 0; i < length; i++) {
      const t = i / SAMPLE_RATE;
      const instHz = tomEndHz + (tomStartHz - tomEndHz) * Math.exp(-t / pitchTau);
      phase += (2 * Math.PI * instHz) / SAMPLE_RATE;

      const osc =
        Math.sin(phase) +
        Math.sin(phase * 1.58 + 0.2) * (0.14 + harmLevel * 0.22) * Math.exp(-t / (bodyTau * 0.55)) +
        Math.sin(phase * 2.0) * (harmLevel * 0.2) * Math.exp(-t / (bodyTau * 0.75));

      let env = 1;
      const progress = t / bodySec;
      if (params.tailShape === "tight") {
        env = Math.exp(-t / (bodyTau * 0.75));
      } else if (params.tailShape === "round") {
        env = progress < 0.16 ? 1 : Math.exp(-(t - 0.16 * bodySec) / bodyTau);
      } else if (params.tailShape === "boomy") {
        env = progress < 0.28 ? 1 : Math.exp(-(t - 0.28 * bodySec) / (bodyTau * 1.28));
      } else {
        const gateTime = bodySec * 0.85;
        env = t < gateTime ? 1 - 0.18 * (t / gateTime) : 0.82 * Math.exp(-(t - gateTime) / 0.008);
      }

      const attack = t < 0.0005 ? t / 0.0005 : 1;
      rawBody[i] = osc * env * attack;
      if (t < 0.018 && clickGain > 0.01) {
        rawStick[i] = nextRand() * Math.exp(-t / 0.0032);
      }
    }

    const bodyBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    bodyBuf.copyToChannel(rawBody, 0);
    const bodySrc = offline.createBufferSource();
    bodySrc.buffer = bodyBuf;

    const stickBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    stickBuf.copyToChannel(rawStick, 0);
    const stickSrc = offline.createBufferSource();
    stickSrc.buffer = stickBuf;

    const stickBp = offline.createBiquadFilter();
    stickBp.type = "bandpass";
    stickBp.frequency.value = Math.max(650, Math.min(6500, params.transientToneHz));
    stickBp.Q.value = 1.0;

    const stickGain = offline.createGain();
    stickGain.gain.value = clickGain * 0.55;

    const punchEq = offline.createBiquadFilter();
    punchEq.type = "peaking";
    punchEq.frequency.value = tomEndHz * 1.35;
    punchEq.Q.value = 1.25;
    punchEq.gain.value = Math.max(0, Math.min(9, params.punchBoostDb));

    const shaper = offline.createWaveShaper();
    shaper.curve = createSaturationCurve(drive);
    shaper.oversample = "4x";

    const dcHpf = offline.createBiquadFilter();
    dcHpf.type = "highpass";
    dcHpf.frequency.value = 28;

    const masterLpf = offline.createBiquadFilter();
    masterLpf.type = "lowpass";
    masterLpf.frequency.value = Math.max(450, Math.min(14000, params.lowpassCutoffHz));
    masterLpf.Q.value = 0.707;

    bodySrc.connect(punchEq);
    punchEq.connect(shaper);

    stickSrc.connect(stickBp);
    stickBp.connect(stickGain);
    stickGain.connect(shaper);

    shaper.connect(dcHpf);
    dcHpf.connect(masterLpf);
    masterLpf.connect(offline.destination);

    bodySrc.start(0);
    stickSrc.start(0);
  }

  const rendered = await offline.startRendering();
  const left = rendered.getChannelData(0);
  const right = rendered.getChannelData(1);

  let maxAbs = 0;
  for (let i = 0; i < length; i++) {
    const a = Math.abs(left[i]);
    if (a > maxAbs) maxAbs = a;
  }

  const gain = maxAbs > 0.0001 ? 0.955 / maxAbs : 1;
  const fadeSamples = Math.min(Math.floor(0.008 * SAMPLE_RATE), length);
  let squares = 0;
  let finalPeak = 0;

  for (let i = 0; i < length; i++) {
    const remain = length - 1 - i;
    const fade = remain < fadeSamples ? remain / fadeSamples : 1;
    const sample = left[i] * gain * fade;
    left[i] = sample;
    right[i] = sample;
    const abs = Math.abs(sample);
    if (abs > finalPeak) finalPeak = abs;
    squares += sample * sample;
  }

  const rms = Math.sqrt(squares / Math.max(1, length));
  return {
    audioBuffer: rendered,
    waveform: downsampleWaveform(left, 160),
    peakDb: finalPeak > 0 ? Number((20 * Math.log10(finalPeak)).toFixed(1)) : -60,
    rmsDb: rms > 0 ? Number((20 * Math.log10(rms)).toFixed(1)) : -60,
    durationSec,
  };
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
