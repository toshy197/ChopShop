# Architecture

## Folders

```
Source/Core/               engine, namespace cs; no UI code
Source/UI/                 editor, one header per area
Source/PluginProcessor.*   host glue, parameters, transport, bounce
Tests/                     six headless test programs
Resources/fonts/           Inter and Pixelify Sans, the interface fonts (SIL Open Font License, OFL.txt, OFL-PixelifySans.txt)
Resources/icons/           icons exported from the design file, as SVG
third_party/               Signalsmith Stretch and Signalsmith Linear (MIT)
```

## Core (`Source/Core/`)

| File | Role |
|---|---|
| `Types.h` | Constants and data types: 4 loops, 256 cells, up to 288 slices a loop, 3 effect chains (bus 1, bus 2, master) of 4 slots. 128 keys, one per MIDI note; `kRootNote = 0` is C0. A cell's `skip` is where it starts inside its slice, in beats at the loop's tempo. The cell offset (−16..+1 steps) only remains for old projects made with *In order*. |
| `Slicer` | Transient (energy rise), RMS, Fixed, Grid and One Shot slicing. BPM estimate (assumes 1, 2, 4, 8 or 16 bars). Key detection (Krumhansl–Schmuckler; stored as the minor tonic plus a major flag). |
| `Stretch` | Time-stretch and pitch with Signalsmith Stretch, fixed seed so results repeat. |
| `StretchWorker` | Background thread: stretches loops to the host tempo and matches their key. |
| `Patterns` | Presets, randomize / clear, scales, cell edits (add, delete, `cutCell`, swap, shift…), key map. |
| `Project` | `SharedProject`: a `writer` lock for editors and a `lock` the audio thread only try-locks; undo / redo, 60 steps, with the audio only undo holds capped at 512 MB; state as a ValueTree with loops embedded as 24-bit FLAC (scaled by a power of two above 0 dBFS, re-used until a loop's audio changes); `moveMarker`, `addMarker`, `removeMarker`. |
| `Player` | 28 voices, Hermite interpolation, sequencer, macros, MIDI, guide drums, duck. Plays cells from `skip`; at a cut the two parts crossfade. |
| `Engine` | The signal path shared by playback and rendering: Player → dry + bus 1 + bus 2 → master → duck → + guide → output gain. |
| `Fx`, `FxInfo` | Eight effects: Delay, Reverb, Dynamics, Distortion, Filter, Glitch, Grains, Shaper. `FxInfo` holds the parameter metadata the UI builds its knobs from. |
| `Guide` | The synthesised guide grooves: one 4/4 bar each, started again on every bar of the pattern's time signature. |
| `Hash.h` | Hash-based random numbers, shared by Player and Fx. |
| `Library` | The user's loop folder: subfolders are categories; background analysis with a cache. |
| `AudioFiles` | Reading the audio formats JUCE knows, writing 32-bit float WAV. |

## UI (`Source/UI/`)

| File | Area |
|---|---|
| `Theme.h` | Themes (`Theme`, `makeTheme`, `themes()`, `setTheme`) and the active one's colours (`col::`, references into `activeTheme`; widgets keep pointers to `col::` colours, never copies, so a switch shows on the next repaint), fonts (`pt`), `drawIcon`, `Btn`, `Drag` (the wheel moves one step for whole-number values), the shared `Context` |
| `Icons.h` | Names for the SVG files in `Resources/icons` and their loader |
| `Editor` | `Root`, `Backdrop` (stars, or a theme's halftone field drawn once into a cached picture at the window's pixel scale; panels) |
| `TopBar` | Top bar, including MIDI only |
| `Orbs` | The circles with their slice dots |
| `LoopPanel` | Loop settings and `WaveStrip` (pick a slice, type its start, Delete, zoom) |
| `SequenceView` | Sequence grid (Delete, double-click cuts a cell on the grid), the selected cell's bar, Rnd / Clear, presets |
| `MacroView` | The five macro knobs and the scale panel |
| `KeyboardView` | The 128-note keyboard |
| `EffectsView` | Effects tab |
| `LibraryPanel` | Loop library browser |

`Context` (Theme.h) carries `view` (a copy of the project for drawing), `selectedLoop`, `selectedCell`, and `sync()`, `edit()`, `setParam()`.

## Parameters

Host parameters (PluginProcessor): `gate`, `nudge`, `chance`, `tight` (−1..1), `rndPitch`, `pitchScale`, `scaleNotes`, `bipolar`, `gain` (−48..12 dB), `play` (the internal transport; once the DAW has played it waits for Play to be pressed again), `bpm` (internal tempo while the host is stopped, 40..240), `midiOnly`. Everything else lives in the project state.

## Threads and rules

- The audio thread allocates nothing and only try-locks. Copies of the project are taken under the `writer` lock, so the audio thread never misses a block.
- Randomness comes from a hash of the pass, the cell and the repeat (sequencer), or of the place on the song timeline and the slot (Glitch, Grains, delay hiss). A drag to the DAW renders from the pass the host is on (`renderMix` with a start position), so its choices are those that played there, and two drags give the same file.
- An effect chain whose input and output have been silent for 4 s sleeps until sound arrives.
- The editor redraws only what changed: the playhead, the sounding dot, knobs the host moved.

## Grid and timing

`Pattern::division` is steps per whole note (4, 8, 12, 16, 24, 32; 12 and 24 are the triplet grids 1/8T and 1/16T). The player uses `ppqPerStep = 4 / division`, so any division works there; `changeDivision`, the project load clamp and the UI division control limit the choices.
