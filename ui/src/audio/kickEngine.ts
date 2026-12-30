import type { KickDspParams, SoundType } from "../types/plugin";
import { synthesizeVocalSpeech } from "./vocalEngine";
import { renderExtendedStereo } from "./extendedEngines";

const SAMPLE_RATE = 44100;

export interface RenderedKickResult {
  audioBuffer: AudioBuffer;
  waveform: Float32Array;
  peakDb: number;
  rmsDb: number;
  durationSec: number;
}

/** Local procedural one-shot renderer for drums, instruments, V3 synths, Vocals, and VFX. */
export async function renderPercussionOneShot(
  type: Exclude<SoundType, "kick">,
  params: KickDspParams,
  variationSeed = 0,
  prompt = "",
  vocalText = ""
): Promise<RenderedKickResult> {
  const isVfx = type === "riser" || type === "noise_texture";
  const isVocal = type === "vocal_en" || type === "vocal_fr";
  const isExtended = isVfx || isVocal || type === "synth_pad";
  const maxDurSec = isExtended ? 3.6 : 1.25;
  const maxBodySec = isExtended ? 3.2 : 1.15;
  const durationSec = Math.max(0.15, Math.min(maxDurSec, params.durationMs / 1000));

  if (isVocal) {
    const lang = type === "vocal_fr" ? "fr" : "en";
    const mono = synthesizeVocalSpeech(lang, prompt, vocalText, params, SAMPLE_RATE, variationSeed, durationSec);
    const outBuf = new AudioBuffer({ length: mono.length, numberOfChannels: 2, sampleRate: SAMPLE_RATE });
    const left = outBuf.getChannelData(0);
    const right = outBuf.getChannelData(1);
    let squares = 0;
    let finalPeak = 0;
    for (let i = 0; i < mono.length; i++) {
      const s = mono[i];
      left[i] = s;
      right[i] = s;
      const a = Math.abs(s);
      if (a > finalPeak) finalPeak = a;
      squares += s * s;
    }
    const rms = Math.sqrt(squares / Math.max(1, mono.length));
    return {
      audioBuffer: outBuf,
      waveform: downsampleWaveform(left, 160),
      peakDb: finalPeak > 0 ? Number((20 * Math.log10(finalPeak)).toFixed(1)) : -60,
      rmsDb: rms > 0 ? Number((20 * Math.log10(rms)).toFixed(1)) : -60,
      durationSec: mono.length / SAMPLE_RATE,
    };
  }

  const ext = renderExtendedStereo(type, params, SAMPLE_RATE, variationSeed, prompt);
  if (ext) {
    const outBuf = new AudioBuffer({ length: ext.left.length, numberOfChannels: 2, sampleRate: SAMPLE_RATE });
    const left = outBuf.getChannelData(0);
    const right = outBuf.getChannelData(1);
    const monoForWave = new Float32Array(ext.left.length);
    let squares = 0;
    let finalPeak = 0;
    for (let i = 0; i < ext.left.length; i++) {
      const sL = ext.left[i];
      const sR = ext.right[i];
      left[i] = sL;
      right[i] = sR;
      const m = 0.5 * (sL + sR);
      monoForWave[i] = m;
      const a = Math.max(Math.abs(sL), Math.abs(sR));
      if (a > finalPeak) finalPeak = a;
      squares += 0.5 * (sL * sL + sR * sR);
    }
    const rms = Math.sqrt(squares / Math.max(1, ext.left.length));
    return {
      audioBuffer: outBuf,
      waveform: downsampleWaveform(monoForWave, 160),
      peakDb: finalPeak > 0 ? Number((20 * Math.log10(finalPeak)).toFixed(1)) : -60,
      rmsDb: rms > 0 ? Number((20 * Math.log10(rms)).toFixed(1)) : -60,
      durationSec: ext.durationSec,
    };
  }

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

  const bodySec = Math.max(0.06, Math.min(maxBodySec, params.bodyDecayMs / 1000));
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
  } else if (
    type === "bell" ||
    type === "pluck" ||
    type === "flute" ||
    type === "harp" ||
    type === "violin" ||
    type === "piano" ||
    type === "guitar" ||
    type === "accordion" ||
    type === "trumpet" ||
    type === "synth_lead" ||
    type === "synth_pad" ||
    type === "synth_stab" ||
    type === "synth_acid" ||
    type === "synth_brass" ||
    type === "riser" ||
    type === "noise_texture"
  ) {
    // Physical & V3 Synth models: Bell, Pluck, Flûte, Harpe, Violon, Piano, Guitare, Accordéon, Trompette, Synth V3, VFX
    const rawTone = new Float32Array(length);
    const rootSub = Math.max(32.7, Math.min(65.41, params.endFreqHz));
    const octScale =
      type === "synth_acid"
        ? 2.0
        : type === "guitar" || type === "synth_brass"
        ? 3.0
        : type === "piano" || type === "accordion" || type === "riser" || type === "synth_pad" || type === "synth_stab"
        ? 4.0
        : type === "harp" || type === "trumpet" || type === "pluck"
        ? 5.0
        : type === "violin" || type === "synth_lead"
        ? 6.0
        : 8.0; // bell, flute, noise_texture
    const f0 = rootSub * octScale * (1 + 0.002 * vA);
    const vibratoDelaySec = Math.max(0.05, Math.min(0.28, params.pitchDecayMs / 500));

    const shapeEnv = (t: number, tau: number) => {
      if (params.tailShape === "tight") return Math.exp(-t / Math.max(0.032, tau * 0.52));
      if (params.tailShape === "boomy") return Math.exp(-t / Math.max(0.11, tau * 1.32));
      if (params.tailShape === "gated") {
        const g = Math.max(0.09, bodySec * 0.85);
        return t < g ? 1 - 0.14 * (t / g) : 0.86 * Math.exp(-(t - g) / 0.009);
      }
      return Math.exp(-t / Math.max(0.05, tau));
    };

    if (type === "bell") {
      // Hybrid percussive/melodic bell: strong metallic clapper strike + short FM splash + fast-damped bronze partials
      const partials = [1.0, 2.0, 2.404, 2.756, 3.0, 4.07];
      const amps = [0.78, 0.44, 0.36, 0.24, 0.20, 0.12];
      const decays = [0.72, 0.48, 0.36, 0.28, 0.24, 0.16];
      const beatDetune = 1.0 + 0.0022 + harmLevel * 0.0026;
      const bellTauBase = Math.min(0.42, bodySec * 0.68);
      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        let sum = 0;
        for (let k = 0; k < partials.length; k++) {
          const fk = f0 * partials[k];
          const env = shapeEnv(t, bellTauBase * decays[k]);
          sum +=
            (Math.sin(2 * Math.PI * fk * t) +
              (k < 3 ? 0.32 * Math.sin(2 * Math.PI * fk * beatDetune * t) : 0)) *
            amps[k] *
            env;
        }
        // Percussive mallet/clapper knock (gives drum-like impact)
        const fmSplash =
          t < 0.055
            ? Math.sin(
                2 * Math.PI * f0 * 1.414 * t +
                  (1.8 + clickGain * 2.2) * Math.exp(-t / 0.009) * Math.sin(2 * Math.PI * f0 * 3.17 * t)
              ) *
              Math.exp(-t / 0.016) *
              (0.28 + clickGain * 0.35)
            : 0;
        const bodyKnock =
          t < 0.018 ? Math.sin(2 * Math.PI * (240 + 180 * clickGain) * t) * Math.exp(-t / 0.0042) * (0.28 + 0.34 * clickGain) : 0;
        const clapper =
          t < 0.010
            ? (0.35 + clickGain * 0.65) *
              Math.exp(-t / 0.0019) *
              (nextRand() * 0.55 + Math.sin(2 * Math.PI * params.transientToneHz * t) * 0.45)
            : 0;
        const atk = t < 0.0005 ? t / 0.0005 : 1;
        rawTone[i] = (sum * 0.46 + fmSplash + bodyKnock + clapper) * atk;
      }
    } else if (type === "flute") {
      // Open-open cylindrical pipe air-jet model: pure fundamental, pitched bandpass breath noise, organic chiff + AM/FM vibrato
      const randA = 0.5 + 0.5 * vA;
      const randB = 0.5 + 0.5 * vB;
      const vibHz = 4.6 + 1.4 * randA;
      const breathAmount = 0.06 + 0.07 * randB + clickGain * 0.08;
      const chiffDur = 0.022 + 0.022 * randA;
      const h2Ratio = 0.08 + harmLevel * 0.14 + 0.05 * randB;
      const h3Ratio = 0.015 + harmLevel * 0.04;
      const scoopDepth = 0.012 + 0.016 * randA;
      const atkSec = 0.048 + 0.036 * randB;

      // Resonant 2-pole bandpass filters tracking f0 and 2*f0 for aeroacoustic jet turbulence (NOT raw hiss!)
      const bpCoeff = (fc: number, q: number) => {
        const w0 = (2 * Math.PI * Math.min(fc, SAMPLE_RATE * 0.4)) / SAMPLE_RATE;
        const alpha = Math.sin(w0) / (2 * q);
        const a0 = 1 + alpha;
        return { b0: alpha / a0, b2: -alpha / a0, a1: (-2 * Math.cos(w0)) / a0, a2: (1 - alpha) / a0 };
      };
      const jet1 = bpCoeff(f0 * (1.02 + 0.04 * vA), 4.8);
      const jet2 = bpCoeff(f0 * (2.0 + 0.06 * vB), 3.6);
      const airHigh = bpCoeff(Math.min(3400, f0 * 3.8), 1.8);
      let x1a = 0, x2a = 0, y1a = 0, y2a = 0;
      let x1b = 0, x2b = 0, y1b = 0, y2b = 0;
      let x1c = 0, x2c = 0, y1c = 0, y2c = 0;

      let phase = 0;
      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const vibEnv = t > vibratoDelaySec ? Math.min(1, (t - vibratoDelaySec) / 0.22) : 0;
        const vibWave = Math.sin(2 * Math.PI * vibHz * t);
        // Real flute vibrato is strongly amplitude-modulated with subtle pitch wobble
        const pitchVib = 1 + vibEnv * (0.0022 + harmLevel * 0.002) * vibWave;
        const ampVib = 1 + vibEnv * (0.065 + 0.045 * randA) * vibWave;
        const scoop = 1 - scoopDepth * Math.exp(-t / 0.036);
        phase += (2 * Math.PI * f0 * pitchVib * scoop) / SAMPLE_RATE;

        const w = nextRand();
        const n1 = jet1.b0 * w + jet1.b2 * x2a - jet1.a1 * y1a - jet1.a2 * y2a;
        x2a = x1a; x1a = w; y2a = y1a; y1a = n1;
        const n2 = jet2.b0 * w + jet2.b2 * x2b - jet2.a1 * y1b - jet2.a2 * y2b;
        x2b = x1b; x1b = w; y2b = y1b; y1b = n2;
        const n3 = airHigh.b0 * w + airHigh.b2 * x2c - airHigh.a1 * y1c - airHigh.a2 * y2c;
        x2c = x1c; x1c = w; y2c = y1c; y1c = n3;

        // Smooth air-column onset + gradual release
        const atk = t < atkSec ? 0.5 - 0.5 * Math.cos((Math.PI * t) / atkSec) : 1;
        const env = params.tailShape === "gated" ? shapeEnv(t, bodySec) : shapeEnv(t, bodySec * 1.25);

        // Delicate embouchure chiff (brief turbulent air burst resolving into standing wave)
        const chiffEnv = Math.exp(-t / chiffDur) * (t < 0.003 ? t / 0.003 : 1);
        const chiff = chiffEnv * (0.55 * n2 + 0.35 * n1 + 0.25 * n3) * (0.55 + clickGain * 0.85);
        const steadyBreath = breathAmount * env * atk * (0.65 * n1 + 0.28 * n2 + 0.14 * n3);

        // Pure fundamental swells smoothly; 2nd & 3rd harmonics bloom slightly later (open pipe physics)
        const h2Bloom = Math.min(1, t / (atkSec * 1.4));
        const tone =
          Math.sin(phase) * 0.88 +
          Math.sin(phase * 2) * h2Ratio * h2Bloom +
          Math.sin(phase * 3) * h3Ratio * h2Bloom;

        rawTone[i] = tone * env * atk * ampVib + chiff + steadyBreath;
      }
    } else if (type === "harp") {
      // Deep concert harp: dual sympathetic Karplus-Strong strings + spruce soundboard modes + warm finger pluck
      const delayLen = Math.max(24, Math.min(2048, Math.round(SAMPLE_RATE / f0)));
      const sympLen = Math.max(12, Math.min(1024, Math.round(delayLen * 0.5))); // sympathetic octave
      const ring = new Float32Array(delayLen);
      const symp = new Float32Array(sympLen);
      let lpState = 0;
      const bright = Math.max(0.18, Math.min(0.86, 0.28 + clickGain * 0.45));
      for (let k = 0; k < delayLen; k++) {
        const w = nextRand();
        lpState = lpState * (1 - bright) + w * bright;
        // Soft rounded finger-pluck shape (no harsh plectrum bite)
        const tri = Math.sin((Math.PI * k) / delayLen);
        ring[k] = lpState * (0.45 + 0.55 * tri);
      }
      // Subtle pluck-point shaping at ~1/3 string length for rich woody harp timbre
      const pluckOffset = Math.max(2, Math.floor(delayLen * 0.34));
      const copy = ring.slice();
      for (let k = 0; k < delayLen; k++) {
        ring[k] = copy[k] - 0.18 * copy[(k + pluckOffset) % delayLen];
      }

      const fbMain = params.tailShape === "tight" ? 0.991 : params.tailShape === "boomy" ? 0.9982 : 0.9968;
      const fbSymp = 0.9962;
      const damp = 0.18 + (1 - harmLevel) * 0.16;
      let idx = 0, sIdx = 0, prevOut = 0;
      let bodyLp1 = 0, bodyLp2 = 0;
      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const cur = ring[idx];
        const nextIdx = (idx + 1) % delayLen;
        ring[idx] = (cur * (1 - damp) + ring[nextIdx] * damp) * fbMain;
        idx = nextIdx;

        // Sympathetic octave string softly excited by the bridge
        const sCur = symp[sIdx];
        const sNext = (sIdx + 1) % sympLen;
        symp[sIdx] = (sCur * 0.72 + symp[sNext] * 0.28) * fbSymp + cur * (0.045 + harmLevel * 0.04);
        sIdx = sNext;

        // Multi-mode wooden concert harp soundboard resonance (deep warm low-mids)
        const board =
          0.16 * Math.sin(2 * Math.PI * 165 * t) * Math.exp(-t / 0.26) +
          0.11 * Math.sin(2 * Math.PI * 308 * t) * Math.exp(-t / 0.18) +
          0.07 * Math.sin(2 * Math.PI * 585 * t) * Math.exp(-t / 0.12) +
          0.18 * Math.sin(2 * Math.PI * f0 * t) * Math.exp(-t / (bodySec * 1.15));
        const fingerAtk = t < 0.010 ? clickGain * 0.18 * Math.exp(-t / 0.0028) * (nextRand() * 0.5 + 0.5 * Math.sin(2 * Math.PI * 820 * t)) : 0;
        const envGate = params.tailShape === "gated" && t > bodySec * 0.78 ? Math.exp(-(t - bodySec * 0.78) / 0.012) : 1;
        const mixed = 0.76 * cur + 0.22 * sCur + board * (0.55 + harmLevel * 0.45) + fingerAtk;
        bodyLp1 += 0.32 * (mixed - bodyLp1);
        bodyLp2 += 0.12 * (bodyLp1 - bodyLp2);
        const warmOut = 0.68 * mixed + 0.32 * (bodyLp1 - 0.35 * bodyLp2);
        rawTone[i] = (0.86 * warmOut + 0.14 * prevOut) * envGate;
        prevOut = rawTone[i];
      }
    } else if (type === "guitar") {
      // Natural acoustic guitar: crisp pick impact + tension pitch bend + damped fractional Karplus-Strong + dreadnought body
      const baseDelay = SAMPLE_RATE / f0;
      const bufSize = Math.max(64, Math.min(2048, Math.ceil(baseDelay) + 16));
      const ring = new Float32Array(bufSize);
      let lpState = 0;
      const bright = Math.max(0.28, Math.min(0.95, 0.46 + clickGain * 0.46));
      const initLen = Math.floor(baseDelay);
      for (let k = 0; k < initLen; k++) {
        const w = nextRand();
        lpState = lpState * (1 - bright) + w * bright;
        ring[k] = lpState;
      }
      // Realistic pick position comb notch (near bridge/soundhole ~19%)
      const notchOffset = Math.max(2, Math.floor(initLen * 0.19));
      const copy = ring.slice();
      for (let k = 0; k < initLen; k++) {
        ring[k] = copy[k] - 0.42 * copy[(k + notchOffset) % initLen];
      }

      const feedback = params.tailShape === "tight" ? 0.983 : params.tailShape === "boomy" ? 0.9935 : 0.9885;
      const damp = 0.44 + (1 - harmLevel) * 0.14;
      let writeIdx = 0;
      let lpLoop = 0;
      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        // Hard-pluck pitch tension drop (+16 cents -> 0 over 28ms)
        const pitchMult = 1 + (0.009 + 0.007 * clickGain) * Math.exp(-t / 0.028);
        const curDelay = Math.max(12, Math.min(bufSize - 2, baseDelay / pitchMult));
        let readPos = writeIdx - curDelay;
        while (readPos < 0) readPos += bufSize;
        const idx0 = Math.floor(readPos);
        const idx1 = (idx0 + 1) % bufSize;
        const frac = readPos - idx0;
        const delayed = ring[idx0] * (1 - frac) + ring[idx1] * frac;

        lpLoop = lpLoop * damp + delayed * (1 - damp);
        ring[writeIdx] = lpLoop * feedback;
        writeIdx = (writeIdx + 1) % bufSize;

        // Sharp plectrum attack + wooden fret/palm thump
        const pickClick =
          t < 0.009
            ? (0.38 + clickGain * 0.62) *
              Math.exp(-t / 0.0017) *
              (0.6 * nextRand() + 0.4 * Math.sin(2 * Math.PI * (2400 + clickGain * 1400) * t))
            : 0;
        const fretThump =
          t < 0.024 ? Math.sin(2 * Math.PI * 165 * t) * Math.exp(-t / 0.0065) * (0.24 + 0.22 * clickGain) : 0;
        // Dreadnought acoustic body modes (air hole ~105Hz, spruce top ~212Hz, mid ~460Hz)
        const bodyRes =
          0.16 * Math.sin(2 * Math.PI * 105 * t) * Math.exp(-t / 0.075) +
          0.10 * Math.sin(2 * Math.PI * 212 * t) * Math.exp(-t / 0.055) +
          0.06 * Math.sin(2 * Math.PI * 460 * t) * Math.exp(-t / 0.038);
        const envGate = params.tailShape === "gated" && t > bodySec * 0.68 ? Math.exp(-(t - bodySec * 0.68) / 0.009) : 1;
        // Crisp exponential pick-fade envelope so guitar stays tight & percussive
        const strFade = Math.exp(-t / Math.max(0.14, bodySec * 0.85));
        rawTone[i] = (delayed * strFade + pickClick + fretThump + bodyRes) * envGate;
      }
    } else if (type === "violin") {
      let phase = 0;
      const vibHz = 5.4 + 0.55 * vA;
      let lpA = 0, bpB = 0, bpC = 0;
      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const vibEnv = t > vibratoDelaySec ? Math.min(1, (t - vibratoDelaySec) / 0.19) : 0;
        const vibW = Math.sin(2 * Math.PI * vibHz * t);
        const vib = 1 + vibEnv * (0.0055 + harmLevel * 0.0045) * vibW;
        const ampVib = 1 + vibEnv * 0.045 * vibW;
        phase += (2 * Math.PI * f0 * vib) / SAMPLE_RATE;
        const saw = 2 * ((phase / (2 * Math.PI)) % 1) - 1;
        // Helmholtz bowed wave with softer upper buzz + rosin grit only during bow catch
        const bowed = 0.52 * saw + 0.30 * Math.sin(phase) + 0.18 * Math.sin(phase * 2);
        const rosin =
          t < 0.095
            ? clickGain * 0.22 * Math.exp(-t / 0.032) * nextRand()
            : clickGain * 0.025 * nextRand();
        const atk = t < 0.09 ? 0.5 - 0.5 * Math.cos((Math.PI * t) / 0.09) : 1;
        const env = shapeEnv(t, bodySec * 1.38);
        // Violin body formants (air cavity + bridge hill)
        lpA += 0.15 * (bowed + rosin - lpA);
        bpB += 0.048 * (lpA - bpB);
        bpC += 0.24 * (bowed - bpC);
        const body = 0.58 * lpA + 0.48 * (lpA - bpB) + 0.18 * (bowed - bpC);
        rawTone[i] = body * atk * env * ampVib;
      }
    } else if (type === "piano") {
      // Acoustic Grand Piano: nonlinear felt hammer thump + octave-scaled steel inharmonicity + 2-stage string decay + soundboard
      const B = 0.00042 + Math.pow(f0 / 440, 2) * 0.00035;
      const detunes = [-0.0011, 0.0, 0.0013];
      const pOffsets = [0.0, 0.42, 0.91];
      const maxH = 10;
      const phases = new Float32Array(maxH * 3);
      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        // Two-stage decay: fast initial hammer bloom + warm singing sustain
        const fastDrop = Math.exp(-t / Math.max(0.08, bodySec * 0.28));
        const slowHold = Math.exp(-t / Math.max(0.22, bodySec * 1.05));
        let sum = 0;
        for (let h = 1; h <= maxH; h++) {
          const fh = f0 * h * Math.sqrt(1 + B * h * h);
          if (fh > SAMPLE_RATE * 0.42) break;
          // Higher steel partials die sharply faster (eliminates synthy buzz!)
          const hFade = Math.exp(-t / Math.max(0.025, (bodySec * 0.85) / (0.45 + 0.52 * h * h * 0.22)));
          const hAmp = (1 / Math.pow(h, 1.48)) * (h === 1 ? 1.0 : 0.65 + clickGain * 0.35);
          const stageMix = (0.58 * fastDrop + 0.42 * slowHold) * hFade;
          for (let d = 0; d < 3; d++) {
            const idx = (h - 1) * 3 + d;
            phases[idx] += (2 * Math.PI * fh * (1 + detunes[d])) / SAMPLE_RATE;
            sum += Math.sin(phases[idx] + pOffsets[d]) * hAmp * stageMix * 0.33;
          }
        }
        // Nonlinear felt hammer & wooden keybed strike
        const keyThump =
          t < 0.026 ? Math.sin(2 * Math.PI * 118 * t) * Math.exp(-t / 0.0068) * (0.26 + 0.20 * clickGain) : 0;
        const feltImpact =
          t < 0.015
            ? clickGain *
              0.46 *
              Math.exp(-t / 0.0029) *
              (0.55 * nextRand() + 0.45 * Math.sin(2 * Math.PI * Math.min(2200, params.transientToneHz) * t))
            : 0;
        // Spruce soundboard sympathetic body warmth
        const board =
          0.075 * Math.sin(2 * Math.PI * 258 * t) * Math.exp(-t / 0.16) +
          0.045 * Math.sin(2 * Math.PI * 518 * t) * Math.exp(-t / 0.12);
        const atk = t < 0.0014 ? t / 0.0014 : 1;
        rawTone[i] = (sum * 0.52 + keyThump + feltImpact + board) * atk;
      }
    } else if (type === "accordion") {
      // Accordéon musette: zero background white noise! Warm asymmetrical free-reeds + grille formant + valve click
      const detuneAmt = 0.0052 + harmLevel * 0.0068; // wet musette chorus (~9-20 cents)
      const ratios = [1 - detuneAmt, 1.0, 1 + detuneAmt * 1.08];
      const phases = [0, 0, 0];
      let bassPhase = 0;
      let fmt1 = 0, fmt2 = 0;
      let valveLp = 0;
      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        // Gentle bellows swell (zero static synthetic gate)
        const bellowSwell = 1.0 + 0.08 * Math.sin(2 * Math.PI * 2.2 * t);
        let reeds = 0;
        for (let r = 0; r < 3; r++) {
          phases[r] += (2 * Math.PI * f0 * ratios[r]) / SAMPLE_RATE;
          const p = phases[r];
          // Rounded asymmetrical free-reed pressure pulse (richer low-mids, less organ/synth sine)
          const saw = ((p / (2 * Math.PI)) % 1) * 2 - 1;
          const shaped = Math.tanh(saw * 1.35 + 0.35 * Math.sin(p));
          reeds += (0.58 * shaped + 0.42 * Math.sin(p)) / 3;
        }
        // Subtle bass reed sub-octave warmth
        bassPhase += (2 * Math.PI * f0 * 0.5) / SAMPLE_RATE;
        const bassReed = (0.18 + 0.14 * harmLevel) * Math.sin(bassPhase);

        // Wooden accordion grille formant shaping (~850–1500 Hz)
        const rawReed = (reeds * 0.88 + bassReed) * bellowSwell;
        fmt1 += 0.20 * (rawReed - fmt1);
        fmt2 += 0.06 * (fmt1 - fmt2);
        const voiced = 0.52 * fmt1 + 0.56 * (fmt1 - fmt2);

        // Tiny soft-filtered bellows valve puff ONLY in first 20ms (ZERO hiss during sustain!)
        let valve = 0;
        if (t < 0.020) {
          valveLp = valveLp * 0.86 + nextRand() * 0.14;
          valve = clickGain * 0.14 * Math.exp(-t / 0.0055) * valveLp;
        }
        const atk = t < 0.026 ? 0.5 - 0.5 * Math.cos((Math.PI * t) / 0.026) : 1;
        const env = params.tailShape === "gated" ? shapeEnv(t, bodySec) : shapeEnv(t, bodySec * 1.25);
        rawTone[i] = voiced * atk * env + valve;
      }
    } else if (type === "trumpet") {
      // Brass Trumpet: lip-reed harmonic excitation + velocity-linked brightness filter + bell formant + chiff
      let phase = 0;
      let lp1 = 0, lp2 = 0, bellFmt = 0, breathLp = 0;
      const vibHz = 5.1 + 0.65 * vA;
      const startLipHz = f0 * (0.985 - 0.015 * Math.max(0, vB));
      const pitchGlideSec = Math.max(0.012, Math.min(0.045, params.pitchDecayMs / 1000));
      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const glide = 1 + (startLipHz / f0 - 1) * Math.exp(-t / pitchGlideSec);
        const vibEnv = t > vibratoDelaySec ? Math.min(1, (t - vibratoDelaySec) / 0.24) : 0;
        const vib = 1 + vibEnv * (0.0042 + harmLevel * 0.0045) * Math.sin(2 * Math.PI * vibHz * t);
        phase += (2 * Math.PI * f0 * glide * vib) / SAMPLE_RATE;

        // Asymmetric brass lip-buzz harmonic spectrum
        let brass = 0;
        const maxH = 12;
        const brightness = 0.35 + 0.55 * (1 - Math.exp(-t / 0.065)) * Math.exp(-t / Math.max(0.28, bodySec * 1.15));
        const cutoffH = 2.5 + brightness * (5.5 + clickGain * 3.5);
        for (let h = 1; h <= maxH; h++) {
          const tilt = Math.exp(-Math.max(0, h - 1) / cutoffH);
          brass += (Math.sin(phase * h + h * 0.14) / Math.pow(h, 0.72)) * tilt;
        }
        // Subtle brass flare nonlinear saturation
        const flared = Math.tanh(brass * (0.95 + drive * 0.85)) * 0.72;

        // Brief lip-attack tongue chiff burst (first 22 ms)
        breathLp = breathLp * 0.72 + nextRand() * 0.28;
        const chiff =
          t < 0.024
            ? clickGain * 0.28 * Math.exp(-t / 0.0075) * breathLp
            : 0;

        // Trumpet bell formant (~1.1–1.6 kHz vocal brass projection)
        const alpha = Math.min(0.42, 0.08 + brightness * 0.24 + clickGain * 0.08);
        lp1 += alpha * (flared + chiff - lp1);
        lp2 += alpha * (lp1 - lp2);
        bellFmt += 0.14 * (lp1 - bellFmt);
        const voiced = 0.54 * lp2 + 0.46 * (lp1 - bellFmt * 0.65);

        const atk = t < 0.022 ? 0.5 - 0.5 * Math.cos((Math.PI * t) / 0.022) : 1;
        const env = params.tailShape === "gated" ? shapeEnv(t, bodySec) : shapeEnv(t, bodySec * 1.32);
        rawTone[i] = voiced * atk * env;
      }
    } else if (type === "riser") {
      // VFX Riser: 6 distinct synthesis archetypes selected by prompt cue or variationSeed
      const normPrompt = `${prompt} ${params.soundDesignNotes || ""}`
        .toLowerCase()
        .normalize("NFD")
        .replace(/[\u0300-\u036f]/g, "");
      const hasCue = (kws: string[]) => kws.some((k) => normPrompt.includes(k));
      let archetype = ((variationSeed >>> 0) + Math.abs(Math.round(vA * 100))) % 6;
      if (hasCue(["whoosh", "jet", "vent", "wind", "air", "souffle"])) archetype = 0;
      else if (hasCue(["shepard", "siren", "sirene", "gliss", "octave", "unison"])) archetype = 1;
      else if (hasCue(["braam", "cinema", "cuivre", "horn", "brass", "sub"])) archetype = 2;
      else if (hasCue(["alien", "scifi", "sci-fi", "laser", "fm", "warp", "espace"])) archetype = 3;
      else if (hasCue(["stutter", "chopper", "gate", "pulse", "rythm", "trance"])) archetype = 4;
      else if (hasCue(["shimmer", "cymbal", "cymbale", "reverse", "invers", "metal"])) archetype = 5;

      const totalDur = Math.max(0.22, durationSec);
      const curveExp = 1.25 + clickGain * 1.45 + (archetype % 2) * 0.25;
      const startSweepHz = Math.max(58, f0 * (archetype === 2 ? 0.35 : archetype === 3 ? 0.45 : 0.65));
      const endSweepHz = Math.min(
        7600,
        Math.max(820, params.startFreqHz * (archetype === 2 ? 4.2 : 8.5) + harmLevel * 1900)
      );

      let p1 = 0, p2 = 0, p3 = 0, pMod = 0;
      let bpX1 = 0, bpX2 = 0, bpY1 = 0, bpY2 = 0;
      let bp2X1 = 0, bp2X2 = 0, bp2Y1 = 0, bp2Y2 = 0;
      let lp = 0;
      const bellRatios = [1.0, 1.414, 1.98, 2.57, 3.19, 4.13];
      const bellPhases = new Float64Array(bellRatios.length);

      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const u = Math.min(1, t / totalDur);
        const shaped = Math.pow(u, curveExp);
        const instHz = startSweepHz * Math.pow(endSweepHz / startSweepHz, shaped);
        const wn = nextRand();
        let sample = 0;

        if (archetype === 0) {
          // 0: Jet / Air Whoosh — dual swept resonant bandpass noise + subtle wind whistle
          const fc1 = Math.min(SAMPLE_RATE * 0.38, 180 * Math.pow(48, shaped));
          const fc2 = Math.min(SAMPLE_RATE * 0.42, 420 * Math.pow(24, shaped));
          const q1 = 2.6 + params.punchBoostDb * 0.48;
          const q2 = 4.2 + harmLevel * 3.0;
          const w1 = (2 * Math.PI * fc1) / SAMPLE_RATE;
          const a1 = Math.sin(w1) / (2 * q1);
          const n1 = 1 + a1;
          const y1 = (a1 / n1) * wn - (a1 / n1) * bpX2 - ((-2 * Math.cos(w1)) / n1) * bpY1 - ((1 - a1) / n1) * bpY2;
          bpX2 = bpX1; bpX1 = wn; bpY2 = bpY1; bpY1 = y1;

          const w2 = (2 * Math.PI * fc2) / SAMPLE_RATE;
          const a2 = Math.sin(w2) / (2 * q2);
          const n2 = 1 + a2;
          const y2 = (a2 / n2) * wn - (a2 / n2) * bp2X2 - ((-2 * Math.cos(w2)) / n2) * bp2Y1 - ((1 - a2) / n2) * bp2Y2;
          bp2X2 = bp2X1; bp2X1 = wn; bp2Y2 = bp2Y1; bp2Y1 = y2;

          p1 += (2 * Math.PI * fc2 * 0.52) / SAMPLE_RATE;
          sample = y1 * 0.72 + y2 * 0.42 + Math.sin(p1) * 0.14 * shaped;
        } else if (archetype === 1) {
          // 1: Shepard / Detuned Saw Siren Glide — smooth octave-layered rise
          const octPos = ((u * 2.4 + (vB * 0.5 + 0.5)) % 1);
          const baseShep = f0 * 0.5;
          let shep = 0;
          for (let k = 0; k < 3; k++) {
            const pos = (octPos + k / 3) % 1;
            const hz = baseShep * Math.pow(8, pos);
            const envW = Math.sin(Math.PI * pos);
            shep += Math.sin(2 * Math.PI * hz * t + k * 0.9) * envW * 0.45;
          }
          p1 += (2 * Math.PI * instHz) / SAMPLE_RATE;
          p2 += (2 * Math.PI * instHz * 1.012) / SAMPLE_RATE;
          const saw1 = 2 * ((p1 / (2 * Math.PI)) % 1) - 1;
          const saw2 = 2 * ((p2 / (2 * Math.PI)) % 1) - 1;
          lp += (0.04 + 0.34 * shaped) * ((saw1 + saw2) * 0.35 - lp);
          sample = shep * 0.62 + lp * 0.52;
        } else if (archetype === 2) {
          // 2: Cinematic Sub / Braam Fifth Swell — low brassy power-chord rise
          const lowHz = Math.max(42, f0 * (0.25 + 0.5 * shaped));
          p1 += (2 * Math.PI * lowHz) / SAMPLE_RATE;
          p2 += (2 * Math.PI * lowHz * 1.498) / SAMPLE_RATE;
          p3 += (2 * Math.PI * lowHz * 2.006) / SAMPLE_RATE;
          const s1 = 2 * ((p1 / (2 * Math.PI)) % 1) - 1;
          const s2 = 2 * ((p2 / (2 * Math.PI)) % 1) - 1;
          const s3 = 2 * ((p3 / (2 * Math.PI)) % 1) - 1;
          const raw = Math.tanh((s1 * 0.55 + s2 * 0.42 + s3 * 0.34) * (1.2 + drive * 1.8));
          lp += (0.03 + 0.28 * shaped) * (raw - lp);
          sample = lp * 0.85 + Math.sin(p1) * 0.32;
        } else if (archetype === 3) {
          // 3: Sci-Fi FM / Alien Warp — nonlinear chirp FM sweep
          const chirpHz = startSweepHz * Math.pow(Math.max(2, endSweepHz / startSweepHz), Math.pow(u, 1.15));
          const ratio = 1.618 + (vB * 0.5 + 0.5) * 1.8;
          pMod += (2 * Math.PI * chirpHz * ratio) / SAMPLE_RATE;
          const fmIndex = (0.4 + 4.8 * shaped) * (0.7 + clickGain * 0.6);
          p1 += (2 * Math.PI * chirpHz) / SAMPLE_RATE;
          const carrier = Math.sin(p1 + Math.sin(pMod) * fmIndex);
          const sub = Math.sin(p1 * 0.5) * 0.25;
          sample = carrier * 0.72 + sub + wn * 0.08 * shaped;
        } else if (archetype === 4) {
          // 4: Rhythmic Stutter / Chopper Pulse — accelerating gate on rising harmonic chord
          p1 += (2 * Math.PI * instHz * 0.5) / SAMPLE_RATE;
          p2 += (2 * Math.PI * instHz * 0.749) / SAMPLE_RATE;
          p3 += (2 * Math.PI * instHz * 1.004) / SAMPLE_RATE;
          const chord =
            (2 * ((p1 / (2 * Math.PI)) % 1) - 1) * 0.34 +
            (2 * ((p2 / (2 * Math.PI)) % 1) - 1) * 0.30 +
            (2 * ((p3 / (2 * Math.PI)) % 1) - 1) * 0.30;
          lp += (0.05 + 0.32 * shaped) * (chord - lp);
          const gateHz = 2.4 + 24 * Math.pow(u, 1.55);
          const gatePhase = (gateHz * t) % 1;
          const gate = gatePhase < 0.52 ? 1.0 : 0.08 + 0.28 * u;
          sample = (lp * 0.8 + wn * 0.16 * shaped) * gate;
        } else {
          // 5: Shimmer / Reverse Cymbal Wash — metallic inharmonic cluster swelling upward
          let metal = 0;
          const baseM = Math.max(320, f0 * 1.45);
          for (let b = 0; b < bellRatios.length; b++) {
            const hz = baseM * bellRatios[b] * (0.94 + 0.22 * shaped);
            bellPhases[b] += (2 * Math.PI * hz) / SAMPLE_RATE;
            metal += Math.sin(bellPhases[b] + Math.sin(bellPhases[b] * 2.1) * 0.45 * shaped);
          }
          metal /= bellRatios.length;
          const fc = Math.min(SAMPLE_RATE * 0.40, 1200 + 6800 * shaped);
          const w0 = (2 * Math.PI * fc) / SAMPLE_RATE;
          const alpha = Math.sin(w0) / (2 * (1.2 + harmLevel * 1.5));
          const a0 = 1 + alpha;
          const air = (alpha / a0) * wn - (alpha / a0) * bpX2 - ((-2 * Math.cos(w0)) / a0) * bpY1 - ((1 - alpha) / a0) * bpY2;
          bpX2 = bpX1; bpX1 = wn; bpY2 = bpY1; bpY1 = air;
          sample = metal * 0.52 + air * 0.62;
        }

        const amp = Math.pow(u, 1.15);
        const cutStart = params.tailShape === "gated" ? 0.945 : 0.965;
        const tailCut = u > cutStart ? Math.max(0, (1 - u) / (1 - cutStart)) : 1;
        rawTone[i] = sample * amp * tailCut;
      }
    } else if (type === "noise_texture") {
      // VFX Noise / Texture: melodic harmonic pad bed tuned to f0 + high sustained RMS plateau (2x-3x longer) + air/vinyl grain
      const normPrompt = `${prompt} ${params.soundDesignNotes || ""}`
        .toLowerCase()
        .normalize("NFD")
        .replace(/[\u0300-\u036f]/g, "");
      const hasCue = (kws: string[]) => kws.some((k) => normPrompt.includes(k));
      let palette = ((variationSeed >>> 0) + Math.abs(Math.round(vB * 100))) % 4;
      if (hasCue(["maj", "lumineu", "clair", "celeste", "crystal", "cristal"])) palette = 0;
      else if (hasCue(["min", "sombre", "dark", "melancol", "nocturne"])) palette = 1;
      else if (hasCue(["drone", "profond", "deep", "sub", "nappe"])) palette = 2;
      else if (hasCue(["sus", "ether", "space", "espace", "dream", "reve"])) palette = 3;

      const chordRatios =
        palette === 0
          ? [0.5, 1.0, 1.26, 1.498, 1.888] // Major 7th warm pad
          : palette === 1
          ? [0.5, 1.0, 1.189, 1.498, 1.782] // Minor 7th / atmospheric pad
          : palette === 2
          ? [0.5, 1.0, 1.498, 2.0, 2.996] // Open fifth drone
          : [0.5, 1.0, 1.122, 1.498, 2.245]; // Sus2 / ethereal shimmer

      const vPhases = new Float64Array(chordRatios.length);
      const vPhasesDet = new Float64Array(chordRatios.length);
      let pink0 = 0, pink1 = 0, pink2 = 0;
      let bpX1 = 0, bpX2 = 0, bpY1 = 0, bpY2 = 0;
      let lp = 0;
      const baseHz = Math.max(110, Math.min(440, f0 * 0.5));
      const centerBase = Math.max(320, Math.min(6800, params.transientToneHz * (0.55 + harmLevel * 0.5)));
      const modRate = 0.28 + (params.pitchDecayMs / 160) * 1.15;
      const totalDur = Math.max(0.24, durationSec);
      const attackSec = Math.min(0.16, totalDur * 0.1);
      const releaseStart = params.tailShape === "tight" ? 0.62 : params.tailShape === "gated" ? 0.88 : 0.84;
      const crackleProb = hasCue(["vinyle", "vinyl", "dust", "poussier", "pluie", "rain"])
        ? 0.0012 + clickGain * 0.0028
        : 0.00025 + clickGain * 0.0012;

      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const u = Math.min(1, t / totalDur);
        const wn = nextRand();

        // Tuned harmonic pad voices with slow organic breathing detune
        let melodicPad = 0;
        for (let k = 0; k < chordRatios.length; k++) {
          const drift = 1 + 0.0028 * Math.sin(2 * Math.PI * (0.18 + k * 0.09) * t + k * 1.3 + vA);
          const hz = baseHz * chordRatios[k] * drift;
          const det = 1.003 + 0.0025 * (k % 2 === 0 ? 1 : -1) + harmLevel * 0.003;
          vPhases[k] += (2 * Math.PI * hz) / SAMPLE_RATE;
          vPhasesDet[k] += (2 * Math.PI * hz * det) / SAMPLE_RATE;
          const voiceWave =
            0.55 * Math.sin(vPhases[k]) +
            0.28 * Math.sin(vPhasesDet[k]) +
            0.17 * Math.sin(vPhases[k] * 2);
          const breath = 0.72 + 0.28 * Math.sin(2 * Math.PI * (0.22 + k * 0.11) * t + k * 2.1 + vC);
          const weight = k === 0 ? 0.85 : k <= 2 ? 1.0 : 0.7;
          melodicPad += voiceWave * breath * weight;
        }
        melodicPad /= chordRatios.length;

        // Warm pink noise air layer + optional vinyl/rain micro-crackle
        pink0 = 0.997 * pink0 + wn * 0.029;
        pink1 = 0.985 * pink1 + wn * 0.032;
        pink2 = 0.950 * pink2 + wn * 0.048;
        const pink = (pink0 + pink1 + pink2 + wn * 0.08) * 0.62;
        const crackle = Math.abs(nextRand()) > 1 - crackleProb ? nextRand() * (0.28 + clickGain * 0.35) : 0;

        // Slow resonant formant breathing filter on the air/grain bed
        const mod = Math.sin(2 * Math.PI * modRate * t + vA * 3.14) * 0.5 + 0.5;
        const fc = Math.max(220, Math.min(SAMPLE_RATE * 0.36, centerBase * (0.58 + 0.82 * mod)));
        const q = 0.9 + harmLevel * 2.4;
        const w0 = (2 * Math.PI * fc) / SAMPLE_RATE;
        const alpha = Math.sin(w0) / (2 * q);
        const a0 = 1 + alpha;
        const bp = (alpha / a0) * pink - (alpha / a0) * bpX2 - ((-2 * Math.cos(w0)) / a0) * bpY1 - ((1 - alpha) / a0) * bpY2;
        bpX2 = bpX1; bpX1 = pink; bpY2 = bpY1; bpY1 = bp;
        lp += (0.06 + 0.18 * (1 - drive * 0.35)) * (pink - lp);

        // Melodic harmonic bed carries the main energy (~68%), filtered noise texture enriches (~32%)
        const airBed = bp * 0.58 + lp * 0.30 + crackle * 0.45;
        const mixed = melodicPad * 0.92 + airBed * (0.34 + clickGain * 0.24);

        // High sustained RMS plateau across 84% of duration (smooth fade-in/fade-out)
        const atk = t < attackSec ? 0.5 - 0.5 * Math.cos((Math.PI * t) / attackSec) : 1;
        const rel = u > releaseStart ? Math.cos(((u - releaseStart) / Math.max(0.01, 1 - releaseStart)) * (Math.PI / 2)) : 1;
        const swell = 0.90 + 0.10 * Math.sin(2 * Math.PI * (0.35 + vA * 0.1) * t);
        rawTone[i] = mixed * atk * Math.max(0, rel) * swell;
      }
    } else if (type === "pluck") {
      // Keys Pluck: snappy modern keyboard pluck (saw-tri hybrid + FM tine click + resonant LP decay)
      let p1 = 0, p2 = 0, pFm = 0;
      let lp1 = 0, lp2 = 0;
      const pluckTau = Math.max(0.032, Math.min(0.26, bodySec * 0.42));
      const det = 1.004 + harmLevel * 0.004;
      const baseCut = Math.max(240, Math.min(2600, params.lowpassCutoffHz * 0.28));
      const envCut = Math.max(baseCut, Math.min(11000, params.lowpassCutoffHz * (0.85 + clickGain * 0.5)));
      const qRes = Math.min(0.55, 0.14 + (params.punchBoostDb / 9) * 0.28);

      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        p1 += f0 / SAMPLE_RATE;
        p2 += (f0 * det) / SAMPLE_RATE;
        if (p1 >= 1) p1 -= 1;
        if (p2 >= 1) p2 -= 1;
        pFm += (2 * Math.PI * f0 * 3.0) / SAMPLE_RATE;

        const saw1 = 2 * p1 - 1;
        const tri2 = 4 * Math.abs(p2 - 0.5) - 1;
        const tine = Math.sin(2 * Math.PI * p1 + Math.sin(pFm) * (1.2 + clickGain * 1.4)) * Math.exp(-t / 0.024);
        const osc = saw1 * 0.52 + tri2 * 0.36 + tine * (0.28 + clickGain * 0.35);

        const filtEnv = Math.exp(-t / Math.max(0.018, pluckTau * 0.58));
        const fc = baseCut + (envCut - baseCut) * filtEnv;
        const f = Math.min(0.62, (2 * Math.PI * fc) / SAMPLE_RATE);
        const fb = qRes * 3.0 * (lp1 - lp2);
        lp1 += f * (osc - lp1 + fb);
        lp2 += f * (lp1 - lp2);

        const atk = t < 0.0018 ? t / 0.0018 : 1;
        const env = params.tailShape === "gated" ? shapeEnv(t, bodySec * 0.72) : shapeEnv(t, pluckTau * 1.45);
        rawTone[i] = (lp2 * 0.85 + tine * 0.18) * atk * env;
      }
    } else if (type === "synth_lead") {
      // Synth Lead: 5 distinct archetypes (supersaw, fm, square/pwm, vocal formant, hard sync)
      const q = (prompt + " " + params.soundDesignNotes).toLowerCase();
      let arch = (variationSeed >>> 0) % 5;
      if (/supersaw|unison|wide|large|epais|épais|trance/.test(q)) arch = 0;
      else if (/\bfm\b|cyber|metal|métal|bell|clang|digital/.test(q)) arch = 1;
      else if (/square|chip|8bit|8-bit|retro|rétro|pwm|carre|carré|hollow/.test(q)) arch = 2;
      else if (/vocal|chant|formant|sing|voix|talk/.test(q)) arch = 3;
      else if (/hard|sync|screech|raw|indus|agressif|fold|dist/.test(q)) arch = 4;

      const vibHz = arch === 3 ? 5.2 + 0.4 * vA : 5.5 + 0.6 * vA;
      const scoop = arch === 4 ? 0.9 : arch === 1 ? 1.0 : 1.0 - 0.03 * Math.min(1, clickGain + 0.2);
      const glideSec = Math.max(0.012, Math.min(0.095, params.pitchDecayMs / 1000));
      const baseCut = Math.max(360, Math.min(5800, params.lowpassCutoffHz * (arch === 2 ? 0.42 : 0.52)));
      const peakCut = Math.max(baseCut, Math.min(12000, params.lowpassCutoffHz * (arch === 4 ? 1.35 : 1.15)));
      const reso = Math.min(0.68, (arch === 4 ? 0.34 : 0.16) + (params.punchBoostDb / 9) * 0.36);

      const uPh = new Float64Array(5);
      const uDet = [-0.019, -0.008, 0.0, 0.0085, 0.0195];
      let p1 = 0, p2 = 0, pSub = 0, pSync = 0, pMod = 0;
      let lp1 = 0, lp2 = 0, f1y1 = 0, f1y2 = 0, f2y1 = 0, f2y2 = 0;

      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const glide = 1 + (scoop - 1) * Math.exp(-t / glideSec);
        const vibEnv = t > vibratoDelaySec ? Math.min(1, (t - vibratoDelaySec) / 0.18) : 0;
        const vibDepth = arch === 3 ? 0.0095 : arch === 2 ? 0.003 : 0.0055;
        const vib = 1 + vibEnv * vibDepth * Math.sin(2 * Math.PI * vibHz * t);
        const hz = f0 * glide * vib;
        let osc = 0;

        if (arch === 0) {
          const spread = 0.65 + harmLevel * 0.95;
          let sum = 0;
          for (let k = 0; k < 5; k++) {
            uPh[k] += (hz * (1 + uDet[k] * spread)) / SAMPLE_RATE;
            if (uPh[k] >= 1) uPh[k] -= 1;
            sum += (2 * uPh[k] - 1) * (k === 2 ? 0.9 : 0.72);
          }
          pSub += (hz * 0.5) / SAMPLE_RATE;
          if (pSub >= 1) pSub -= 1;
          osc = sum * 0.25 + Math.sin(2 * Math.PI * pSub) * (0.2 + harmLevel * 0.16);
        } else if (arch === 1) {
          const ratio = ((variationSeed >>> 0) & 1) === 0 ? 2.0 : 3.0;
          p1 += hz / SAMPLE_RATE;
          pMod += (hz * ratio) / SAMPLE_RATE;
          pSub += (hz * (ratio * 1.5)) / SAMPLE_RATE;
          if (p1 >= 1) p1 -= 1;
          if (pMod >= 1) pMod -= 1;
          if (pSub >= 1) pSub -= 1;
          const idxEnv = 1.4 + (3.6 + clickGain * 2.8) * Math.exp(-t / Math.max(0.04, bodySec * 0.42));
          const mod = Math.sin(2 * Math.PI * pMod) * idxEnv + Math.sin(2 * Math.PI * pSub) * 0.85 * Math.exp(-t / 0.09);
          osc = Math.sin(2 * Math.PI * p1 + mod) * 0.88 + Math.sin(Math.PI * p1) * 0.22;
        } else if (arch === 2) {
          const pw = 0.5 + 0.28 * Math.sin(2 * Math.PI * (2.6 + Math.abs(vB)) * t);
          p1 += hz / SAMPLE_RATE;
          p2 += (hz * 2.0) / SAMPLE_RATE;
          if (p1 >= 1) p1 -= 1;
          if (p2 >= 1) p2 -= 1;
          const sq1 = p1 < pw ? 0.85 : -0.85;
          const sq2 = p2 < 0.25 ? 0.4 : -0.4;
          const raw = sq1 * 0.72 + sq2 * (0.28 + harmLevel * 0.25);
          osc = Math.round(raw * 6) / 6;
        } else if (arch === 3) {
          p1 += hz / SAMPLE_RATE;
          p2 += (hz * 1.004) / SAMPLE_RATE;
          if (p1 >= 1) p1 -= 1;
          if (p2 >= 1) p2 -= 1;
          const src = (2 * p1 - 1) * 0.58 + (2 * p2 - 1) * 0.42;
          const u = Math.min(1, t / Math.max(0.18, bodySec));
          const vf1 = 520 + 360 * Math.sin(Math.PI * u);
          const vf2 = 1150 + 1050 * (0.5 + 0.5 * Math.cos(Math.PI * u));
          const a1 = 0.96, a2 = 0.94;
          const y1 = (1 - a1) * src + 2 * a1 * Math.cos((2 * Math.PI * vf1) / SAMPLE_RATE) * f1y1 - a1 * a1 * f1y2;
          const y2 = (1 - a2) * src + 2 * a2 * Math.cos((2 * Math.PI * vf2) / SAMPLE_RATE) * f2y1 - a2 * a2 * f2y2;
          f1y2 = f1y1; f1y1 = y1;
          f2y2 = f2y1; f2y1 = y2;
          osc = src * 0.22 + (y1 * 0.72 + y2 * 0.52) * 0.95;
        } else {
          const syncMult = 1.65 + (2.2 + clickGain * 1.6) * Math.exp(-t / Math.max(0.035, bodySec * 0.46));
          p1 += hz / SAMPLE_RATE;
          if (p1 >= 1) { p1 -= 1; pSync = 0; }
          pSync += (hz * syncMult) / SAMPLE_RATE;
          if (pSync >= 1) pSync -= 1;
          const folded = Math.sin((2 * pSync - 1) * (2.6 + harmLevel * 2.2));
          pSub += (hz * 0.5) / SAMPLE_RATE;
          if (pSub >= 1) pSub -= 1;
          osc = folded * 0.72 + (2 * p1 - 1) * 0.28 + Math.sin(2 * Math.PI * pSub) * 0.22;
        }

        const fc = baseCut + (peakCut - baseCut) * (0.35 + 0.65 * Math.exp(-t / Math.max(0.06, bodySec * 0.55)));
        const f = Math.min(0.68, (2 * Math.PI * fc) / SAMPLE_RATE);
        lp1 += f * (osc - lp1 + reso * 2.6 * (lp1 - lp2));
        lp2 += f * (lp1 - lp2);

        const atkLen = arch === 3 ? 0.022 : 0.006;
        const atk = t < atkLen ? t / atkLen : 1;
        const env = params.tailShape === "gated" ? shapeEnv(t, bodySec) : shapeEnv(t, bodySec * 1.38);
        const sat = arch === 4 ? 1.9 + drive * 1.8 : 1.08 + drive * 0.9;
        rawTone[i] = Math.tanh(lp2 * sat) * atk * env;
      }
    } else if (type === "synth_pad") {
      // Synth Pad: 5 distinct archetypes (analog, glass fm, dark drone, choir formant, strings)
      const q = (prompt + " " + params.soundDesignNotes).toLowerCase();
      let arch = (variationSeed >>> 0) % 5;
      if (/glass|cristal|crystal|shimmer|\bfm\b|bell|glace|lumineu/.test(q)) arch = 1;
      else if (/dark|sombre|drone|sub|profond|deep|abyss/.test(q)) arch = 2;
      else if (/choir|choeur|vocal|voix|aah|ooh|angel/.test(q)) arch = 3;
      else if (/string|corde|ensemble|orchestr|symphon/.test(q)) arch = 4;
      else if (/analog|warm|chaud|vintage|tape|juno/.test(q)) arch = 0;

      const totalDur = Math.max(0.32, durationSec);
      const attackSec = Math.min(0.42, Math.max(0.04, totalDur * (arch === 1 ? 0.1 : 0.14 + (1 - clickGain) * 0.12)));
      const releaseStart = params.tailShape === "tight" ? 0.64 : params.tailShape === "gated" ? 0.88 : 0.78;
      const phases = new Float64Array(6);
      const modPhases = new Float64Array(6);
      let lp1 = 0, lp2 = 0, f1y1 = 0, f1y2 = 0, f2y1 = 0, f2y2 = 0;

      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const u = Math.min(1, t / totalDur);
        let sum = 0;

        if (arch === 0) {
          const ratios = [0.5, 1.0, 1.006, 1.498, 2.004];
          const detunes = [-0.011, -0.004, 0.005, 0.009, -0.007];
          for (let k = 0; k < 5; k++) {
            const drift = 1 + detunes[k] * (0.7 + harmLevel * 0.9) + 0.0022 * Math.sin(2 * Math.PI * (0.31 + k * 0.13) * t + k * 1.7 + vA);
            phases[k] += (f0 * 0.5 * ratios[k] * drift) / SAMPLE_RATE;
            if (phases[k] >= 1) phases[k] -= 1;
            const saw = 2 * phases[k] - 1;
            const tri = 4 * Math.abs(phases[k] - 0.5) - 1;
            sum += (saw * 0.55 + tri * 0.45) * (k === 0 ? 0.65 : k === 3 ? 0.55 : 0.82);
          }
          sum /= 5;
        } else if (arch === 1) {
          const cRat = [1.0, 1.498, 2.0, 3.003];
          const mRat = [2.0, 3.5, 4.0, 5.0];
          for (let k = 0; k < 4; k++) {
            phases[k] += (f0 * 0.5 * cRat[k] * (1 + 0.003 * Math.sin(2 * Math.PI * (0.4 + k * 0.17) * t))) / SAMPLE_RATE;
            modPhases[k] += (f0 * 0.5 * mRat[k]) / SAMPLE_RATE;
            if (phases[k] >= 1) phases[k] -= 1;
            if (modPhases[k] >= 1) modPhases[k] -= 1;
            const idx = (0.6 + harmLevel * 1.2) * (0.45 + 0.55 * Math.sin(Math.PI * u + k * 0.7));
            sum += Math.sin(2 * Math.PI * phases[k] + Math.sin(2 * Math.PI * modPhases[k]) * idx) * (k === 3 ? 0.35 : 0.72);
          }
          sum /= 3.6;
        } else if (arch === 2) {
          const m7 = [0.5, 1.0, 1.1892, 1.7818];
          for (let k = 0; k < 4; k++) {
            phases[k] += (f0 * 0.5 * m7[k] * (1 + 0.004 * (k - 1.5))) / SAMPLE_RATE;
            if (phases[k] >= 1) phases[k] -= 1;
            sum += (Math.sin(2 * Math.PI * phases[k]) * 0.65 + (2 * phases[k] - 1) * 0.35) * (k === 0 ? 1.05 : 0.62);
          }
          sum /= 3.4;
        } else if (arch === 3) {
          const ch = [1.0, 1.005, 1.498, 2.002];
          let raw = 0;
          for (let k = 0; k < 4; k++) {
            const vib = 1 + 0.0045 * Math.sin(2 * Math.PI * (4.6 + k * 0.35) * t + k);
            phases[k] += (f0 * 0.5 * ch[k] * vib) / SAMPLE_RATE;
            if (phases[k] >= 1) phases[k] -= 1;
            raw += (2 * phases[k] - 1) * 0.28;
          }
          const vf1 = 440 + 360 * (0.5 + 0.5 * Math.sin(2 * Math.PI * 0.55 * t));
          const vf2 = 860 + 480 * (0.5 + 0.5 * Math.cos(2 * Math.PI * 0.42 * t));
          const a1 = 0.962, a2 = 0.948;
          const y1 = (1 - a1) * raw + 2 * a1 * Math.cos((2 * Math.PI * vf1) / SAMPLE_RATE) * f1y1 - a1 * a1 * f1y2;
          const y2 = (1 - a2) * raw + 2 * a2 * Math.cos((2 * Math.PI * vf2) / SAMPLE_RATE) * f2y1 - a2 * a2 * f2y2;
          f1y2 = f1y1; f1y1 = y1;
          f2y2 = f2y1; f2y1 = y2;
          sum = y1 * 0.72 + y2 * 0.48 + raw * 0.14;
        } else {
          const sDet = [-0.014, -0.007, -0.002, 0.0025, 0.008, 0.015];
          for (let k = 0; k < 6; k++) {
            const ens = 1 + sDet[k] + 0.0038 * Math.sin(2 * Math.PI * (1.2 + k * 0.37) * t + k * 1.1);
            const oct = k === 5 ? 2.0 : 1.0;
            phases[k] += (f0 * 0.5 * oct * ens) / SAMPLE_RATE;
            if (phases[k] >= 1) phases[k] -= 1;
            sum += (2 * phases[k] - 1) * (k === 5 ? 0.55 : 0.78);
          }
          sum /= 5.2;
        }

        const lfo = 0.5 + 0.5 * Math.sin(2 * Math.PI * (0.45 + (params.pitchDecayMs / 160) * 1.2) * t + vB * Math.PI);
        const cutScale = arch === 2 ? 0.22 : arch === 1 || arch === 4 ? 0.72 : 0.42;
        const fc = Math.max(220, Math.min(9200, params.lowpassCutoffHz * (cutScale + 0.42 * lfo)));
        const f = Math.min(0.6, (2 * Math.PI * fc) / SAMPLE_RATE);
        lp1 += f * (sum - lp1);
        lp2 += f * (lp1 - lp2);

        const atk = t < attackSec ? 0.5 - 0.5 * Math.cos((Math.PI * t) / attackSec) : 1;
        const rel = u > releaseStart ? Math.cos(((u - releaseStart) / Math.max(0.01, 1 - releaseStart)) * (Math.PI / 2)) : 1;
        rawTone[i] = Math.tanh(lp2 * (arch === 2 ? 1.75 : 1.48)) * atk * Math.max(0, rel);
      }
    } else if (type === "synth_stab") {
      // Synth Stab: 5 distinct archetypes (minor, major, M1 organ/FM, rave hoover, sus2 ethereal)
      const q = (prompt + " " + params.soundDesignNotes).toLowerCase();
      let arch = (variationSeed >>> 0) % 5;
      if (/organ|orgue|\bm1\b|\bfm\b|donk|garage|ukg/.test(q)) arch = 2;
      else if (/rave|hoover|90s|oldschool|dist|hard|agressif/.test(q)) arch = 3;
      else if (/sus|ether|éther|space|dream|reve|rêve|ambient|quart/.test(q)) arch = 4;
      else if (/maj|happy|bright|lumineu|uplift|soleil|house/.test(q)) arch = 1;
      else if (/min|deep|sombre|dark|techno|dub/.test(q)) arch = 0;

      const chord =
        arch === 1 ? [1.0, 1.2599, 1.4983, 1.8877] :
        arch === 2 ? [1.0, 1.1892, 1.4983, 2.0] :
        arch === 3 ? [1.0, 1.4983, 2.0, 2.3784] :
        arch === 4 ? [1.0, 1.1225, 1.4983, 2.2449] :
        [1.0, 1.1892, 1.4983, 1.7818];

      const phasesA = new Float64Array(4);
      const phasesB = new Float64Array(4);
      let lp1 = 0, lp2 = 0;
      const stabTau = Math.max(0.045, Math.min(0.34, bodySec * (arch === 2 ? 0.36 : arch === 4 ? 0.68 : 0.48)));
      const baseCut = Math.max(240, Math.min(3200, params.lowpassCutoffHz * (arch === 3 ? 0.36 : 0.28)));
      const peakCut = Math.max(baseCut, Math.min(12000, params.lowpassCutoffHz * (arch === 1 || arch === 3 ? 1.22 : 1.08)));
      const reso = Math.min(0.66, (arch === 3 ? 0.32 : 0.2) + (params.punchBoostDb / 9) * 0.34);

      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const raveBend = arch === 3 ? 1 - 0.14 * Math.exp(-t / 0.048) : 1;
        let sum = 0;
        for (let k = 0; k < 4; k++) {
          const hz = f0 * 0.5 * chord[k] * raveBend;
          phasesA[k] += hz / SAMPLE_RATE;
          const det = arch === 3 ? 1.018 : arch === 4 ? 1.009 : 1.005 + harmLevel * 0.005;
          phasesB[k] += (hz * det) / SAMPLE_RATE;
          if (phasesA[k] >= 1) phasesA[k] -= 1;
          if (phasesB[k] >= 1) phasesB[k] -= 1;

          if (arch === 2) {
            const fmClick = Math.sin(2 * Math.PI * phasesA[k] * 4) * (1.5 * Math.exp(-t / 0.025));
            sum += Math.sin(2 * Math.PI * phasesA[k] + fmClick) * 0.55 + Math.sin(2 * Math.PI * phasesA[k] * 2) * 0.32 + Math.sin(2 * Math.PI * phasesB[k] * 3) * 0.2;
          } else if (arch === 4) {
            const tri = 4 * Math.abs(phasesA[k] - 0.5) - 1;
            sum += tri * 0.62 + (2 * phasesB[k] - 1) * 0.38;
          } else {
            sum += (2 * phasesA[k] - 1) * 0.5 + (2 * phasesB[k] - 1) * 0.5;
          }
        }
        sum *= 0.25;

        const fc = baseCut + (peakCut - baseCut) * Math.exp(-t / Math.max(0.022, stabTau * 0.55));
        const f = Math.min(0.66, (2 * Math.PI * fc) / SAMPLE_RATE);
        lp1 += f * (sum - lp1 + reso * 2.9 * (lp1 - lp2));
        lp2 += f * (lp1 - lp2);

        const atkLen = arch === 4 ? 0.012 : 0.0025;
        const atk = t < atkLen ? t / atkLen : 1;
        const env = params.tailShape === "gated" ? shapeEnv(t, bodySec * 0.65) : shapeEnv(t, stabTau * 1.25);
        const sat = arch === 3 ? 2.1 + drive * 1.9 : 1.15 + drive * 1.1;
        rawTone[i] = Math.tanh(lp2 * sat) * atk * env;
      }
    } else if (type === "synth_acid") {
      // Synth Acid 303: 5 distinct archetypes (saw, square, scream, drive/fuzz, liquid)
      const q = (prompt + " " + params.soundDesignNotes).toLowerCase();
      let arch = (variationSeed >>> 0) % 5;
      if (/square|carre|carré|hollow|wood|sub|rubber/.test(q)) arch = 1;
      else if (/scream|cri|self|hurl|whistle|high-q|peak/.test(q)) arch = 2;
      else if (/drive|fuzz|dist|indus|hard|raw|rave|overdrive/.test(q)) arch = 3;
      else if (/liquid|psy|bubble|bulle|band|trance|squish/.test(q)) arch = 4;
      else if (/saw|classic|tb|303|squelch/.test(q)) arch = 0;

      let phase = 0, lp1 = 0, lp2 = 0, lp3 = 0;
      const accentTau = Math.max(0.028, Math.min(0.3, bodySec * (arch === 2 ? 0.52 : arch === 4 ? 0.44 : 0.34)));
      const baseCut = Math.max(85, Math.min(2200, params.lowpassCutoffHz * (arch === 1 ? 0.12 : arch === 4 ? 0.24 : 0.16)));
      const peakCut = Math.max(baseCut, Math.min(10800, baseCut + (0.45 + clickGain * 0.78) * (arch === 2 ? 8400 : 6200)));
      const reso = Math.min(0.96, (arch === 2 ? 0.86 : arch === 4 ? 0.74 : 0.58) + (params.punchBoostDb / 9) * 0.26);

      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const slideAmt = arch === 4 ? 0.3 : arch === 2 ? 0.22 : 0.14;
        const slide = arch === 4
          ? 1 + slideAmt * Math.exp(-t / 0.065) * Math.cos(2 * Math.PI * 6 * t)
          : 1 + slideAmt * Math.exp(-t / Math.max(0.012, params.pitchDecayMs / 1000));
        phase += (f0 * slide) / SAMPLE_RATE;
        if (phase >= 1) phase -= 1;

        const saw = 2 * phase - 1;
        const sq = phase < 0.5 ? 0.88 : -0.88;
        let osc = saw;
        if (arch === 1) osc = sq * 0.84 + saw * 0.16;
        else if (arch === 2) osc = saw * 0.75 + sq * 0.25;
        else if (arch === 3) osc = Math.tanh(saw * 2.6) * 0.78 + sq * 0.28;
        else if (arch === 4) osc = Math.sin(2 * Math.PI * phase) * 0.32 + saw * 0.68;

        const fEnv = Math.exp(-t / accentTau);
        const fc = baseCut + (peakCut - baseCut) * fEnv * fEnv;
        const f = Math.min(0.7, (2 * Math.PI * fc) / SAMPLE_RATE);
        lp1 += f * (osc - lp1 - reso * 3.9 * Math.tanh(lp3 * (arch === 2 ? 1.45 : 1.15)));
        lp2 += f * (lp1 - lp2);
        lp3 += f * (lp2 - lp3);

        let sig = arch === 4 ? lp2 - lp3 * 0.55 : lp3;
        if (arch === 3) {
          sig = sig >= 0 ? Math.tanh(sig * (3.6 + drive * 3.0)) : Math.tanh(sig * (2.2 + drive * 2.4));
        } else {
          sig = Math.tanh(sig * (1.55 + drive * 2.1));
        }

        const atk = t < 0.0025 ? t / 0.0025 : 1;
        const env = params.tailShape === "gated" ? shapeEnv(t, bodySec * 0.82) : shapeEnv(t, bodySec * 0.96);
        rawTone[i] = sig * atk * env;
      }
    } else if (type === "synth_brass") {
      // Synth Brass: 5 distinct archetypes (80s OB, FM DX7, cinema braam, warm horn, funk staccato)
      const q = (prompt + " " + params.soundDesignNotes).toLowerCase();
      let arch = (variationSeed >>> 0) % 5;
      if (/\bfm\b|\bdx\b|dx7|metal|métal|glass|digital|sharp/.test(q)) arch = 1;
      else if (/cinema|cinéma|braam|epic|épic|horn|sub|fifth|sombre|dark/.test(q)) arch = 2;
      else if (/warm|chaud|soft|doux|muted|sourd|tri|feutr/.test(q)) arch = 3;
      else if (/funk|stacc|punch|pop|short|court|sec|snappy/.test(q)) arch = 4;
      else if (/80s|juno|\bob\b|synthwave|retro|rétro|analog|poly/.test(q)) arch = 0;

      const phases = new Float64Array(4);
      const detunes = [-0.009, -0.003, 0.003, 0.0095];
      let pMod = 0, lp1 = 0, lp2 = 0;
      const scoopSec = Math.max(0.016, Math.min(0.08, params.pitchDecayMs / 1000));
      const bloomSec = arch === 4 ? 0.018 : arch === 2 ? 0.14 : Math.max(0.032, Math.min(0.16, 0.045 + (1 - clickGain) * 0.095));
      const baseCut = Math.max(180, Math.min(2200, params.lowpassCutoffHz * (arch === 3 ? 0.16 : 0.22)));
      const peakCut = Math.max(baseCut, Math.min(11000, params.lowpassCutoffHz * (arch === 3 ? 0.56 : arch === 4 ? 1.15 : 0.92)));

      for (let i = 0; i < length; i++) {
        const t = i / SAMPLE_RATE;
        const scoopAmt = arch === 4 ? 0.038 : arch === 2 ? 0.015 : 0.022;
        const scoop = 1 - scoopAmt * Math.exp(-t / scoopSec);
        let sum = 0;

        if (arch === 1) {
          phases[0] += (f0 * scoop) / SAMPLE_RATE;
          pMod += (f0 * scoop) / SAMPLE_RATE;
          if (phases[0] >= 1) phases[0] -= 1;
          if (pMod >= 1) pMod -= 1;
          const fmIdx = 1.1 + 3.2 * (1 - Math.exp(-t / 0.028)) * Math.exp(-t / Math.max(0.14, bodySec * 0.72));
          sum = Math.sin(2 * Math.PI * phases[0] + Math.sin(2 * Math.PI * pMod) * fmIdx) * 0.85
              + Math.sin(2 * Math.PI * phases[0] * 1.005 + Math.sin(2 * Math.PI * pMod * 2) * (fmIdx * 0.42)) * 0.42;
        } else if (arch === 2) {
          const cRat = [0.5, 0.503, 0.749, 1.002];
          for (let k = 0; k < 4; k++) {
            phases[k] += (f0 * scoop * cRat[k]) / SAMPLE_RATE;
            if (phases[k] >= 1) phases[k] -= 1;
            sum += (2 * phases[k] - 1) * (k === 0 ? 0.95 : 0.7);
          }
          sum *= 0.3;
        } else if (arch === 3) {
          for (let k = 0; k < 4; k++) {
            phases[k] += (f0 * scoop * (1 + detunes[k] * 0.55)) / SAMPLE_RATE;
            if (phases[k] >= 1) phases[k] -= 1;
            const tri = 4 * Math.abs(phases[k] - 0.5) - 1;
            sum += tri * 0.72 + (2 * phases[k] - 1) * 0.28;
          }
          sum *= 0.28;
        } else {
          const spread = arch === 4 ? 0.45 : 0.7 + harmLevel * 0.8;
          for (let k = 0; k < 4; k++) {
            phases[k] += (f0 * scoop * (1 + detunes[k] * spread)) / SAMPLE_RATE;
            if (phases[k] >= 1) phases[k] -= 1;
            sum += 2 * phases[k] - 1;
          }
          sum *= 0.25;
        }

        const bloomTau = arch === 4 ? Math.max(0.08, bodySec * 0.42) : Math.max(0.28, bodySec * 1.15);
        const bloom = (1 - Math.exp(-t / bloomSec)) * Math.exp(-t / bloomTau);
        const fc = baseCut + (peakCut - baseCut) * bloom;
        const f = Math.min(0.66, (2 * Math.PI * fc) / SAMPLE_RATE);
        lp1 += f * (sum - lp1 + (arch === 4 ? 0.95 : 0.72) * (lp1 - lp2));
        lp2 += f * (lp1 - lp2);

        const atkSec = arch === 4 ? 0.005 : arch === 2 ? 0.042 : 0.018;
        const atk = t < atkSec ? 0.5 - 0.5 * Math.cos((Math.PI * t) / atkSec) : 1;
        const envTau = arch === 4 ? bodySec * 0.58 : params.tailShape === "gated" ? bodySec : bodySec * 1.35;
        const env = shapeEnv(t, envTau);
        const sat = arch === 2 ? 1.85 + drive * 1.6 : 1.2 + drive * 0.95;
        rawTone[i] = Math.tanh(lp2 * sat) * atk * env;
      }
    }

    const toneBuf = offline.createBuffer(1, length, SAMPLE_RATE);
    toneBuf.copyToChannel(rawTone, 0);
    const toneSrc = offline.createBufferSource();
    toneSrc.buffer = toneBuf;

    const bodyEq = offline.createBiquadFilter();
    bodyEq.type = "peaking";
    bodyEq.frequency.value = Math.max(
      120,
      Math.min(2400, f0 * (type === "violin" || type === "accordion" || type === "trumpet" ? 1.8 : 1.3))
    );
    bodyEq.Q.value = 1.0;
    bodyEq.gain.value = Math.max(0, Math.min(9, params.punchBoostDb * 0.55));

    const shaper = offline.createWaveShaper();
    shaper.curve = createSaturationCurve(drive * 0.55);
    shaper.oversample = "4x";

    const dcHpf = offline.createBiquadFilter();
    dcHpf.type = "highpass";
    dcHpf.frequency.value = 35;

    const masterLpf = offline.createBiquadFilter();
    masterLpf.type = "lowpass";
    masterLpf.frequency.value = Math.max(450, Math.min(14000, params.lowpassCutoffHz));
    masterLpf.Q.value = 0.707;

    toneSrc.connect(bodyEq);
    bodyEq.connect(shaper);
    shaper.connect(dcHpf);
    dcHpf.connect(masterLpf);
    masterLpf.connect(offline.destination);
    toneSrc.start(0);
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

export function applyPostBufferTransform(
  source: AudioBuffer,
  reverse: boolean,
  targetPeakDb: number,
  channelMode: "mono" | "stereo" = "stereo"
): { audioBuffer: AudioBuffer; waveform: Float32Array; peakDb: number; rmsDb: number } {
  const numChannels = Math.max(2, source.numberOfChannels);
  const len = source.length;
  const sr = source.sampleRate;
  const out = new AudioBuffer({
    length: len,
    numberOfChannels: numChannels,
    sampleRate: sr,
  });

  const srcL = source.getChannelData(0);
  const srcR = source.numberOfChannels > 1 ? source.getChannelData(1) : srcL;

  const workL = new Float32Array(len);
  const workR = new Float32Array(len);

  // 1-pole crossover (~180 Hz) keeps sub-bass strictly centered in stereo mode
  const lpAlpha = 1 - Math.exp((-2 * Math.PI * 180) / Math.max(8000, sr));
  const delaySamples = Math.max(12, Math.min(len - 1, Math.round(sr * 0.0068)));
  const sideDelayBuf = new Float32Array(delaySamples);
  let lpMid = 0;
  let dIdx = 0;

  let maxAbs = 0;
  for (let i = 0; i < len; i++) {
    const srcIdx = reverse ? len - 1 - i : i;
    const lIn = srcL[srcIdx];
    const rIn = srcR[srcIdx];
    const mid = 0.5 * (lIn + rIn);
    const sideIn = 0.5 * (lIn - rIn);

    if (channelMode === "mono") {
      workL[i] = mid;
      workR[i] = mid;
    } else {
      lpMid += lpAlpha * (mid - lpMid);
      const hiMid = mid - lpMid;
      const delayedHi = sideDelayBuf[dIdx];
      sideDelayBuf[dIdx] = hiMid;
      dIdx = (dIdx + 1) % delaySamples;

      // Mono-compatible complementary high-band side (sub stays 100% centered!)
      const wideSide = sideIn * 1.15 + delayedHi * 0.36;
      workL[i] = lpMid + hiMid + wideSide;
      workR[i] = lpMid + hiMid - wideSide;
    }

    const aL = Math.abs(workL[i]);
    const aR = Math.abs(workR[i]);
    if (aL > maxAbs) maxAbs = aL;
    if (aR > maxAbs) maxAbs = aR;
  }

  const targetLin = Math.pow(10, Math.max(-24, Math.min(0, targetPeakDb)) / 20);
  const gain = maxAbs > 1e-5 ? targetLin / maxAbs : 1;

  const dstL = out.getChannelData(0);
  const dstR = out.getChannelData(1);
  let finalPeak = 0;
  let squares = 0;
  for (let i = 0; i < len; i++) {
    const sL = Math.max(-1, Math.min(1, workL[i] * gain));
    const sR = Math.max(-1, Math.min(1, workR[i] * gain));
    dstL[i] = sL;
    dstR[i] = sR;
    const a = Math.max(Math.abs(sL), Math.abs(sR));
    if (a > finalPeak) finalPeak = a;
    squares += 0.5 * (sL * sL + sR * sR);
  }

  const rms = Math.sqrt(squares / Math.max(1, len));
  return {
    audioBuffer: out,
    waveform: downsampleWaveform(dstL, 160),
    peakDb: finalPeak > 0 ? Number((20 * Math.log10(finalPeak)).toFixed(1)) : -60,
    rmsDb: rms > 0 ? Number((20 * Math.log10(rms)).toFixed(1)) : -60,
  };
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

export function playAudioBuffer(
  buffer: AudioBuffer,
  gain = 0.92,
  playbackRate = 1.0
): AudioBufferSourceNode {
  const ctx = getPlaybackAudioContext();
  const src = ctx.createBufferSource();
  src.buffer = buffer;
  src.playbackRate.value = Math.max(0.25, Math.min(4.0, playbackRate));

  const gainNode = ctx.createGain();
  gainNode.gain.value = gain;

  src.connect(gainNode);
  gainNode.connect(ctx.destination);
  src.start(0);
  return src;
}
