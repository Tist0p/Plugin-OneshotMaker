# Plugin VST3 C++ / JUCE + ONNX Runtime (`plugin-vst3/`)

Squelette C++17 du plugin **OneShot Forge** pour FL Studio.

## Architecture embarquée

- **`OnnxAudioEngine`** : charge le modèle local `oneshot_kick_int8.onnx` exporté depuis `model/`, exécute l'inférence locale sans appel réseau et écrit un fichier `.wav` temporaire (`juce::File::getSpecialLocation(tempDirectory)`).
- **`PluginProcessor`** : joue le sample one-shot généré en réponse aux notes MIDI du *Channel Rack* ou du *Piano Roll* de FL Studio.
- **`PluginEditor`** : héberge l'interface WebView (`ui/`) et expose le **glisser-déposer natif** vers FL Studio grâce à `juce::DragAndDropContainer::performExternalDragDropOfFiles()`.

## Compilation dans Zed (Windows / macOS)

1. Téléchargez les binaires **ONNX Runtime** (`onnxruntime-win-x64` ou `onnxruntime-osx-arm64`).
2. Configurez et compilez le VST3 via CMake :

```bash
cd plugin-vst3
cmake -B build -DCMAKE_BUILD_TYPE=Release -DONNXRUNTIME_ROOT=/chemin/vers/onnxruntime
cmake --build build --config Release
```

3. Le fichier `OneShot Forge.vst3` est copié automatiquement dans votre dossier VST3 système et devient scannable dans FL Studio (*Options → Manage Plugins → Find installed plugins*).
