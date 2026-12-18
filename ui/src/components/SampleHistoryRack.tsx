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
      <div className="bg-[#14171C] border border-white/[0.08] rounded-lg px-6 py-8 text-center">
        <p className="text-sm font-medium text-[#E6E9EF]">
          Aucun sample généré dans cette session
        </p>
        <p className="text-xs text-[#9AA3B2] mt-1">
          Saisissez un prompt ci-dessus et cliquez sur Générer le One-Shot pour construire votre banque et noter vos sons sur 5 étoiles.
        </p>
      </div>
    );
  }

  return (
    <div className="bg-[#14171C] border border-white/[0.08] rounded-lg overflow-hidden">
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
                isSelected ? "bg-[#1F242D]" : "hover:bg-[#191D24]"
              }`}
            >
              <div className="flex items-center gap-3 min-w-0 flex-1">
                <button
                  type="button"
                  onClick={() => onPlaySample(sample)}
                  aria-label={`Écouter ${sample.params.suggestedFilename}`}
                  className="w-9 h-9 rounded-md bg-[#232832] hover:bg-[#FF8C24] text-[#E6E9EF] hover:text-[#111419] flex items-center justify-center transition-colors shrink-0 cursor-pointer"
                >
                  <Play className="w-4 h-4 fill-current" />
                </button>

                <button
                  type="button"
                  onClick={() => onSelect(sample)}
                  className="text-left min-w-0 flex-1 cursor-pointer"
                >
                  <div className="flex items-center gap-2 min-w-0">
                    <span className="text-sm font-mono font-medium text-[#E6E9EF] truncate">
                      {sample.params.suggestedFilename}.wav
                    </span>
                  </div>
                  <div className="flex items-center gap-2 text-xs text-[#9AA3B2] mt-0.5 truncate">
                    <span className="font-mono text-[#FFB36B] uppercase">{sample.soundType}</span>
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
                {/* 5-star human feedback selector + Submit button */}
                <div
                  className="flex items-center gap-2 bg-[#111419] border border-white/[0.08] rounded-md px-2.5 py-1"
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
                                ? "text-[#FF8C24] fill-[#FF8C24]"
                                : "text-[#586274] hover:text-[#9AA3B2]"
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
                    className={`px-2.5 py-1 text-xs font-semibold rounded transition-colors flex items-center gap-1 whitespace-nowrap cursor-pointer disabled:opacity-40 disabled:cursor-not-allowed ${
                      sample.feedbackSubmitted
                        ? "bg-[#193326] text-[#6EE7B7] border border-[#22C55E]/35 hover:bg-[#1E3F2F]"
                        : currentRating >= 1
                        ? "bg-[#FF8C24] hover:bg-[#FFA048] text-[#111419]"
                        : "bg-[#222730] text-[#9AA3B2]"
                    }`}
                  >
                    {sample.feedbackSubmitting ? (
                      <>
                        <Loader2 className="w-3 h-3 animate-spin" />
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
                  className={`px-3 py-1.5 text-xs font-medium rounded-md transition-colors whitespace-nowrap cursor-pointer ${
                    isSelected
                      ? "bg-[#FF8C24]/15 text-[#FFB36B] border border-[#FF8C24]/40"
                      : "bg-[#222730] text-[#D0D6E0] hover:bg-[#2B313C]"
                  }`}
                >
                  {isSelected ? "Chargé" : "Charger"}
                </button>
                <button
                  type="button"
                  onClick={() => onDelete(sample.id)}
                  aria-label={`Supprimer ${sample.params.suggestedFilename}`}
                  className="p-2 text-[#7C8596] hover:text-[#F87171] rounded-md transition-colors cursor-pointer"
                >
                  <Trash2 className="w-4 h-4" />
                </button>
              </div>
            </div>
          );
        })}
      </div>
    </div>
  );
};
