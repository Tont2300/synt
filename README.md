# Voice Synth — voix → synthétiseur (VST3)

Le plugin écoute l'entrée micro et :

- **détecte la hauteur** de la voix (algorithme YIN) → elle pilote la fréquence de l'oscillateur ;
- **suit le volume** de la voix (enveloppe) → il pilote le volume du synthé ;
- un **gate** coupe le synthé quand tu ne chantes pas ou sur les consonnes non voisées (s, f, ch…).

## Compilation sous Windows

**Option A : GitHub Actions (rien à installer).** Crée un dépôt GitHub, pousse
le contenu de ce dossier, puis ouvre l'onglet *Actions* : le workflow
« Build VST3 Windows » compile le plugin. Télécharge l'artefact
`VoiceSynth-VST3-Windows`, dézippe-le et copie le dossier `Voice Synth.vst3`
dans `C:\Program Files\Common Files\VST3\`.

**Option B : en local.** Installe [Visual Studio 2022 Community](https://visualstudio.microsoft.com/)
(charge « Développement Desktop en C++ », qui inclut CMake), puis dans
« Developer PowerShell for VS 2022 » :

```powershell
cd VoiceSynth
cmake -B build
cmake --build build --config Release
```

Le plugin est copié dans `C:\Program Files\Common Files\VST3\` (lance le terminal
en administrateur). Pour désactiver la copie : `-DVOICESYNTH_COPY_AFTER_BUILD=OFF`,
le plugin se trouve alors dans `build\VoiceSynth_artefacts\Release\VST3\`.

## Compilation sous macOS / Linux

Prérequis : CMake ≥ 3.22, un compilateur C++17.

- **Windows** : Visual Studio 2022 (charge « Développement Desktop en C++ »)
- **macOS** : Xcode Command Line Tools
- **Linux** : `sudo apt install build-essential cmake libasound2-dev libjack-jackd2-dev libfreetype-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libcurl4-openssl-dev`

```bash
cd VoiceSynth
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE est téléchargé automatiquement (il faut Internet au premier `cmake`).
Le VST3 est copié automatiquement dans le dossier VST3 système (sinon, il se
trouve dans `build/VoiceSynth_artefacts/`).

## Utilisation

1. Insère le plugin sur une piste audio dont l'entrée est ton micro.
2. **Mets un casque** : sinon le synthé repart dans le micro (larsen).
3. Chante une note tenue. Règle :
   - **Seuil gate** : monte-le si le synthé déclenche sur le bruit de fond.
   - **Sensibilité volume** : plus haut = le synthé atteint plus vite son volume max.
   - **Glide** : 0 = changement de note instantané, 30–100 ms = glissando fluide.
   - **Quantifier** : cale la note sur les demi-tons (effet « autotune »).

## Remarques

- Fonctionne mieux sur une voix seule, dans un environnement calme, avec un micro proche.
- Le détecteur utilise ~46 ms de signal : un léger retard sur la hauteur est normal.
- Plage détectée : ~70 Hz à ~1000 Hz.
- Pistes d'amélioration : mode MIDI-out, polyphonie, enveloppe de filtre, interface personnalisée.
