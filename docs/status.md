# Status

## Verification (2026-12-04, v1.5.0)

| Check | Result |
|---|---|
| Windows build (MSVC 19.44) | Builds; all six test programs pass in Release. A Debug build (JUCE assertions and the leak detector on, `E:\chopshop-build-debug`) also passes all six, with JUCE's debug output captured (`debug-test.ps1`): no assertion and no leak report. That run first showed two, both fixed in 1.5.0 and neither a fault in use: the UI test grabbed the keyboard focus for components that are never on screen, and the icon cache outlived JUCE's path counter. The Debug run of the effects test is too slow for its CPU check when the machine is busy; that check means something only in Release. |
| pluginval, strictness 10, on the Windows VST3 | Passes (pluginval 1.0.4). Steinberg's own validator was not run. |
| CI | Since 1.5.0 the workflow also runs pluginval 1.0.4 at strictness 10 before packing. Not run yet: it runs on the next pushed tag. |
| Code review fixes (1.5) | Each fix from `review-2026-12.md` that went in has a test that failed before the fix and passes now; the list is at the end of that file. |
| Interface against the design file | Every screen of the design file compared by eye with the test program's snapshots; the differences left on purpose are in `decisions.md` |
| Real DAW on Windows | 1.0 was loaded and used. The owner ran 1.4.0 in FL Studio 26.2 and found a crash choosing a Conv reverb mode (a null knob name compared as text), fixed in 1.4.1; the UI test now switches every effect between all its modes |
| Themes | Each theme snapshotted on six screens by the UI test and looked at; contrast checked by numbers. The default theme draws the same pixels as 1.3.1 (compared on every fixed screen) |
| CPU (development machine, 44.1 kHz, 1.0) | Full effects rack: about 10 % of one core. Stopped, default effects: 0.06 %. Playing with nothing sent to the buses: 0.1 %. |
Not checked yet:
- The 1.5 changes by ear and in a DAW: the guide in 3/4, 5/4 and 7/8; Glitch and Grains in two slots at once; the new Grains spawn timing; dragging from a later bar; Play staying off after the DAW stops with the plugin window closed; the library's notice for a file that fails to load.
- Whether every DAW reports its play head while stopped. The drag starts at the pass the play head is on; a DAW that reports nothing while stopped gives a drag from the top.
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
