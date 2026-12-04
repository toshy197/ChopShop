# Interface layout (from the design file)

Source: Figma file `FbFR6molj88A6wdxqj49jt`, Page 1, read 2026-12-02. Window 1280 x 760.
Positions are window pixels: `x,y` is the top-left corner, then `w x h`. Text positions are the top-left of the text box.
Screenshots of the design are kept outside the repo, in `../design/`.

Frames in the file:

| Frame | Shows |
|---|---|
| ChopShop — Sequence · Playing | The main screen (13:2) |
| ChopShop — Keyboard | Keyboard tab |
| ChopShop — Effects · Bus 1 / · Master | Effects tab |
| ChopShop — Loop settings · Transient / RMS / Fixed / Grid / One Shot | Loop settings with the slice strip |
| Sample Library | Library dialog |
| Guide, Rnd Pitch, Rnd / Clear, Patterns | Popovers and the Patterns panel |

## Colours

The default theme's colours, as in the design file; they match `Theme {}` in `Source/UI/Theme.h`. The other themes are mixed from palettes (see `decisions.md`, "Themes (1.4)" and "Themes and Add a sample (1.6)").

| Use | Hex |
|---|---|
| Background | `#0a0612` |
| Sequence panel | `#111021` |
| Footer | `#0d0c1c` |
| Lane | `#0d0b1a` |
| Buttons, boxes, discs | `#17162a` |
| Play button | `#2a2753` |
| Cell bar | `#1e1b33` |
| Borders | `#3f3c66` |
| Accent | `#a6a9ff` |
| Text | `#e9e9f7` |
| Soft text | `#b4b1ce` |
| Labels | `#8582a8` |
| Slice colours | cyan `#5fe0ff` → blue `#5a68ff` → pink `#ff56e8` |

Type: Inter. Loop name 19, BPM line 11, small labels 9 to 10, wordmark 22 bold, letter-spaced. Since 1.7.1 (not in the design file): text of 17 pt and more in Pixelify Sans, all other text (JUCE's menus and text boxes too) in Departure Mono, tooltips in Inter; the wordmark "CHOPCORN" in square pixels (see the footer).

## Icons

SVG files in `Resources/icons`, stroked, 1.5 to 1.7 px lines with round caps. Boxes: 16 px for most, 20 px for Sound Lib and Randomize, 19 px for the slice modes, 14 to 15 px in small buttons, 13 px in Samples and Slices. The design draws the same icon at several sizes with the same line width.

## Main screen

Regions: top bar 0,0 1280 x 100; stage 0,100 1280 x 420; sequence panel 0,520 1280 x 196 (1 px divider on top); footer 0,716 1280 x 44.

### Top bar

| Element | Box | Notes |
|---|---|---|
| Drag Audio to DAW | 16,16 156 x 30 | text at +12; icon 14 px at 149,24 |
| Chevron (drag options) | 172,16 24 x 30 | icon 16 px |
| Refresh | 202,16 30 x 30 | icon 16 px. Opens Settings (popover 16,54 360 x 478 with fifteen themes: "Interface size" chips 60 x 26, five a row; a divider at y 140; "Theme" at 148; theme chips 160 x 28 in two columns from y 172, 34 apart, a 30 x 10 palette strip at x 10 and the name at x 50; a divider 34 px above the bottom and the version ("Chopcorn 1.7.0"), 9.5 pt, 26 px above it) |
| "AUDIO + MIDI SLICER" | 16,59 | small caps, letter-spaced |
| Transport block | 431,0 418 x 49 | Sound Lib icon 20 px at 446,14, text 474,16; Randomize text 721,16, icon 20 px at 813,14 |
| Play / Pause | 591,0 98 x 69 | lighter fill; pause bars 6 x 22 at 629,23 and 644,23 |
| Samples | 472,49 105 x 26 | icon 13 px at 480,55; text 501 |
| Slices | 703,49 105 x 26 | icon 13 px at 713,55; text 737 |
| "128 BPM" | 616,80 | centred under Play |
| MIDI only switch | 717,82 24 x 12 | thumb 8 x 8; label "MIDI only" at 748,81 |
| "Guide" | 1072,21 | label |
| Guide dropdown | 1112,16 152 x 28 | "None"; chevron 16 px at 1240,22 |
| Pitch dial | 1169,54 30 x 30 | icon 16 px; "Pitch" 1168,88 regular; value "E Min" 1167,102 |
| Out dial | 1230,54 30 x 30 | icon 16 px; "Out" 1229,88 regular; value "−1.0 dB" 1228,102 |

### Stage

About 100 star dots of 1.8 px over the whole stage.

Loop column (left):

| Element | Box |
|---|---|
| "LOOP 01" | 24,133 |
| Loop name | 24,153 (about 19 pt) |
| "130 BPM  /  E Min" | 24,182 |
| Status dot (cyan, 6 px) | 24,211 |
| "219 slices · Transient" | 38,207 |
| "Drag a slice to the sequence or keyboard" | 24,466 |
| "01 / 04 LOOPS" | 24,487 |
| "Add a sample": a 72 x 72 circle with a 16 px "+", the label 6 px under the circle (72 x 91 in all; 1.6, the label used to sit inside and ran past the edge) | 340,270 (on the stage, left of the circle) |

Circle:

| Element | Box | Notes |
|---|---|---|
| Circle | 455,115 370 x 370 | centre 640,300; inner rim 458,118 364 x 364 |
| Corner brackets | 12 x 12 at 445,105 / 823,105 / 445,483 / 823,483 | frame 445..835 x 105..495 |
| Slice dots | 3.2 px, hollow | one per slice, sunflower layout |
| Used slices | 7 px, white, glow | joined by thin lines |
| Playing slice | 10 px cyan + 22 px pulse ring | |
| Loop tool bar | 531,455 218 x 32 | swap 543, S 581, M 618, trash 655, divider 684, sliders 710 (all y 463, 16 px) |
| Caption "Complex · 130 BPM · E Min" | centred, y 500 | |

Sunflower layout: slice *i* (1-based) sits at radius `11.23 * sqrt(i - 0.5)` px from the centre and angle `(i - 1) * 137.5°`, clockwise from 3 o'clock. With 219 slices the outermost dot is at 0.45 of the circle's width.

Performance (right):

| Element | Box |
|---|---|
| "PERFORMANCE" | 992,405 |
| Options button "···" | 1237,397 27 x 22 |
| Macro discs, 36 x 36 | x = 992, 1048, 1104, 1160, 1216 (step 56), y 433 |
| Icon in each disc | 16 px at disc +10,+10 |
| Names | y 479: Gate, Nudge, Chance, Tight, Rnd Pitch |
| Values | y 502: `75%`, `12%`, `100%`, `0%`, `0 st` (no space before %) |

### Sequence panel

Toolbar row (y 532, height 28):

| Element | x | w |
|---|---|---|
| Choose… (chevron at 125) | 16 | 132 |
| ‹ › preset | 148, 173 | 25 each |
| Sparkle 16 px (randomize pattern) | 204 | 30 |
| "Swing" label | 501 (text y 541) | |
| Swing value "0%" | 542 | 44 |
| ‹ Grid › | 600, 626, 674 | 26, 48, 26 |
| ÷2 ×2 | 714, 745 | 31 each |
| "2 bars" | 784 (text y 541) | the app makes it a value box 782,532 50 x 28 (drag / wheel) |
| 1/16 | 837 | 50 |
| 4 / 4 | 901, "/" 935, 947 | 28 each |
| Lock | 987 | 28 |
| Grid settings (sliders) | 1021 | 28 |
| Rnd / Clear (chevron at 1239) | 1061 | 203 |

Lane 16,572 1248 x 86:
- 32 steps of 39 px. Beat lines (every 4 steps) 1 px, step lines 0.5 px.
- Bar.beat numbers at y 577, 7 px right of each beat line.
- Cells y 591..658. Each cell: the slice's colour as a 1.4 px line down its left edge; waveform centred with a thin dark outline; tags at +6,+3 (`B1`, `B2`, `×2`).
- Selected cell: lighter fill over the whole cell; fade handles 5 x 5 in the top corners; gate handle 10 x 6 on the bottom edge at the gate point; stretch handle a flat white bar inside the top edge. The app draws the original's <> tab there instead (28 x 15 at the top centre, accent border; a dot beside it when the audio is slid), shown when the cell is at least 34 px wide.
- Playhead: 1.5 px line, 5 px glow, 8 x 6 cap at the top.

Under the lane:

| Element | Box | Notes |
|---|---|---|
| View bar | 16,662 1248 x 3 | |
| "SLICE 122" | 16,679 | |
| Hint | 16,695 | "Selected · drag to move · right-click to lock" (single spaces around ·) |
| Cell bar | 484,673 561 x 31 | chips y 677, height 23 |
| BUS 1 / BUS 2 | 491 w51 / 547 w51 | on: a box with a light border; off: a dark chip like the values |
| +0 st / ×1 re / 78 gt / +0 dB | 603 w61 / 669 w59 / 733 w59 / 797 w65 | |
| Icons 15 px | 895 shuffle, 940 copy, 985 trash | y 681 |
| "●  PLAYING" | 1155,683 | |

### Footer

| Element | Box |
|---|---|
| Logo ("CS" in the design; "CC" in 2 px squares since 1.7, icon 26 x 14 at 16,730) | 16,726 27 x 23 |
| Sequence tab (selected) | 59,716 106 x 44; accent line 66 x 2 at 79,716; text 81,732 |
| Keyboard | 190,732 |
| Effects | 292,732 |
| Wordmark ("CHOPSHOP" in the design; since 1.7 "CHOPCORN" in 3 px squares, 5 x 7 a letter, 2 squares apart: 162 x 21 from x 516, centred on y 738) | 516,726 158 x 27 |
| Undo, Redo icons 16 px | 1094,729 and 1146,729 |
| Clear All | 1174,725 90 x 28 |

## Keyboard tab (lower panel 0,520)

| Element | Box | Notes |
|---|---|---|
| Randomize keys | 16,529 139 x 26 | dice icon |
| Reset keys | 163,529 108 x 26 | "↺" |
| Info | 298,529 and 298,546 | "C#1 · Slice 2", "0.27 s · Complex" |
| Focused slice waveform | 454,532 268 x 27 | |
| Place in the loop | 742,541 145 x 2 | marker 9 x 6 |
| "48 / 48 keys assigned" | 1108,535 | |
| ‹ › | 16,564 27 x 16 and 1237,564 | |
| All 128 notes | from x 51 to 1227 at y 566, cells 7.6 x 10 | window over the visible octaves 160.4,563 443.6 x 16 |
| White keys | 28 keys 43.6 x 122 from x 16, step ~44.57, y 586 | dark; waveform 29.6 wide at y ≈654; slice-colour bar 7 px at y 701; label at y 684 (note name on C, slice number otherwise) |
| Black keys | 27 x 73 at y 586 | waveform 17 wide at y ≈617; colour bar 6 px at y 653; number at y 641 |
| Playing key | | pink |

Shows C1..B4.

## Effects tab (lower panel 0,520)

| Element | Box | Notes |
|---|---|---|
| Bus 1 / Bus 2 / Master | 16,530 / 559 / 588, 96 x 25 | |
| Level knob | 52,625 26 x 26 | "Level" at y 654, value at y 666 |
| Caption | 32,692 | "WET CHAIN" (buses) or "OUTPUT" (master) |
| Slot cards | 278 x 176 at x 128 / 414 / 700 / 986, y 530 | |

Inside a card (offsets from its corner):
- "⠿" handle at +9,+8; number "01" at +27,+10.
- Type dropdown +51,+5 170 x 23; enable switch +237,+10 28 x 14.
- Mode dropdown +9,+36 260 x 22.
- 8 knobs of 19 px in 2 rows (y 595 and 649; x +29 / +96 / +163 / +230); name 22 px and value 34 px below each knob's top.
- Empty slot: "+ Add effect" and "Empty slot", centred.
- Add-effect picker: 8 type buttons 126 x 25 at x +10 / +142, y 570 / 601 / 632 / 663.
- Shaper: 4 knobs in the first row; curve editor 252 x 43 at +13,+120 with a grid and 4 px points.

## Loop settings (panel 650,113 510 x 448)

Header:
- Title 666,129; "130 BPM · E Min" at 744,132.
- Icons: swap 987,130; S 1015,125 24 x 26; M 1042; trash 1080; close 1126.
- Play button 666,161 32 x 32; waveform 709,165 435 x 25.

Fields:
- Pitch / Gain / Tempo at y 222, 26 high (x 666 / 754 / 842, widths 78 / 78 / 99); ÷2 948, ×2 981 (29 wide); Timestretch switch 1079,227 30 x 16.
- Key row y 261: root dropdown 712 w68, Minor 788 w94, Auto 890 w58, "Detected key" at 965.

Slice settings:
- Divider at y 297; collapse chevron 664,310; "Slice Settings" 685,309; summary at the right ("Transient · 219 Slices").
- Mode tiles 73 x 52 at x 666 / 745 / 824 / 903 / 982, y 338 (icon 19 px, label below). Divider at 1067; Drum switch 1094,348 with label "Drum". The header waveform (709,165 435 x 25) shows slice gaps; a click hides them.
- Rows from y 404:
  - Transient: Sensitivity bar 780,407 260 x 20 with value box 1052,404 92 x 26 ("219 Slices"); Min Gap 780,436 w104; Range 780 → 923 and Clear 1052; De-click 780,500.
  - RMS: Sensitivity, and "Level-based slice detection".
  - Fixed: a "Slices" bar with value 16, and "Equal-length slices".
  - Grid: "130 bpm" and "1/8" boxes, "128 Slices", "Tempo-synced slice boundaries".
  - One Shot: "One continuous slice across the selected range."
- Apply Slicing 666,533 478 x 26.

Stage while the panel is open: circle 210..580, brackets 199..591, caption "Complex · 29.54 s", hint "Select a slice below to edit its start point".

Slice strip (0,580 1280 x 136):
- Collapse "⌃" 620,571 40 x 17.
- Title 16,592; "Slice 4 starts at" 925,594 with a field 1023,587 78 x 26 and "s".
- Waveform 16,621 1248 x 63 with markers and 23 x 22 range handles at the edges.
- View bar at y 690; hints at y 700.

## Sample library (dialog 130,103 1020 x 552, over a dimmed screen)

| Element | Box |
|---|---|
| Title "Sample Library" | 152,128 |
| Search | 344,121 376 x 36, icon 16 px at 356,131 |
| Open file | 738,121 100 x 36 |
| Choose folder | 848,121 132 x 36 |
| Close | 1108,130, 18 px |
| Header divider | y 175 |
| Sidebar | 130,176 184 x 429; categories with icon, name at 179, count at 273; selected row 142,191 160 x 34; rows 43 apart |
| Columns | Name 378, Tempo 567, Key 641, Preview 724 (y 191) |
| Rows | 51 high from y 214: play button 334 30 x 30; name (15 px) and category below; waveform 285 x 27 at 724; Add / Added 1039 78 x 30 |
| Scrollbar | 1137, 3 wide |
| Footer | divider y 605; "128 sounds · 6 folders" 152,626; "Stretch previews to project BPM" switch 1088,622 38 x 19 |

The design's TAGS section is left out (owner's choice).

## Popovers

Guide (1030,51 234 x 413):
- "GUIDE DRUM" 1046,67; close icon 14 px at 1232,65.
- Items 28 apart from y 94 (218 x 28 rows): None ✓, Kick, House, Drum & Bass, Dubstep Simple, Dubstep Complex, Riddim, Trap, Metronome.
- Divider at y 357; Volume (value at the right) with a 202 x 5 track at y 397, 6 x 13 thumb; Duck the same at y 441.

Rnd Pitch (888,180 376 x 311):
- Title "Rnd Pitch – Scale" 904,197; ± and + buttons 30 x 28 at 1146 / 1180; close 16 px at 1230,197.
- 13 scale buttons 81 x 26 in 4 columns (x 904 / 991 / 1078 / 1165, y 235 / 266 / 297 / 328).
- "ROOT  E" at 904,369 and "Minor · click notes to customize" at 989,369.
- Keyboard from the root: 7 white keys 47 x 65 from 904,393 (49 apart), 5 black keys 29 x 39.
- Footer "Custom note mask follows the loop key" 904,470.

Rnd / Clear (930,160 334 x 350):
- Title "Randomize / Clear" 946,176; close 15 px at 1233,178.
- Rows 42 apart from y 217: Fades (fade-in and fade-out icon toggles 24 x 23 at 991 and 1019), Gates, Repeats, Slice pitch; divider y 383; Everything ("Rnd all ✧", "Clear all"); divider y 434; Bus FX.
- Buttons "Rnd ✧" 1096 78 x 29 and "Clear" 1174 74 x 29.
- Clear Sequence 946,476 302 x 25.

## Patterns panel (16,98 416 x 414)

- "Patterns" 32,114; "Randomize ✧" 256,108 132 x 28; × 396,108 25 x 28.
- Tabs: Rhythms 32,150 189 x 30 and Slice Patterns 227,150.
- Rhythms tab:
  - Feel: Straight / Dotted / Triplet, 124 x 27 at x 32 / 162 / 292, y 192.
  - "Slices" 32,235 with "Approx. 8 hits" at the right; slider 384 x 6 at y 258, thumb 7 x 14.
  - Group header ("STRAIGHT") 32,282; rows 28 apart from y 300 (selected row 24,300 392 x 27): Four on the Floor, Straight Eighths, Sixteenths, Boom Bap, Backbeat, Amen Roll, Sixteenth Drive, …
  - Each row shows its hits as 5 px bars from x 270 to 402.
- Slice Patterns tab:
  - 8 group buttons 91 x 25 in 2 rows (y 192, 223; x 32 / 129 / 226 / 323): Spacious, Dotted, Quarters, Eighths, Driving, Syncopated, Tresillo, Broken.
  - "Sort" 32,269 with a "Complexity" dropdown 96,260 320 x 28.
  - "Free — Any slice, anywhere" row 24,299 392 x 29.
  - Group header ("SPACIOUS") 32,340; Spacious 01–05 rows 28 apart from y 363, hits as coloured bars.
- Scrollbar 421,303 2 x 191.
