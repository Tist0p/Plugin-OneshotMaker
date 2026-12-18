import type { KickDspParams, SoundType } from "../types/plugin";

const SAMPLE_RATE = 44100;

export interface RenderedKickResult {
  audioBuffer: AudioBuffer;
  waveform: Float32Array;
  peakDb: number;
  rmsDb: number;
  durationSec: number;
}

/** Local procedural one-shot renderer for non-kick drums (Snare, Hi-Hat, OpenHat, Tom) and V2 Bass. */
export async function renderPercussionOneShot(
  type: Exclude<SoundType, "kick" | "synth" | "vocal">,
  params: KickDspParams,
  variationSeed = 0
): Promise<RenderedKickResult> {
  const durationSec = Math.max(0.15, Math.min(1.25, params.durationMs / 1000));
  const length = Math.floor(durationSec * SAMPLE_RATE);

  let seed =
    (Math.round(params.transientToneHz * 19 + params.durationMs * 31 + type.length * 7919) ^
      Math.imul(variationSeed >>> 0, 2654435761)) >>>
    0;
  const nextRand = () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return (seed / 0xffffffff) * 2 - 1;
  };
  const vA = nextRand();
  const vB = nextRand();
  const vC = nextRand();

  const bodySec = Math.max(0.06, Math.min(1.15, params.bodyDecayMs / 1000));
  const clickGain = Math.max(0, Math.min(1, params.transientClickGain));
  const harmLevel = Math.max(0, Math.min(1, params.subHarmonicBoost));
  const drive = Math.max(0, Math.min(1, params.driveAmount));

  const offline = new OfflineAudioContext(2, length, SAMPLE_RATE);

  if (type === "snare") {
    const rawShell = new Float32Array(length);
    const rawWires = new Float32Array(length);
    const rawClick = new Float32Array(length);

    const shellHz = Math.max(135, Math.min(290, params.startFreqHz * 0.78 * (1 + 0.04 * vA)));
    const pitchTau = Math.max(0.003, Math.min(0.045, params.pitchDecayMs / 1000));
    const shapeFactor =
      params.tailShape === "tight" ? 0.68 : params.tailShape === "round" ? 0.98 : params.tailShape === "boomy" ? 1.18 : 1.0;

    const shellTau = Math.max(0.016, Math.min(0.14, bodySec * 0.26 * shapeFactor * (1 + 0.06 * vB)));
    const wireTau = Math.max(0.02, Math.min(0.16, bodySec * (0.2 + clickGain * 0.16) * shapeFactor * (1 + 0.08 * vA)));

    let phase = 0;
    let overtonePhase = 0;
    for (let i = 0; i < length; i++) {
      const t = i / SAMPLE_RATE;
      const shellEnv = Math.exp(-t / shellTau);
      let wireEnv = Math.exp(-t / wireTau);
      if (params.tailShape === "gated" && t > bodySec * 0.45) {
        wireEnv *= Math.exp(-(t - bodySec * 0.45) / 0.005);
      }
      const attack = t < 0.00012 ? t / 0.00012 : 1;
      const pitch = shellHz + 0.45 * shellHz * Math.exp(-t / pitchTau);
      phase += (2 * Math.PI * pitch) / SAMPLE_RATE;
      overtonePhase += (2 * Math.PI * pitch * 1.56) / SAMPLE_RATE;

      rawShell[i] =
        (Math.sin(phase) + 0.35 * Math.sin(overtonePhase) * Math.exp(-t / (shellTau * 0.5))) * shellEnv * attack;

      const white = nextRand();
      rawWires[i] = white * wireEnv * attack;

      if (t < 0.011) {
        const stickEnv = Math.exp(-t / 0.0022);
        const woodImp = t < 0.0014 ? Math.sin((t / 0.0014) * Math.PI) * 0.95 : 0;
        const shellSlap = Math.sin(2 * Math.PI * 365 * t) * Math.exp(-t / 0.0042) * 0.65;
        rawClick[i] = ((woodImp + white * 0.85) * stickEnv + shellSlap) * attack;
      }
    }

    const shellBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    shellBuf.copyToChannel(rawShell, 0);
    const shellSrc = offline.createBufferSource();
    shellSrc.buffer = shellBuf;

    const wiresBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    wiresBuf.copyToChannel(rawWires, 0);
    const wiresSrc = offline.createBufferSource();
    wiresSrc.buffer = wiresBuf;

    const clickBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    clickBuf.copyToChannel(rawClick, 0);
    const clickSrc = offline.createBufferSource();
    clickSrc.buffer = clickBuf;

    const shellBp = offline.createBiquadFilter();
    shellBp.type = "bandpass";
    shellBp.frequency.value = shellHz;
    shellBp.Q.value = 1.05;

    const shellGain = offline.createGain();
    const punchGain = Math.pow(10, Math.max(0, Math.min(9, params.punchBoostDb)) / 20);
    shellGain.gain.value = (0.22 + harmLevel * 0.34) * punchGain;

    const wireHpHz = Math.max(1150, Math.min(3800, 1050 + params.transientToneHz * 0.58 * (1 + 0.07 * vB)));
    const wireHp = offline.createBiquadFilter();
    wireHp.type = "highpass";
    wireHp.frequency.value = wireHpHz;
    wireHp.Q.value = 0.707;

    const wireGain = offline.createGain();
    wireGain.gain.value = Math.max(0.14, Math.min(0.95, 0.24 + clickGain * 0.58));

    const stickBp = offline.createBiquadFilter();
    stickBp.type = "bandpass";
    stickBp.frequency.value = Math.max(1450, Math.min(3400, 1400 + params.transientToneHz * 0.45 * (1 + 0.06 * vC)));
    stickBp.Q.value = 1.1;

    const stickGain = offline.createGain();
    stickGain.gain.value = 0.48 + clickGain * 0.92;

    const shaper = offline.createWaveShaper();
    shaper.curve = createSaturationCurve(drive * 0.85);
    shaper.oversample = "4x";

    const dcHpf = offline.createBiquadFilter();
    dcHpf.type = "highpass";
    dcHpf.frequency.value = 32;

    const masterLpf = offline.createBiquadFilter();
    masterLpf.type = "lowpass";
    masterLpf.frequency.value = Math.max(1200, Math.min(11500, params.lowpassCutoffHz));
    masterLpf.Q.value = 0.707;

    shellSrc.connect(shellBp);
    shellBp.connect(shellGain);
    shellGain.connect(shaper);

    wiresSrc.connect(wireHp);
    wireHp.connect(wireGain);
    wireGain.connect(shaper);

    clickSrc.connect(stickBp);
    stickBp.connect(stickGain);
    stickGain.connect(shaper);

    shaper.connect(dcHpf);
    dcHpf.connect(masterLpf);
    masterLpf.connect(offline.destination);

    shellSrc.start(0);
    wiresSrc.start(0);
    clickSrc.start(0);
  } else if (type === "hihat" || type === "openhat") {
    const isOpen = type === "openhat";
    const rawMetal = new Float32Array(length);
    const rawBronze = new Float32Array(length);

    const bronzeRatios = [1.0, 1.372, 1.789, 2.241, 2.794, 3.418, 4.167, 5.083];
    const detuneGlobal = 1 + 0.045 * nextRand();
    const baseMetalHz = (isOpen ? 295 : 340) + Math.max(650, Math.min(6500, params.transientToneHz)) * 0.042;
    const phases = new Float64Array(bronzeRatios.length);
    const ratioJitter = new Float64Array(bronzeRatios.length);
    for (let k = 0; k < bronzeRatios.length; k++) {
      phases[k] = (nextRand() + 1) * Math.PI;
      ratioJitter[k] = detuneGlobal * (1 + 0.025 * nextRand());
    }

    const pitchTau = Math.max(0.004, Math.min(0.04, params.pitchDecayMs / 1000));
    const bodyNorm = Math.max(0, Math.min(1, (bodySec - 0.09) / 0.95));
    const shapeFactor =
      params.tailShape === "tight" ? 0.76 : params.tailShape === "round" ? 1.08 : params.tailShape === "boomy" ? 1.28 : 1.0;

    const baseTau = isOpen
      ? Math.max(0.075, Math.min(0.4, (0.11 + bodyNorm * 0.28) * shapeFactor * (1 + 0.07 * nextRand())))
      : Math.max(0.009, Math.min(0.056, (0.011 + bodyNorm * 0.044) * shapeFactor * (1 + 0.08 * nextRand())));

    const bronzeMix = isOpen ? 0.34 + harmLevel * 0.24 : 0.38 + harmLevel * 0.26;
    const airMix = isOpen ? 0.64 + clickGain * 0.24 : 0.62 + clickGain * 0.34;
    const flutterHz = 6.2 + 3.8 * (nextRand() * 0.5 + 0.5);
    const flutterPhase0 = (nextRand() + 1) * Math.PI;

    let prevMetal = 0;
    let airPrev = 0;
    for (let i = 0; i < length; i++) {
      const t = i / SAMPLE_RATE;
      const pitchBend = 1 + (isOpen ? 0.025 : 0.05) * Math.exp(-t / pitchTau);
      const fmDepth = (isOpen ? 0.42 : 0.65) * Math.exp(-t / (isOpen ? 0.16 : 0.022));

      let bronzeSum = 0;
      for (let k = 0; k < bronzeRatios.length; k++) {
        const f = baseMetalHz * bronzeRatios[k] * ratioJitter[k] * pitchBend;
        phases[k] += (2 * Math.PI * f) / SAMPLE_RATE;
        const partialWeight = 1 / (1 + 0.14 * k);
        const osc = Math.sin(phases[k] + fmDepth * prevMetal * (k % 2 === 0 ? 1 : -0.7));
        bronzeSum += (isOpen ? osc : Math.tanh(osc * 1.8)) * partialWeight;
      }
      bronzeSum /= 5.2;
      prevMetal = bronzeSum;

      const w = nextRand();
      const air = 0.78 * w - 0.22 * airPrev;
      airPrev = w;

      let env = Math.exp(-t / baseTau);
      if (isOpen) {
        const bloom = 0.72 + 0.28 * (1 - Math.exp(-t / 0.008));
        const flutter = 1 + 0.11 * Math.sin(2 * Math.PI * flutterHz * t + flutterPhase0);
        env *= bloom * flutter;
        if (params.tailShape === "gated" && t > bodySec * 0.58) {
          env *= Math.exp(-(t - bodySec * 0.58) / 0.008);
        }
      } else if (params.tailShape === "gated") {
        const gateAt = Math.min(0.055, bodySec * 0.28);
        if (t > gateAt) env *= Math.exp(-(t - gateAt) / 0.003);
      }

      const attack = t < 0.00022 ? t / 0.00022 : 1;
      const stickTransient =
        t < 0.0055
          ? clickGain * (isOpen ? 0.32 : 0.44) * Math.exp(-t / 0.0012) * (0.6 * w + 0.4 * Math.sin(2 * Math.PI * 2200 * t))
          : 0;

      rawMetal[i] = (bronzeMix * bronzeSum + airMix * air + stickTransient) * env * attack;
      rawBronze[i] = (bronzeSum * 0.8 + air * 0.35) * env * attack;
    }

    const metalBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    metalBuf.copyToChannel(rawMetal, 0);
    const metalSrc = offline.createBufferSource();
    metalSrc.buffer = metalBuf;

    const bronzeBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    bronzeBuf.copyToChannel(rawBronze, 0);
    const bronzeSrc = offline.createBufferSource();
    bronzeSrc.buffer = bronzeBuf;

    const hpf1 = offline.createBiquadFilter();
    hpf1.type = "highpass";
    hpf1.frequency.value = isOpen
      ? Math.max(2400, Math.min(6800, 1850 + params.transientToneHz * 0.58))
      : Math.max(3200, Math.min(8800, 2600 + params.transientToneHz * 0.72));
    hpf1.Q.value = 0.707;

    const shimmerPeak = offline.createBiquadFilter();
    shimmerPeak.type = "peaking";
    shimmerPeak.frequency.value = isOpen
      ? Math.max(3200, Math.min(8200, 2600 + params.transientToneHz * 0.85))
      : Math.max(4400, Math.min(11000, 3600 + params.transientToneHz * 0.95));
    shimmerPeak.Q.value = 0.9;
    shimmerPeak.gain.value = 3.2;

    const warmBronzeBp = offline.createBiquadFilter();
    warmBronzeBp.type = "bandpass";
    warmBronzeBp.frequency.value = isOpen ? 540 : 950;
    warmBronzeBp.Q.value = 1.1;

    const warmBronzeGain = offline.createGain();
    warmBronzeGain.gain.value = isOpen ? 0.26 : 0.1;

    const shaper = offline.createWaveShaper();
    shaper.curve = createSaturationCurve(drive * (isOpen ? 0.45 : 0.65));
    shaper.oversample = "4x";

    const masterLpf = offline.createBiquadFilter();
    masterLpf.type = "lowpass";
    masterLpf.frequency.value = Math.max(2600, Math.min(16000, params.lowpassCutoffHz));
    masterLpf.Q.value = 0.707;

    metalSrc.connect(hpf1);
    hpf1.connect(shimmerPeak);
    shimmerPeak.connect(shaper);

    bronzeSrc.connect(warmBronzeBp);
    warmBronzeBp.connect(warmBronzeGain);
    warmBronzeGain.connect(shaper);

    shaper.connect(masterLpf);
    masterLpf.connect(offline.destination);
    metalSrc.start(0);
    bronzeSrc.start(0);
  } else if (type === "bass") {
    // V.2 Bass synthesizer (Analog/808, Acid 303, Reese Detuned, FM Growl) with resonant SVF filter envelope
    const rawBass = new Float32Array(length);
    const rootHz = Math.max(32, Math.min(98, params.endFreqHz));
    const startHz = Math.max(rootHz, Math.min(260, params.startFreqHz * 0.75 * (1 + 0.02 * vA)));
    const pitchTau = Math.max(0.004, Math.min(0.065, params.pitchDecayMs / 1000 / 3.0));
    const toneHz = params.transientToneHz;
    const isAcid = toneHz >= 1700 && toneHz < 2900;
    const isReese = toneHz >= 2900 && toneHz < 4400;
    const isFm = toneHz >= 4400;

    const baseCutoff = Math.max(85, Math.min(4200, params.lowpassCutoffHz * 0.55));
    const peakCutoff = Math.max(baseCutoff, Math.min(9200, baseCutoff + clickGain * (isAcid ? 4200 : 2800)));
    const filterTau = Math.max(0.028, Math.min(0.36, bodySec * (isAcid ? 0.38 : 0.3) * (1 + 0.06 * vB)));
    const reso = Math.max(0.08, Math.min(0.8, (isAcid ? 0.42 : 0.14) + (params.punchBoostDb / 9) * 0.32));
    const detune = isReese ? 0.009 + 0.007 * (0.5 + 0.5 * vA) + harmLevel * 0.008 : 0;

    let phase = 0;
    let phaseL = 0;
    let phaseR = 0;
    let lp1 = 0;
    let lp2 = 0;

    for (let i = 0; i < length; i++) {
      const t = i / SAMPLE_RATE;
      const instHz = rootHz + (startHz - rootHz) * Math.exp(-t / pitchTau);
      const inc = (2 * Math.PI * instHz) / SAMPLE_RATE;
      phase += inc;

      const subSine = Math.sin(phase);
      let osc = 0;
      if (isReese) {
        phaseL += inc * (1 - detune);
        phaseR += inc * (1 + detune);
        const sawL = 2 * ((phaseL / (2 * Math.PI)) % 1) - 1;
        const sawR = 2 * ((phaseR / (2 * Math.PI)) % 1) - 1;
        osc = 0.58 * subSine + (0.34 + 0.36 * harmLevel) * 0.5 * (sawL + sawR);
      } else if (isAcid) {
        const saw = 2 * ((phase / (2 * Math.PI)) % 1) - 1;
        osc = 0.36 * subSine + (0.64 + 0.22 * harmLevel) * saw;
      } else if (isFm) {
        const modIndex = (1.1 + harmLevel * 2.2) * (0.45 + 0.55 * Math.exp(-t / (bodySec * 0.42)));
        osc = 0.5 * subSine + 0.58 * Math.sin(phase + modIndex * Math.sin(phase * 2)) + Math.sin(phase * 3) * (0.14 * harmLevel);
      } else {
        const saw = 2 * ((phase / (2 * Math.PI)) % 1) - 1;
        const tri = 2 * Math.abs(saw) - 1;
        osc = 0.76 * subSine + 0.28 * harmLevel * tri + 0.18 * harmLevel * saw + 0.16 * harmLevel * Math.sin(phase * 2 + 0.12);
      }

      const cutHz = baseCutoff + (peakCutoff - baseCutoff) * Math.exp(-t / filterTau);
      const f = Math.max(0.01, Math.min(0.72, 2 * Math.sin((Math.PI * Math.min(cutHz, SAMPLE_RATE * 0.28)) / SAMPLE_RATE)));
      const q = Math.max(0.18, 1 - reso * 0.84);
      const hp = osc - lp2 - q * (lp1 - lp2);
      lp1 += f * hp;
      lp2 += f * lp1;

      const progress = t / Math.max(0.05, bodySec);
      let ampEnv = 1;
      if (params.tailShape === "tight") {
        ampEnv = Math.exp(-t / (bodySec * 0.52));
      } else if (params.tailShape === "round") {
        ampEnv = progress < 0.28 ? 1 : Math.exp(-(t - 0.28 * bodySec) / (bodySec * 0.55));
      } else if (params.tailShape === "boomy") {
        ampEnv = progress < 0.48 ? 1 : Math.exp(-(t - 0.48 * bodySec) / (bodySec * 0.85));
      } else {
        ampEnv = t < bodySec * 0.9 ? 1 - 0.15 * progress : 0.85 * Math.exp(-(t - bodySec * 0.9) / 0.008);
      }
      const attack = t < 0.0025 ? t / 0.0025 : 1;
      rawBass[i] = lp2 * ampEnv * attack;
    }

    const bassBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    bassBuf.copyToChannel(rawBass, 0);
    const bassSrc = offline.createBufferSource();
    bassSrc.buffer = bassBuf;

    const shaper = offline.createWaveShaper();
    shaper.curve = createSaturationCurve(drive * 0.82);
    shaper.oversample = "4x";

    const subBodyEq = offline.createBiquadFilter();
    subBodyEq.type = "peaking";
    subBodyEq.frequency.value = Math.max(50, Math.min(120, rootHz * 1.5));
    subBodyEq.Q.value = 1.1;
    subBodyEq.gain.value = Math.max(0, Math.min(9, params.punchBoostDb * 0.6));

    const dcHpf = offline.createBiquadFilter();
    dcHpf.type = "highpass";
    dcHpf.frequency.value = 26;

    bassSrc.connect(shaper);
    shaper.connect(subBodyEq);
    subBodyEq.connect(dcHpf);
    dcHpf.connect(offline.destination);
    bassSrc.start(0);
  } else {
    // Acoustic Tom: circular Bessel membrane modes + wooden shell + mallet strike
    const rawBody = new Float32Array(length);
    const rawStick = new Float32Array(length);
    const tomEndHz = Math.max(78, Math.min(185, params.endFreqHz * 2.35 * (1 + 0.025 * vA)));
    const tomStartHz = Math.max(tomEndHz * 1.32, Math.max(135, Math.min(390, params.startFreqHz * 0.92)));
    const pitchTau = Math.max(0.005, Math.min(0.026, params.pitchDecayMs / 1000 / 3.4));
    const bodyTau = Math.max(0.032, Math.min(0.28, bodySec / 2.6));

    const m1Gain = 0.26 + harmLevel * 0.26 + 0.04 * vB;
    const m2Gain = 0.14 + harmLevel * 0.16 + 0.03 * vC;
    const m3Gain = 0.09 + harmLevel * 0.12;
    const m4Gain = 0.07 + clickGain * 0.08;

    let phase = 0;
    for (let i = 0; i < length; i++) {
      const t = i / SAMPLE_RATE;
      const instHz = tomEndHz + (tomStartHz - tomEndHz) * Math.exp(-t / pitchTau);
      phase += (2 * Math.PI * instHz) / SAMPLE_RATE;

      const osc =
        Math.sin(phase) +
        Math.sin(phase * 1.594 + 0.18) * m1Gain * Math.exp(-t / (bodyTau * 0.48)) +
        Math.sin(phase * 2.136 + 0.45) * m2Gain * Math.exp(-t / (bodyTau * 0.3)) +
        Math.sin(phase * 2.296 + 0.9) * m3Gain * Math.exp(-t / (bodyTau * 0.22)) +
        Math.sin(phase * 2.653 + 1.2) * m4Gain * Math.exp(-t / (bodyTau * 0.11));

      let env = 1;
      if (params.tailShape === "tight") {
        env = Math.exp(-t / (bodyTau * 0.72));
      } else if (params.tailShape === "round") {
        env = 0.55 * Math.exp(-t / (bodyTau * 0.65)) + 0.45 * Math.exp(-t / (bodyTau * 1.08));
      } else if (params.tailShape === "boomy") {
        env = 0.45 * Math.exp(-t / (bodyTau * 0.85)) + 0.55 * Math.exp(-t / (bodyTau * 1.35));
      } else {
        const gateTime = bodySec * 0.62;
        env =
          t < gateTime
            ? Math.exp(-t / (bodyTau * 1.1))
            : Math.exp(-gateTime / (bodyTau * 1.1)) * Math.exp(-(t - gateTime) / 0.007);
      }

      const attack = t < 0.00035 ? t / 0.00035 : 1;
      rawBody[i] = osc * env * attack;
      if (t < 0.015) {
        const headThump = Math.sin(2 * Math.PI * 340 * t) * Math.exp(-t / 0.004) * 0.48;
        rawStick[i] = nextRand() * Math.exp(-t / 0.0026) + headThump * 0.55;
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
    stickBp.frequency.value = Math.max(650, Math.min(4200, params.transientToneHz * (1 + 0.06 * vB)));
    stickBp.Q.value = 1.05;

    const stickGain = offline.createGain();
    stickGain.gain.value = 0.32 + clickGain * 0.62;

    const punchEq = offline.createBiquadFilter();
    punchEq.type = "peaking";
    punchEq.frequency.value = tomEndHz * 1.28;
    punchEq.Q.value = 1.15;
    punchEq.gain.value = Math.max(0, Math.min(9, params.punchBoostDb));

    const shaper = offline.createWaveShaper();
    shaper.curve = createSaturationCurve(drive * 0.72);
    shaper.oversample = "4x";

    const dcHpf = offline.createBiquadFilter();
    dcHpf.type = "highpass";
    dcHpf.frequency.value = 35;

    const masterLpf = offline.createBiquadFilter();
    masterLpf.type = "lowpass";
    masterLpf.frequency.value = Math.max(550, Math.min(9500, params.lowpassCutoffHz));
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
export async function renderKickOneShot(params: KickDspParams, variationSeed = 0): Promise<RenderedKickResult> {
  const durationSec = Math.max(0.15, Math.min(1.25, params.durationMs / 1000));
  const totalSamples = Math.floor(durationSec * SAMPLE_RATE);

  const rawBody = new Float32Array(totalSamples);
  const rawClick = new Float32Array(totalSamples);

  let seed =
    (Math.round(params.transientToneHz * 13 + params.startFreqHz * 7 + 101) ^
      Math.imul(variationSeed >>> 0, 2654435761)) >>>
    0;
  const nextRand = () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return (seed / 0xffffffff) * 2 - 1;
  };
  const varA = variationSeed > 0 ? nextRand() : 0;
  const varB = variationSeed > 0 ? nextRand() : 0;

  const startHz = Math.max(90, Math.min(500, params.startFreqHz * (1 + 0.035 * varA)));
  const endHz = Math.max(28, Math.min(85, params.endFreqHz));
  const pitchTau = Math.max(0.004, ((params.pitchDecayMs * (1 + 0.05 * varB)) / 1000) / 3.2);
  const bodyTau = Math.max(0.025, params.bodyDecayMs / 1000 / 2.6);
  const subHarmonic = Math.max(0, Math.min(1, params.subHarmonicBoost));
  const harmPhaseOffset = 0.12 + 0.25 * varA;

  let phase = 0;

  for (let i = 0; i < totalSamples; i++) {
    const t = i / SAMPLE_RATE;

    // Instantaneous frequency sweep (exponential pitch drop)
    const instFreq = endHz + (startHz - endHz) * Math.exp(-t / pitchTau);
    phase += (2 * Math.PI * instFreq) / SAMPLE_RATE;

    // Body oscillator: pure fundamental sine + subtle phase-aligned 2nd harmonic warmth
    const fundamental = Math.sin(phase);
    const secondHarmonic = Math.sin(phase * 2 + harmPhaseOffset) * (subHarmonic * 0.26);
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
      const clickEnv = Math.exp(-t / (0.0028 * (1 + 0.12 * varA)));
      const impulseW = 0.0018 * (1 + 0.14 * varB);
      const impulse = t < impulseW ? Math.sin((t / impulseW) * Math.PI) * 0.85 : 0;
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
  clickFilter.frequency.value = Math.max(800, Math.min(7000, params.transientToneHz * (1 + 0.05 * varB)));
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
