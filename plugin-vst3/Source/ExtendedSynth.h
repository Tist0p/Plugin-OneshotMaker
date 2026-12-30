#pragma once

#include "PromptConditioner.h"
#include <juce_core/juce_core.h>
#include <cstdint>
#include <vector>

namespace ExtendedSynth
{
    /** Retourne true pour les 36 types étendus (IDs 24..59). */
    bool isExtendedSound(int soundType) noexcept;

    /** Libellé d'état FR pour la barre de statut du plugin. */
    juce::String getStatusLabel(int soundType);

    /**
     * Synthèse stéréo 44.1 kHz (ou sampleRate arbitraire) avec 4 à 6 archétypes
     * pilotés par le prompt texte, variation déterministe par seed et pièce stéréo.
     * Retourne true si soundType est pris en charge (24..59).
     */
    bool renderStereo(int soundType,
                      const KickDspParams& params,
                      const juce::String& prompt,
                      uint64_t variationSeed,
                      double sampleRate,
                      std::vector<float>& outL,
                      std::vector<float>& outR);
}
