# Voicenator

A free voice changer as an AU and VST3 plugin, for macOS (Apple Silicon and Intel) and Windows. The editor draws an old tin-can robot, and every knob changes him: the
head rises with the pitch, the can grows with a lower formant, the lens comes out with the nose, the grille is a
level meter.

![Voicenator](docs/voicenator.png)

**Download:** [Releases](https://github.com/pavel-konrad/voicenator/releases/latest), installation steps
in each zip (`INSTALL.txt`) and below.

## Parameters

| Box | Parameter | What it does | On the creature |
|---|---|---|---|
| Voice | Pitch | −24 … +24 semitones, the formants stay | the head rises on its neck, or sinks |
| | Formant | −12 … +12 semitones, the pitch stays: up is a smaller head | the can: smaller and paler, or bigger and warmer |
| Nose | Amount | a narrow peak where the nose rings (higher in a smaller head), the chest cut away | the lens comes out |
| Grit | Amount | a slow rattle (vocal fry) and an uneven clipper | the tin dents, the lens burns |
| Synth | Amount, Note | the buzz of the voice swapped for a fixed note: a vocoder | the antenna grows, its light blinks |
| Ring | Amount, Rate | ring modulator | the head spins |
| Radio | (a switch) | the voice through a village loudspeaker: a band of 350 Hz – 3.2 kHz, a horn ringing at 1.8 kHz, an overdriven amplifier and the street's echo (230 ms, a few darker repeats) | |
| Out | Mix, Output | dry against wet, level | the grille's slats show the output level |

Nose, Grit, Synth, Ring and Radio each switch on and off. Radio has no knobs: automate its switch (*Radio on*) to
have the announcement only in some places; it fades in and out over 30 ms, so it does not click, and its echo
rings on after the voice (the host gets a tail of 1.5 s). Presets (the host's programs): Init, Goblin, Shrill, Chipmunk,
Ogre, Robot, Goblin robot. A preset sets every parameter but Output.

## How it works

`src/Voice.cpp`. A phase vocoder of 1024 samples (2048 above 60 kHz), four hops a frame. Each frame is split
into its envelope (the log spectrum smoothed through the cepstrum, a 1 ms lifter: the formants) and what is left
(the buzz of the vocal cords). The buzz moves by Pitch, the envelope by Formant, so the two are independent.
Peaks keep the phase distances of their neighbouring bins (phase locking), so a harmonic does not smear into
a metallic ring. The synth puts the harmonics of its note in place of the buzz. After the spectral part, in the
time domain: nose (high pass and peak), grit, ring, mix. Then the radio (`src/Radio.h`), which always runs and is
faded in by its switch.

The plugin delays the voice by one frame (21 ms at 48 kHz) and tells the host, which compensates on playback.
Through headphones while speaking that delay is heard.

`src/Creature.cpp`. The robot is a low-poly model (about 1200 triangles) drawn by a small renderer of its own:
each part moves with its knob (the head and neck lift, the lens slides along its axis, the antenna stretches, the
can dents by a fixed noise per vertex), the robot rocks and turns slowly, faces turned away are dropped, the rest
are lit flat (a key light, a shine on the metal, a green rim) and painted back to front. Only the stage repaints, 30 times a second; its background is
painted once per size. A frame of the stage takes about 3.7 ms on an M-series Mac (`--bench`). His look comes from a
ComfyUI concept (variant 4 of four, "old can"); he is an original design, not a film droid.

`tools/robot.py` builds the robot in Blender and writes `src/RobotMesh.h` (vertices with the part each belongs to,
triangles with a material, a pivot and an axis per part). The header is generated: change the script and run

```bash
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -noaudio -P tools/robot.py -- --preview robot.png
```

## Install

| System | Plugin | Where it goes |
|---|---|---|
| macOS | `Voicenator.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| macOS | `Voicenator.component` (AU, Logic) | `~/Library/Audio/Plug-Ins/Components/` |
| Windows | `Voicenator.vst3` (a folder) | `C:\Program Files\Common Files\VST3\` |

**macOS, the easy way:** unzip, open Terminal, type `bash ` and drag `Install.command` from the zip into
it, Return. It makes the folders, copies both plugins and clears the download quarantine (Voicenator is
not signed with an Apple Developer ID, so macOS would block it). By hand: copy the two files as in the table
(`mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components` if the folders are missing), then

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Voicenator.vst3 ~/Library/Audio/Plug-Ins/Components/Voicenator.component
```

Then restart the DAW. **Ableton Live:** *Settings > Plug-Ins > Use VST3 Plug-In System Folders* on,
*Rescan*; the browser lists it under *Plug-Ins > Pavel Konrad > Voicenator*. Drop it on the audio track with
the voice.

### Instalace (česky)

1. Stáhni zip pro svůj systém z [Releases](https://github.com/pavel-konrad/voicenator/releases/latest)
   a rozbal ho.
2. **Mac:** otevři Terminál, napiš `bash ` (s mezerou), přetáhni do okna soubor `Install.command` ze zipu
   a stiskni Enter. Skript vytvoří složky, zkopíruje plugin a odblokuje ho.
   **Windows:** složku `Voicenator.vst3` zkopíruj do `C:\Program Files\Common Files\VST3\` (když složka
   `VST3` neexistuje, vytvoř ji).
3. Restartuj DAW. V Abletonu: *Nastavení > Plug-Ins > Use VST3 Plug-In System Folders* zapnout, *Rescan*,
   pak *Plug-Ins > Pavel Konrad > Voicenator* přetáhnout na audio stopu s hlasem.
4. **Rozhlas:** přepínač RADIO pustí hlas jako z amplionu na sloupu, i s ozvěnou. Jen v některých místech:
   automatizuj parametr *Radio on*.

## Build

```
git clone https://github.com/pavel-konrad/voicenator && cd voicenator
cmake -B build -DCMAKE_BUILD_TYPE=Release        # fetches JUCE 8.0.4, or uses external/JUCE if present
cmake --build build --config Release --target Voicenator_AU Voicenator_VST3 -j 10
```

`external/JUCE` is not in git (here a link to the copy in `bassonator.plugin`). The build copies the plugins
into the system folders (`-DVOICENATOR_COPY_PLUGIN=OFF` to skip); restart Live to load a new build. A tag
`v*` makes GitHub Actions build macOS (universal) and Windows, run pluginval (strictness 5) on both and
publish the zips as a release.

## Snapshot tool

Plays a WAV file through the plugin, saves a picture of the editor and what the plugin played:

```bash
build/voicenator_snapshot_artefacts/Release/voicenator_snapshot voice.wav out.png --preset 1 --at 1.3 --render out.wav
```

`--set PARAM=VALUE` sets a parameter by its own value (`pitch=5`, `nasalOn=1`); `out.png` as `-` saves no
picture; `--bench N` paints the stage N times and prints the time a frame takes. A test voice: `say -v "Eddy (English (US))" -o voice.wav --data-format=LEI16@48000 "..."`.

## Licence

Voicenator is open source under the **GNU Affero General Public License v3** (`LICENSE`), © Pavel Konrád.
It is built with JUCE 8, used under the AGPLv3.
