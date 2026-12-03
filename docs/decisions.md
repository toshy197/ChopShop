# Decisions

Choices that the specification and the design file do not settle. They may differ from what you expect.

## Sound and behaviour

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
- **Space** starts and stops the sequence from the plugin window while the DAW is stopped (the same as the Play button). While the DAW plays, the plugin leaves Space alone. On Windows, JUCE posts keys the plugin did not use to the host's window, so the DAW's own Space should still work. When Space is handled, its key-down and key-up are claimed too, so the host does not also get them. The editor takes the keyboard focus when clicked; text boxes keep Space for typing. When the DAW starts playing, the internal Play switches off, so stopping the DAW does not set the plugin's sequence running.
- **Settings** opens from the button beside Drag Audio (the design's refresh icon stays). It holds the interface size: 50, 75, 100, 125, 150, 175, 200, 250 or 300 %. The size is kept for every project in `%APPDATA%\ChopShop\ChopShop.settings`. The window corner still resizes freely between 50 and 300 %.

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
