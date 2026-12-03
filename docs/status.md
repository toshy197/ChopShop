# Status

## Verification (2026-12-04, v1.4.1)

| Check | Result |
|---|---|
| Windows build (MSVC 19.44) | Builds; all six test programs pass |
| pluginval, strictness 10, on the Windows VST3 | Passes. Steinberg's own validator was not run. |
| Interface against the design file | Every screen of the design file compared by eye with the test program's snapshots; the differences left on purpose are in `decisions.md` |
| Real DAW on Windows | 1.0 was loaded and used. The owner ran 1.4.0 in FL Studio 26.2 and found a crash choosing a Conv reverb mode (a null knob name compared as text), fixed in 1.4.1; the UI test now switches every effect between all its modes |
| Themes | Each theme snapshotted on six screens by the UI test and looked at; contrast checked by numbers. The default theme draws the same pixels as 1.3.1 (compared on every fixed screen) |
| CPU (development machine, 44.1 kHz, 1.0) | Full effects rack: about 10 % of one core. Stopped, default effects: 0.06 %. Playing with nothing sent to the buses: 0.1 %. |
Not checked yet:
- How it sounds by ear, including cutting cells, sliding a cell's audio and Drum in a DAW.
- Space inside a DAW (FL Studio and others): whether the plugin window gets the key, and whether the DAW still gets Space while it plays.
- Interface sizes above 200 % on a real screen.
- The themes on a real screen and inside a DAW, including tooltips in the light themes, and two ChopShop windows switching together.
- Pop-up menus (effect type and mode, key, scale, Sort, Drag passes) in the theme's colours: until 1.4.1 they used JUCE's default grey-blue in every theme. Not yet seen on screen; the snapshots cannot show them.
- The 1.1 interface in a DAW window, at other scales and on other screens.
- The new presets and triplet grids by ear, and pop-up menus (effect type, key, Sort) inside a DAW.
- Slicing and key detection on a wide range of real loops.
- Dragging a file out to every DAW.
- File and folder choosers and dropping files from Explorer.
- CPU use at 96 and 192 kHz.

## Not implemented

- Library tags.
- A tempo control in the editor. The plugin follows the host tempo; the Standalone runs at the *Internal BPM* parameter, 130 by default.
- AU, CLAP, an installer, macOS and Linux.
