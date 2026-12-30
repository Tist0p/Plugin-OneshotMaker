import {
  AdsrCurveMode,
  LimiterCeilingDb,
  OversamplingFactor,
  PostChainMetrics,
  PostChainParams,
  TempoSyncDiv,
} from "../types/plugin";

export const DEFAULT_POST_CHAIN_PARAMS: PostChainParams = {
  trimStartNorm: 0,
  trimEndNorm: 1,
  fadeInMs: 1.5,
  fadeOutMs: 4.0,
  autoTrimSilence: false,
  zeroCrossSnap: true,
  adsrEnabled: false,
  adsrAttackMs: 2,
  adsrDecayMs: 180,
  adsrSustain: 0.72,
  adsrReleaseMs: 140,
  adsrCurveMode: "exp",
  oversamplingFactor: 2,
  clipperDrive: 0,
  limiterCeilingDb: -0.1,
  limiterHardClip: false,
  tempoSyncDiv: "free",
  tempoBpm: 128,
};

export const TEMPO_SYNC_OPTIONS: { value: TempoSyncDiv; label: string }[] = [
  { value: "free", label: "FREE" },
  { value: "1/16", label: "1/16" },
  { value: "1/8", label: "1/8" },
  { value: "1/4", label: "1/4" },
  { value: "1/2", label: "1/2" },
  { value: "1bar", label: "1B" },
];

export const LIMITER_CEILINGS: LimiterCeilingDb[] = [-0.1, -0.3, -1.0];
export const OVERSAMPLING_FACTORS: OversamplingFactor[] = [1, 2, 4];

export function computeTempoSyncMs(div: TempoSyncDiv, bpm: number): number {
  const safeBpm = Math.max(40, Math.min(240, bpm || 128));
  const q = 60000 / safeBpm;
  switch (div) {
    case "1/16":
      return q * 0.25;
    case "1/8":
      return q * 0.5;
    case "1/4":
      return q;
    case "1/2":
      return q * 2;
    case "1bar":
      return q * 4;
    default:
      return 0;
  }
}

export function evalAdsrCurve(t01: number, mode: AdsrCurveMode): number {
  const t = Math.max(0, Math.min(1, t01));
  if (mode === "lin") return t;
  if (mode === "log") return Math.log1p(t * 9) / Math.LN10;
  return t * t;
}

export function evalTransferSample(
  x: number,
  drive: number,
  ceilingLin: number,
  hardClip: boolean
): number {
  const safeCeil = Math.max(0.25, Math.min(1, ceilingLin));
  const drv = Math.max(0, Math.min(1, drive));
  const preGain = 1 + drv * 3.2;
  const driven = x * preGain;

  if (hardClip) {
    return Math.max(-safeCeil, Math.min(safeCeil, driven));
  }

  const norm = driven / safeCeil;
  if (drv <= 0.001) {
    const absN = Math.abs(norm);
    if (absN <= 0.72) return driven;
    const knee = 0.72 + (1 - 0.72) * Math.tanh((absN - 0.72) / (1 - 0.72));
    return Math.sign(norm) * knee * safeCeil;
  }
  const shaped = Math.tanh(norm);
  const denom = Math.tanh(preGain);
  const unityComp =
    denom > 0.05 ? Math.min(1.6, (preGain / denom) * 0.52 + 0.48) : 1;
  return Math.max(
    -safeCeil,
    Math.min(
      safeCeil,
      shaped * safeCeil * Math.max(0.85, Math.min(1, unityComp * 0.72 + 0.28))
    )
  );
}

function snapToZeroCrossing(
  chL: Float32Array,
  chR: Float32Array,
  index: number,
  windowSamples: number
): number {
  const len = chL.length;
  if (len <= 2) return 0;
  const center = Math.max(1, Math.min(len - 2, index));
  const lo = Math.max(1, center - windowSamples);
  const hi = Math.min(len - 2, center + windowSamples);

  let best = center;
  let bestDist = windowSamples + 1;
  let prev = 0.5 * (chL[lo - 1] + chR[lo - 1]);
  for (let i = lo; i <= hi; i++) {
    const cur = 0.5 * (chL[i] + chR[i]);
    if ((prev <= 0 && cur >= 0) || (prev >= 0 && cur <= 0)) {
      const d = Math.abs(i - center);
      if (d < bestDist) {
        bestDist = d;
        best = i;
      }
    }
    prev = cur;
  }
  return best;
}

export function detectAutoTrimBounds(
  chL: Float32Array,
  chR: Float32Array,
  zeroCrossSnap: boolean,
  thresholdDb = -52
): { startNorm: number; endNorm: number } {
  const len = chL.length;
  if (len <= 64) return { startNorm: 0, endNorm: 1 };
  const thresh = Math.pow(10, thresholdDb / 20);
  let start = 0;
  let end = len - 1;

  for (let i = 0; i < len; i++) {
    if (Math.max(Math.abs(chL[i]), Math.abs(chR[i])) >= thresh) {
      start = Math.max(0, i - 16);
      break;
    }
  }
  for (let i = len - 1; i > start; i--) {
    if (Math.max(Math.abs(chL[i]), Math.abs(chR[i])) >= thresh) {
      end = Math.min(len - 1, i + 96);
      break;
    }
  }
  if (end - start < 64) {
    start = 0;
    end = len - 1;
  } else if (zeroCrossSnap) {
    start = snapToZeroCrossing(chL, chR, start, 128);
    end = snapToZeroCrossing(chL, chR, end, 128);
    if (end - start < 64) {
      start = 0;
      end = len - 1;
    }
  }
  const s = Math.max(0, Math.min(0.9, start / (len - 1)));
  const e = Math.max(s + 0.05, Math.min(1, end / (len - 1)));
  return { startNorm: s, endNorm: e };
}

function evalAdsrGain(
  sampleIdx: number,
  totalSamples: number,
  sampleRate: number,
  params: PostChainParams
): number {
  if (totalSamples <= 1) return 1;
  const totalMs = (totalSamples * 1000) / Math.max(8000, sampleRate);
  let aLen = Math.max(0, Math.min(totalMs * 0.85, params.adsrAttackMs));
  let dLen = Math.max(1, Math.min(totalMs * 0.9, params.adsrDecayMs));
  let rLen = Math.max(1, Math.min(totalMs * 0.85, params.adsrReleaseMs));
  const sustain = Math.max(0, Math.min(1, params.adsrSustain));

  const sumADR = aLen + dLen + rLen;
  if (sumADR > totalMs && sumADR > 1e-6) {
    const scale = totalMs / sumADR;
    aLen *= scale;
    dLen *= scale;
    rLen *= scale;
  }

  const tMs = (sampleIdx * 1000) / Math.max(8000, sampleRate);
  const relStartMs = Math.max(aLen + dLen, totalMs - rLen);

  if (tMs < aLen && aLen > 0.01) {
    return evalAdsrCurve(tMs / aLen, params.adsrCurveMode);
  }
  if (tMs < aLen + dLen && dLen > 0.01) {
    const shaped = evalAdsrCurve((tMs - aLen) / dLen, params.adsrCurveMode);
    return 1 + (sustain - 1) * shaped;
  }
  if (tMs < relStartMs) return sustain;
  if (rLen > 0.01) {
    const shaped = evalAdsrCurve((tMs - relStartMs) / rLen, params.adsrCurveMode);
    return sustain * (1 - shaped);
  }
  return 0;
}

function downsampleWaveformLocal(samples: Float32Array, bins: number): number[] {
  const out = new Array<number>(bins).fill(0);
  if (samples.length === 0) return out;
  const block = samples.length / bins;
  for (let i = 0; i < bins; i++) {
    const start = Math.floor(i * block);
    const end = Math.min(samples.length, Math.max(start + 1, Math.floor((i + 1) * block)));
    let maxVal = 0;
    let signed = 0;
    for (let j = start; j < end; j++) {
      const v = samples[j];
      if (Math.abs(v) > maxVal) {
        maxVal = Math.abs(v);
        signed = v;
      }
    }
    out[i] = signed;
  }
  return out;
}

/**
 * Compute 64 log-spaced magnitude spectrum bins (0..1) via fast radix-2 FFT.
 */
export function computeSpectrumBins(
  buffer: AudioBuffer,
  numBins = 64
): number[] {
  const out = new Array<number>(numBins).fill(0);
  const srcLen = buffer.length;
  if (srcLen <= 32) return out;

  const chL = buffer.getChannelData(0);
  const chR = buffer.numberOfChannels > 1 ? buffer.getChannelData(1) : chL;
  const fftSize = 1024;
  const winLen = Math.min(srcLen, fftSize);

  // Locate loudest window so short transients keep vivid spectrum
  let bestOff = 0;
  let bestPeak = 0;
  const hop = Math.max(64, Math.floor(winLen / 4));
  for (let off = 0; off + winLen <= srcLen; off += hop) {
    let p = 0;
    for (let i = 0; i < winLen; i += 4) {
      const a = Math.abs(chL[off + i]);
      if (a > p) p = a;
    }
    if (p > bestPeak) {
      bestPeak = p;
      bestOff = off;
    }
  }

  const re = new Float32Array(fftSize);
  const im = new Float32Array(fftSize);
  for (let i = 0; i < winLen; i++) {
    const mono = 0.5 * (chL[bestOff + i] + chR[bestOff + i]);
    const w = 0.5 - 0.5 * Math.cos((2 * Math.PI * i) / Math.max(1, winLen - 1));
    re[i] = mono * w;
  }

  // Iterative Cooley-Tukey radix-2 FFT
  for (let i = 1, j = 0; i < fftSize; i++) {
    let bit = fftSize >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      const tr = re[i];
      re[i] = re[j];
      re[j] = tr;
    }
  }
  for (let len = 2; len <= fftSize; len <<= 1) {
    const ang = (-2 * Math.PI) / len;
    const wlenRe = Math.cos(ang);
    const wlenIm = Math.sin(ang);
    for (let i = 0; i < fftSize; i += len) {
      let curRe = 1;
      let curIm = 0;
      const half = len >> 1;
      for (let j = 0; j < half; j++) {
        const uRe = re[i + j];
        const uIm = im[i + j];
        const vRe = re[i + j + half] * curRe - im[i + j + half] * curIm;
        const vIm = re[i + j + half] * curIm + im[i + j + half] * curRe;
        re[i + j] = uRe + vRe;
        im[i + j] = uIm + vIm;
        re[i + j + half] = uRe - vRe;
        im[i + j + half] = uIm - vIm;
        const nRe = curRe * wlenRe - curIm * wlenIm;
        curIm = curRe * wlenIm + curIm * wlenRe;
        curRe = nRe;
      }
    }
  }

  const sr = Math.max(8000, buffer.sampleRate);
  const minF = 35;
  const maxF = Math.min(19000, sr * 0.48);
  const logRatio = Math.log(maxF / minF);
  const normScale = 1 / (winLen * 0.35);

  for (let b = 0; b < numBins; b++) {
    const f0 = minF * Math.exp(logRatio * (b / numBins));
    const f1 = minF * Math.exp(logRatio * ((b + 1) / numBins));
    const i0 = Math.max(1, Math.min(fftSize / 2 - 1, Math.floor((f0 * fftSize) / sr)));
    const i1 = Math.max(i0, Math.min(fftSize / 2 - 1, Math.ceil((f1 * fftSize) / sr)));
    let peak = 0;
    for (let i = i0; i <= i1; i++) {
      const m = Math.hypot(re[i], im[i]);
      if (m > peak) peak = m;
    }
    const db = 20 * Math.log10(Math.max(1e-5, peak * normScale));
    out[b] = Math.max(0, Math.min(1, (db + 62) / 62));
  }

  return out;
}

export function applyFullPostChain(
  src: AudioBuffer,
  reverse: boolean,
  targetPeakDb: number,
  channelMode: "mono" | "stereo",
  params: PostChainParams
): {
  audioBuffer: AudioBuffer;
  waveform: number[];
  spectrum: number[];
  peakDb: number;
  rmsDb: number;
  metrics: PostChainMetrics;
} {
  const sr = src.sampleRate;
  const srcLen = src.length;
  const srcL = src.getChannelData(0);
  const srcR = src.numberOfChannels > 1 ? src.getChannelData(1) : srcL;

  // 1. Copy & optional Reverse
  const baseL = new Float32Array(srcLen);
  const baseR = new Float32Array(srcLen);
  for (let i = 0; i < srcLen; i++) {
    const sIdx = reverse ? srcLen - 1 - i : i;
    baseL[i] = srcL[sIdx];
    baseR[i] = srcR[sIdx];
  }

  // 2. Trim + auto-trim + zero-crossing snap
  let startNorm = Math.max(0, Math.min(0.92, params.trimStartNorm));
  let endNorm = Math.max(startNorm + 0.04, Math.min(1, params.trimEndNorm));
  if (params.autoTrimSilence) {
    const detected = detectAutoTrimBounds(baseL, baseR, params.zeroCrossSnap, -52);
    startNorm = detected.startNorm;
    endNorm = detected.endNorm;
  }

  let startIdx = Math.max(0, Math.min(srcLen - 2, Math.round(startNorm * (srcLen - 1))));
  let endIdx = Math.max(startIdx + 1, Math.min(srcLen - 1, Math.round(endNorm * (srcLen - 1))));
  if (params.zeroCrossSnap && srcLen > 128) {
    if (startIdx > 0) startIdx = snapToZeroCrossing(baseL, baseR, startIdx, 128);
    if (endIdx < srcLen - 1) endIdx = snapToZeroCrossing(baseL, baseR, endIdx, 128);
    if (endIdx - startIdx < 32) {
      startIdx = 0;
      endIdx = srcLen - 1;
    }
  }

  const len = Math.max(1, endIdx - startIdx + 1);
  const workL = new Float32Array(len);
  const workR = new Float32Array(len);

  // 3. Mono/Stereo complementary high-band widening
  const delaySamples = 19;
  const sideDelay = new Float32Array(delaySamples);
  let dIdx = 0;
  let lpMid = 0;
  const lpAlpha = 0.028;

  for (let i = 0; i < len; i++) {
    const lIn = baseL[startIdx + i];
    const rIn = baseR[startIdx + i];
    const mid = 0.5 * (lIn + rIn);
    const sideIn = 0.5 * (lIn - rIn);
    if (channelMode === "mono") {
      workL[i] = mid;
      workR[i] = mid;
    } else {
      lpMid += lpAlpha * (mid - lpMid);
      const hiMid = mid - lpMid;
      const delayedHi = sideDelay[dIdx];
      sideDelay[dIdx] = hiMid;
      dIdx = (dIdx + 1) % delaySamples;
      const wideSide = sideIn * 1.15 + delayedHi * 0.36;
      workL[i] = lpMid + hiMid + wideSide;
      workR[i] = lpMid + hiMid - wideSide;
    }
  }

  // 4. Graphic ADSR Envelope
  if (params.adsrEnabled) {
    for (let i = 0; i < len; i++) {
      const g = evalAdsrGain(i, len, sr, params);
      workL[i] *= g;
      workR[i] *= g;
    }
  }

  // 5. Raised-cosine micro-fades
  const fadeInSamples = Math.min(Math.floor(len / 2), Math.max(0, Math.round(params.fadeInMs * 0.001 * sr)));
  const fadeOutSamples = Math.min(Math.floor(len / 2), Math.max(0, Math.round(params.fadeOutMs * 0.001 * sr)));
  if (fadeInSamples > 1) {
    for (let i = 0; i < fadeInSamples; i++) {
      const g = 0.5 - 0.5 * Math.cos((Math.PI * i) / (fadeInSamples - 1));
      workL[i] *= g;
      workR[i] *= g;
    }
  }
  if (fadeOutSamples > 1) {
    for (let i = 0; i < fadeOutSamples; i++) {
      const g = 0.5 + 0.5 * Math.cos((Math.PI * i) / (fadeOutSamples - 1));
      const idx = len - fadeOutSamples + i;
      workL[idx] *= g;
      workR[idx] *= g;
    }
  }

  // 6. Automatic DC offset detection & removal
  let meanL = 0;
  let meanR = 0;
  for (let i = 0; i < len; i++) {
    meanL += workL[i];
    meanR += workR[i];
  }
  meanL /= len;
  meanR /= len;
  const dcBefore = Math.max(Math.abs(meanL), Math.abs(meanR));
  const r = Math.exp((-2 * Math.PI * 12) / Math.max(8000, sr));
  let xPL = 0, yPL = 0, xPR = 0, yPR = 0;
  let sumAL = 0, sumAR = 0;
  for (let i = 0; i < len; i++) {
    const xL = workL[i] - meanL;
    const yL = xL - xPL + r * yPL;
    xPL = xL;
    yPL = yL;
    workL[i] = yL;
    sumAL += yL;

    const xR = workR[i] - meanR;
    const yR = xR - xPR + r * yPR;
    xPR = xR;
    yPR = yR;
    workR[i] = yR;
    sumAR += yR;
  }
  const dcAfter = Math.max(Math.abs(sumAL / len), Math.abs(sumAR / len));

  // 7. Normalize before master clipper/limiter
  let prePeak = 0;
  for (let i = 0; i < len; i++) {
    const p = Math.max(Math.abs(workL[i]), Math.abs(workR[i]));
    if (p > prePeak) prePeak = p;
  }
  const targetLin = Math.pow(10, Math.max(-24, Math.min(0, targetPeakDb)) / 20);
  const normGain = prePeak > 1e-5 ? targetLin / prePeak : 1;

  // 8. Oversampled (1x / 2x / 4x) waveshaper + calibrated ceiling
  const os = params.oversamplingFactor;
  const ceilLin = Math.pow(10, Math.max(-6, Math.min(-0.05, params.limiterCeilingDb)) / 20);
  const drive = Math.max(0, Math.min(1, params.clipperDrive));
  const preGain = 1 + drive * 3.2;

  const out = new AudioBuffer({ length: len, numberOfChannels: 2, sampleRate: sr });
  const dstL = out.getChannelData(0);
  const dstR = out.getChannelData(1);

  let maxTruePeak = 0;
  let finalPeak = 0;
  let squares = 0;

  for (let i = 0; i < len; i++) {
    const curL = workL[i] * normGain;
    const curR = workR[i] * normGain;
    const nextL = i + 1 < len ? workL[i + 1] * normGain : curL;
    const nextR = i + 1 < len ? workR[i + 1] * normGain : curR;

    let accL = 0;
    let accR = 0;
    for (let s = 0; s < os; s++) {
      const f = s / os;
      const inL = curL + (nextL - curL) * f;
      const inR = curR + (nextR - curR) * f;
      maxTruePeak = Math.max(maxTruePeak, Math.abs(inL * preGain), Math.abs(inR * preGain));
      accL += evalTransferSample(inL, drive, ceilLin, params.limiterHardClip);
      accR += evalTransferSample(inR, drive, ceilLin, params.limiterHardClip);
    }

    const sL = Math.max(-ceilLin, Math.min(ceilLin, accL / os));
    const sR = Math.max(-ceilLin, Math.min(ceilLin, accR / os));
    dstL[i] = sL;
    dstR[i] = sR;

    const a = Math.max(Math.abs(sL), Math.abs(sR));
    if (a > finalPeak) finalPeak = a;
    squares += 0.5 * (sL * sL + sR * sR);
  }

  const rms = Math.sqrt(squares / Math.max(1, len));
  const peakDb = finalPeak > 1e-5 ? Number((20 * Math.log10(finalPeak)).toFixed(1)) : -60;
  const rmsDb = rms > 1e-5 ? Number((20 * Math.log10(rms)).toFixed(1)) : -60;
  const grLin = finalPeak > 1e-5 && maxTruePeak > finalPeak ? maxTruePeak / finalPeak : 1;
  const gainReductionDb = grLin > 1.0001 ? Number((20 * Math.log10(grLin)).toFixed(1)) : 0;

  return {
    audioBuffer: out,
    waveform: downsampleWaveformLocal(dstL, 180),
    spectrum: computeSpectrumBins(out, 64),
    peakDb,
    rmsDb,
    metrics: {
      peakDb,
      truePeakDb: peakDb,
      rmsDb,
      dcOffsetBefore: dcBefore,
      dcOffsetAfter: dcAfter,
      gainReductionDb,
      effectiveTrimStart: startIdx / Math.max(1, srcLen - 1),
      effectiveTrimEnd: endIdx / Math.max(1, srcLen - 1),
      trimmedMs: Math.round((len * 1000) / Math.max(8000, sr)),
    },
  };
}
