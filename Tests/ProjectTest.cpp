// Project state, undo and pattern editing tests. Headless.
#include "TestUtil.h"
#include "Core/Fx.h"
#include "Core/Patterns.h"
#include "Core/Project.h"
#include "Core/Slicer.h"

using namespace cs;
namespace pat = cs::patterns;

static bool wellFormed (const Project& pr)
{
    const auto& p = pr.pattern;
    int end = 0;
    for (auto& c : p.cells)
    {
        if (c.start < end || c.length < 1 || c.endStep() > p.totalSteps()) return false;
        if (c.pid >= (int) p.pids.size()) return false;
        if (c.pid >= 0 && pr.loadedCount() > 0 && ! pat::refExists (pr, p.pids[(size_t) c.pid])) return false;
        end = c.endStep();
    }
    return (int) p.cells.size() <= kMaxCells;
}

static void load (SharedProject& sp, int slot, int hits = 8)
{
    sp.setLoop (slot, "loop" + juce::String (slot), makeHits (hits));
}

static void testLoading()
{
    SharedProject sp;
    CHECK (sp.project.chains[0].slots[0].type == FxType::Delay, "default: delay on bus 1");
    CHECK (sp.project.chains[1].slots[0].type == FxType::Reverb, "default: reverb on bus 2");

    load (sp, 0);
    CHECK (sp.project.loops[0].loaded() && sp.project.loops[0].starts.size() == 8, "load: sliced");
    CHECK (std::abs (sp.project.loops[0].tempo - 120.0) < 0.01, "load: tempo detected");
    CHECK (! sp.project.pattern.cells.empty() && wellFormed (sp.project), "load: first loop makes a sequence");
    CHECK (kRootNote == 0 && sp.project.keyMap[0] == (SliceRef { 0, 0 }) && sp.project.keyMap[7] == (SliceRef { 0, 7 })
           && ! sp.project.keyMap[8].valid(), "load: default keys from C0");

    SharedProject again;
    load (again, 0);
    CHECK (again.project.pattern.cells.size() == sp.project.pattern.cells.size(), "load: first sequence is repeatable");

    const auto cells = sp.project.pattern.cells.size();
    load (sp, 1, 4);
    CHECK (sp.project.pattern.cells.size() == cells, "add loop: sequence kept");
    sp.edit ([] (Project& p) { p.chains[2].slots[0].type = FxType::Filter; });
    sp.setLoop (0, "other", makeHits (4));
    CHECK (sp.project.pattern.cells.size() == cells && wellFormed (sp.project), "replace: sequence kept, refs valid");
    CHECK (sp.project.chains[2].slots[0].type == FxType::Filter, "replace: effects kept");

    sp.removeLoop (0);
    CHECK (! sp.project.loops[0].loaded() && wellFormed (sp.project), "remove: refs move to the other loop");
}

static void testKeyMatching()
{
    SharedProject sp;
    sp.setLoop (0, "a", makeHits(), 120.0, 2);     // D
    sp.setLoop (1, "b", makeHits(), 128.0, 11);    // B
    CHECK (masterKey (sp.project) == 2, "key: first loop is master");
    CHECK (totalSemitones (sp.project, 0) == 0.f, "key: master unshifted");
    CHECK (totalSemitones (sp.project, 1) == 3.f, "key: second loop matched");
    sp.edit ([] (Project& p) { p.globalPitch = -2; p.loops[1].pitch = 1; });
    CHECK (totalSemitones (sp.project, 1) == 2.f, "key: global and loop pitch add up");
}

static void testRandomise()
{
    SharedProject sp;
    load (sp, 0);
    load (sp, 1);
    juce::Random rng (3);
    bool ok = true, sawBoth = false;
    for (int i = 0; i < 300; ++i)
    {
        sp.edit ([&] (Project& p) { pat::randomizeAll (p, rng); });
        ok = ok && wellFormed (sp.project);
        bool a = false, b = false;
        for (auto& r : sp.project.pattern.pids) { a = a || r.loop == 0; b = b || r.loop == 1; }
        sawBoth = sawBoth || (a && b);
    }
    CHECK (ok, "randomize all: always well formed");
    CHECK (sawBoth, "randomize all: uses several loops");

    // locked cells and locked gaps survive
    sp.edit ([&] (Project& p)
    {
        p.pattern.bars = 1;
        pat::applyPreset (p, 1, rng);          // eighths
        pat::deleteCell (p, 7);
        pat::toggleLock (p, 14);               // lock the empty space
        pat::toggleLock (p, 0);
    });
    const auto lockedCell = sp.project.pattern.cells.front();
    const auto lockedRef = pat::refOf (sp.project, lockedCell);
    for (int i = 0; i < 100; ++i)
    {
        sp.edit ([&] (Project& p)
        {
            pat::randomizeAll (p, rng);
            pat::randomizeSlices (p, rng);
            pat::randomizeRepeats (p, rng);
            pat::randomizePitch (p, rng, 0, 12, true);
        });
        const auto& cells = sp.project.pattern.cells;
        ok = ok && wellFormed (sp.project) && ! cells.empty() && cells.front().locked && cells.front().start == 0
             && cells.front().length == lockedCell.length && cells.front().repeats == lockedCell.repeats
             && cells.front().pitch == lockedCell.pitch && pat::refOf (sp.project, cells.front()) == lockedRef;
        const int gap = pat::cellAt (sp.project.pattern, 14);
        ok = ok && gap >= 0 && sp.project.pattern.cells[(size_t) gap].pid < 0;
    }
    CHECK (ok, "lock: cell and empty gap survive randomise");
}

static void testSliceStructure()
{
    SharedProject sp;
    sp.setLoop (0, "a", makeHits (32, 8.0));
    juce::Random rng (5);
    const int preset = 13;   // first slice pattern
    CHECK (! pat::isRhythm (preset) && pat::presetSliceText (preset) == "1 1 2 3 3 2", "slice pattern: slices");
    CHECK (pat::presetName (preset).startsWith (pat::groupName (pat::presetGroup (preset))), "slice pattern: named by its group");
    sp.edit ([&] (Project& p) { p.pattern.bars = 1; pat::clearSequence (p); pat::applyPreset (p, preset, rng); });

    auto shape = [&]
    {
        juce::String s;
        std::vector<SliceRef> seen;
        for (auto& c : sp.project.pattern.cells)
        {
            const auto r = pat::refOf (sp.project, c);
            auto it = std::find (seen.begin(), seen.end(), r);
            if (it == seen.end()) { seen.push_back (r); it = seen.end() - 1; }
            s << (int) (it - seen.begin()) + 1;
        }
        return s;
    };
    CHECK (shape() == "112332", "slice pattern: structure applied");
    sp.edit ([&] (Project& p) { pat::randomizeSlices (p, rng); });
    CHECK (shape() == "112332", "slices button keeps the structure");

    const auto& cells = sp.project.pattern.cells;
    SliceRef unused { 0, 0 };
    while (std::any_of (cells.begin(), cells.end(), [&] (const Cell& c) { return pat::refOf (sp.project, c) == unused; }))
        ++unused.slice;
    sp.edit ([&] (Project& p) { pat::setCellSlice (p, 5, unused); });
    CHECK (shape() == "112334", "editing a cell makes a new pattern");
    sp.edit ([&] (Project& p) { pat::randomizeSlices (p, rng); });
    CHECK (shape() == "112334", "the new pattern is remembered");

    const auto ref = pat::refOf (sp.project, sp.project.pattern.cells[0]);
    sp.edit ([&] (Project& p) { pat::setCellSlice (p, 4, ref); });
    sp.edit ([&] (Project& p) { pat::randomizeSlices (p, rng); });
    CHECK (shape() == "112314", "cells given the same slice stay linked");
}

static void testPresetLibrary()
{
    // saved projects name presets by index: the first 26 keep their place
    CHECK (pat::presetName (0) == "Four on the Floor" && pat::presetName (12) == "Two Bar Drop", "presets: old rhythm indices");
    CHECK (pat::presetSliceText (25) == "1 2 3 1 2 3 1 2 3 4 4 5 5 5 5", "presets: old slice pattern indices");

    int rhythms = 0, slicePatterns = 0;
    bool sorted = true, everyGroupFull = true;
    for (int f = 0; f < pat::kFeels; ++f)
    {
        for (int i : pat::rhythmsOf ((pat::Feel) f))
            rhythms += pat::isRhythm (i) && pat::presetFeel (i) == (pat::Feel) f ? 1 : 100;
    }
    for (int g = 0; g < pat::kSliceGroups; ++g)
    {
        const auto list = pat::slicePatternsOf (g);
        slicePatterns += (int) list.size();
        everyGroupFull = everyGroupFull && list.size() == 5
                         && pat::presetName (list.front()) == pat::groupName (g) + " 01";
        for (size_t i = 1; i < list.size(); ++i)
            sorted = sorted && pat::presetComplexity (list[i - 1]) <= pat::presetComplexity (list[i]);
    }
    CHECK (rhythms + slicePatterns == pat::kPresets && slicePatterns == 40, "presets: every one listed once");
    CHECK (everyGroupFull, "presets: eight groups of five, numbered by complexity");
    CHECK (sorted, "presets: slice patterns sorted by complexity");
    CHECK (pat::presetBars (11) == 2 && pat::presetBars (41) == 1 && pat::presetBars (0) == 1, "presets: own length in bars");

    // a full lap of next visits every preset
    std::vector<int> seen;
    for (int i = 0, p = 0; i < pat::kPresets; ++i, p = pat::neighbourPreset (p, 1))
        seen.push_back (p);
    std::sort (seen.begin(), seen.end());
    CHECK (std::unique (seen.begin(), seen.end()) == seen.end() && pat::neighbourPreset (pat::neighbourPreset (5, 1), -1) == 5,
           "presets: next and previous walk the whole list");

    // triplet presets move the grid to triplets, the rest move it back
    SharedProject sp;
    load (sp, 0);
    juce::Random rng (21);
    const auto& p = sp.project.pattern;
    const int shuffle = pat::rhythmsOf (pat::Feel::triplet).front();
    sp.edit ([&] (Project& pr) { pr.pattern.bars = 1; pat::applyPreset (pr, shuffle, rng); });
    CHECK (pat::isTripletGrid (p.division) && p.totalSteps() == p.division && wellFormed (sp.project), "triplet preset: triplet grid");
    sp.edit ([&] (Project& pr) { pat::applyPreset (pr, 41, rng); });   // triplet sixteenths
    CHECK (p.division == 24 && p.cells.size() == 24, "triplet sixteenths: 1/16T grid");
    bool tripletOnly = true;
    for (int i = 0; i < 50; ++i)
    {
        sp.edit ([&] (Project& pr) { pat::randomizeAll (pr, rng); });
        tripletOnly = tripletOnly && pat::isTripletGrid (p.division) && wellFormed (sp.project);
    }
    CHECK (tripletOnly, "randomize all keeps a triplet grid");
    sp.edit ([&] (Project& pr) { pr.pattern.bars = 1; pat::applyPreset (pr, 1, rng); });
    CHECK (p.division == 16 && p.cells.size() == 8, "straight preset: back to 1/16");

    // Randomize in the panel: about the asked number of hits a bar, every one its own slice
    bool hitsRight = true;
    for (int f = 0; f < pat::kFeels; ++f)
        for (int hits : { 1, 4, 8, 15 })
        {
            sp.edit ([&] (Project& pr) { pr.pattern.bars = 2; pat::randomRhythm (pr, (pat::Feel) f, hits, rng); });
            std::vector<SliceRef> refs;
            for (auto& c : p.cells) refs.push_back (pat::refOf (sp.project, c));
            hitsRight = hitsRight && (int) p.cells.size() == 2 * juce::jmin (hits, p.stepsPerBar()) && p.cells.front().start == 0
                        && (f == 2) == pat::isTripletGrid (p.division) && p.preset == -1 && wellFormed (sp.project);
        }
    CHECK (hitsRight, "random rhythm: hits a bar, feel and grid");

    sp.edit ([&] (Project& pr) { pr.pattern.bars = 1; pat::applyPreset (pr, 13, rng); pat::freeSlices (pr, rng); });
    std::vector<int> pids;
    for (auto& c : p.cells) pids.push_back (c.pid);
    std::sort (pids.begin(), pids.end());
    CHECK (std::unique (pids.begin(), pids.end()) == pids.end() && p.cells.size() == 6, "free: every cell its own slice");

    sp.edit ([&] (Project& pr) { pat::changeDivision (pr, 12); });
    CHECK (p.division == 12, "1/8T is a grid step");
    sp.edit ([&] (Project& pr) { pat::changeDivision (pr, 20); });
    CHECK (p.division == 12, "1/20 is not");
}

static void testCellOps()
{
    SharedProject sp;
    load (sp, 0);
    juce::Random rng (9);
    auto reset = [&] { sp.edit ([&] (Project& p) { p.pattern.bars = 1; pat::clearSequence (p); pat::applyPreset (p, 0, rng); }); };
    auto& p = sp.project.pattern;

    reset();
    CHECK (p.cells.size() == 4 && p.totalSteps() == 16, "quarters");
    sp.edit ([&] (Project& pr) { pat::cutCell (pr, 0, 2, 120.0); });
    CHECK (p.cells.size() == 5 && p.cells[0].length == 2 && p.cells[1].start == 2 && p.cells[1].length == 2, "split");
    sp.edit ([] (Project& pr) { pat::deleteCell (pr, 1); });
    CHECK (p.cells.size() == 4 && pat::cellAt (p, 2) < 0, "delete leaves a gap");
    sp.edit ([&] (Project& pr) { pat::addCell (pr, 2, rng); });
    CHECK (pat::cellAt (p, 3) >= 0 && wellFormed (sp.project), "add into a gap");

    reset();
    sp.edit ([] (Project& pr) { pat::resizeCell (pr, 0, 0, 100); });
    CHECK (p.cells[0].length == 4, "resize stops at the neighbour");
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].repeats = 3; pat::swapCells (pr, 0, 1); });
    CHECK (p.cells[1].repeats == 3 && p.cells[0].repeats == 1 && p.cells[0].start == 0, "swap moves contents");
    sp.edit ([] (Project& pr) { pat::copyToNext (pr, 1); });
    CHECK (p.cells[2].repeats == 3 && p.cells[2].pid == p.cells[1].pid, "copy to next");

    // the <> tab: slide the audio, move the slice
    reset();
    float lo = 0.f, hi = 0.f;
    const auto lastSlice = (int) sp.project.loops[0].starts.size() - 1;
    sp.edit ([&] (Project& pr) { pat::setCellSlice (pr, 0, { 0, 0 }); pat::setCellSlice (pr, 3, { 0, lastSlice }); });
    pat::slideRange (sp.project, p.cells[0], lo, hi);
    CHECK (lo == 0.f && hi > 0.f, "slide range: the first slice cannot go before the loop");
    pat::slideRange (sp.project, p.cells[3], lo, hi);
    CHECK (lo < 0.f && hi == 0.f, "slide range: the last slice cannot go past the loop's audio");
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].slide = 0.25f; pat::swapCells (pr, 0, 1); });
    CHECK (p.cells[1].slide == 0.25f && p.cells[0].slide == 0.f, "slide moves with a swap");
    const auto refAt1 = pat::refOf (sp.project, p.cells[1]);
    sp.edit ([] (Project& pr) { pat::deleteCell (pr, 2); });   // a gap at steps 8..11
    int moved = -1;
    sp.edit ([&] (Project& pr) { moved = pat::moveCell (pr, 1, 9); });
    CHECK (moved >= 0 && p.cells[(size_t) moved].start == 9 && p.cells[(size_t) moved].length == 3
               && pat::refOf (sp.project, p.cells[(size_t) moved]) == refAt1 && p.cells[(size_t) moved].slide == 0.25f
               && pat::cellAt (p, 4) < 0 && wellFormed (sp.project),
           "move a cell into a gap: it fits the gap");
    const auto refAt0 = pat::refOf (sp.project, p.cells[0]), refLast = pat::refOf (sp.project, p.cells.back());
    sp.edit ([&] (Project& pr) { moved = pat::moveCell (pr, 0, pr.pattern.cells.back().start); });
    CHECK (moved == (int) p.cells.size() - 1 && pat::refOf (sp.project, p.cells.back()) == refAt0
               && pat::refOf (sp.project, p.cells[0]) == refLast && p.cells[0].start == 0,
           "move a cell onto another: they swap");
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].locked = true; });
    sp.edit ([&] (Project& pr) { moved = pat::moveCell (pr, 0, 5); });
    CHECK (moved == 0 && p.cells[0].start == 0, "a locked cell does not move");
    sp.edit ([&] (Project& pr) { pr.pattern.cells[1].slide = 0.5f; pat::shuffleCell (pr, 1, rng); });
    CHECK (p.cells[1].slide == 0.f, "a new slice plays from its own place");

    // /2 and x2: double and half speed, as in the original
    reset();
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
    CHECK (p.bars == 1 && p.division == 16 && p.cells.size() == 8 && p.cells[1].start == 2 && p.cells[1].length == 2
               && p.cells[4].start == 8 && p.cells[4].pid == p.cells[0].pid && wellFormed (sp.project),
           "double speed: half as long, played twice in one bar");
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, false); });
    CHECK (p.bars == 2 && p.cells.size() == 8 && p.cells[1].start == 4 && p.cells[1].length == 4 && wellFormed (sp.project),
           "half speed: twice as long, twice the bars");
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
    CHECK (p.bars == 1 && p.cells.size() == 8 && p.cells[1].length == 2, "double speed from two bars: one bar");
    reset();
    sp.edit ([] (Project& pr) { pat::resizeCell (pr, 0, 0, 3); pr.pattern.cells[1].skip = 1.f; });
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
    CHECK (p.division == 32 && p.cells[0].length == 3 && p.cells[1].start == 4 && p.cells[1].skip == 0.5f && p.totalSteps() == 32
               && p.cells.size() == 8 && p.cells[4].start == 16,
           "double speed with an odd length: a grid twice as fine");
    sp.edit ([] (Project& pr) { pat::changeSpeed (pr, true); });
    CHECK (pat::speedBlock (p, true) == pat::SpeedBlock::tooShort && p.division == 32 && p.cells[0].length == 3,
           "double speed is refused when a cell would be shorter than a 1/32");
    sp.edit ([&] (Project& pr) { pr.pattern.cells.clear(); pat::changeDivision (pr, 16); pat::applyPreset (pr, 0, rng); pat::setBars (pr, 8); });
    CHECK (pat::speedBlock (p, false) == pat::SpeedBlock::tooLong, "half speed is refused past 8 bars");

    reset();
    sp.edit ([] (Project& pr) { pat::setBars (pr, 2); });
    CHECK (p.cells.size() == 8 && p.totalSteps() == 32 && p.cells[4].pid == p.cells[0].pid, "two bars tiles");
    sp.edit ([] (Project& pr) { pat::setBars (pr, 1); });
    CHECK (p.cells.size() == 4, "one bar clips");
    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 32); });
    CHECK (p.totalSteps() == 32 && p.cells[1].start == 8 && p.cells[1].length == 8, "division 1/32 keeps time");
    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 16); pat::shiftGrid (pr, 2); });
    CHECK (p.cells.size() == 5 && p.cells[0].start == 0 && p.cells[0].length == 2 && wellFormed (sp.project), "shift wraps");
    sp.edit ([] (Project& pr) { pat::setTimeSignature (pr, 3, 4); });
    CHECK (p.totalSteps() == 12 && wellFormed (sp.project), "3/4");
    sp.edit ([] (Project& pr) { pat::setTimeSignature (pr, 4, 1); });
    CHECK (p.beatUnit == 1 && p.totalSteps() == 64 && wellFormed (sp.project), "4/1");
    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 4); pat::setTimeSignature (pr, 7, 8); });
    CHECK (p.division == 8 && p.totalSteps() == 7 && wellFormed (sp.project), "7/8 refines a 1/4 grid");
    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 4); });
    CHECK (p.division == 8, "a grid that cannot hold the bar is refused");
    sp.edit ([] (Project& pr) { pat::setTimeSignature (pr, 4, 4); pat::changeDivision (pr, 16); });

    reset();
    const auto before = p.cells;
    sp.edit ([] (Project& pr) { pr.pattern.cells[0].repeats = 3; pat::shiftSlices (pr, 1); });
    CHECK (p.cells[1].repeats == 3 && p.cells[1].pid == before[0].pid && p.cells[0].pid == before[3].pid
               && p.cells[1].start == before[1].start && p.cells[0].repeats == 1,
           "shift by slice moves the sounds, not the rhythm");
    sp.edit ([] (Project& pr) { pr.pattern.cells[2].locked = true; pat::shiftSlices (pr, -1); });
    CHECK (p.cells[2].pid == before[1].pid && p.cells[0].repeats == 3 && p.cells[1].pid == before[2].pid,
           "shift by slice steps over locked cells");

    reset();
    sp.edit ([&] (Project& pr) { pat::randomizeFades (pr, rng, false, true); });
    bool onlyOut = true, someOut = false;
    for (int i = 0; i < 20 && ! someOut; ++i)
    {
        sp.edit ([&] (Project& pr) { pat::randomizeFades (pr, rng, false, true); });
        for (auto& c : p.cells) { onlyOut = onlyOut && c.fadeIn == 0.f; someOut = someOut || c.fadeOut > 0.f; }
    }
    CHECK (onlyOut && someOut, "fade-out only");
    sp.edit ([] (Project& pr) { pat::clearSequence (pr); });
    CHECK (p.cells.empty() && p.pids.empty(), "clear sequence");

    bool inScale = true;
    for (int i = 0; i <= 100; ++i)
    {
        const int v = pat::pickPitch (pat::kOctaves, 12, false, (float) i / 100.f);
        inScale = inScale && (v == 0 || v == 12);
        const int f = pat::pickPitch (pat::kFifths, 12, true, (float) i / 100.f);
        inScale = inScale && (f == -12 || f == -5 || f == 0 || f == 7 || f == 12);
    }
    CHECK (inScale, "scales: octaves and fifths");

    bool custom = true;
    for (int i = 0; i <= 100; ++i)
    {
        const int v = pat::pickPitch (pat::kCustomScale, 12, false, (float) i / 100.f, (1 << 2) | (1 << 3));
        custom = custom && (v == 2 || v == 3);
    }
    CHECK (custom, "scales: custom notes");
    CHECK (pat::scaleName (pat::kOctaves) == "Octaves" && pat::scaleName (pat::kFifths) == "Fifths"
               && pat::scaleMask (1) == 0xab5 && pat::scaleMask (2) == 0x5ad,
           "scales: list order, major and minor");
}

// Double-click in the sequence: a cell cut on a grid line. The loop keeps its slices.
static void testCutCell()
{
    SharedProject sp;
    load (sp, 0);                                     // 8 slices over one bar at 120 BPM
    juce::Random rng (9);
    const auto& p = sp.project;
    const auto& cells = sp.project.pattern.cells;
    sp.edit ([&] (Project& pr)
    {
        pr.pattern.bars = 1;
        pat::clearSequence (pr);
        pat::applyPreset (pr, 0, rng);                // quarters: four cells of four steps
        auto& c = pr.pattern.cells[1];                // steps 4..8
        c.fadeIn = 0.5f;                              // two steps
        c.fadeOut = 0.25f;                            // one step
        c.pitch = 12;
        c.gainDb = -3.f;
        c.bus1 = true;
    });
    const auto whole = cells[1];
    const auto ref = pat::refOf (p, whole);

    int second = -1;
    sp.edit ([&] (Project& pr) { second = pat::cutCell (pr, 1, 7, 120.0); });
    CHECK (second == 2 && cells.size() == 5 && cells[1].start == 4 && cells[1].length == 3 && cells[2].start == 7
               && cells[2].length == 1 && wellFormed (p),
           "cut: the cell in two on the grid line");
    CHECK (pat::refOf (p, cells[2]) == ref && cells[2].pid != cells[1].pid && p.loops[0].starts.size() == 8,
           "cut: the second part keeps the slice under its own id, the loop keeps its slices");
    CHECK (cells[1].skip == 0.f && std::abs (cells[2].skip - 1.5f) < 1.0e-5f,
           "cut: the second part starts where the first one stops (3 steps an octave up = 1.5 beats)");
    CHECK (std::abs (cells[1].fadeIn * 3.f - 2.f) < 1.0e-4f && cells[1].fadeOut == 0.f && cells[2].fadeIn == 0.f
               && std::abs (cells[2].fadeOut - 1.f) < 1.0e-4f,
           "cut: the fades keep their place");
    CHECK (cells[2].pitch == 12 && cells[2].gainDb == -3.f && cells[2].bus1 && cells[2].gate == whole.gate,
           "cut: the second part keeps the cell's settings");
    sp.undo();
    CHECK (cells.size() == 4 && cells[1].length == 4, "cut: undoable");
    sp.redo();

    {
        auto copy = p;
        CHECK (pat::cutCell (copy, 2, 7, 120.0) < 0 && pat::cutCell (copy, 1, 4, 120.0) < 0 && pat::addCell (copy, 5, rng) < 0,
               "cut only strictly inside a cell; add only in a gap");
        copy.pattern.cells[0].locked = true;
        CHECK (pat::cutCell (copy, 0, 2, 120.0) < 0, "cut: a locked cell stays whole");
        copy.pattern.cells[0].locked = false;
        copy.loops[0].stretch = false;               // plays at its recorded 120 BPM in a 60 BPM host
        CHECK (pat::cutCell (copy, 0, 2, 60.0) == 1 && std::abs (copy.pattern.cells[1].skip - 1.f) < 1.0e-3f,
               "cut: a loop that is not stretched counts at its own speed");
    }

    // cutting again: a part cut from a part plays on from where that one stops
    sp.edit ([] (Project& pr) { pat::cutCell (pr, 1, 5, 120.0); });   // 4..5 | 5..7 | 7..8
    sp.edit ([] (Project& pr) { pat::cutCell (pr, 2, 6, 120.0); });   // 5..6 | 6..7
    CHECK (cells.size() == 7 && std::abs (cells[2].skip - 0.5f) < 1.0e-5f && std::abs (cells[3].skip - 1.f) < 1.0e-5f
               && std::abs (cells[4].skip - 1.5f) < 1.0e-5f && wellFormed (p),
           "cut: cutting a part again keeps the chain");

    sp.edit ([] (Project& pr) { pr.pattern.cells[0].offset = -0.25f; });   // as "In order" left them before 0.8.2
    {
        SharedProject copy;
        copy.fromValueTree (sp.toValueTree());
        const auto loaded = copy.snapshot().pattern.cells;
        bool same = loaded.size() == cells.size();
        for (size_t i = 0; same && i < loaded.size(); ++i)
            same = std::abs (loaded[i].skip - cells[i].skip) < 1.0e-6f && std::abs (loaded[i].offset - cells[i].offset) < 1.0e-6f;
        CHECK (same, "cut parts and old offsets are saved");
    }

    // where a part starts in its slice belongs to its sound
    sp.edit ([] (Project& pr) { pat::swapCells (pr, 3, 5); });
    CHECK (std::abs (cells[5].skip - 1.f) < 1.0e-5f && cells[3].skip == 0.f, "drag: the place in the slice moves with the sound");
    sp.edit ([] (Project& pr) { pat::copyToNext (pr, 5); });
    CHECK (std::abs (cells[6].skip - 1.f) < 1.0e-5f && cells[6].pid == cells[5].pid, "copy to next copies it");
    sp.edit ([&] (Project& pr) { pat::shuffleCell (pr, 5, rng); });
    CHECK (cells[5].skip == 0.f, "shuffle: the new slice plays from its start");
    sp.edit ([] (Project& pr) { pat::setCellSlice (pr, 6, { 0, 2 }); });
    CHECK (cells[6].skip == 0.f, "a slice dropped on a cell plays from its start");
    sp.edit ([&] (Project& pr) { pr.pattern.cells[4].locked = true; pat::randomizeSlices (pr, rng); });
    CHECK (cells[2].skip == 0.f && std::abs (cells[4].skip - 1.5f) < 1.0e-5f, "slices: new slices play from the start, locked cells keep theirs");

    // a project saved before 0.8 kept 48 keys from C3
    auto tree = sp.toValueTree();
    auto patternTree = tree.getChildWithName ("PATTERN");
    juce::StringArray old;
    for (int i = 0; i < 48; ++i) old.add (i == 0 ? "0:3" : "-1:-1");
    patternTree.setProperty ("keys", old.joinIntoString (";"), nullptr);
    SharedProject loaded;
    loaded.fromValueTree (tree);
    CHECK (loaded.snapshot().keyMap[kLegacyFirstKey] == (SliceRef { 0, 3 }) && ! loaded.snapshot().keyMap[0].valid(), "keys: old projects keep their notes");
}

static void testMoveMarker()
{
    SharedProject sp;
    load (sp, 0);
    const auto before = sp.project.loops[0].starts;
    sp.moveMarker (0, 3, before[3] + 1000);
    CHECK (sp.project.loops[0].starts[3] == before[3] + 1000 && sp.project.loops[0].starts.size() == before.size(),
           "move marker: a slice starts where it is told");
    sp.moveMarker (0, 3, 0);
    CHECK (sp.project.loops[0].starts[3] == before[2] + kMinSliceSamples, "move marker: kept after its neighbour");
    sp.moveMarker (0, 7, 10000000);
    CHECK (sp.project.loops[0].starts[7] == sp.project.loops[0].end - kMinSliceSamples, "move marker: kept before the end");
    sp.undo();
    sp.undo();
    sp.undo();
    CHECK (sp.project.loops[0].starts == before, "move marker: undoable");
}

static void testMarkersAndUndo()
{
    SharedProject sp;
    load (sp, 0);
    const auto before = sp.project.loops[0].starts;
    const SliceRef keyed = sp.project.keyMap[kRootNote + 5];
    sp.addMarker (0, before[2] + 2000);
    CHECK (sp.project.loops[0].starts.size() == before.size() + 1, "marker added");
    CHECK (sp.project.keyMap[kRootNote + 5] == (SliceRef { 0, keyed.slice + 1 }), "marker: refs follow the audio");
    sp.removeMarker (0, 3);
    CHECK (sp.project.loops[0].starts == before && sp.project.keyMap[kRootNote + 5] == keyed, "marker removed");

    SliceSettings s;
    s.mode = SliceMode::Fixed;
    s.fixedCount = 2;
    sp.reslice (0, s);
    CHECK (sp.project.loops[0].starts.size() == 2 && wellFormed (sp.project), "reslice keeps refs valid");
    CHECK (sp.undo() && sp.project.loops[0].starts == before, "undo reslice");
    CHECK (sp.redo() && sp.project.loops[0].starts.size() == 2, "redo reslice");

    for (int i = 0; i < SharedProject::kUndoDepth + 20; ++i)
        sp.edit ([i] (Project& p) { p.globalPitch = i % 12; });
    int steps = 0;
    while (sp.undo()) ++steps;
    CHECK (steps == SharedProject::kUndoDepth, "undo depth is 60");

    sp.clearAll();
    CHECK (sp.project.loadedCount() == 0 && sp.project.pattern.cells.empty(), "clear all");
}

static void testProcessed()
{
    SharedProject sp;
    load (sp, 0);
    const auto id = sp.project.loops[0].id;
    auto buf = makeHits();
    sp.installProcessed (0, id + 1, buf, sp.project.loops[0].starts, buf->length(), 140.0, 0.f);
    CHECK (sp.project.loops[0].processed == nullptr, "processed: stale loop id ignored");
    sp.installProcessed (0, id, buf, { 0 }, buf->length(), 140.0, 0.f);
    CHECK (sp.project.loops[0].processed == nullptr, "processed: stale slicing ignored");
    const bool couldUndo = sp.canUndo();
    sp.installProcessed (0, id, buf, sp.project.loops[0].starts, buf->length(), 140.0, 1.f);
    CHECK (sp.project.loops[0].processed != nullptr && sp.canUndo() == couldUndo, "processed: installed, not undoable");
    sp.edit ([] (Project& p) { p.globalPitch = 1; });
    sp.undo();
    CHECK (sp.project.loops[0].processed != nullptr, "processed: survives undo of an unrelated edit");

    std::weak_ptr<const Sample> watch = sp.project.loops[0].processed;
    buf.reset();
    sp.clearAll();
    CHECK (! watch.expired(), "garbage: replaced buffer is parked, not freed by the swap");
    sp.collectGarbage();
    CHECK (watch.expired(), "garbage: collected");
}

static void testState()
{
    SharedProject a;
    load (a, 0);
    load (a, 2, 4);
    juce::Random rng (11);
    a.edit ([&] (Project& p)
    {
        pat::randomizeAll (p, rng);
        pat::randomizeFades (p, rng, true, true);
        pat::randomizeBusFx (p, rng);
        pat::toggleLock (p, p.pattern.cells[0].start);
        p.pattern.swing = 0.25f;
        p.globalPitch = 3;
        p.guide = { GuideType::Dubstep, -6.f, 0.5f };
        p.chains[2].slots[3].type = FxType::Shaper;
        p.chains[2].slots[3].points = { { 0.f, 1.f }, { 0.5f, 0.25f }, { 1.f, 1.f } };
        p.chains[1].level = 0.5f;
        p.loops[2].gainDb = -3.f;
        p.loops[2].solo = true;
        p.loops[2].drum = true;
        p.pattern.cells.back().slide = -0.375f;
    });

    juce::MemoryOutputStream out;
    a.toValueTree().writeToStream (out);
    const auto tree = juce::ValueTree::readFromData (out.getData(), out.getDataSize());

    SharedProject b;
    CHECK (b.fromValueTree (tree), "state: loads");
    const auto ta = a.toValueTree(), tb = b.toValueTree();
    CHECK (tb.isEquivalentTo (ta), "state: round trip is exact");
    SharedProject c;
    c.fromValueTree (tb);
    CHECK (c.toValueTree().isEquivalentTo (ta), "state: stable over a second cycle");
    CHECK (b.project.loops[2].loaded() && ! b.project.loops[1].loaded(), "state: slots kept");
    CHECK (b.project.chains[2].slots[3].points.size() == 3, "state: shaper points");
    CHECK (b.project.guide.type == GuideType::Dubstep && wellFormed (b.project), "state: guide and pattern");
    CHECK (b.project.loops[2].drum && ! b.project.loops[0].drum && b.project.pattern.cells.back().slide == -0.375f, "state: drum and slide");

    const auto& x = a.project.loops[0].source->audio;
    const auto& y = b.project.loops[0].source->audio;
    float worst = 0.f;
    for (int i = 0; i < x.getNumSamples(); ++i)
        worst = juce::jmax (worst, std::abs (x.getSample (0, i) - y.getSample (0, i)));
    CHECK (y.getNumSamples() == x.getNumSamples() && worst < 1.0e-5f, "state: 24-bit audio");

    CHECK (! b.fromValueTree (juce::ValueTree ("JUNK")), "state: rejects other trees");
}

// What a saved state can hold that this build cannot play as it is: an effect mode past the type's
// last one, and audio louder than 0 dBFS.
static void testStateEdges()
{
    SharedProject a;
    load (a, 0);
    a.edit ([] (Project& p) { p.chains[2].slots[1] = defaultSlot (FxType::Delay); });
    auto tree = a.toValueTree();
    for (auto chain : tree)
        if (chain.hasType ("CHAIN") && (int) chain.getProperty ("index") == 2)
        {
            auto f = juce::StringArray::fromTokens (chain.getProperty ("s1").toString(), ",", "");
            f.set (1, "9");
            chain.setProperty ("s1", f.joinIntoString (","), nullptr);
        }
    SharedProject b;
    b.fromValueTree (tree);
    CHECK (b.project.chains[2].slots[1].mode == fxModeCount (FxType::Delay) - 1,
           "state: an effect mode past the last one loads as the last");

    auto loud = makeHits();
    loud->audio.applyGain (2.5f);                     // a float file peaking well over 0 dBFS
    SharedProject c;
    c.setLoop (0, "loud", loud, 120.0, 0);
    SharedProject d;
    d.fromValueTree (c.toValueTree());
    const auto& got = d.project.loops[0].source->audio;
    float worst = 0.f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < got.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (got.getSample (ch, i) - loud->audio.getSample (ch, i)));
    CHECK (loud->audio.getMagnitude (0, loud->length()) > 1.5f && got.getNumSamples() == loud->length() && worst < 1.0e-4f,
           "state: audio above 0 dBFS is kept");
    SharedProject e;
    e.fromValueTree (d.toValueTree());
    CHECK (e.toValueTree().isEquivalentTo (d.toValueTree()), "state: loud audio is stable over a second cycle");
}

// A save re-uses the encoded audio of loops that have not changed since the last one.
static void testStateCache()
{
    SharedProject sp;
    for (int slot = 0; slot < kMaxLoops; ++slot)
        sp.setLoop (slot, "long", makeHits (16, 30.0), 120.0, 0);
    auto time = [&]
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        sp.toValueTree();
        return juce::Time::getMillisecondCounterHiRes() - t0;
    };
    const double first = time();
    sp.edit ([] (Project& p) { p.globalPitch = 2; });
    const double second = time();
    std::printf ("state of 4 x 30 s loops: first save %.0f ms, second %.1f ms\n", first, second);
    CHECK (second < first / 4.0, "state: unchanged loops are not encoded again");

    sp.setLoop (1, "short", makeHits (8), 120.0, 0);
    SharedProject check;
    check.fromValueTree (sp.toValueTree());
    CHECK (check.project.loops[1].source->length() == makeHits (8)->length() && check.project.loops[1].name == "short"
               && check.project.loops[0].source->length() == sp.project.loops[0].source->length(),
           "state: a replaced loop is encoded again");
}

// Undo keeps a bounded amount of replaced audio: past it, the oldest steps go.
static void testUndoAudioLimit()
{
    const size_t oneLoop = (size_t) makeHits()->length() * 2 * sizeof (float);
    SharedProject sp (oneLoop * 5);                   // room for five replaced loops
    for (int i = 0; i < 12; ++i)
        sp.setLoop (0, "loop" + juce::String (i), makeHits(), 120.0, 0);
    int steps = 0;
    while (sp.undo()) ++steps;
    CHECK (steps == 5 && sp.project.loops[0].name == "loop6", "undo: replaced audio past the limit is let go, oldest first");

    SharedProject roomy;
    for (int i = 0; i < 12; ++i)
        roomy.setLoop (0, "loop" + juce::String (i), makeHits(), 120.0, 0);
    steps = 0;
    while (roomy.undo()) ++steps;
    CHECK (steps == 12, "undo: every step kept under the default limit");

    SharedProject quiet;
    load (quiet, 0);
    CHECK (! quiet.setLoop (1, "too short", makeHits (2, 0.001)) && ! quiet.project.loops[1].loaded(),
           "load: audio too short to slice is refused");
}

int main()
{
    testLoading();
    testKeyMatching();
    testRandomise();
    testSliceStructure();
    testPresetLibrary();
    testCellOps();
    testCutCell();
    testMarkersAndUndo();
    testMoveMarker();
    testProcessed();
    testState();
    testStateEdges();
    testStateCache();
    testUndoAudioLimit();
    return testResult();
}
