# Decisions

Choices that the specification and the design file do not settle. They may differ from what you expect.

## Sound and behaviour

- **Randomness is repeatable.** Chance, Nudge and Rnd Pitch come from a hash of the pass, the step and a salt. Glitch, Grains and the delay's hiss hash their place on the song timeline, salted by the slot's place in the rack (1.5). Each pass of the loop differs from the last, but the same state always renders the same audio, and dragging twice gives the same file.
- **Drag Audio starts where the song is** (owner's choice, 1.5): at the start of the pass the DAW's play head is on, playing or stopped, or where *Play* is. The random choices then match what played there. What a bounce cannot match: effect tails carried in from before that pass (delay echoes, reverb, the grains' history and feedback), because the bounce starts its effects fresh. The bounce holds the tempo to 20–400 BPM.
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
- **Idle effects sleep.** An effect chain whose input and output have been silent (below −120 dB) for 4 s stops processing until sound arrives. A delay's flutter then resumes from where it stopped instead of having moved on.
- **The editor redraws only what changed:** the playhead strip, the sounding slice's dot, and knobs the host moved. Nothing is redrawn while nothing happens.

## Interface (1.0 and later)

- The layout follows the design file (`docs/ui-layout.md`). Where the design shows something the app can't truthfully show, the app wins:
  - Waveforms show the audio each cell really plays; a short slice fills only the start of a long cell.
  - Cell colours follow the slice number (early slices cyan, late ones pink).
  - The view bar's thumb shows the part of the lane in view.
  - The lines between used slices on the circle join them in cell order.
- The selected cell's bar follows the selected cell instead of staying at the design's fixed place (owner's choice, 2026-12-02).
- The cell bar keeps a lock button, so it is wider than in the design.
- Fade handles sit where each fade ends, with a small circle on the fade line for its curve. The design draws the squares in the cell's corners and no circles; a handle in the corner would not show how long the fade is.
- The part of a cell after its gate point stays a little darker, also on the selected cell (the design fills the selected cell evenly), so the gate can be seen.
- The circle's tool bar shows on hover only. The grid settings button is lit while the settings show.
- Icons are the design file's SVG exports. Strokes keep their pixel width when an icon is drawn smaller or larger, as the design's icons do at their different sizes.
- The library has no tags (owner's choice, 2026-12-02).
- The Keyboard and Effects tabs use the design's lower panel from y 520, so the circles and the Performance knobs stay in view on every tab.
- The shaper has five knobs (Rate, Depth, Smooth, Phase, Mix); they sit in one row above its curve, where the design draws four.
- An effect's type menu ends with *Remove effect*, which empties the slot; the design shows no way to remove one.
- Loop settings show that loop's circle alone, as the design does; the other circles come back when the panel closes.
- The small tab over the slice strip (the design's ⌃) closes loop settings.
- In the slice strip a dragged marker moves when it is let go, as one undo step.
- *Auto* in loop settings is lit while the loop's key is the detected one; otherwise the detected key is shown beside it.
- The library marks a loop as *Added* when a loaded loop has the same name; Added can't be added again.

## Patterns (1.1)

- **Preset library:** 31 rhythms and 40 slice patterns, written for ChopShop. Saved projects keep the preset by index, so the 26 from 1.0 keep indices 0–25 (Quarters is now called Four on the Floor, Eighths Straight Eighths) and the new ones follow.
- Rhythms are grouped by feel (Straight, Dotted, Triplet) in the design's order. Slice patterns are in 8 groups of 5, numbered by complexity (hits + 2 × different slices + hits off the eighth notes); the panel can sort them by hits or slices instead.
- **Triplet rhythms move the grid** to 1/8T or 1/16T; picking a straight rhythm or a slice pattern moves it back to 1/16. *Randomize* on the top bar stays with the kind of grid the pattern has.
- **The panel's Randomize** makes a new rhythm in the feel in view with about as many hits a bar as the *Slices* slider says (1–15), every hit its own slice; on the Slice Patterns tab it picks another pattern of the group in view. The design does not say what the slider does; this is our reading.
- **Free** gives every unlocked cell a slice of its own and keeps the rhythm.
- Clicking a pattern applies it and leaves the panel open, so several can be tried in a row.
- Swing delays every second grid step on triplet grids too.

## Cells and loop settings (1.2)

The owner sent hover texts from the original (2026-12-03). Behaviour follows them where they say enough; the rest is our reading.

- **The <> tab** sits at the top of the selected cell, as in the original:
  - **Drag:** slides the audio under the cell. The cell stays; it plays the same length of audio from earlier or later in the loop, across slice boundaries (owner's choice: free within the whole loop, not only within the slice). Dragging right brings earlier audio in, as if the waveform were pulled. The amount is stored per cell in beats of the loop's own tempo (`Cell::slide`), so it survives tempo changes and time-stretching.
  - **Alt-drag:** every unlocked cell slides by the same amount, each kept inside its loop.
  - **Ctrl-drag:** moves the slice to another cell. Onto a cell the two swap (owner's choice); into a gap the cell moves there, shortened to fit. Locked cells don't move. Dragging a cell's body does the same.
  - **Double-click:** back in place (Alt: every cell).
  - Swaps carry the slide with the sound. A cell that gets another slice (Shuffle, *Slices*, a dropped slice) plays it unmoved. Nudge's replacement slices are not moved.
- **Drum** (slice settings) is on per loop and applies at once, without Apply Slicing. Its hover text in the original: "each slice plays its hit right up to the next one, keeping its whole tail (with any mode)". Our reading: a sequence hit from that loop is not stopped at the end of its cell but rings to the end of its slice; the next hit still cuts it. A gate below 100 % (cell or macro) and repeats still stop it as before. The cell's waveform shows only what fits in the cell.
- **The loop's waveform** in the loop settings header shows its slices as gaps; clicking it folds the slice settings away or opens them, as in the original (1.3; 1.2 hid the gaps instead).
- **Hover texts** were rewritten for most controls in our own words, following what the original's say. The sequence's ÷2 and ×2 say why they can't be used.

## Speed, Space and settings (1.3)

- **÷2 / ×2 change the speed**, as in the original (owner's choice, 2026-12-03):
  - ×2 (half speed) doubles every cell and the number of bars. Refused past 8 bars.
  - ÷2 (double speed) halves every cell. If a cell has an odd length the grid gets twice as fine instead (1/16 to 1/32, 1/8T to 1/16T). Refused when that would need a step shorter than 1/32 (or 1/16T). With two or more bars the bar count halves; a one-bar pattern plays twice in its bar.
  - Cut parts keep playing on from the right place (their start in the slice scales with the speed). Slides, pitch and the rest stay.
- **The bar count** is now its own box (1–8, drag or wheel) where the design writes it: more bars repeat the pattern, fewer cut it off. Before 1.3, ÷2 and ×2 did this.
- **Space** starts and stops the sequence from the plugin window while the DAW is stopped (the same as the Play button). While the DAW plays, the plugin leaves Space alone. On Windows, JUCE posts keys the plugin did not use to the host's window, so the DAW's own Space should still work. When Space is handled, its key-down and key-up are claimed too, so the host does not also get them. The editor takes the keyboard focus when clicked; text boxes keep Space for typing. When the DAW starts playing, the internal Play switches off, so stopping the DAW does not set the plugin's sequence running. Since 1.5 the processor keeps this rule, with the window open or closed: the *Play* parameter stays as it is, but the internal transport waits until Play is pressed again. A state saved with Play on does not start the sequence when it is loaded.
- **Settings** opens from the button beside Drag Audio (the design's refresh icon stays). It holds the interface size: 50, 75, 100, 125, 150, 175, 200, 250 or 300 %. The size is kept for every project in `%APPDATA%\ChopShop\ChopShop.settings` (since 1.7 `%APPDATA%\Chopcorn\Chopcorn.settings`). The window corner still resizes freely between 50 and 300 %.

## Themes (1.4)

- **Eleven colour themes** in Settings, under the interface size: *Default* (the design file's colours, unchanged) and ten from the palettes the owner sent on 2026-12-03, in that order: Akane, Koke, Ruri, Kyoto dusk, Moss light, Aurora field, Low tide, Fuji morning, Plum ember, Shrine gate. The choice applies at once to every open ChopShop window and is kept with the size in `ChopShop.settings` (key `theme`, by name).
- **How a palette becomes a theme** (`makeTheme` in `Theme.h`): each theme names a background, a border colour, the text, the accent, a warning colour and three slice colours. Every other colour (panels, lanes, labels, keys, the circles' fill...) is mixed from those in the same proportions as in the default theme. The palette's own stops are drawn as the strip beside each name in Settings.
- **Light themes**: *Moss light* and *Fuji morning* are light (dark text on the light end of the palette); their names and mostly light palettes suggest it. The other eight are dark. On a light theme the sounding slice and the playhead's glow use the accent, because the first slice colour is too pale there. Gated audio and the page behind the library are washed with the background colour instead of darkened.
- **Colours picked, not in the palettes** (palettes have no near-white text, no contrasting warning colour, and their darkest stops are often too dark for slices on a dark lane):

| Theme | Background | Borders | Text | Accent | Warning (locked cells) | Slices |
|---|---|---|---|---|---|---|
| Akane | `#111327` | `#4c3954` picked | `#e7e3e4` picked | `#f44f62` | `#f6a04d` picked | `#e3aeb5` picked, `#f44f62`, `#9c5b9e` picked |
| Koke | `#141e19` picked | `#42563c` picked | `#e4e8c8` picked | `#aab771` | `#e39a5b` picked | `#dde2b7`, `#aab771`, `#7a8d58` picked |
| Ruri | `#101528` picked | `#283a70` picked | `#e4e8e4` | `#87aede` | `#f2a65a` picked | `#e4e8e4`, `#87aede`, `#5073c8` picked |
| Kyoto dusk | `#0a1633` | `#1e3d6e` | `#f3e9df` picked | `#e66c27` | `#f2617a` picked | `#8294a8`, `#ebae7e`, `#e66c27` |
| Moss light | `#dfe3d3` | `#a6b79c` | `#223225` | `#5d765d` | `#b5543c` picked | `#8fa587` picked, `#5d765d`, `#223225` |
| Aurora field | `#050807` | `#204128` picked | `#e3eee6` picked | `#9bc79f` | `#e58fb0` picked | `#8aaedb`, `#9bc79f`, `#5c9a5c` picked |
| Low tide | `#0a1a24` | `#25505c` picked | `#e4ece3` picked | `#86b1ac` | `#e8a26a` picked | `#c8d5c7`, `#86b1ac`, `#4f8d95` picked |
| Fuji morning | `#f4eae2` | `#c0b7be` | `#2b3855` picked | `#5e6e95` picked | `#c8654c` picked | `#d9a08a` picked, `#9a92b0` picked, `#3e5079` |
| Plum ember | `#1b090e` picked | `#501b1e` picked | `#e6e2ea` picked | `#8cbbc4` | `#e8c26a` picked | `#a95140` picked, `#bb866c`, `#8cbbc4` |
| Shrine gate | `#10121e` | `#491f2b` picked | `#e9deda` picked | `#c57b71` | `#e8b04a` picked | `#924445` picked, `#c57b71`, `#e2d3ce` |

  "Picked" colours are mixes of the palette's own stops (or of a stop with white or black), except the warnings, which are chosen to stand apart from the accent.
- **Readability**: the UI test checks every theme for contrast (WCAG ratio): text on the background at least 7, button text on panels 4.5, labels on the lower panel 3.5, the accent on panels 3, the warning on the lane 3, each slice colour on the lane 1.8. It prints the ratios.

## Code review fixes (1.5)

From the review in `review-2026-12.md`; the owner chose the small, clear fixes (2026-12-04).

- **Effect modes this build does not have** (a newer version's state) load and play as the type's last mode.
- **Host tempo:** chunk positions follow the host's own tempo at any value, so tempos outside 20–400 BPM no longer double or drop hits in big host blocks. The effects still hold their rates to 20–400 BPM.
- **The guide follows the time signature** (owner's choice): the grooves are one 4/4 bar of sixteenths, and each bar of the pattern starts one again. In 3/4 the groove's last beat is cut; in 5/4 the bar goes on with the groove's start. The metronome accents each bar and clicks each beat of the signature's unit (eighths in 7/8 and 6/8).
- **Glitch and Grains slots are independent** (owner's choice): each slot salts its random choices with its place in the rack (chain × 4 + slot). The first slot of bus 1 keeps 1.4's Glitch choices; Glitch elsewhere decides differently. Grains changed in every slot: there is one grain in each step of a spawn grid on the song timeline, placed in its step by *Spawn Rnd* (up to 80 % of the gap). Before, the gaps themselves varied by up to ±80 % and counted from when the effect started.
- **Free knob labels:** Glitch *Free* shows its rate as 1–16 Hz (events a second, slow on the left), Grains *Free* its spawn as 60–2 Hz. *Sync* still shows note values. Glitch *Free* and *Sync* turn opposite ways (Sync's 1/32 on the left is fast); the knob mapping was kept so saved projects sound the same.
- **Drag Audio writes 32-bit float WAV** (owner's choice), so a mix above 0 dBFS is not clipped.
- **Temporary WAVs are kept** (owner's choice): each drag writes a new `ChopShop_*.wav` in `%TEMP%`, and nothing deletes them. Deleting them is unsafe, because some DAWs use the dragged file where it is instead of copying it.
- **Loops above 0 dBFS in the state:** such a loop is scaled down by a power of two before the 24-bit FLAC encoding (exact, so saving again does not drift), and the loop stores a `gain` property to undo it. Versions before 1.5 ignore `gain` and play such a loop quieter by that factor.
- **A save re-uses the encoded audio** of each loop until the loop's audio changes. That costs memory: each loop's FLAC, roughly half the size of its 24-bit audio, stays in memory.
- **Each loop remembers its file** (`file` in the loop's state), so undo brings the path back with the loop. The paths are still written beside the project (`file0`–`file3`) for older versions, and read from there for states saved before 1.5. The library marks a row *Added* only for that very file, not another file of the same name.
- **Undo:** one press of *Samples* is one undo step. Audio that only undo steps still hold (replaced or removed loops) is kept up to 512 MB; past it the oldest steps go, but the last step always stays.
- **A loop that fails to load** (unreadable, too short, longer than 120 s) shows why in the library's footer for 4 s.
- **Double-click in the slice strip** adds or removes a marker only on the waveform itself, not on the title row, the view bar or a range handle.
- **On the audio thread:** JUCE's on-screen keyboard state takes a short lock in `processBlock` (standard JUCE practice, kept). MIDI for each 512-sample chunk has 64 KB reserved in `prepare`.

## Themes and Add a sample (1.6)

- **Four more themes**, after Shrine gate, from images the owner sent on 2026-12-04: *Riso halftone*, *Halftone cyan* and *Night halftone* (three halftone palettes, with their colour codes) and *Leaf blur* (a photo of blurred leaves, no codes: its colours were sampled from the picture; the name is mine, the photo's studio name is not used). Riso and Cyan are light; Night and Leaf blur are dark.
- **The halftone field** (the owner chose it over colours only, and over moving dots that would cost CPU in a DAW): on the three halftone themes the stage shows dots on a 7 px square grid in place of the stars. Five soft blobs, placed by a hash of the theme's name (the same picture every time), set each dot's size and colour; below a set strength there is no dot, which leaves open space between the blobs; the dots fade out over 48 px at the top of the window and at the lower panel. The field is drawn once into a picture at the window's real pixel scale and redrawn only when the theme, the interface size or the lower panel's top (loop settings open) changes, so a repaint while playing only copies it. Nothing is drawn over the lower panel, the footer or popovers.
- **Dot strength** is limited by readability: the UI test checks the stage's text (at least 4.5) and labels (at least 3) against the background mixed with each dot colour at full strength. That is why the dots are faint (opacity 0.35, 0.25 and 0.22), why Halftone cyan uses a lighter blue `#3f7fd0` (picked) instead of the palette's navy, and why Night halftone leaves out the palette's near-white `#d9fbff` for dots.
- **Colours picked, not in the images** (as for 1.4):

| Theme | Background | Borders | Text | Accent | Warning | Slices | Dots, opacity |
|---|---|---|---|---|---|---|---|
| Riso halftone | `#f6f1e7` | `#c9bfae` picked | `#1c1b19` picked | `#3a5bff` | `#d93a63` picked | `#c99000` picked, `#ff4f7b`, `#3a5bff` | `#3a5bff` `#ff4f7b` `#ffb800`, 0.35 |
| Halftone cyan | `#ffffff` | `#b9cbe0` picked | `#0b3d91` | `#0088b8` picked | `#e0388f` picked | `#00a3d9`, `#ff5cae`, `#0b3d91` | `#00a3d9` `#3f7fd0` picked `#ff5cae`, 0.25 |
| Night halftone | `#08090c` | `#1f2a3d` picked | `#d9fbff` | `#47c6ff` | `#ffb800` picked | `#d9fbff`, `#47c6ff`, `#1f3fff` | `#47c6ff` `#1f3fff`, 0.22 |
| Leaf blur | `#0c160d` picked | `#2d562f` | `#ecf3ea` picked | `#b1bc50` | `#e8936a` picked | `#bdd6e6`, `#b1bc50`, `#76984c` | none (stars) |

  The palettes' pale yellow and cyan were darkened for slices and the accent where the contrast checks of 1.4 failed (`#ffb800` on the Riso lane: 1.5, where 1.8 is needed; `#c99000` gives 2.4).
- **Add a sample**: the label ran past the 72 px circle (seen on Fuji morning). The circle now holds only a larger "+" (16 px) and the label sits 6 px under it; the circle keeps its place, and the label is clickable too.
- **Settings** ends with the version (`ChopShop 1.6.0`), from CMake's project version (`CHOPSHOP_VERSION`).

## Chopcorn, pixel titles, Fuji morning (1.7)

- **The name is Chopcorn** (the owner's pick on 2026-12-05, after Kirie): plugin and vendor name, the VST3 file (`Chopcorn.vst3`), the Standalone (`Chopcorn.exe`), the window title, Settings' version line and the footer. "Chop Shop" is also a commercial EQ plugin and another company's product. A web search found no plugin called Chopcorn; no trademark check was done.
- **What did not change, on purpose:** the manufacturer and plugin codes (`Chop`, `Chsh`), which make the VST3's ID, so a host should open old projects with Chopcorn (not checked in a host); the saved state's type `CHOPSHOP`, so old projects load; the code's names (`ChopShopProcessor`, the CMake targets, the `ChopShop_artefacts` folder) and the GitHub repository's name.
- **Settings folder:** `%APPDATA%\Chopcorn`. On the first start the processor copies `%APPDATA%\ChopShop` there (Sound Lib folder, library cache) and renames the window's `ChopShop.settings` to `Chopcorn.settings` (size, theme). It copies rather than moves, so ChopShop 1.6, if still installed, keeps its own; it runs only while the new folder does not exist.
- **Fonts:** the owner chose "pixel titles" from three test builds (Inter only, pixel titles, pixel everywhere). Text of 13 pt and more is in Pixelify Sans (SIL Open Font License, `Resources/fonts/OFL-PixelifySans.txt`), smaller text in Inter, where a pixel face stops being readable. Monocraft was left out: it is wide and close to a game's lettering.
- **The wordmark** is drawn in code in square pixels (5 x 7 a letter, 3 px a square, 2 squares between letters), not set in Pixelify: Pixelify's capital C has only a notch for an opening, and in spaced capitals the footer read "OHOPOORN" (the owner saw it). This C is open on its whole right side. The squares snap to device pixels at every interface size. The footer's logo is now "CC" in the same squares.
- **Fuji morning is the default theme**: on a first start, and for a saved theme name that no longer exists. The design file's theme, called "Default" until 1.6, is now **Original**, still first in the list. A saved "Default" (the old name) opens Fuji morning, since on the owner's machine it most likely meant "the default"; Original is one click away.
- **Sequence cells** draw their waveform mirrored round the middle of the space below the tags and the <> tab, and whole: it used to sit low (y 40 to 96 in an 86 px lane), so its lower half was cut off at the lane's edge. The keyboard strip, which the owner pointed to, already drew it that way.

## Fonts again (1.7.1)

- **The owner saw Pixelify's "e" blur at small sizes** and asked for other faces. Four were built and compared in snapshots (Pixelify from 13 pt, Pixelify from 17 pt, Pixel Operator, Departure Mono), then three ways of putting every text in a pixel face. The cause, from the font file: Pixelify's strokes are about 90 units of 1000 and start 60 units in, so at no size do they land on whole pixels, and below about 17 pt the three bars of an "e" run together. Pixelify for every text made "c" read as "o" ("Ohanoe", "SLIOE"); he chose **Pixelify Sans from 17 pt and Departure Mono for every other text** (SIL Open Font License, `Resources/fonts/OFL-DepartureMono.txt`), JUCE's menus and text boxes included, and **tooltips left in Inter** (his words: all fonts change except the pop-ups on hover). Tooltips are laid out as JUCE's own (13 px, centred, 400 px a line) in Inter SemiBold, where JUCE used its default face in bold.
- **Departure Mono is wider** (a monospace face) than Inter, so the UI test now measures every label it draws against its box. The ones that did not fit, and what changed: "Drag a slice to the sequence or keyboard" (the loop column is 290 wide, was 250); "Add a sample" 9 pt (was 9.5); the Patterns panel's Randomize and Rnd / Clear's "Rnd all" have less padding round the text; "Randomize keys" and "Reset keys" 6 px wider; the selected cell's hint now reads "Drag: move · right-click: lock" (was "Selected · drag to move · right-click to lock", which needs 258 px where 210 are left of the cell bar); Pitch's key line "F# Maj +3" (the "st" dropped; the tooltip says semitones). Drag Audio's text, which ran into its icon, is 10 pt and stops 6 px before it; with more than one pass it reads "Drag to DAW ×8".
