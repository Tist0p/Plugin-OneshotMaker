#pragma once

#include "PromptConditioner.h"
#include <cstdint>
#include <vector>

/**
 * Returns true if a local offline Piper TTS binary and language ONNX voice model
 * are installed (zero network calls).
 */
bool isLocalPiperAvailable(bool isFrench);

/**
 * 100% offline FR/EN vocal synthesizer.
 * Uses local Piper ONNX TTS (when installed in ~/Documents/OneShotForge/models/tts/
 * or PATH / OSF_PIPER_BIN) with full DSP voice-profile shaping, and seamlessly falls
 * back to the built-in G2P + 3-formant glottal engine when Piper is absent.
 * Renders directly to mono PCM float32 so oscilloscope, DSP faders, reverse/norm,
 * loop playback, WAV/MP3 export, and FL Studio drag-drop all work identically.
 */
void synthesizePhysicalVocal(bool isFrench,
                             const KickDspParams& params,
                             std::vector<float>& out,
                             uint64_t variationSeed,
                             double sampleRate,
                             bool* usedPiperOut = nullptr);
