# ChopShop — spec (from HANDOFF.md, status lines corrected 2026-11-30)

A VST3 slicer-sampler (JUCE 8.0.4, C++17) that re-creates the **function and workflow** of Virtual Riot's SuperSlicer (Lunacy). Own name; no SuperSlicer / Virtual Riot branding, assets or sounds.

**Status note.** The original handoff described a finished and tested v2 core. Those files did not survive; only the v1 sources did. Everything below is the target specification, not a record of what exists. What was built is in README.md; every decision made since is in docs/decisions.md.

## Architecture

**Types.h** — constants `kMaxLoops=4, kMaxCells=256, kMaxSlices=288, kFxSlots=4, kChains=3 (bus1, bus2, master), kKeys=48 (C1..B4), kRootNote=36, kFxParams=8`. Structs: `Sample` (stereo, sampleRate), `SliceSettings` (mode Transient/Rms/Fixed/Grid/OneShot, sensitivity, minGap 0–4, rangeStart/End seconds, declickMs=3, fixedCount, gridDiv, gridBpm), `Loop` (source, tempo, key, pitch, gain, stretch, mute/solo, slice starts; plus worker-filled `processed`, `pStarts`, `pEnd`, `pBpm`, `pSemis`, `pId`), `Cell` (start/length in grid steps, loop/slice, `pid`, locked, gate, repeats, fadeIn/Out, curveIn/Out, gainDb, pitch, bus1/bus2), `Pattern` (bars, beatsPerBar, division 4/8/16/32, swing, cells, pids), `FxSlot{type,mode,on,p[8]}`, `FxChain{slots[4],level}`, `Project`, `Macros` (gate, nudge, chance, tight, rndPitch, scale, bipolar, outGainDb), `Transport`.

**"Same slice" semantics**: cells share an abstract slice id `pid` → `pattern.pids[pid]` = `SliceRef`. Changing one cell's slice gives it its own pid if shared. Locked cells survive randomise.

**Slicer** — range, Fixed, Grid, Transient (energy log-rise ODF, peak pick, refine), Rms, OneShot; min-gap from beat grid at loop tempo; 256-sample minimum slice; cap 288. `estimateBpm` assumes 1/2/4/8/16 bars of 4/4, closest to 130 within 70–180. `detectKey`: FFT order 13 chromagram + Krumhansl-Schmuckler; keys normalised to the relative-minor tonic; semitone shift = shortest signed distance (−6..+6).

**Stretch** — `stretchAndShift(src, lengthRatio, semitones)` returns nullptr if neutral. Latency trim: `trim = round(inLat*ratio) + outLat`. Test: first transient stays near the start after stretching.

**SharedProject** — `CriticalSection lock`, `project`, `version` atomic, snapshot undo/redo (60 deep), `setLoop` (analyses off-lock; first loop builds a random pattern with `randomizeAll(rng 42)` and `assignDefaultKeys`), `removeLoop`, `reslice`, `clearAll`, `installProcessed` (worker result; not undoable), `totalSemitones`, `masterKey`. State = ValueTree: loops embedded as 24-bit FLAC, cells as 16 comma-separated fields, three `CHAIN` children with `s0..s3` strings. Gotcha: `MemoryOutputStream::getMemoryBlock()` returns a copy; keep it in a local before constructing a `MemoryInputStream` from it.

**Patterns** — 13 rhythm presets, 13 slice patterns ("1 1 2 3 3 2" …), tiled to `bars` and scaled by `division/16`; `randomizeAll`, `randomizeSlices`, per-modifier randomise/clear (fades, gates, repeats, slice pitch, bus FX), `clearSequence`, scales (chromatic, octaves, fifths, minor pent ×2, major, minor, whole tone), cell ops (split, add, delete, copy-to-next, swap, resize), `setBars`, `changeDivision`, key-map helpers.

**Player** — audio-thread safe, no allocation in `process`. 28 voices, Hermite interpolation, de-click from loop settings, per-hit RNG derived from a hash of (lap, cell, repeat, salt) so results are deterministic and block-size independent (test with 37/211-sample blocks). Sequencer hits choke earlier sequencer voices (2 ms). Swing delays odd steps by `swing*0.33` step. Macros: Gate (`effective = 1 − macro·(1 − cell.gate)`), Nudge, Chance, Tight, Rnd Pitch. Outputs are added to three stereo buffers: dry, send1, send2. MIDI C1–B4 → `keyMap` slices, polyphonic, release 5 ms. Synthesised guide drums; never in offline renders. `renderPattern()` renders N laps offline into dry/send1/send2.

## Behaviour

From transcript / screenshots: load up to 4 loops; auto BPM/key; time-stretch to host tempo and key-match to the first loop; slice modes Transient / RMS / Fixed / Grid / One Shot with sensitivity, min gap (off, 1/32, 1/16, 1/8, 1/4), range, declick; sequence grid with per-cell slice choice, gate, repeats, fades with curves, gain, pitch, bus FX toggles; macros Gate / Nudge / Chance / Tight / Rnd Pitch with scale choice and bipolar toggle; Rnd/Clear menu; keyboard mapping; guide drums with volume and duck; two send buses and a master chain, 4 effects each; drag the result to the DAW.

- **Nudge** = chance that a step plays a different slice (stated in the walkthrough).
- **Tight** = fade in/out on each step (stated in the walkthrough).
- **Guide drums** = built-in reference patterns (kick, house, drum & bass, dubstep, rhythm), a bed for chopping, e.g. vocals (from Him).
- **Duck** = sidechain driven by the guide drum's kick, pushing the sampler output (dry and bus returns) down (from Him; depth and release are guesses).

Guesses: exact drum patterns; "4 / 4" fields are the time signature; Chance/Gate curves; Tight depth (up to 25 % of the hit). The "Drum" toggle in Slice Settings: meaning unknown, not implemented.

## Effects

Eight types selectable per slot: delay (digital, tape with noise, ping-pong, ambient with pitch shift; LP/HP, feedback, flutter, duck), reverb (hall, plate, shimmer, convolution with synthesised IRs), dynamics (compressor smooth/punch/natural, clip, auto gain; OTT), distortion (soft, hard, fuzz, fold, crunch, bitcrush), filter (LP-BP-HP morph, envelope follow retriggered per slice, LFO rate/shape), glitch (stutter, drop, reverse, random octave, sync), grains (rate/size + random, pitch + random octave, feedback, spawn sync), shaper (presets + drawn points, synced). Slots can be reordered. `p[8]` normalised 0..1 with generic metadata. Default: delay on bus 1, reverb on bus 2.

## Rules

- No SuperSlicer / Virtual Riot names, logos, screenshots or sounds.
- State only what was built and checked; say "didn't check" otherwise.
- `Player::process` stays allocation-free and lock-free (try-lock only).
- Randomisation is deterministic (hash-seeded) so drag-to-DAW renders match playback.
