# Chopcorn

A loop slicer and pattern sampler: VST3 and Standalone, built with JUCE 8.0.4 and C++17.

Load up to four loops. Chopcorn slices them, stretches them to the host tempo, puts them in the same key, and builds a step sequence from the slices. You can reshuffle the sequence, edit it, run it through effects, and drag the result into your DAW as a WAV file.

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
- *Drum*: hits from that loop ring on to the end of their slice instead of stopping with their cell; the next hit still cuts them. Works with every mode and needs no Apply.

**Sequence**
- 31 rhythm presets (straight, dotted, triplet) and 40 slice patterns in 8 groups, plus a Randomize that makes a new rhythm of about the hits you ask for.
- Double-click inside a cell to cut it on the nearest grid line. The second part keeps the slice and plays on from where the first part stops, so a cut alone does not change the sound. Each part can then be shuffled, pitched, gated or moved on its own. The loop's slices are not touched.
- Each cell shows the audio it really plays: from its place in the slice, for as long as the cell lasts. When the slice is shorter than the cell, the rest of the cell stays empty.
- The selected cell has a <> tab at the top. Drag it to slide the audio under the cell (it can reach into the slices before and after), Alt-drag to slide every cell together, Ctrl-drag to move the slice to another cell. Double-click it to put the audio back.
- Length 1–8 bars (the bars box: more bars repeat the pattern), grid 1/4, 1/8, 1/8T, 1/16, 1/16T or 1/32, time signature 1–16 / 1, 2, 4, 8 or 16, swing, and *Lock len*.
- ÷2 plays the whole sequence at double speed, ×2 at half speed. ÷2 makes the grid finer when a cell has an odd length.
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
- The guide follows the pattern's time signature: each bar starts the groove again, and the metronome clicks the beats of the bar.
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

**Interface**
- Laid out from the design file: a loop column on the left (name, tempo, key, slice count, *+ Add loop*, loop count), the circles in a corner frame, the five Performance knobs, and the sequence below.
- The sliders button right of the length lock shows or hides the grid settings (Swing through the lock), to keep the bar tidy.
- The selected cell has its fade and gate handles and a bar with bus sends, pitch, repeats, gate, gain, lock, shuffle, copy and delete.
- Icons are the design file's SVG exports (`Resources/icons`). Titles (17 pt and up) are in Pixelify Sans, every other text in Departure Mono, tooltips in Inter; the CHOPCORN wordmark in the footer is drawn in square pixels. All are built into the plugin.
- Since 1.1 every screen follows the design file: the Keyboard and Effects tabs, the loop settings and slice strip, the library and the popovers.

**Getting audio out**
- *Drag Audio to DAW* renders the sequence with effects to a 32-bit float WAV, plus a 2 s tail, so a mix above 0 dBFS is not clipped. Right-click it to choose 1, 2, 4 or 8 passes. It starts at the pass the DAW's play head is on (or where *Play* is), so Chance, Nudge, Rnd Pitch, Glitch and Grains choose what played there.
- The plugin state saves the loops inside the DAW project as 24-bit FLAC, along with everything else. Loops louder than 0 dBFS keep their level.
- Undo / redo, 60 steps. One press of *Samples* is one step.
- *Settings* (the button beside Drag Audio): interface size 50–300 % and the colour theme (fifteen, four of them light; three draw a still halftone dot pattern behind the circles; Fuji morning until you pick one, Original is the design file's), both kept for every project. The version is shown at the bottom. The window corner also resizes the interface.
- Space starts and stops the sequence while the DAW is stopped. While the DAW plays, Space is left to the DAW.

## Gestures that are not visible on screen

| Where | Gesture | Result |
|---|---|---|
| Circles | point at a dot | highlights and names the slice |
| Circles | click a dot / drag a dot | preview the slice / put it on a cell or a key |
| Circles | point at a circle | replace, solo, mute, delete, open settings |
| Sequence | double-click | in a cell: cut it on the nearest grid line; in a gap: add a cell; on a handle: reset it |
| Sequence | click a cell, then drag its handles | fades and curves (top), gate (bottom triangle); only the selected cell has handles |
| Sequence | right-click | lock or unlock a cell (also an empty gap) |
| Sequence | drag a cell onto another / into a gap | swap their contents / move it there |
| Sequence | drag the <> tab (Alt: every cell, Ctrl: move the slice) | slide the audio inside the cell |
| Loop settings | click the waveform at the top | fold the slice settings away or open them |
| Plugin window | Space | play / stop while the DAW is stopped |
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

Output goes to `build/ChopShop_artefacts/Release/VST3/Chopcorn.vst3` and `.../Standalone/Chopcorn.exe`.

**From ChopShop (1.6 and older):** the plugin was called ChopShop until 1.6. Remove the old `ChopShop.vst3` from your VST3 folder when you install `Chopcorn.vst3`. The plugin's IDs did not change, so a host should open old projects with Chopcorn (not checked in a host). On the first start Chopcorn copies `%APPDATA%\ChopShop` (Sound Lib folder, library cache, interface size and theme) to `%APPDATA%\Chopcorn`; the old folder is left as it was.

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

## More documentation

| File | What it holds |
|---|---|
| [docs/decisions.md](docs/decisions.md) | Our own decisions, where the spec and the design said nothing. Read this if something behaves differently from what you expect. |
| [docs/status.md](docs/status.md) | What has been checked, what has not, and what is not implemented |
| [docs/architecture.md](docs/architecture.md) | Source files, threads, signal flow, parameters |
| [docs/ui-layout.md](docs/ui-layout.md) | Every screen's layout from the design file |
| [docs/spec-original.md](docs/spec-original.md) | The original specification; this README describes the current state |
| [CLAUDE.md](CLAUDE.md) | Build commands and working rules for this repository |

## Licences

- Signalsmith Stretch and Signalsmith Linear are MIT-licensed; see `third_party/*/LICENSE.txt`.
- Inter (https://github.com/rsms/inter) is under the SIL Open Font License 1.1; see `Resources/fonts/OFL.txt`. It is built into the plugin.
- JUCE is dual-licensed, under the AGPLv3 or a commercial JUCE licence. Check the JUCE terms before you distribute binaries.
- VST is a trademark of Steinberg Media Technologies GmbH.
