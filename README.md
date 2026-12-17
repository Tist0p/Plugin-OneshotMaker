# OneShot Forge — Plugin IA Audio Locale pour FL Studio

Architecture structurée en trois modules complémentaires :

**Périmètre produit :** V.0 = Kick ; V.1 = Kick, Snare, Hi-Hat, OpenHat et Tom ; V.2 = Synth, Vocal et Bass.

- **`ui/`** : Interface utilisateur React / TypeScript / Tailwind CSS (prototype V.0 fonctionnel hors-ligne avec moteur DSP Web Audio, verrouillage de tonalité, boucle 4 temps avec tempo variable, et export MP3/WAV). Destinée à être embarquée dans la WebView du plugin C++.
- **`model/`** : Pipeline Python d'entraînement et de quantification (collecte/nettoyage strict de one-shots, modèle génératif audio conditionné par texte/tonalité/durée, et export **ONNX INT8/FP16**).
- **`plugin-vst3/`** : Squelette **C++17 / JUCE + ONNX Runtime** exposant le plugin VST3 pour FL Studio avec inférence 100 % locale et glisser-déposer natif de fichiers WAV temporaires vers le Channel Rack et la Playlist.

## Démarrer en local (Zed)

```bash
# 1. Créer la branche de travail dédiée après git clone
git checkout -b feat/vst3-onnx

# 2. Lancer l'interface web V.0
npm install
npm run dev
```
