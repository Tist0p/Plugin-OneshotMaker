#pragma once

#include "PromptConditioner.h"
#include <cstdint>
#include <vector>

/**
 * 100% offline FR/EN G2P + 3-formant glottal vocal synthesizer.
 * Renders directly to mono PCM float32 so oscilloscope, DSP faders, reverse/norm,
 * loop playback, WAV/MP3 export, and FL Studio drag-drop all work identically.
 */
void synthesizePhysicalVocal(bool isFrench,
                             const KickDspParams& params,
                             std::vector<float>& out,
                             uint64_t variationSeed,
                             double sampleRate);
