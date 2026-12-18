import React, { useState } from "react";
import { Check, Loader2, Play, Star, Trash2 } from "lucide-react";
import type { GeneratedSample } from "../types/plugin";

interface SampleHistoryRackProps {
  samples: GeneratedSample[];
  activeId: string | null;
  onSelect: (sample: GeneratedSample) => void;
  onPlaySample: (sample: GeneratedSample) => void;
  onDelete: (id: string) => void;
  onRateSample: (id: string, rating: number) => void;
  onSubmitFeedback: (sample: GeneratedSample) => void;
}

export const SampleHistoryRack: React.FC<SampleHistoryRackProps> = ({
  samples,
  activeId,
  onSelect,
  onPlaySample,
  onDelete,
  onRateSample,
  onSubmitFeedback,
}) => {
  const [hoveredRatings, setHoveredRatings] = useState<Record<string, number>>({});

  if (samples.length === 0) {
    return (
      <div className="hw-subpanel px-6 py-8 text-center">
        <p className="text-sm font-medium text-[#DCE2EA]">
          Aucun sample généré dans cette session
        </p>
        <p className="text-xs text-[#7F8A99] mt-1">
          Saisissez un prompt ci-dessus et cliquez sur Générer le One-Shot pour construire votre banque et noter vos sons sur 5 étoiles.
        </p>
      </div>
    );
  }

  return (
    <div className="hw-subpanel overflow-hidden">
      <div className="divide-y divide-white/[0.06]">
        {samples.map((sample) => {
          const isSelected = sample.id === activeId;
          const currentRating = sample.rating ?? 0;
          const previewRating = hoveredRatings[sample.id] ?? currentRating;
          const canSubmit = currentRating >= 1 && !sample.feedbackSubmitting;

          return (
            <div
              key={sample.id}
              className={`flex flex-col lg:flex-row lg:items-center justify-between gap-3 px-4 py-3 transition-colors ${
                isSelected ? "bg-[#152028]/80" : "hover:bg-[#151920]/70"
              }`}
            >
              <div className="flex items-center gap-3 min-w-0 flex-1">
                <button
                  type="button"
                  onClick={() => onPlaySample(sample)}
                  aria-label={`Écouter ${sample.params.suggestedFilename}`}
                  className="hw-btn-3d w-9 h-9 shrink-0"
                >
                  <Play className="w-3.5 h-3.5 fill-current hw-led-icon" />
                </button>

                <button
                  type="button"
                  onClick={() => onSelect(sample)}
                  className="text-left min-w-0 flex-1 cursor-pointer"
                >
                  <div className="flex items-center gap-2 min-w-0">
                    <span className="text-sm font-mono font-medium text-[#DCE2EA] truncate">
                      {sample.params.suggestedFilename}.wav
                    </span>
                  </div>
                  <div className="flex items-center gap-2 text-xs text-[#7F8A99] mt-0.5 truncate">
                    <span className="font-mono text-[#7EE8FF] uppercase">{sample.soundType}</span>
                    <span aria-hidden="true">·</span>
                    <span>{sample.genre}</span>
                    <span aria-hidden="true">·</span>
                    <span className="font-mono">{sample.params.endFreqHz} Hz</span>
                    <span aria-hidden="true">·</span>
                    <span className="font-mono">{sample.params.durationMs} ms</span>
                    <span aria-hidden="true">·</span>
                    <span className="truncate">{sample.prompt}</span>
                  </div>
                </button>
              </div>

              <div className="flex flex-wrap items-center justify-end gap-2.5 shrink-0">
                {/* 5-star human feedback selector + 3D Submit button */}
                <div
                  className="flex items-center gap-2 bg-[#06080b] border border-[#262d37] rounded-[2px] px-2.5 py-1 shadow-[inset_0_1px_4px_rgba(0,0,0,0.85)]"
                  onMouseLeave={() =>
                    setHoveredRatings((prev) => {
                      if (!(sample.id in prev)) return prev;
                      const next = { ...prev };
                      delete next[sample.id];
                      return next;
                    })
                  }
                >
                  <div
                    role="group"
                    aria-label={`Noter ${sample.params.suggestedFilename} sur 5`}
                    className="flex items-center gap-0.5"
                  >
                    {[1, 2, 3, 4, 5].map((starValue) => {
                      const active = starValue <= previewRating;
                      return (
                        <button
                          key={starValue}
                          type="button"
                          onMouseEnter={() =>
                            setHoveredRatings((prev) => ({ ...prev, [sample.id]: starValue }))
                          }
                          onClick={() => onRateSample(sample.id, starValue)}
                          aria-label={`${starValue} étoile${starValue > 1 ? "s" : ""}`}
                          title={`Noter ${starValue}/5`}
                          className="p-0.5 transition-transform hover:scale-110 cursor-pointer"
                        >
                          <Star
                            className={`w-4 h-4 transition-colors ${
                              active
                                ? "text-[#7EE8FF] fill-[#7EE8FF] drop-shadow-[0_0_5px_rgba(126,232,255,0.7)]"
                                : "text-[#424d5e] hover:text-[#7F8C9F]"
                            }`}
                          />
                        </button>
                      );
                    })}
                  </div>

                  <button
                    type="button"
                    disabled={!canSubmit}
                    onClick={() => onSubmitFeedback(sample)}
                    className={`hw-btn-3d px-2.5 py-1 text-xs font-semibold whitespace-nowrap ${
                      sample.feedbackSubmitted
                        ? "hw-btn-3d-ok"
                        : currentRating >= 1
                        ? "hw-btn-3d-primary"
                        : ""
                    }`}
                  >
                    {sample.feedbackSubmitting ? (
                      <>
                        <Loader2 className="w-3 h-3 animate-spin hw-led-icon" />
                        <span>Envoi…</span>
                      </>
                    ) : sample.feedbackSubmitted ? (
                      <>
                        <Check className="w-3 h-3" />
                        <span>Envoyé ({currentRating}/5)</span>
                      </>
                    ) : (
                      <span>Submit</span>
                    )}
                  </button>
                </div>

                <button
                  type="button"
                  onClick={() => onSelect(sample)}
                  className={`hw-btn-3d px-3 py-1.5 text-xs font-semibold whitespace-nowrap ${
                    isSelected ? "hw-btn-3d-active" : ""
                  }`}
                >
                  <span className="hw-led-pip" aria-hidden="true" />
                  <span>{isSelected ? "Chargé" : "Charger"}</span>
                </button>
                <button
                  type="button"
                  onClick={() => onDelete(sample.id)}
                  aria-label={`Supprimer ${sample.params.suggestedFilename}`}
                  className="hw-btn-3d p-2 hover:text-[#FCA5A5]"
                >
                  <Trash2 className="w-3.5 h-3.5 hw-led-icon" />
                </button>
              </div>
            </div>
          );
        })}
      </div>
    </div>
  );
};
