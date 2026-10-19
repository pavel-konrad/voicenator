# Grimble

A voice changer as an AU and VST3 plugin: speak into it and a small green creature answers. The editor draws
him, and every knob changes him: the ears follow the pitch, the head the formant, the nose the nose.

## Parameters

| Box | Parameter | What it does | On the creature |
|---|---|---|---|
| Voice | Pitch | −24 … +24 semitones, the formants stay | ears: long and up, or hanging |
| | Formant | −12 … +12 semitones, the pitch stays: up is a smaller head | head: smaller and lighter, or bigger and darker |
| Nose | Amount | a narrow peak where the nose rings (higher in a smaller head), the chest cut away | longer, redder nose |
| Grit | Amount | a slow rattle (vocal fry) and an uneven clipper | burning eyes, stubble |
| Synth | Amount, Note | the buzz of the voice swapped for a fixed note: a vocoder | an antenna with a blinking light |
| Ring | Amount, Rate | ring modulator | gold earrings swinging at the rate |
| Out | Mix, Output | dry against wet, level | the mouth opens with the output |

Nose, Grit, Synth and Ring each switch on and off. Presets (the host's programs): Init, Goblin, Shrill, Chipmunk,
Ogre, Robot, Goblin robot. A preset sets every parameter but Output.

## How it works

`src/Voice.cpp`. A phase vocoder of 1024 samples (2048 above 60 kHz), four hops a frame. Each frame is split
into its envelope (the log spectrum smoothed through the cepstrum, a 1 ms lifter: the formants) and what is left
(the buzz of the vocal cords). The buzz moves by Pitch, the envelope by Formant, so the two are independent.
Peaks keep the phase distances of their neighbouring bins (phase locking), so a harmonic does not smear into
a metallic ring. The synth puts the harmonics of its note in place of the buzz. After the spectral part, in the
time domain: nose (high pass and peak), grit, ring, mix.

The plugin delays the voice by one frame (21 ms at 48 kHz) and tells the host, which compensates on playback.
Through headphones while speaking that delay is heard.

`src/Creature.cpp`. The creature is a low-poly head (about 1100 triangles) drawn by a small renderer of its own:
each part moves with its knob (ears stretch and lift about their roots, the nose grows along its axis, the mouth
opens down from its top edge), the head turns slowly, faces turned away are dropped, the rest are lit flat (a key
light and a green rim) and painted back to front. Only the stage repaints, 30 times a second; its background is
painted once per size. A frame of the stage takes about 3.6 ms on an M-series Mac (`--bench`). He is an original
character, not one from a game.

`tools/goblin.py` builds the head in Blender and writes `src/GoblinMesh.h` (vertices with the part each belongs to,
triangles with a material, a pivot and an axis per part). The header is generated: change the script and run

```bash
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -noaudio -P tools/goblin.py -- --preview head.png
```

## Build

JUCE 8 sits in `external/JUCE` (not in git; here a link to the copy in `bassonator.plugin`).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Grimble_AU Grimble_VST3 -j 10
```

The build copies the plugin to `~/Library/Audio/Plug-Ins`. Restart Live to load a new build.

## Snapshot tool

Plays a WAV file through the plugin, saves a picture of the editor and what the plugin played:

```bash
build/grimble_snapshot_artefacts/Release/grimble_snapshot voice.wav out.png --preset 1 --at 1.3 --render out.wav
```

`--set PARAM=VALUE` sets a parameter by its own value (`pitch=5`, `nasalOn=1`); `out.png` as `-` saves no
picture; `--bench N` paints the stage N times and prints the time a frame takes. A test voice: `say -v "Eddy (English (US))" -o voice.wav --data-format=LEI16@48000 "..."`.
