// Project state, undo and pattern editing tests. Headless.
#include "TestUtil.h"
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
    CHECK (sp.project.keyMap[kRootNote] == (SliceRef { 0, 0 }) && sp.project.keyMap[kRootNote + 7] == (SliceRef { 0, 7 })
           && ! sp.project.keyMap[kRootNote + 8].valid() && ! sp.project.keyMap[kRootNote - 1].valid(), "load: default keys from C3");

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
    const int preset = pat::kRhythmPresets;   // first slice pattern
    CHECK (pat::presetName (preset) == "1 1 2 3 3 2", "slice pattern: name");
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

static void testCellOps()
{
    SharedProject sp;
    load (sp, 0);
    juce::Random rng (9);
    auto reset = [&] { sp.edit ([&] (Project& p) { p.pattern.bars = 1; pat::clearSequence (p); pat::applyPreset (p, 0, rng); }); };
    auto& p = sp.project.pattern;

    reset();
    CHECK (p.cells.size() == 4 && p.totalSteps() == 16, "quarters");
    sp.edit ([&] (Project& pr) { pat::addCell (pr, 2, rng); });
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

static void testInOrder()
{
    SharedProject sp;
    load (sp, 0);                                     // 8 hits over one bar at 120 BPM: one every 2 steps
    load (sp, 1, 4);
    auto& p = sp.project.pattern;
    auto refAt = [&] (int cell) { return pat::refOf (sp.project, p.cells[(size_t) cell]); };

    sp.edit ([] (Project& pr) { pr.pattern.bars = 3; pr.pattern.cells[0].repeats = 4; pat::layOutInOrder (pr, 0); });
    bool inPlace = p.cells.size() == 8 && p.bars == 1 && p.preset == -1;
    for (int i = 0; inPlace && i < 8; ++i)
        inPlace = p.cells[(size_t) i].start == 2 * i && p.cells[(size_t) i].length == 2 && refAt (i) == (SliceRef { 0, i })
                  && p.cells[(size_t) i].repeats == 1;
    CHECK (inPlace && wellFormed (sp.project), "in order: every slice at its place, length fits the loop");
    bool offsets = true;                              // each slice starts 48 samples before its hit
    for (auto& c : p.cells) offsets = offsets && c.offset <= 0.f && c.offset > -0.01f;
    offsets = offsets && p.cells[0].offset == 0.f && p.cells[1].offset < 0.f;
    CHECK (offsets, "in order: cells keep how far off the grid their slice is");
    {
        SharedProject copy;
        copy.fromValueTree (sp.toValueTree());
        CHECK (std::abs (copy.snapshot().pattern.cells[3].offset - p.cells[3].offset) < 1.0e-6f, "in order: offsets are saved");
    }
    CHECK (p.beatsPerBar == 4 && p.beatUnit == 4 && p.division == 16, "in order: grid and time signature untouched");

    sp.edit ([] (Project& pr) { pat::layOutInOrder (pr, 1); });
    CHECK (p.cells.size() == 4 && p.cells[1].start == 4 && refAt (3) == (SliceRef { 1, 3 }), "in order: the chosen loop");

    sp.edit ([] (Project& pr) { pr.pattern.bars = 2; pr.pattern.lengthLocked = true; pat::layOutInOrder (pr, 0); });
    CHECK (p.bars == 2 && p.cells.size() == 16 && p.cells[8].start == 16 && p.cells[8].pid == p.cells[0].pid,
           "in order: a locked length is kept and filled by repeating the loop");
    sp.edit ([] (Project& pr) { pr.pattern.lengthLocked = false; });

    sp.edit ([] (Project& pr)
    {
        pat::layOutInOrder (pr, 1);
        pr.pattern.cells[1].locked = true;            // slice 1 of loop 1 at steps 4..8
        pat::layOutInOrder (pr, 0);
    });
    CHECK (p.cells.size() == 7 && p.cells[2].locked && refAt (2) == (SliceRef { 1, 1 }) && p.cells[3].start == 8
               && refAt (3) == (SliceRef { 0, 4 }) && wellFormed (sp.project),
           "in order: locked cells stay, slices under them are left out");
    sp.edit ([] (Project& pr) { pr.pattern.cells[2].locked = false; });

    sp.edit ([] (Project& pr) { pat::changeDivision (pr, 4); pat::layOutInOrder (pr, 0); });
    bool ascending = p.cells.size() < 8 && ! p.cells.empty();
    for (int i = 1; ascending && i < (int) p.cells.size(); ++i)
        ascending = refAt (i).slice > refAt (i - 1).slice;
    CHECK (ascending && wellFormed (sp.project), "in order: more slices than steps: the ones with no free step are left out");

    sp.undo();
    CHECK (p.division == 16, "in order: undoable");

    // crowded slices and one just before the end: every one still gets a cell
    {
        SharedProject dense;
        load (dense, 0);
        const auto l = dense.snapshot().loops[0];
        dense.addMarker (0, l.starts[2] + 300);
        dense.addMarker (0, l.starts[2] + 600);
        dense.addMarker (0, l.end - 1000);
        dense.edit ([] (Project& pr) { pat::layOutInOrder (pr, 0); });
        const auto& dp = dense.project.pattern;
        bool all = dp.cells.size() == dense.project.loops[0].starts.size();
        for (int i = 0; all && i < (int) dp.cells.size(); ++i)
            all = pat::refOf (dense.project, dp.cells[(size_t) i]) == (SliceRef { 0, i });
        CHECK (all && wellFormed (dense.project), "in order: crowded slices and one at the very end all get a cell");
        CHECK (dp.cells[4].offset < -1.f && dp.cells.back().start == 15 && dp.cells.back().offset > 0.5f,
               "in order: pushed later with a negative offset, the last on the last step");
    }
}

static void testSplitCell()
{
    SharedProject sp;
    load (sp, 0);                                     // 8 slices, two steps each
    sp.edit ([] (Project& p) { pat::layOutInOrder (p, 0); });
    const auto& p = sp.project;
    const auto cell = p.pattern.cells[3];
    const int from = p.loops[0].starts[3], to = p.loops[0].starts[4], cut = (from + to) / 2;
    CHECK (sp.splitCell (3, cut), "split: done");
    const auto& cells = p.pattern.cells;
    CHECK (p.loops[0].starts.size() == 9 && p.loops[0].starts[4] == cut, "split: a marker where it was cut");
    CHECK (cells.size() == 9 && cells[3].start == 6 && cells[3].length == 1 && cells[4].start == 7 && cells[4].length == 1
               && pat::refOf (p, cells[3]) == (SliceRef { 0, 3 }) && pat::refOf (p, cells[4]) == (SliceRef { 0, 4 })
               && pat::refOf (p, cells[5]) == (SliceRef { 0, 5 }) && p.keyMap[kRootNote + 5] == (SliceRef { 0, 6 }),
           "split: the cell in two, later slices and keys renumbered");
    CHECK (std::abs (cells[4].start + cells[4].offset - (cell.start + cell.offset + 1.0)) < 0.01, "split: the second part sounds where the cut was");
    CHECK (wellFormed (p), "split: well formed");
    CHECK (! sp.splitCell (3, cut), "split: a one-step cell is not cut again");
    sp.undo();
    CHECK (p.loops[0].starts.size() == 8 && cells.size() == 8, "split: undoable");

    // a project saved before 0.8 kept 48 keys from C3
    auto tree = sp.toValueTree();
    auto patternTree = tree.getChildWithName ("PATTERN");
    juce::StringArray old;
    for (int i = 0; i < 48; ++i) old.add (i == 0 ? "0:3" : "-1:-1");
    patternTree.setProperty ("keys", old.joinIntoString (";"), nullptr);
    SharedProject loaded;
    loaded.fromValueTree (tree);
    CHECK (loaded.snapshot().keyMap[kRootNote] == (SliceRef { 0, 3 }) && ! loaded.snapshot().keyMap[0].valid(), "keys: old projects keep their notes");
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

    const auto& x = a.project.loops[0].source->audio;
    const auto& y = b.project.loops[0].source->audio;
    float worst = 0.f;
    for (int i = 0; i < x.getNumSamples(); ++i)
        worst = juce::jmax (worst, std::abs (juce::jlimit (-1.f, 1.f, x.getSample (0, i)) - y.getSample (0, i)));
    CHECK (y.getNumSamples() == x.getNumSamples() && worst < 1.0e-5f, "state: 24-bit audio");

    CHECK (! b.fromValueTree (juce::ValueTree ("JUNK")), "state: rejects other trees");
}

int main()
{
    testLoading();
    testKeyMatching();
    testRandomise();
    testSliceStructure();
    testCellOps();
    testInOrder();
    testMarkersAndUndo();
    testMoveMarker();
    testSplitCell();
    testProcessed();
    testState();
    return testResult();
}
