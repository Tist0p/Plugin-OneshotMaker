import React from "react";
import { Play, Trash2 } from "lucide-react";
import type { GeneratedSample } from "../types/plugin";

interface SampleHistoryRackProps {
  samples: GeneratedSample[];
  activeId: string | null;
  onSelect: (sample: GeneratedSample) => void;
  onPlaySample: (sample: GeneratedSample) => void;
  onDelete: (id: string) => void;
}

export const SampleHistoryRack: React.FC<SampleHistoryRackProps> = ({
  samples,
  activeId,
  onSelect,
  onPlaySample,
  onDelete,
}) => {
  if (samples.length === 0) {
    return (
      <div className="bg-[#14171C] border border-white/[0.08] rounded-lg px-6 py-8 text-center">
        <p className="text-sm font-medium text-[#E6E9EF]">
          Aucun sample généré dans cette session
        </p>
        <p className="text-xs text-[#9AA3B2] mt-1">
          Saisissez un prompt ci-dessus et cliquez sur Générer le One-Shot pour construire votre banque de kicks.
        </p>
      </div>
    );
  }

  return (
    <div className="bg-[#14171C] border border-white/[0.08] rounded-lg overflow-hidden">
      <div className="divide-y divide-white/[0.06]">
        {samples.map((sample) => {
          const isSelected = sample.id === activeId;
          return (
            <div
              key={sample.id}
              className={`flex items-center justify-between gap-4 px-4 py-3 transition-colors ${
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
                      {sample.params.suggestedFilename}.mp3
                    </span>
                  </div>
                  <div className="flex items-center gap-2 text-xs text-[#9AA3B2] mt-0.5 truncate">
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

              <div className="flex items-center gap-2 shrink-0">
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
