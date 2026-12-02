# Status

## Verification (2026-12-02, v1.1.0)

| Check | Result |
|---|---|
| Windows build (MSVC 19.44) | Builds; all six test programs pass |
| pluginval, strictness 10, on the Windows VST3 | Passes. Steinberg's own validator was not run. |
| Interface against the design file | Every screen of the design file compared by eye with the test program's snapshots; the differences left on purpose are in `decisions.md` |
| Real DAW on Windows | 1.0 was loaded and used; 1.1 not yet |
| CPU (development machine, 44.1 kHz, 1.0) | Full effects rack: about 10 % of one core. Stopped, default effects: 0.06 %. Playing with nothing sent to the buses: 0.1 %. |
Not checked yet:
- How it sounds by ear, including cutting cells by double-click in a DAW.
- The 1.1 interface in a DAW window, at other scales and on other screens.
- The new presets and triplet grids by ear, and pop-up menus (effect type, key, Sort) inside a DAW.
- Slicing and key detection on a wide range of real loops.
- Dragging a file out to every DAW.
- File and folder choosers and dropping files from Explorer.
- CPU use at 96 and 192 kHz.

## Not implemented

- What the "Drum" toggle in slice settings does: its meaning is unknown.
- The refresh button next to the drag button: a placeholder in the design.
- Library tags.
- A tempo control in the editor. The plugin follows the host tempo; the Standalone runs at the *Internal BPM* parameter, 130 by default.
- AU, CLAP, an installer, macOS and Linux.
