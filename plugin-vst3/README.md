# Plugin VST3 C++17 / JUCE 8 + ONNX Runtime (`plugin-vst3/`)

Implémentation C++ native du plugin **OneShot Forge** pour FL Studio (et format Standalone).

## Modules inclus

- **`PromptConditioner`** : analyse sémantique locale FR/EN + table de tonalités (`F1 = 43.65 Hz`, `G1 = 49.00 Hz`, etc.) + encodage du vecteur `float[128]` aligné avec `model/scripts/prompt_conditioning.py`.
- **`OnnxAudioEngine`** : chargement et exécution locale d'un modèle `.onnx` quantifié INT8 via **ONNX Runtime C++**, verrouillage hybride du sub sous `80 Hz`, chaîne post-DSP studio et export WAV 24-bit.
- **`OneShotForgeAudioProcessor`** : `APVTS` complet, génération asynchrone hors thread audio (`juce::ThreadPool`), déclenchement MIDI + séquenceur interne **Boucle 4 Temps** piloté par le slider **BPM (60–180)**, sauvegarde XML dans les projets FL Studio.
- **`OneShotForgeAudioProcessorEditor` & `WaveformComponent`** : interface C++ JUCE native complète (onglets Drums/Mélodies, sélecteurs, prompt, oscilloscope OLED, slider BPM sous le bouton boucle, bouton **Glisser-Déposer vers FL Studio** et 10 curseurs DSP temps réel).

## Compilation dans Zed (Linux / Windows / macOS)

1. Compilation rapide avec le moteur DSP local (sans ONNX Runtime pour tester tout de suite dans FL Studio / Standalone) :

```bash
cd plugin-vst3
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

2. Compilation avec **ONNX Runtime** pour charger votre modèle `oneshot_kick_int8.onnx` :

```bash
cd plugin-vst3
cmake -B build -DCMAKE_BUILD_TYPE=Release -DONNXRUNTIME_ROOT=/chemin/vers/onnxruntime
cmake --build build -j
```
