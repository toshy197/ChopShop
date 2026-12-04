# Status

## Verification (2026-12-05, v1.7.1)

| Check | Result |
|---|---|
| Windows build (MSVC 19.44) | 1.7.1 and 1.7.0: all six test programs pass in Release, and the Debug run passes all six with no JUCE assertion and no leak report. 1.6.0: all six test programs pass in Release, and the Debug run (`debug-test.ps1`) passes all six with no JUCE assertion and no leak report. 1.5.0: all six test programs pass in Release. A Debug build (JUCE assertions and the leak detector on, `E:\chopshop-build-debug`) also passes all six, with JUCE's debug output captured (`debug-test.ps1`): no assertion and no leak report. That run first showed two, both fixed in 1.5.0 and neither a fault in use: the UI test grabbed the keyboard focus for components that are never on screen, and the icon cache outlived JUCE's path counter. The Debug run of the effects test is too slow for its CPU check when the machine is busy; that check means something only in Release. |
| pluginval, strictness 10, on the Windows VST3 | 1.7.1, 1.7.0 (`Chopcorn.vst3`) and 1.6.0 pass (pluginval 1.0.4). Steinberg's own validator was not run. |
| CI | Since 1.5.0 the workflow also runs pluginval 1.0.4 at strictness 10 before packing. Not run yet: it runs on the next pushed tag. |
| Code review fixes (1.5) | Each fix from `review-2026-12.md` that went in has a test that failed before the fix and passes now; the list is at the end of that file. |
| Interface against the design file | Every screen of the design file compared by eye with the test program's snapshots; the differences left on purpose are in `decisions.md` |
| Real DAW on Windows | 1.0 was loaded and used. The owner ran 1.4.0 in FL Studio 26.2 and found a crash choosing a Conv reverb mode (a null knob name compared as text), fixed in 1.4.1; the UI test now switches every effect between all its modes |
| Themes | Each theme snapshotted on six screens by the UI test and looked at; contrast checked by numbers. The default theme draws the same pixels as 1.3.1 (compared on every fixed screen). 1.6: the four new themes looked at in the snapshots; the halftone field checked by the UI test (dots only on the stage, none on the lower panel with or without loop settings, text and labels readable over the strongest dot, the cached picture redrawn only for a new size), and "Add a sample" checked for its label fitting under the circle. 1.7: the footer wordmark, the pixel titles and Fuji morning looked at in the snapshots; the UI test checks the wordmark's C is open where the O is closed, which face each size gets, the default theme, and that a cell's waveform is whole and mirrored round one line. 1.7.1: the UI test measures every label it draws against its box, on every screen it visits, and fails if one does not fit; JUCE's own widgets (menus, text boxes) are not measured, only looked at in the snapshots |
| CPU (development machine, 44.1 kHz, 1.0) | Full effects rack: about 10 % of one core. Stopped, default effects: 0.06 %. Playing with nothing sent to the buses: 0.1 %. |
Not checked yet:
- The 1.7 rename in a host: that FL Studio opens a project saved with ChopShop using Chopcorn (the plugin's IDs are unchanged), and that the settings move from `%APPDATA%\ChopShop` on the first start on the owner's machine (checked only on temp folders by the processor test).
- Pop-up menus and tooltips in their fonts (Departure Mono, Inter) on screen: the snapshots cannot show them.
- Pixelify Sans titles, Departure Mono and the pixel wordmark on a real screen at 50 % to 300 % and with Windows display scaling.
- The 1.6 themes on a real screen and in FL Studio, at 100 % to 300 % and with Windows display scaling: whether the halftone dots look sharp, and how long the first paint after a theme switch takes on a large window.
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
