#include "Patterns.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace cs::patterns
{
namespace
{
// 16 characters per bar of 1/16 steps: x = hit, - = hold, . = rest
struct Rhythm { const char* name; const char* steps; };
const Rhythm rhythms[kRhythmPresets] {
    { "Quarters",       "x---x---x---x---" },
    { "Eighths",        "x-x-x-x-x-x-x-x-" },
    { "Sixteenths",     "xxxxxxxxxxxxxxxx" },
    { "Syncopated",     "x--x--x-x-x--x--" },
    { "Offbeat",        "..x-..x-..x-..x-" },
    { "Tresillo",       "x--x--x-x--x--x-" },
    { "Half Time",      "x-------x---x-x-" },
    { "Breakbeat",      "x-x-x--xx-x-x-xx" },
    { "Gallop",         "x-xxx-xxx-xxx-xx" },
    { "Sparse",         "x-----x---x-----" },
    { "Stutter End",    "x---x---x-x-xxxx" },
    { "Two Bar Roller", "x--x--x---x-x---x--x--x---x-xx-x" },
    { "Two Bar Drop",   "x-----x-x---x---x-----x-x-x-xxxx" },
};

// "slice:steps" tokens over one bar of 1/16 (or two)
const char* const slicePatterns[kSlicePatterns] {
    "1:2 1:2 2:4 3:2 3:2 2:4",
    "1:4 2:4 1:4 3:4",
    "1:2 2:2 1:2 2:2 3:2 4:2 3:2 4:2",
    "1:4 1:4 1:4 2:4",
    "1:3 2:3 1:2 1:3 2:3 3:2",
    "1:2 1:2 1:2 2:2 1:2 1:2 3:2 4:2",
    "1:8 2:4 3:4",
    "1:1 1:1 2:2 3:2 1:2 1:1 1:1 2:2 4:4",
    "1:4 2:2 3:2 1:4 2:2 4:2",
    "1:2 2:1 2:1 3:4 1:2 2:1 2:1 4:4",
    "1:6 2:6 3:4 1:6 2:6 4:4",
    "1:4 2:4 3:4 4:4 1:4 2:4 3:2 3:2 5:2 5:2",
    "1:2 2:2 3:4 1:2 2:2 3:4 1:2 2:2 3:4 4:2 4:2 5:1 5:1 5:1 5:1",
};

struct Hit { int start, length, id; };

// Preset hits in 1/16 steps, plus the preset's own length in 1/16 steps.
std::vector<Hit> presetHits (int preset, int& length16)
{
    std::vector<Hit> hits;
    length16 = 0;
    if (preset < kRhythmPresets)
    {
        const char* s = rhythms[preset].steps;
        for (int i = 0; s[i] != 0; ++i)
        {
            if (s[i] == 'x')
                hits.push_back ({ i, 1, (int) hits.size() });
            else if (s[i] == '-' && ! hits.empty())
                ++hits.back().length;
            ++length16;
        }
        return hits;
    }
    for (auto& tok : juce::StringArray::fromTokens (slicePatterns[preset - kRhythmPresets], " ", ""))
    {
        const int id = tok.upToFirstOccurrenceOf (":", false, false).getIntValue() - 1;
        const int len = tok.fromFirstOccurrenceOf (":", false, false).getIntValue();
        hits.push_back ({ length16, len, id });
        length16 += len;
    }
    return hits;
}

template <typename Fn>
void forUnlocked (Project& pr, Fn&& fn)
{
    for (auto& c : pr.pattern.cells)
        if (! c.locked)
            fn (c);
}

void copyModifiers (const Cell& from, Cell& to)
{
    to.pid = from.pid;
    to.gate = from.gate;
    to.repeats = from.repeats;
    to.fadeIn = from.fadeIn;
    to.fadeOut = from.fadeOut;
    to.curveIn = from.curveIn;
    to.curveOut = from.curveOut;
    to.gainDb = from.gainDb;
    to.pitch = from.pitch;
    to.bus1 = from.bus1;
    to.bus2 = from.bus2;
}

int newPid (Pattern& p, SliceRef ref)
{
    p.pids.push_back (ref);
    return (int) p.pids.size() - 1;
}

// A random slice not in `used` when the pool is big enough.
SliceRef freshRef (const Project& pr, juce::Random& rng, const std::vector<SliceRef>& used)
{
    SliceRef r;
    for (int attempt = 0; attempt < 24; ++attempt)
    {
        r = randomRef (pr, rng);
        if (std::find (used.begin(), used.end(), r) == used.end()) break;
    }
    return r;
}

// One bit per semitone above the root. Plain integers: pickPitch runs on the audio thread.
constexpr int degrees (std::initializer_list<int> steps)
{
    int mask = 0;
    for (int s : steps) mask |= 1 << s;
    return mask;
}

constexpr int scaleMasks[kCustomScale] {
    0xfff,                                       // chromatic
    degrees ({ 0, 2, 4, 5, 7, 9, 11 }),          // major
    degrees ({ 0, 2, 3, 5, 7, 8, 10 }),          // minor
    degrees ({ 0, 2, 3, 5, 7, 9, 10 }),          // dorian
    degrees ({ 0, 1, 3, 5, 7, 8, 10 }),          // phrygian
    degrees ({ 0, 2, 4, 6, 7, 9, 11 }),          // lydian
    degrees ({ 0, 2, 4, 5, 7, 9, 10 }),          // mixolydian
    degrees ({ 0, 2, 3, 5, 7, 8, 11 }),          // harmonic minor
    degrees ({ 0, 2, 4, 7, 9 }),                 // major pentatonic
    degrees ({ 0, 3, 5, 7, 10 }),                // minor pentatonic
    degrees ({ 0, 3, 5, 6, 7, 10 }),             // blues
    degrees ({ 0, 7 }),                          // fifths
    degrees ({ 0 }),                             // octaves
};
}

//==============================================================================
juce::String presetName (int preset)
{
    if (preset < 0 || preset >= kPresets) return "Custom";
    if (preset < kRhythmPresets) return rhythms[preset].name;
    int len = 0;
    juce::StringArray ids;
    for (auto& h : presetHits (preset, len))
        ids.add (juce::String (h.id + 1));
    return ids.joinIntoString (" ");
}

std::vector<Cell> presetCells (int preset, const Pattern& shape)
{
    std::vector<Cell> cells;
    if (preset < 0 || preset >= kPresets) return cells;

    int length16 = 0;
    const auto hits = presetHits (preset, length16);
    const int total = shape.totalSteps();
    const double scale = shape.division / 16.0;
    const bool rhythm = preset < kRhythmPresets;

    int idOffset = 0;
    for (int tile = 0; tile * length16 * scale < total && (int) cells.size() < kMaxCells; ++tile)
    {
        for (auto& h : hits)
        {
            const int a = juce::roundToInt ((tile * length16 + h.start) * scale);
            const int b = juce::jmin (total, juce::roundToInt ((tile * length16 + h.start + h.length) * scale));
            if (b <= a || a >= total || (int) cells.size() >= kMaxCells) continue;
            Cell c;
            c.start = a;
            c.length = b - a;
            c.pid = h.id + idOffset;
            cells.push_back (c);
        }
        // every hit of a rhythm preset is its own slice; slice patterns repeat the same ids
        if (rhythm) idOffset += (int) hits.size();
    }
    return cells;
}

void applyPreset (Project& pr, int preset, juce::Random& rng)
{
    auto& p = pr.pattern;
    auto fresh = presetCells (preset, p);
    if (fresh.empty()) return;

    std::vector<Cell> kept;
    for (auto& c : p.cells)
        if (c.locked && c.start < p.totalSteps())
            kept.push_back (c);

    std::vector<SliceRef> used;
    for (auto& c : kept)
        used.push_back (refOf (pr, c));

    std::map<int, int> idToPid;
    auto result = kept;
    for (auto c : fresh)
    {
        // cut the new hit down to the free space between locked cells
        int a = c.start, b = c.endStep();
        for (auto& k : kept)
        {
            if (k.endStep() <= a || k.start >= b) continue;
            if (k.start <= a) a = k.endStep();
            else b = k.start;
        }
        if (b <= a) continue;

        auto it = idToPid.find (c.pid);
        if (it == idToPid.end())
        {
            const auto ref = freshRef (pr, rng, used);
            used.push_back (ref);
            it = idToPid.emplace (c.pid, newPid (p, ref)).first;
        }
        c.start = a;
        c.length = b - a;
        c.pid = it->second;
        result.push_back (c);
    }

    p.cells = std::move (result);
    p.preset = preset;
    sanitize (p);
}

void layOutInOrder (Project& pr, int slot)
{
    if (slot < 0 || slot >= kMaxLoops || ! pr.loops[(size_t) slot].loaded()) return;
    const auto& loop = pr.loops[(size_t) slot];
    const int n = (int) loop.starts.size();
    if (n == 0 || loop.tempo <= 0.0) return;
    auto& p = pr.pattern;

    // exact positions in grid steps, from the first slice, at the loop's own tempo
    const double stepsPerSample = loop.tempo / 60.0 / loop.source->sampleRate / p.ppqPerStep();
    const int first = loop.starts.front();
    auto posOf = [&] (int sample) { return (sample - first) * stepsPerSample; };
    const double loopLength = juce::jmax (1.0, posOf (loop.end));

    if (! p.lengthLocked)
        p.bars = juce::jlimit (1, 8, (juce::roundToInt (loopLength) + p.stepsPerBar() - 1) / p.stepsPerBar());
    const int total = p.totalSteps();

    std::vector<Cell> kept;
    for (auto& c : p.cells)
        if (c.locked && c.start < total)
            kept.push_back (c);
    auto lockedAt = [&] (int step)
    {
        return std::any_of (kept.begin(), kept.end(), [step] (const Cell& k) { return step >= k.start && step < k.endStep(); });
    };

    struct Placed { int slice, step; float offset; };
    std::vector<Placed> placed;
    int nextFree = 0;
    for (int tile = 0; tile * loopLength < total; ++tile)
        for (int i = 0; i < n; ++i)
        {
            const double pos = tile * loopLength + posOf (loop.starts[(size_t) i]);
            if (pos >= total) break;
            const int nearest = juce::jmin (total - 1, juce::roundToInt (pos));   // the end rounds onto the last step
            if (lockedAt (nearest)) continue;                                     // under a locked cell: left out
            const int step = juce::jmax (nextFree, nearest);                      // crowded: the next free step
            if (step >= total || lockedAt (step) || pos - step < kMinCellOffset) continue;
            placed.push_back ({ i, step, (float) (pos - step) });
            nextFree = step + 1;
        }

    std::vector<int> pidOf ((size_t) n, -1);   // one pid per slice, shared by the repeats
    auto result = kept;
    for (size_t k = 0; k < placed.size(); ++k)
    {
        const auto& s = placed[k];
        int end = k + 1 < placed.size() ? placed[k + 1].step : total;
        for (auto& l : kept)
            if (l.start > s.step) end = juce::jmin (end, l.start);
        if (pidOf[(size_t) s.slice] < 0) pidOf[(size_t) s.slice] = newPid (p, { slot, s.slice });
        Cell c;
        c.start = s.step;
        c.length = end - s.step;
        c.offset = s.offset;
        c.pid = pidOf[(size_t) s.slice];
        result.push_back (c);
    }

    p.cells = std::move (result);
    p.preset = -1;
    sanitize (p);
}
void randomizeAll (Project& pr, juce::Random& rng)
{
    auto& p = pr.pattern;
    if (pr.loadedCount() == 0) return;

    const bool anyLocked = std::any_of (p.cells.begin(), p.cells.end(), [] (const Cell& c) { return c.locked; });
    const int preset = rng.nextInt (kPresets);
    if (! p.lengthLocked && ! anyLocked)
        p.bars = rng.nextFloat() < 0.65f ? 1 : 2;

    applyPreset (pr, preset, rng);
    clearModifiers (pr);
    if (rng.nextFloat() < 0.35f) randomizeFades (pr, rng, true, true);
    if (rng.nextFloat() < 0.35f) randomizeGates (pr, rng);
    if (rng.nextFloat() < 0.30f) randomizeRepeats (pr, rng);
}

void randomizeSlices (Project& pr, juce::Random& rng)
{
    auto& p = pr.pattern;
    std::vector<char> fixed (p.pids.size(), 0), inUse (p.pids.size(), 0);
    for (auto& c : p.cells)
    {
        if (c.pid < 0 || c.pid >= (int) p.pids.size()) continue;
        inUse[(size_t) c.pid] = 1;
        if (c.locked) fixed[(size_t) c.pid] = 1;
    }

    std::vector<SliceRef> used;
    for (size_t i = 0; i < p.pids.size(); ++i)
        if (fixed[i]) used.push_back (p.pids[i]);

    for (size_t i = 0; i < p.pids.size(); ++i)
    {
        if (! inUse[i] || fixed[i]) continue;
        const auto ref = freshRef (pr, rng, used);
        if (! ref.valid()) continue;
        p.pids[i] = ref;
        used.push_back (ref);
    }
}

//==============================================================================
void randomizeFades (Project& pr, juce::Random& rng, bool allowIn, bool allowOut)
{
    forUnlocked (pr, [&] (Cell& c)
    {
        c.fadeIn = c.fadeOut = c.curveIn = c.curveOut = 0.f;
        if (allowIn && rng.nextFloat() < 0.3f)
        {
            c.fadeIn = 0.1f + 0.6f * rng.nextFloat();
            c.curveIn = rng.nextFloat() - 0.5f;
        }
        if (allowOut && rng.nextFloat() < 0.4f)
        {
            c.fadeOut = 0.1f + 0.8f * rng.nextFloat();
            c.curveOut = rng.nextFloat() - 0.5f;
        }
        const float sum = c.fadeIn + c.fadeOut;
        if (sum > 1.f) { c.fadeIn /= sum; c.fadeOut /= sum; }
    });
}

void randomizeGates (Project& pr, juce::Random& rng)
{
    forUnlocked (pr, [&] (Cell& c)
    {
        static const float amounts[] { 0.25f, 0.5f, 0.625f, 0.75f };
        c.gate = rng.nextFloat() < 0.4f ? amounts[rng.nextInt (4)] : 1.f;
    });
}

void randomizeRepeats (Project& pr, juce::Random& rng)
{
    forUnlocked (pr, [&] (Cell& c)
    {
        static const int counts[] { 2, 2, 2, 3, 4 };
        c.repeats = rng.nextFloat() < 0.2f ? counts[rng.nextInt (5)] : 1;
    });
}

void randomizePitch (Project& pr, juce::Random& rng, int scale, int range, bool bipolar, int customMask)
{
    forUnlocked (pr, [&] (Cell& c) { c.pitch = pickPitch (scale, range, bipolar, rng.nextFloat(), customMask); });
}

void randomizeBusFx (Project& pr, juce::Random& rng)
{
    forUnlocked (pr, [&] (Cell& c)
    {
        c.bus1 = rng.nextFloat() < 0.2f;
        c.bus2 = rng.nextFloat() < 0.2f;
    });
}

void clearFades (Project& pr)   { forUnlocked (pr, [] (Cell& c) { c.fadeIn = c.fadeOut = c.curveIn = c.curveOut = 0.f; }); }
void clearGates (Project& pr)   { forUnlocked (pr, [] (Cell& c) { c.gate = 1.f; }); }
void clearRepeats (Project& pr) { forUnlocked (pr, [] (Cell& c) { c.repeats = 1; }); }
void clearPitch (Project& pr)   { forUnlocked (pr, [] (Cell& c) { c.pitch = 0; }); }
void clearBusFx (Project& pr)   { forUnlocked (pr, [] (Cell& c) { c.bus1 = c.bus2 = false; }); }

void clearModifiers (Project& pr)
{
    clearFades (pr);
    clearGates (pr);
    clearRepeats (pr);
    clearPitch (pr);
    clearBusFx (pr);
    forUnlocked (pr, [] (Cell& c) { c.gainDb = 0.f; });
}

void clearSequence (Project& pr)
{
    pr.pattern.cells.clear();
    pr.pattern.pids.clear();
    pr.pattern.preset = -1;
}

//==============================================================================
juce::String scaleName (int scale)
{
    static const char* names[kScales] { "Chromatic", "Major", "Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian",
                                        "Harm. Minor", "Maj Penta", "Min Penta", "Blues", "Fifths", "Octaves", "Custom" };
    return names[juce::jlimit (0, kScales - 1, scale)];
}

int scaleMask (int scale, int customMask)
{
    const int s = juce::jlimit (0, kScales - 1, scale);
    return s == kCustomScale ? customMask & 0xfff : scaleMasks[s];
}

int pickPitch (int scale, int range, bool bipolar, float r01, int customMask)
{
    range = juce::jlimit (0, 36, range);
    const int mask = scaleMask (scale, customMask);
    int notes[80];
    int n = 0;
    for (int s = bipolar ? -range : 0; s <= range && n < 80; ++s)
        if ((mask >> (((s % 12) + 12) % 12)) & 1)
            notes[n++] = s;
    if (n == 0) return 0;
    return notes[juce::jlimit (0, n - 1, (int) (r01 * (float) n))];
}

//==============================================================================
bool refExists (const Project& pr, SliceRef r)
{
    return r.loop >= 0 && r.loop < kMaxLoops && pr.loops[(size_t) r.loop].loaded()
           && r.slice >= 0 && r.slice < (int) pr.loops[(size_t) r.loop].starts.size();
}

SliceRef randomRef (const Project& pr, juce::Random& rng)
{
    int slots[kMaxLoops];
    int n = 0;
    for (int i = 0; i < kMaxLoops; ++i)
        if (pr.loops[(size_t) i].loaded() && ! pr.loops[(size_t) i].starts.empty())
            slots[n++] = i;
    if (n == 0) return {};
    const int slot = slots[rng.nextInt (n)];
    return { slot, rng.nextInt ((int) pr.loops[(size_t) slot].starts.size()) };
}

SliceRef refOf (const Project& pr, const Cell& c)
{
    return c.pid >= 0 && c.pid < (int) pr.pattern.pids.size() ? pr.pattern.pids[(size_t) c.pid] : SliceRef {};
}

//==============================================================================
int cellAt (const Pattern& p, int step)
{
    for (size_t i = 0; i < p.cells.size(); ++i)
        if (step >= p.cells[i].start && step < p.cells[i].endStep())
            return (int) i;
    return -1;
}

int addCell (Project& pr, int step, juce::Random& rng)
{
    auto& p = pr.pattern;
    if (step < 0 || step >= p.totalSteps() || (int) p.cells.size() >= kMaxCells) return -1;

    Cell c;
    const int hit = cellAt (p, step);
    if (hit >= 0)
    {
        auto& old = p.cells[(size_t) hit];
        if (old.locked || step == old.start) return -1;
        c.start = step;
        c.length = old.endStep() - step;
        old.length = step - old.start;
    }
    else
    {
        int end = p.totalSteps();
        for (auto& o : p.cells)
            if (o.start > step) end = juce::jmin (end, o.start);
        c.start = step;
        c.length = juce::jmin (end - step, juce::jmax (1, p.division / 8));
    }
    c.pid = newPid (p, randomRef (pr, rng));
    p.cells.push_back (c);
    p.preset = -1;
    sanitize (p);
    return cellAt (p, step);
}

void deleteCell (Project& pr, int i)
{
    auto& p = pr.pattern;
    if (i < 0 || i >= (int) p.cells.size()) return;
    p.cells.erase (p.cells.begin() + i);
    p.preset = -1;
    sanitize (p);
}

void setCellSlice (Project& pr, int i, SliceRef ref)
{
    auto& p = pr.pattern;
    if (i < 0 || i >= (int) p.cells.size() || ! refExists (pr, ref)) return;
    auto& c = p.cells[(size_t) i];

    // cells showing the same slice share an id, so "randomise slices" keeps them equal
    int target = -1;
    for (auto& o : p.cells)
        if (&o != &c && o.pid >= 0 && p.pids[(size_t) o.pid] == ref) { target = o.pid; break; }

    if (target < 0)
    {
        const bool shared = std::any_of (p.cells.begin(), p.cells.end(),
                                         [&] (const Cell& o) { return &o != &c && o.pid == c.pid; });
        if (c.pid >= 0 && ! shared)
            p.pids[(size_t) c.pid] = ref;
        else
            c.pid = newPid (p, ref);
    }
    else
        c.pid = target;

    p.preset = -1;
    sanitize (p);
}

void shuffleCell (Project& pr, int i, juce::Random& rng)
{
    auto& p = pr.pattern;
    if (i < 0 || i >= (int) p.cells.size()) return;
    auto& c = p.cells[(size_t) i];
    if (c.locked) return;
    const auto ref = freshRef (pr, rng, { refOf (pr, c) });
    if (! ref.valid()) return;
    c.pid = newPid (p, ref);
    p.preset = -1;
    sanitize (p);
}

void resizeCell (Project& pr, int i, int newStart, int newLength)
{
    auto& p = pr.pattern;
    if (i < 0 || i >= (int) p.cells.size()) return;
    const int lo = i > 0 ? p.cells[(size_t) i - 1].endStep() : 0;
    const int hi = i + 1 < (int) p.cells.size() ? p.cells[(size_t) i + 1].start : p.totalSteps();
    auto& c = p.cells[(size_t) i];
    c.start = juce::jlimit (lo, hi - 1, newStart);
    c.length = juce::jlimit (1, hi - c.start, newLength);
    p.preset = -1;
}

void swapCells (Project& pr, int a, int b)
{
    auto& cells = pr.pattern.cells;
    const int n = (int) cells.size();
    if (a < 0 || b < 0 || a >= n || b >= n || a == b) return;
    if (cells[(size_t) a].locked || cells[(size_t) b].locked) return;
    const Cell first = cells[(size_t) a];
    copyModifiers (cells[(size_t) b], cells[(size_t) a]);
    copyModifiers (first, cells[(size_t) b]);
    pr.pattern.preset = -1;
}

void copyToNext (Project& pr, int i)
{
    auto& p = pr.pattern;
    if (i < 0 || i >= (int) p.cells.size()) return;
    const Cell src = p.cells[(size_t) i];
    const int at = src.endStep();
    if (at >= p.totalSteps()) return;

    const int next = cellAt (p, at);
    if (next >= 0)
    {
        if (p.cells[(size_t) next].locked) return;
        copyModifiers (src, p.cells[(size_t) next]);
    }
    else
    {
        int end = p.totalSteps();
        for (auto& o : p.cells)
            if (o.start > at) end = juce::jmin (end, o.start);
        Cell c = src;
        c.locked = false;
        c.offset = 0.f;
        c.start = at;
        c.length = juce::jmin (src.length, end - at);
        p.cells.push_back (c);
    }
    p.preset = -1;
    sanitize (p);
}

void toggleLock (Project& pr, int step)
{
    auto& p = pr.pattern;
    if (step < 0 || step >= p.totalSteps()) return;
    const int i = cellAt (p, step);
    if (i >= 0)
    {
        auto& c = p.cells[(size_t) i];
        if (c.pid < 0)
            p.cells.erase (p.cells.begin() + i);   // unlocking a locked gap removes it
        else
            c.locked = ! c.locked;
        return;
    }

    int start = 0, end = p.totalSteps();
    for (auto& o : p.cells)
    {
        if (o.endStep() <= step) start = juce::jmax (start, o.endStep());
        if (o.start > step) end = juce::jmin (end, o.start);
    }
    Cell gap;
    gap.start = start;
    gap.length = end - start;
    gap.locked = true;
    p.cells.push_back (gap);
    sanitize (p);
}

//==============================================================================
void setBars (Project& pr, int bars)
{
    auto& p = pr.pattern;
    bars = juce::jlimit (1, 8, bars);
    const int oldTotal = p.totalSteps();
    const bool grow = bars > p.bars;
    p.bars = bars;
    if (grow)
    {
        const auto base = p.cells;
        for (int offset = oldTotal; offset < p.totalSteps(); offset += oldTotal)
            for (auto c : base)
            {
                c.start += offset;
                if ((int) p.cells.size() < kMaxCells) p.cells.push_back (c);
            }
    }
    sanitize (p);
}

// A bar has to be a whole number of grid steps, or the loop drifts against the host.
static bool barFits (const Pattern& p, int division)
{
    return (p.beatsPerBar * division) % juce::jmax (1, p.beatUnit) == 0;
}

void changeDivision (Project& pr, int division)
{
    auto& p = pr.pattern;
    if (division != 4 && division != 8 && division != 16 && division != 32) return;
    if (division == p.division || ! barFits (p, division)) return;
    const double scale = (double) division / p.division;
    p.division = division;
    for (auto& c : p.cells)
    {
        const int a = juce::roundToInt (c.start * scale);
        const int b = juce::roundToInt (c.endStep() * scale);
        c.start = a;
        c.length = b - a;
        c.offset = juce::jlimit (kMinCellOffset, kMaxCellOffset, (float) (c.offset * scale));
    }
    sanitize (p);
}

void setTimeSignature (Project& pr, int beats, int unit)
{
    auto& p = pr.pattern;
    p.beatsPerBar = juce::jlimit (1, 16, beats);
    p.beatUnit = unit == 1 || unit == 2 || unit == 8 || unit == 16 ? unit : 4;
    int division = p.division;
    while (! barFits (p, division) && division < 32) division *= 2;   // e.g. 7/8 on a 1/4 grid
    changeDivision (pr, division);
    sanitize (p);
}

void shiftGrid (Project& pr, int steps)
{
    auto& p = pr.pattern;
    const int total = p.totalSteps();
    std::vector<Cell> out;
    for (auto c : p.cells)
    {
        c.start = ((c.start + steps) % total + total) % total;
        const int over = c.endStep() - total;
        if (over > 0)
        {
            Cell tail = c;   // wraps around: continue at the top
            tail.start = 0;
            tail.length = over;
            out.push_back (tail);
            c.length -= over;
        }
        out.push_back (c);
    }
    p.cells = std::move (out);
    sanitize (p);
}

void shiftSlices (Project& pr, int by)
{
    auto& cells = pr.pattern.cells;
    std::vector<int> free;
    for (int i = 0; i < (int) cells.size(); ++i)
        if (! cells[(size_t) i].locked && cells[(size_t) i].pid >= 0)
            free.push_back (i);
    const int n = (int) free.size();
    if (n < 2 || by % n == 0) return;

    std::vector<Cell> sounds;
    for (int i : free) sounds.push_back (cells[(size_t) i]);
    for (int k = 0; k < n; ++k)
        copyModifiers (sounds[(size_t) (((k - by) % n + n) % n)], cells[(size_t) free[(size_t) k]]);
    pr.pattern.preset = -1;
}

//==============================================================================
void assignDefaultKeys (Project& pr)
{
    pr.keyMap.fill ({});
    int key = kRootNote;
    for (int l = 0; l < kMaxLoops; ++l)
    {
        if (! pr.loops[(size_t) l].loaded()) continue;
        for (int s = 0; s < (int) pr.loops[(size_t) l].starts.size() && key < kKeys; ++s)
            pr.keyMap[(size_t) key++] = { l, s };
    }
}

void randomizeKeys (Project& pr, juce::Random& rng)
{
    std::vector<SliceRef> all;
    for (int l = 0; l < kMaxLoops; ++l)
        if (pr.loops[(size_t) l].loaded())
            for (int s = 0; s < (int) pr.loops[(size_t) l].starts.size(); ++s)
                all.push_back ({ l, s });

    for (size_t i = all.size(); i > 1; --i)
        std::swap (all[i - 1], all[(size_t) rng.nextInt ((int) i)]);

    pr.keyMap.fill ({});
    for (size_t i = 0; i < all.size() && kRootNote + (int) i < kKeys; ++i)
        pr.keyMap[(size_t) kRootNote + i] = all[i];
}

//==============================================================================
void sanitize (Pattern& p)
{
    const int total = p.totalSteps();
    std::stable_sort (p.cells.begin(), p.cells.end(), [] (const Cell& a, const Cell& b) { return a.start < b.start; });

    std::vector<Cell> cells;
    std::vector<SliceRef> pids;
    std::map<int, int> remap;
    int end = 0;
    for (auto c : p.cells)
    {
        const int a = juce::jmax (c.start, end);
        const int b = juce::jmin (total, c.endStep());
        if (b <= a || (int) cells.size() >= kMaxCells) continue;
        c.start = a;
        c.length = b - a;
        if (c.pid >= 0 && c.pid < (int) p.pids.size())
        {
            auto it = remap.find (c.pid);
            if (it == remap.end())
            {
                it = remap.emplace (c.pid, (int) pids.size()).first;
                pids.push_back (p.pids[(size_t) c.pid]);
            }
            c.pid = it->second;
        }
        else
            c.pid = -1;
        end = b;
        cells.push_back (c);
    }
    p.cells = std::move (cells);
    p.pids = std::move (pids);
}

void repairRefs (Project& pr)
{
    juce::Random rng (1);
    auto repair = [&] (SliceRef& r)
    {
        if (refExists (pr, r)) return;
        if (r.loop >= 0 && r.loop < kMaxLoops && r.slice >= 0 && pr.loops[(size_t) r.loop].loaded()
            && ! pr.loops[(size_t) r.loop].starts.empty())
            r.slice %= (int) pr.loops[(size_t) r.loop].starts.size();
        else if (pr.loadedCount() > 0)
            r = randomRef (pr, rng);
    };
    for (auto& r : pr.pattern.pids)
        repair (r);
    for (auto& k : pr.keyMap)
        if (k.valid() && ! refExists (pr, k))
            repair (k);
}
}
