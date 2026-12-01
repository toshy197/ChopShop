# ChopShop

A loop slicer and pattern sampler: VST3 and Standalone, built with JUCE 8.0.4 and C++17.

Load up to four loops. ChopShop slices them, stretches them to the host tempo, puts them in the same key, and builds a step sequence from the slices. You can reshuffle the sequence, edit it, run it through effects, and drag the result into your DAW as a WAV file.

No third-party samples are included. Everything you hear comes from your own files, apart from the built-in synthesised guide drums.

## Features

**Loops**
- Up to 4 loops. Add them from the Sound Lib, with *Open file*, or by dropping files onto the window.
- Tempo and key are detected on load. Both can be corrected by hand: tempo, ÷2, ×2, key root, Min/Maj, and *Auto* to detect the key again.
- Loops are time-stretched to the host tempo with Signalsmith Stretch. Loops 2–4 are pitch-shifted to the key of the first loop. Each loop also has its own pitch (±24 st), gain, solo and mute.

**Slicing**
- Five modes:
  - Transient: sensitivity, plus a minimum gap of off, 1/32, 1/16, 1/8 or 1/4.
  - RMS: sensitivity.
  - Fixed: number of slices.
  - Grid: BPM and note value.
  - One Shot: the whole loop as one slice.
- Every mode has a range (from / to) and a de-click time. The slice count updates as you change settings; nothing changes until *Apply Slicing*.
- Up to 288 slices per loop. Double-click the waveform to add or remove a marker.

**Sequence**
- 13 rhythm presets and 13 slice patterns.
- Double-click inside a cell to cut it on the nearest grid line. The second part keeps the slice and plays on from where the first part stops, so a cut alone does not change the sound. Each part can then be shuffled, pitched, gated or moved on its own. The loop's slices are not touched.
- Each cell shows the audio it really plays: from its place in the slice, for as long as the cell lasts. When the slice is shorter than the cell, the rest of the cell stays empty.
- Length 1–8 bars, grid 1/4–1/32, time signature 1–16 / 1, 2, 4, 8 or 16, swing, and *Lock len*.
- The shift arrows have two modes. *Grid* moves the whole sequence one step. *Slice* keeps the rhythm and moves the sounds one cell along.
- Each cell has a slice, gate, repeats (1–8), fade in and out with curves, gain, pitch, and sends to bus 1 and bus 2.
- *Randomize* picks a new pattern. *Slices* gives new slices but keeps the rhythm and its repetition structure. *Samples* swaps in other loops from the library. Locked cells survive all three.
- *Rnd / Clear* randomises or clears fades, gates, repeats, slice pitch and bus sends.

**Macros**
| Macro | What it does |
|---|---|
| Gate | How strongly each cell's gate applies. |
| Nudge | Chance that a step plays a different slice. Up to 75 % it takes a neighbouring slice; above that, any slice of any loop. |
| Chance | Chance that a step plays at all. |
| Tight | Bipolar, off at centre. Left ends hits early with a fade out; right fades them in. |
| Rnd Pitch | Random pitch per step, up to ±24 st. |

The `...` button next to the macros opens the Rnd Pitch settings:
- 13 scales.
- Up-and-down or up-only.
- A note keyboard that starts on the project key. Clicking a note makes a custom scale.

**Guide drums**
- Synthesised reference grooves: Kick, House, Drum & Bass, Dubstep Simple, Dubstep Complex, Riddim, Trap and Metronome. Each has its own volume.
- *Duck* uses the guide's kick as a sidechain. It ducks the slices and the bus returns, but not the guide itself.
- Neither the guide nor the duck is included in the audio dragged to the DAW.

**Effects**
- Three chains (bus 1, bus 2, master) with four slots each. Drag a slot's title to reorder it.

| Effect | Modes |
|---|---|
| Delay | Digital, Tape, Ping Pong, Ambient |
| Reverb | Hall, Plate, Shimmer, six convolution rooms (impulse responses synthesised in code) |
| Dynamics | Smooth, Punch, Natural compressors, OTT |
| Distortion | Soft Clip, Hard Clip, Fuzz, Fold, Crunch, Bit Crush |
| Filter | LP–BP–HP morph with envelope (retriggered by each slice) and LFO |
| Glitch | Stutter, Drop, Reverse, Octave; Free or Sync |
| Grains | Spawn and size with random amounts, pitch, random octave, feedback; Free or Sync |
| Shaper | Volume shapes synced to tempo, including one you draw |

- By default, bus 1 holds a delay and bus 2 a reverb, both 100 % wet.

**Keyboard**
- Every MIDI note, C0 to G10, named as in FL Studio (C5 is middle C). Four octaves show at a time; a thin bar above them shows all 128 notes and which have a slice.
- The default map puts the slices on C0 (MIDI note 0) and up. Projects saved before 0.8 keep their keys on C3 and up.
- Drag a slice from a circle onto a key to assign it; right-click a key to clear it.
- *Randomize keys* and *Reset keys*.
- Keys play the slice dry: bus sends belong to sequence cells. Effects on the master chain apply to keys too.

**MIDI only**
- The *MIDI only* button under *Slices* keeps the sequence silent while the DAW (or *Play*) runs, so slices played from a MIDI clip do not double up with it. It is a plugin parameter, saved with the DAW project. *Drag Audio to DAW* still renders the sequence.

**Interface (1.0)**
- Laid out from the design file: a loop column on the left (name, tempo, key, slice count, *+ Add loop*, loop count), the circles in a corner frame, the five Performance knobs, and the sequence below.
- The sliders button right of the length lock shows or hides the grid settings (Swing through the lock), to keep the bar tidy.
- The selected cell has its fade and gate handles and a bar with bus sends, pitch, repeats, gate, gain, lock, shuffle, copy and delete.
- Icons are traced from the design. The font is Inter, built into the plugin.
- The Keyboard and Effects tabs, the loop settings and the library keep their earlier layout in the new colours and font until they are designed.

**Getting audio out**
- *Drag Audio to DAW* renders the sequence with effects to a 24-bit WAV, plus a 2 s tail. Right-click it to choose 1, 2, 4 or 8 passes.
- The plugin state saves the loops inside the DAW project as 24-bit FLAC, along with everything else.
- Undo / redo, 60 steps. The interface scales from 60 % to 200 %.

## Gestures that are not visible on screen

| Where | Gesture | Result |
|---|---|---|
| Circles | point at a dot | highlights and names the slice |
| Circles | click a dot / drag a dot | preview the slice / put it on a cell or a key |
| Circles | point at a circle | replace, solo, mute, delete, open settings |
| Sequence | double-click | in a cell: cut it on the nearest grid line; in a gap: add a cell; on a handle: reset it |
| Sequence | click a cell, then drag its handles | fades and curves (top), gate (bottom triangle); only the selected cell has handles |
| Sequence | right-click | lock or unlock a cell (also an empty gap) |
| Sequence | drag a cell onto another | swap their contents |
| Sequence | click a cell | hear it with its own pitch, gain and bus sends |
| Sequence | Delete (or Backspace) | remove the selected cell and select the next one |
| Sequence | wheel / Shift + wheel / drag the bar under the lane | zoom around the pointer / scroll / move the view |
| Slice strip (loop panel) | wheel / Shift + wheel / drag the bar below | zoom around the pointer / scroll / move the view |
| Keyboard | `<` `>`, wheel, or click the bar of all notes | move the four-octave window |
| Slice strip (loop panel) | click a slice, type in the box, Enter | set where the slice starts, in seconds or ms |
| Slice strip (loop panel) | Delete | remove the selected slice's marker |
| Keyboard | point at or play a key | the strip above shows its slice and where it sits in the loop |
| Sequence | Ctrl + drag a handle or value | apply the change to every cell |
| Any value | double-click / Shift + drag | reset / fine adjustment |
| Any value | mouse wheel | one step per notch (semitone, repeat, grid size...) |

## Building

You need CMake 3.22 or newer and a C++17 compiler. JUCE 8.0.4 is fetched from GitHub unless you pass `-DJUCE_DIR=/path/to/JUCE`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Output goes to `build/ChopShop_artefacts/Release/VST3/ChopShop.vst3` and `.../Standalone/`.

- **Windows without Visual Studio:**
  - `env.ps1` puts a portable MSVC, Windows SDK, CMake, Ninja and git on `PATH`. By default it looks in `E:\chopshop-tools`; set `CHOPSHOP_TOOLS` to use another folder.
  - `.\build.ps1 -Test` then configures, builds and tests into `E:\chopshop-build`.

`.github/workflows/build.yml` builds and tests on Windows when a `v*` tag is pushed, and publishes a GitHub release with the VST3. It can also be run by hand from the Actions tab. Plain pushes do not run it.

Only Windows is built and maintained. The code is plain JUCE and C++17, but macOS and Linux are not supported.

### Tests

Six headless test programs live in `Tests/`: Core, Project, Player, Fx, Processor and UI.
- The UI test drives the real editor with synthetic mouse events and drops.
- `ChopShopUiTest <folder>` also writes a PNG of each screen.
- The Player test checks that output is identical across block sizes.
- The Player and Fx tests check that processing makes no C++ allocations.

## Our own decisions

These choices are not documented anywhere else and may differ from what you expect:

- **Randomness is repeatable.** Chance, Nudge and Rnd Pitch come from a hash of the pass, the step and a salt. Each pass of the loop differs from the last, but the same state always renders the same audio. Dragging to the DAW gives exactly what you heard, and dragging twice gives the same file.
- **Content we wrote ourselves:** the guide grooves, the preset rhythms and slice patterns, effect ranges and defaults, and duck depth and release.
- **Inferred from tooltips:** Nudge's "neighbouring slice" below 75 %, how far Tight cuts or fades, the meaning of *Shift by slice*, and custom scales made by clicking notes.
- **Key** is stored as the minor tonic, so C Maj and A Min count as the same key when matching. The Min/Maj choice only changes the name shown.
- **Tempo detection** assumes the loop is 1, 2, 4, 8 or 16 bars of 4/4, and picks the tempo closest to 130 BPM within 70–180.
- **Transient slicing** uses an energy-rise detector. It can miss onsets that do not raise the overall level, such as a legato vocal or a hat over a held bass.
- **Pitch per step** (cell pitch and Rnd Pitch) is resampling, so a higher pitch also makes the slice shorter. Loop pitch, key matching and tempo use the time-stretcher instead.
- **Cutting a cell:**
  - The second part remembers where in the slice it starts, in beats of the loop's own tempo. Host tempo changes, ÷2 and ×2 keep the two parts joined. A loop that is not time-stretched is measured at the host tempo of the moment of the cut.
  - At the cut, the first part runs on by the de-click time and fades out while the second part fades in, so there is no dip.
  - Swing that starts the second part late also moves it on in the audio, so no bit of sound repeats.
  - Fades keep their place. Gate, pitch, gain, repeats and bus sends are copied to both parts.
  - A part that gets another slice (Shuffle, *Slices*, a slice dropped on it) plays that slice from its start.
- **In order** (versions 0.3 to 0.8.1) is gone. Projects laid out with it still play as saved.
- **Grid size:** a bar must be a whole number of grid steps. Odd time signatures make the grid finer instead of drifting against the host.
- **Idle effects sleep.** An effect chain whose input and output have been silent (below -120 dB) for 4 s stops processing until sound arrives. A delay's flutter then resumes from where it stopped instead of having moved on.
- **The editor redraws only what changed:** the playhead strip, the sounding slice's dot, and knobs the host moved. Nothing is redrawn while nothing happens.

## Not implemented

- The "Drum" toggle in slice settings: its meaning is unknown.
- The refresh button next to the drag button: it is in the design as a placeholder and does nothing yet.
- Library tags.
- A tempo control in the editor. The plugin follows the host tempo; the Standalone runs at the *Internal BPM* parameter, 130 by default.
- AU, CLAP, an installer, macOS and Linux.

## Verification status (2026-12-01, v1.0.0)

| Check | Result |
|---|---|
| Windows build (MSVC 19.44) | Builds; all six test programs pass, also with `/permissive-` |
| pluginval, strictness 10, on the Windows VST3 | Passes. Steinberg's own validator was not run. |
| Real DAW on Windows | Loaded and used; no systematic test yet |
| CPU (development machine, 44.1 kHz) | Full effects rack: about 10 % of one core. Stopped, default effects: 0.06 %. Playing with nothing sent to the buses: 0.1 %. |

Not checked yet:
- How it sounds by ear, including cutting cells by double-click in a DAW.
- The 1.0 interface in a DAW window, at other scales and on other screens.
- Slicing and key detection on a wide range of real loops.
- Dragging a file out to every DAW.
- File and folder choosers and dropping files from Explorer.
- CPU use at 96 and 192 kHz.

## Layout

```
Source/Core/   engine: types, slicer, stretch, patterns, project state, player, guide, effects, library
Source/UI/     editor, one header per area
Source/PluginProcessor.*   host glue, parameters, transport, bounce
Tests/         headless tests
third_party/   Signalsmith Stretch and Signalsmith Linear (MIT, licences included)
Resources/fonts/  Inter, the interface font (SIL Open Font License, OFL.txt)
HANDOFF.md     original specification; this README describes the current state
```

## Licences

- Signalsmith Stretch and Signalsmith Linear are MIT-licensed; see `third_party/*/LICENSE.txt`.
- Inter (https://github.com/rsms/inter) is under the SIL Open Font License 1.1; see `Resources/fonts/OFL.txt`. It is built into the plugin.
- JUCE is dual-licensed, under the AGPLv3 or a commercial JUCE licence. Check the JUCE terms before you distribute binaries.
- VST is a trademark of Steinberg Media Technologies GmbH.
