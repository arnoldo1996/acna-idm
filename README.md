# ACNA IDM

**Eight-track IDM groovebox and sequencer.**

ACNA IDM is a Windows x64 VST3 instrument and standalone application for
programmed, mutated electronic rhythm. Eight tracks, eight synthesis engines and
a 32-step sequencer feed a master bus with drive, bit-crush, tempo delay and a
Freeverb-style room.

![ACNA IDM interface](docs/ui-engines.png)

---

## The deck

| Track | Role | Default engine |
|---|---|---|
| KICK | Low-end anchor | Analog Kit |
| SNARE | Backbeat and body | Analog Kit |
| HAT | Closed and open hats | Analog Kit |
| PERC | Metallic and wooden percussion | Analog Kit |
| BASS | Sub and mid bass | Phase FM |
| STAB | Chords and short melodic hits | Wavetable |
| TEXTURE | Pads, drones and background | Grains |
| NOISE | Dust, air and transitions | Digital |

Each track has its own level, pan, send, tune, harmonics, timbre, morph, decay,
low-pass gate and gate length. The inspector edits the selected track and the
selected step.

## Sequencer

- **32 steps** per pattern and **4 patterns** per session.
- Per-step **trigger**, **velocity**, **probability**, **ratchet**, **note**,
  **gate**, **lock** and **slice** lanes.
- Pattern lengths from 1 to 32 steps.
- Five scales: **Minor**, **Dorian**, **Phrygian**, **Major**, **Pentatonic**.
- Four directions: **Forward**, **Reverse**, **Ping-Pong**, **Random**.
- **Chain** mode advances through the four patterns.
- Tempo can follow the host; swing and humanise are internal performance controls.

## Engines

| Engine | Character |
|---|---|
| PLAITS | 16 original ACNA Plaits models: drums, bass, plucks and textures |
| PHASE FM | Four-operator phase/FM with feedback and modulated ratios |
| ANALOG KIT | Synthesized drum-machine kick, snare, hat and percussion |
| WAVETABLE | Eight additive frames, phase distortion and detuned unison |
| GRAINS | Granular cloud using the loaded sample or a built-in textural source |
| PLUCK | Karplus-Strong plucked string with damping and drive |
| DIGITAL | Sample-and-hold noise, ring modulation and bit-depth crush |
| SAMPLER | One-shot slice playback from a loaded audio file |

IDM's sound-design vocabulary is unusually broad. These engines cover the
techniques that keep appearing in the genre: FM (Autechre, Aphex Twin), wavetable
and phase distortion, granular clouds, analog drum synthesis, physical-modelling
plucks, sliced sampling and deliberately broken digital noise. Every engine is a
native implementation; only PLAITS uses the Mutable Instruments-derived voice.

Select the engine in the inspector. The MODEL selector is only active when the
engine is PLAITS; the other engines expose their variation through the regular
HARM / TIMBRE / MORPH / DECAY / COLOUR controls.

## Samples and slicing

Press **SAMPLE** in the inspector to open Sample Lab. It loads WAV, AIFF, FLAC
and OGG files, normalises them, and offers automatic transient slicing or even
divisions from 1 to 32 slices. The loaded sample is global:

- **GRAINS** uses it as the granular source and falls back to its built-in
  textural source when no sample is loaded.
- **SAMPLER** plays one slice per step. Choose the slice with the **SLICE** edit
  lane or the Slice control in the step inspector.
- The host state stores the sample path, root note and slice map. Audio is not
  embedded in the project, so keep the source file with the session.

![Sample Lab](docs/sample-loaded.png)

## Generation and mutation

- **GENERATE** writes a fresh pattern from the selected scale at the current
  density.
- **MUTATE** evolves the current pattern by the mutate amount.
- **CLEAR** empties the current pattern.
- **DUP** copies the current pattern into the next slot.
- **PANIC** stops all voices and rewinds the clock without touching pattern data.

## Master bus

Drive, bit-crush, tempo delay (time, feedback, mix), room (size, mix) and master
gain, followed by a soft limiter. The same signal path is used by the plug-in,
the offline renderer and the test suite.

## Song and export

Press **SONG** in the header to open Song Lab. A song is a sequence of up to 16
sections; each section selects a pattern (A-D) and repeats it from 1 to 16 times.

- **SONG MODE** switches live playback from the selected pattern to the song.
- **LOOP** repeats the arrangement; turn it off for a one-shot pass.
- **EXPORT WAV** renders the song through the same voices and master bus as the
  live instrument, including a two-second effects tail, as a 24-bit WAV.
- **EXPORT MIDI** writes the song as a Standard MIDI File: drums on channel 10,
  melodic tracks on channels 2-5, with ratchets and gate lengths preserved.
- **IMPORT MIDI** loads a `.mid` file into patterns A-D. Channel 10 drums are
  split across the four drum tracks by note, melodic channels are ordered by
  average pitch, notes snap to the 16th grid and the MIDI tempo is applied.
- Song sections, repeats and the mode/loop flags are saved with the host session.

![Song Lab](docs/song-lab.png)

## Presets

Press **PRESET** in the header to open Preset Lab. Presets are full-state `.idm`
files stored in:

```text
<Documents>\ACNA Audio\IDM\Presets
```

A preset captures the engine assignments, every track parameter and step,
all four patterns, the sample path/root/slice map and the song arrangement.

- **SAVE CURRENT** writes the current state under the name in the text field.
- **LOAD** or double-click a preset to restore it.
- **DELETE** removes the selected preset.
- **FACTORY SET** creates the starter bank: *Grain Runner*, *Broken Step*,
  *Cold Circuit*, *Night Transit*, *Acid Rain*, *Static Bloom*, *Neon Grid* and
  *Low Orbit*. The bank is created automatically the first time an empty Preset
  Lab is opened.
- Every factory preset is a short piece: four generated patterns plus an
  A-A-B-C song arrangement. Press **PLAY** and **SONG** to hear the arrangement
  for the presets that enable song mode.

![Preset Lab](docs/preset-lab.png)

## Undo, redo and pattern clipboard

ACNA IDM checkpoints the complete instrument state, so one undo restores
parameters, steps, sample settings and the song arrangement together.

- **UNDO** / **REDO** live in the edit bar, or press **Ctrl+Z** and
  **Ctrl+Shift+Z** (**Ctrl+Y** also redoes).
- One gesture is one undo step: a painted run of steps, a knob drag, a
  generate or clear, a preset load or a song edit.
- **COPY** captures the current pattern and **PASTE** writes it into the
  selected pattern. Shortcuts: **Ctrl+C** and **Ctrl+V**.
- **F1-F4** select patterns A-D, **G** generates, **M** mutates, **C** clears
  and **D** duplicates into the next pattern.
- The history holds 64 steps and is not saved with the session.

## Help

Press **HELP** in the edit bar for a shortcut and workflow overlay: transport,
step editing, generator keys, undo, the pattern clipboard and the three Labs.

![Help overlay](docs/help-overlay.png)

## Distribution

Two packages are produced for Windows x64:

- **Installer** - `ACNA_IDM_0.1.0_Setup.exe`. It installs the standalone to
  `Program Files\ACNA Audio\IDM` and the VST3 to the shared
  `Common Files\VST3` folder. Pass `/CURRENTUSER` to install without elevation,
  which places the VST3 in the per-user VST3 folder instead.
- **Portable ZIP** - the VST3 bundle, standalone, documentation and demo WAV in
  a single archive. Copy `ACNA IDM.vst3` into the VST3 folder used by your host,
  or run the standalone directly.

To rebuild the installer after packaging, run:

```powershell
powershell -ExecutionPolicy Bypass -File installer\build-installer.ps1
```

It expects Inno Setup 6 (`winget install JRSoftware.InnoSetup`) and the portable
package under `dist\ACNA_IDM_0.1.0`.

## User data

Presets use the ACNA Audio user-data tree under
`<Documents>\ACNA Audio\IDM\Presets`. Samples are referenced by path rather
than copied into the session or preset; keep the source audio with the project
when moving between machines.

## Build from source

Requirements: Windows 10/11 x64, Visual Studio 2022, CMake 3.22+.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

JUCE is fetched at configure time unless a local checkout is supplied with
`-DACNA_JUCE_DIR=path\to\JUCE`.

## Status

`v0.1.0` preview. Eight tracks, eight engines, four patterns, the step editor, sample slicing,
song arrangement, WAV/MIDI export, presets, undo/redo, the pattern clipboard, the generator and
the master bus are implemented. Windows installer and an eight-preset factory bank included.
Next milestones: pattern import/export and a built-in help overlay.

---

ACNA Audio | Windows 10/11 x64 | VST3 + Standalone | JUCE 8 / C++20
