#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 || -z "${1// /}" ]]; then
  echo "Usage: ./copier.sh <NomDeLaPersonne>"
  echo "Exemple: ./copier.sh Adrien"
  exit 1
fi

PERSON_RAW="$1"
# Nettoyage minimal pour le nom de dossier (évite / et retours ligne)
PERSON_DISPLAY="$(printf '%s' "$PERSON_RAW" | tr -d '/\r\n' | sed 's/^[[:space:]]*//;s/[[:space:]]*$//')"
if [[ -z "$PERSON_DISPLAY" ]]; then
  echo "Erreur : nom invalide."
  exit 1
fi

# Slug sûr pour les noms de fichiers (ex: "Jean Luc" -> "jean_luc")
PERSON_SLUG="$(printf '%s' "$PERSON_DISPLAY" \
  | tr '[:upper:]' '[:lower:]' \
  | sed -E 's/[^a-z0-9]+/_/g; s/^_+//; s/_+$//')"
[[ -z "$PERSON_SLUG" ]] && PERSON_SLUG="testeur"

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$ROOT_DIR/VST One Shot Creation $PERSON_DISPLAY"

STANDALONE_SRC="$ROOT_DIR/plugin-vst3/build-onnx/OneShotForge_artefacts/Release/Standalone/OneShot Forge"
VST3_SRC="$ROOT_DIR/plugin-vst3/build-onnx/OneShotForge_artefacts/Release/VST3/OneShot Forge.vst3"
if [[ -d "$HOME/.vst3/OneShot Forge.vst3" ]]; then
  VST3_SRC="$HOME/.vst3/OneShot Forge.vst3"
fi
MODELS_SRC="$HOME/Documents/OneShotForge/models"

echo "[Alien Finisher] Création du pack pour : $PERSON_DISPLAY"
echo "[Alien Finisher] Dossier cible         : $OUT"

rm -rf "$OUT"
mkdir -p "$OUT/Standalone" "$OUT/VST3" "$OUT/Models" "$OUT/Feedback"

# 1. Standalone (renommé en "Alien Finisher")
if [[ -f "$STANDALONE_SRC" ]]; then
  cp -a "$STANDALONE_SRC" "$OUT/Standalone/Alien Finisher"
  chmod +x "$OUT/Standalone/Alien Finisher"
  echo "  [OK] Standalone -> Standalone/Alien Finisher"
else
  echo "  [WARN] Standalone introuvable : $STANDALONE_SRC (lance ./compile.sh d'abord)"
fi

# 2. VST3 (nom interne OneShot Forge.vst3 conservé pour compatibilité DAW)
if [[ -d "$VST3_SRC" ]]; then
  cp -a "$VST3_SRC" "$OUT/VST3/"
  echo "  [OK] VST3 -> VST3/OneShot Forge.vst3"
else
  echo "  [WARN] VST3 introuvable : $VST3_SRC"
fi

# 3. Modèles ONNX de production (à côté du binaire ET dans Models/)
MODELS_COPIED=0
for f in oneshot_kick_int8.onnx oneshot_text_encoder_int8.onnx oneshot_model_meta.json; do
  if [[ -f "$MODELS_SRC/$f" ]]; then
    cp -a "$MODELS_SRC/$f" "$OUT/Models/"
    cp -a "$MODELS_SRC/$f" "$OUT/Standalone/"
    MODELS_COPIED=$((MODELS_COPIED + 1))
  fi
done
if [[ "$MODELS_COPIED" -gt 0 ]]; then
  echo "  [OK] Modèles ONNX copiés ($MODELS_COPIED fichiers)"
else
  echo "  [WARN] Aucun modèle ONNX trouvé dans $MODELS_SRC (mode DSP autonome jusqu'à la fin de train_ai.sh)"
fi

# 4. Bibliothèque runtime ONNX (Linux) pour exécution portable depuis une clé USB
LIBS_COPIED=0
shopt -s nullglob
for lib in "$HOME"/onnxruntime/onnxruntime-linux-x64-*/lib/libonnxruntime.so*; do
  cp -a "$lib" "$OUT/Standalone/"
  LIBS_COPIED=$((LIBS_COPIED + 1))
done
shopt -u nullglob
if [[ "$LIBS_COPIED" -gt 0 ]]; then
  echo "  [OK] libonnxruntime.so* copiée ($LIBS_COPIED fichiers)"
fi

# 5. Fichier JSON de feedback (échappement sûr via python3 si dispo)
FEEDBACK_JSON="$OUT/Feedback/feedback_${PERSON_SLUG}.json"
if command -v python3 >/dev/null 2>&1; then
  PERSON_DISPLAY="$PERSON_DISPLAY" FEEDBACK_JSON="$FEEDBACK_JSON" python3 - << 'PY'
import json, os
from pathlib import Path

payload = {
    "plugin": "Alien Finisher",
    "tester": os.environ["PERSON_DISPLAY"],
    "instructions": (
        "Ajoute une entree dans 'entries' pour chaque creation testee. "
        "Les notes etoiles faites directement dans le plugin sont aussi enregistrees "
        "automatiquement dans ~/Documents/OneShotForge/feedback/feedback.jsonl."
    ),
    "entries": [
        {
            "id": "exemple_001",
            "timestamp": "",
            "sound_type_name": "kick",
            "genre": "Techno",
            "prompt": "",
            "rating": 0,
            "duration_ms": 0,
            "audio_file": "",
            "comment": "",
        }
    ],
}
Path(os.environ["FEEDBACK_JSON"]).write_text(
    json.dumps(payload, indent=2, ensure_ascii=False) + "\n",
    encoding="utf-8",
)
PY
else
  cat << EOF > "$FEEDBACK_JSON"
{
  "plugin": "Alien Finisher",
  "tester": "${PERSON_SLUG}",
  "instructions": "Ajoute une entree dans 'entries' pour chaque creation testee. Les notes etoiles faites directement dans le plugin sont aussi enregistrees automatiquement dans ~/Documents/OneShotForge/feedback/feedback.jsonl.",
  "entries": [
    {
      "id": "exemple_001",
      "timestamp": "",
      "sound_type_name": "kick",
      "genre": "Techno",
      "prompt": "",
      "rating": 0,
      "duration_ms": 0,
      "audio_file": "",
      "comment": ""
    }
  ]
}
EOF
fi
echo "  [OK] JSON feedback -> Feedback/feedback_${PERSON_SLUG}.json"

# 6. Script de lancement direct du Standalone (clé USB / portable)
cat << 'EOF' > "$OUT/lancer_alien_finisher.sh"
#!/usr/bin/env bash
set -e
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$DIR/Standalone"
LD_LIBRARY_PATH="$DIR/Standalone:${LD_LIBRARY_PATH:-}" "./Alien Finisher"
EOF
chmod +x "$OUT/lancer_alien_finisher.sh"

# 7. Script d'installation rapide du VST3 + modèles sur le PC cible
cat << 'EOF' > "$OUT/installer_vst3.sh"
#!/usr/bin/env bash
set -e
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
mkdir -p "$HOME/.vst3" "$HOME/Documents/OneShotForge/models"
if [[ -d "$DIR/VST3/OneShot Forge.vst3" ]]; then
  rm -rf "$HOME/.vst3/OneShot Forge.vst3"
  cp -a "$DIR/VST3/OneShot Forge.vst3" "$HOME/.vst3/"
  echo "VST3 installé dans ~/.vst3/OneShot Forge.vst3"
fi
if compgen -G "$DIR/Models/*" > /dev/null; then
  cp -a "$DIR/Models/"* "$HOME/Documents/OneShotForge/models/"
  echo "Modèles installés dans ~/Documents/OneShotForge/models/"
fi
EOF
chmod +x "$OUT/installer_vst3.sh"

# 8. Script pour récupérer les feedbacks générés par le plugin sur la clé USB
cat << EOF > "$OUT/recuperer_feedbacks.sh"
#!/usr/bin/env bash
set -e
DIR="\$(cd "\$(dirname "\${BASH_SOURCE[0]}")" && pwd)"
SRC="\$HOME/Documents/OneShotForge/feedback"
if [[ -d "\$SRC" ]]; then
  mkdir -p "\$DIR/Feedback/from_plugin_${PERSON_SLUG}"
  cp -a "\$SRC/"* "\$DIR/Feedback/from_plugin_${PERSON_SLUG}/"
  echo "Feedbacks copiés dans \$DIR/Feedback/from_plugin_${PERSON_SLUG}/"
else
  echo "Aucun feedback plugin trouvé dans \$SRC"
fi
EOF
chmod +x "$OUT/recuperer_feedbacks.sh"

echo ""
echo "[Alien Finisher] Terminé ! Dossier prêt à déplacer sur clé USB :"
echo "  $OUT"
du -sh "$OUT" 2>/dev/null || true
