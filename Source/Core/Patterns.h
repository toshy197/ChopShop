#pragma once

#include "Types.h"

// Pattern editing. Plain functions on a Project; SharedProject::edit() makes them thread-safe
// and undoable. Locked cells are never changed by randomise or clear operations.
namespace cs::patterns
{
constexpr int kRhythmPresets = 13;
constexpr int kSlicePatterns = 13;
constexpr int kPresets = kRhythmPresets + kSlicePatterns;   // rhythm presets first

juce::String presetName (int preset);

// The preset's hits tiled over `bars` of the pattern, with pid = abstract slice number.
std::vector<Cell> presetCells (int preset, const Pattern& shape);

void applyPreset (Project&, int preset, juce::Random&);      // new rhythm and new slices
void randomizeAll (Project&, juce::Random&);                 // preset + slices + maybe modifiers
void randomizeSlices (Project&, juce::Random&);              // keeps rhythm and repetition structure

void randomizeFades (Project&, juce::Random&, bool allowIn, bool allowOut);
void randomizeGates (Project&, juce::Random&);
void randomizeRepeats (Project&, juce::Random&);
void randomizePitch (Project&, juce::Random&, int scale, int rangeSemis, bool bipolar, int customMask = 0xfff);
void randomizeBusFx (Project&, juce::Random&);
void clearFades (Project&);
void clearGates (Project&);
void clearRepeats (Project&);
void clearPitch (Project&);
void clearBusFx (Project&);
void clearModifiers (Project&);                              // all of the above, plus gain
void clearSequence (Project&);                               // removes every cell, locked too

// scales
constexpr int kScales = 14;                                  // 13 fixed ones, then Custom
constexpr int kFifths = 11, kOctaves = 12, kCustomScale = kScales - 1;
juce::String scaleName (int scale);
// One bit per semitone above the root; `customMask` is what the Custom scale holds.
int scaleMask (int scale, int customMask = 0xfff);
// Maps r01 (0..1) onto a scale note within +-rangeSemis (0..range when unipolar).
int pickPitch (int scale, int rangeSemis, bool bipolar, float r01, int customMask = 0xfff);

// slices
bool refExists (const Project&, SliceRef);
SliceRef randomRef (const Project&, juce::Random&);          // invalid if nothing is loaded
SliceRef refOf (const Project&, const Cell&);

// Beats of a loop's own tempo that `steps` grid steps play at `semis`. A loop that is not
// time-stretched plays at its recorded speed, so for it the host tempo counts.
double beatsPlayed (const Pattern&, const Loop&, double steps, double semis, double hostBpm);
// Samples of a loop's source audio in `beats` of its own tempo.
double sourceSamplesOf (const Loop&, double beats);

// cell editing; cell indices refer to Pattern::cells, which stays sorted
int cellAt (const Pattern&, int step);                       // -1 if empty
int addCell (Project&, int step, juce::Random&);             // a new cell in empty space; -1 inside a cell
// Cuts cell `cell` on grid line `step`, which must lie inside it. The second part keeps the slice
// and plays on from where the first part stops; it gets its own slice id, so it can be shuffled on
// its own. Fades keep their place. Returns the second part, or -1 for a locked or empty cell.
int cutCell (Project&, int cell, int step, double hostBpm);
void deleteCell (Project&, int cell);
void setCellSlice (Project&, int cell, SliceRef);
void shuffleCell (Project&, int cell, juce::Random&);
void resizeCell (Project&, int cell, int newStart, int newLength);   // clamped to the neighbours
void swapCells (Project&, int a, int b);                     // contents move, positions stay
void copyToNext (Project&, int cell);
void toggleLock (Project&, int step);                        // on empty space: locks the gap

// sequence shape
void setBars (Project&, int bars);                           // grows by tiling, shrinks by clipping
void changeDivision (Project&, int division);                // refused if a bar would not be whole steps
void setTimeSignature (Project&, int beats, int unit);       // unit 1..16; refines the grid if it must
void shiftGrid (Project&, int steps);                        // rotate the sequence
void shiftSlices (Project&, int cells);                      // rhythm stays, the sounds move along the cells

// keyboard
void assignDefaultKeys (Project&);
void randomizeKeys (Project&, juce::Random&);

// Re-establishes the invariants: sorted, no overlap, inside the pattern, <= kMaxCells, pids compacted.
void sanitize (Pattern&);
// Points refs at slices that no longer exist back at something that does.
void repairRefs (Project&);
}
