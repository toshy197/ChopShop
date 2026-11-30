# ChopShop

Slicer sampler plugin (JUCE 8, C++17): VST3 + Standalone.

## What it does
- Load or drop a loop. Slice by **Transient**, **RMS**, **Grid** or **Count**.
- Step sequencer (8/16/32/64 x 1/16) that rearranges slices. **Re-roll** randomises unlocked steps; shift/right-click a step to **lock** it. **Original** restores slice order.
- Per slice: **pitch**, **ratchet** (1-4), **fade**, **split**, **send** (dry / bus A / bus B). Drag slice markers to move them.
- Feel: **Chance**, **Nudge** (random late timing, up to 40 ms), **R. Pitch** (random +-12 st), **Tighten** (gates each hit shorter than its step).
- Bus A: multimode filter + drive. Bus B: feedback delay + reverb.
- MIDI: C1 (36) plays slice 1, C#1 slice 2, ... ("MIDI gate" stops a slice on note-off).
- **Match tempo**: varispeed (repitch) of the loop to the host tempo. No time-stretch.
- **Drag to DAW**: bounces the pattern (1-8 bars + 2 s tail, FX included) to a 24-bit WAV and starts an external file drag.
- State saves the audio (FLAC), slices, edits and pattern inside the project.

## Build
Needs CMake 3.22+, a C++17 compiler, and on Linux: ALSA, freetype, fontconfig, X11 (+Xrandr, Xinerama, Xcursor), GL, curl dev packages.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release            # fetches JUCE 8.0.4
    cmake -S . -B build -DJUCE_DIR=/path/to/JUCE              # or use a local checkout
    cmake --build build --target ChopShop_VST3 ChopShop_Standalone ChopShopTests

Headless core test only: `-DCHOPSHOP_BUILD_PLUGIN=OFF`, then run `build/ChopShopTests_artefacts/ChopShopTests`.
