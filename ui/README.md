# Interface Web & WebView (`ui/`)

Ce dossier contient le prototype V.0 React + Tailwind + Web Audio API de **OneShot Forge**.

Périmètre prévu : V.1 couvre Kick, Snare, Hi-Hat, OpenHat et Tom ; Synth, Vocal et Bass sont reportés à la V.2.

- `ui/src/App.tsx` : fenêtre principale du plugin (onglets Drums / Mélodies, sélecteurs Son / Genre / Tonalité Sub / Durée, prompt, transport et boucle 4 temps avec slider BPM, glisser-déposer WAV).
- `ui/src/audio/localPromptEngine.ts` : analyse sémantique 100 % locale sans API.
- `ui/src/audio/kickEngine.ts` : moteur de synthèse temps réel et rendu `OfflineAudioContext` pour l'aperçu web.
- `ui/src/audio/exporters.ts` : encodage WAV 16-bit PCM et MP3 320 kbps.

## Intégration future dans le VST3

Lors du build C++ (`plugin-vst3/`), les fichiers générés par `npm run build` (`dist/`) seront embarqués ou chargés dans la `WebBrowserComponent` de JUCE, et les appels de génération déclencheront directement l'inférence locale `OnnxAudioEngine` côté C++ via le pont natif.
