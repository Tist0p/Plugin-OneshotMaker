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
        <p className="text-sm font-medium text-[#DCE4EE]">
          Aucun sample généré dans cette session
        </p>
        <p className="text-xs text-[#8592A3] mt-1">
          Saisissez un prompt ci-dessus et cliquez sur Générer le One-Shot pour construire votre banque et noter vos sons sur 5 étoiles.
        </p>
      </div>
    );
  }

  return (
    <div className="hw-subpanel overflow-hidden">
      <div className="divide-y divide-[#2B3340]">
        {samples.map((sample) => {
          const isSelected = sample.id === activeId;
          const currentRating = sample.rating ?? 0;
          const previewRating = hoveredRatings[sample.id] ?? currentRating;
          const canSubmit = currentRating >= 1 && !sample.feedbackSubmitting;

          return (
            <div
              key={sample.id}
              className={`flex flex-col lg:flex-row lg:items-center justify-between gap-3 px-4 py-2.5 transition-colors duration-[140ms] ${
                isSelected ? "bg-[#19232E]" : "hover:bg-[#1E2530]"
              }`}
            >
              <div className="flex items-center gap-3 min-w-0 flex-1">
                <button
                  type="button"
                  onClick={() => onPlaySample(sample)}
                  aria-label={`Écouter ${sample.params.suggestedFilename}`}
                  className="hw-btn-3d w-8 h-8 shrink-0"
                >
                  <Play className="w-3.5 h-3.5 fill-current hw-led-icon" strokeWidth={1.5} />
                </button>

                <button
                  type="button"
                  onClick={() => onSelect(sample)}
                  className="text-left min-w-0 flex-1 cursor-pointer"
                >
                  <div className="flex items-center gap-2 min-w-0">
                    <span className="text-sm font-mono font-medium text-[#DCE4EE] truncate">
                      {sample.params.suggestedFilename}.wav
                    </span>
                  </div>
                  <div className="flex items-center gap-2 text-xs text-[#8592A3] mt-0.5 truncate">
                    <span className="font-mono text-[10px] tracking-[0.08em] uppercase" style={{ color: "var(--hw-accent)" }}>
                      {sample.soundType}
                    </span>
                    <span aria-hidden="true" className="text-[#3A4556]">·</span>
                    <span>{sample.genre}</span>
                    <span aria-hidden="true" className="text-[#3A4556]">·</span>
                    <span className="font-mono tabular-nums">{sample.params.endFreqHz} Hz</span>
                    <span aria-hidden="true" className="text-[#3A4556]">·</span>
                    <span className="font-mono tabular-nums">{sample.params.durationMs} ms</span>
                    <span aria-hidden="true" className="text-[#3A4556]">·</span>
                    <span className="truncate">{sample.prompt}</span>
                  </div>
                </button>
              </div>

              <div className="flex flex-wrap items-center justify-end gap-2 shrink-0">
                <div
                  className="flex items-center gap-2 bg-[#0E1116] border border-[#2B3340] rounded-[2px] px-2 py-1"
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
                          className="p-0.5 cursor-pointer"
                        >
                          <Star
                            strokeWidth={1.5}
                            className={`w-3.5 h-3.5 transition-colors duration-[120ms] ${
                              active
                                ? "text-[var(--hw-accent)] fill-[var(--hw-accent)]"
                                : "text-[#424F63] hover:text-[#8592A3]"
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
                    className={`hw-btn-3d px-2.5 py-1 text-[11px] font-semibold whitespace-nowrap tabular-nums ${
                      sample.feedbackSubmitted
                        ? "hw-btn-3d-ok"
                        : currentRating >= 1
                        ? "hw-btn-3d-primary"
                        : ""
                    }`}
                  >
                    {sample.feedbackSubmitting ? (
                      <>
                        <Loader2 className="w-3 h-3 animate-spin hw-led-icon" strokeWidth={1.5} />
                        <span>Envoi…</span>
                      </>
                    ) : sample.feedbackSubmitted ? (
                      <>
                        <Check className="w-3 h-3" strokeWidth={1.5} />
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
                  className={`hw-btn-3d px-3 py-1.5 text-[11px] font-semibold whitespace-nowrap ${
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
                  className="hw-btn-3d p-1.5 hover:text-[#E59292]"
                >
                  <Trash2 className="w-3.5 h-3.5 hw-led-icon" strokeWidth={1.5} />
                </button>
              </div>
            </div>
          );
        })}
      </div>
    </div>
  );
};
