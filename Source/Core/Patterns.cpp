#include "Patterns.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace cs::patterns
{
namespace
{
// A rhythm is one character per grid step: x = hit, - = hold, . = rest. A slice pattern is
// "slice:steps" tokens on the 1/16 grid; slice 0 is a rest. Rhythms name their feel, slice
// patterns their group. The order is the save format: append, never reorder.
constexpr int S = 0, D = 1, T = 2;   // feels
enum Group { spacious, dotted, quarters, eighths, driving, syncopated, tresillo, broken };
struct PresetDef { bool rhythm; int kind; int division; const char* name; const char* text; };
const PresetDef presets[kPresets] {
    // 0..12: the first rhythms
    { true, S, 16, "Four on the Floor", "x---x---x---x---" },
    { true, S, 16, "Straight Eighths",  "x-x-x-x-x-x-x-x-" },
    { true, S, 16, "Sixteenths",        "xxxxxxxxxxxxxxxx" },
    { true, S, 16, "Syncopated",        "x--x--x-x-x--x--" },
    { true, S, 16, "Offbeat",           "..x-..x-..x-..x-" },
    { true, D, 16, "Tresillo",          "x--x--x-x--x--x-" },
    { true, S, 16, "Half Time",         "x-------x---x-x-" },
    { true, S, 16, "Breakbeat",         "x-x-x--xx-x-x-xx" },
    { true, S, 16, "Gallop",            "x-xxx-xxx-xxx-xx" },
    { true, S, 16, "Sparse",            "x-----x---x-----" },
    { true, S, 16, "Stutter End",       "x---x---x-x-xxxx" },
    { true, D, 16, "Two Bar Roller",    "x--x--x---x-x---x--x--x---x-xx-x" },
    { true, S, 16, "Two Bar Drop",      "x-----x-x---x---x-----x-x-x-xxxx" },
    // 13..25: the first slice patterns
    { false, eighths,    16, nullptr, "1:2 1:2 2:4 3:2 3:2 2:4" },
    { false, quarters,   16, nullptr, "1:4 2:4 1:4 3:4" },
    { false, eighths,    16, nullptr, "1:2 2:2 1:2 2:2 3:2 4:2 3:2 4:2" },
    { false, quarters,   16, nullptr, "1:4 1:4 1:4 2:4" },
    { false, tresillo,   16, nullptr, "1:3 2:3 1:2 1:3 2:3 3:2" },
    { false, eighths,    16, nullptr, "1:2 1:2 1:2 2:2 1:2 1:2 3:2 4:2" },
    { false, spacious,   16, nullptr, "1:8 2:4 3:4" },
    { false, broken,     16, nullptr, "1:1 1:1 2:2 3:2 1:2 1:1 1:1 2:2 4:4" },
    { false, syncopated, 16, nullptr, "1:4 2:2 3:2 1:4 2:2 4:2" },
    { false, driving,    16, nullptr, "1:2 2:1 2:1 3:4 1:2 2:1 2:1 4:4" },
    { false, dotted,     16, nullptr, "1:6 2:6 3:4 1:6 2:6 4:4" },
    { false, quarters,   16, nullptr, "1:4 2:4 3:4 4:4 1:4 2:4 3:2 3:2 5:2 5:2" },
    { false, driving,    16, nullptr, "1:2 2:2 3:4 1:2 2:2 3:4 1:2 2:2 3:4 4:2 4:2 5:1 5:1 5:1 5:1" },
    // 26..43: rhythms added in 1.1
    { true, S, 16, "Boom Bap",           "x--xx-x--xx-x-x-" },
    { true, S, 16, "Backbeat",           "x---x-x-x---x-x-" },
    { true, S, 16, "Amen Roll",          "xxx-xxx-x---x---" },
    { true, S, 16, "Sixteenth Drive",    "xx-xxx-xxx-xxx-x" },
    { true, D, 16, "Dotted Eighths",     "x--x--x--x--x--x" },
    { true, D, 16, "Dotted Quarters",    "x-----x-----x-----x-----x-----x-" },
    { true, D, 16, "Habanera",           "x--xx-x-x--xx-x-" },
    { true, D, 16, "Dotted Push",        "x--x--x---x--x--" },
    { true, D, 16, "Dotted Bounce",      "x--x-x--x--x-x--" },
    { true, D, 16, "Dotted Half",        "x-----x-----x---" },
    { true, T, 12, "Triplet Quarters",   "x-x-x-x-x-x-" },
    { true, T, 12, "Triplet Eighths",    "xxxxxxxxxxxx" },
    { true, T, 12, "Shuffle",            "x-xx-xx-xx-x" },
    { true, T, 12, "Half-Time Shuffle",  "x-x--xx-x--x" },
    { true, T, 12, "Gallop Triplet",     "xx-xx-xx-xx-" },
    { true, T, 24, "Triplet Sixteenths", "xxxxxxxxxxxxxxxxxxxxxxxx" },
    { true, T, 24, "Triplet Roll",       "x-----x-----x-----xxxxxx" },
    { true, T, 24, "Trap Roll",          "x--x--x--x--x--x--xxxxxx" },
    // 44..70: slice patterns added in 1.1
    { false, spacious,   16, nullptr, "1:8 2:8" },
    { false, spacious,   16, nullptr, "1:12 2:4" },
    { false, spacious,   16, nullptr, "1:4 0:4 2:4 0:4" },
    { false, spacious,   16, nullptr, "1:16 2:8 3:4 4:4" },
    { false, dotted,     16, nullptr, "1:6 2:6 3:4" },
    { false, dotted,     16, nullptr, "1:3 1:3 2:3 2:3 3:4" },
    { false, dotted,     16, nullptr, "1:3 2:3 1:3 2:3 1:2 3:2" },
    { false, dotted,     16, nullptr, "1:6 2:3 2:3 3:4 1:6 2:3 2:3 4:4" },
    { false, quarters,   16, nullptr, "1:4 2:4 3:4 4:4" },
    { false, quarters,   16, nullptr, "1:4 2:4 1:4 2:4 1:4 2:4 3:4 4:4" },
    { false, eighths,    16, nullptr, "1:2 1:2 2:2 2:2 1:2 1:2 3:2 3:2" },
    { false, eighths,    16, nullptr, "1:2 2:2 3:2 4:2 1:2 2:2 3:2 5:2" },
    { false, driving,    16, nullptr, "1:1 1:1 1:1 1:1 2:2 2:2 1:1 1:1 1:1 1:1 3:2 3:2" },
    { false, driving,    16, nullptr, "1:2 1:1 1:1 2:2 2:1 2:1 3:2 3:1 3:1 4:2 4:1 4:1" },
    { false, driving,    16, nullptr, "1:1 2:1 1:1 2:1 3:1 3:1 4:2 1:1 2:1 1:1 2:1 5:1 5:1 5:1 5:1" },
    { false, syncopated, 16, nullptr, "1:3 2:1 0:2 3:2 1:3 2:3 3:2" },
    { false, syncopated, 16, nullptr, "1:2 0:1 2:3 3:2 0:1 1:3 4:4" },
    { false, syncopated, 16, nullptr, "1:1 2:2 1:1 3:2 2:2 1:3 4:3 2:2" },
    { false, syncopated, 16, nullptr, "1:3 2:3 1:2 3:3 2:3 4:2 1:3 2:3 1:2 5:2 5:1 6:5" },
    { false, tresillo,   16, nullptr, "1:3 1:3 2:2 1:3 1:3 2:2" },
    { false, tresillo,   16, nullptr, "1:3 2:3 3:2 1:3 2:3 3:2" },
    { false, tresillo,   16, nullptr, "1:3 2:3 3:2 4:3 5:3 6:2" },
    { false, tresillo,   16, nullptr, "1:3 2:3 3:2 1:3 2:3 4:2 1:3 2:3 3:2 1:3 5:2 5:1 6:2" },
    { false, broken,     16, nullptr, "1:3 0:1 2:2 0:2 3:3 1:1 0:2 4:2" },
    { false, broken,     16, nullptr, "1:1 0:2 2:1 3:3 0:1 1:2 2:1 0:1 4:4" },
    { false, broken,     16, nullptr, "1:2 2:1 0:1 3:1 1:2 0:1 4:3 2:1 0:1 5:3" },
    { false, broken,     16, nullptr, "1:1 2:1 0:2 3:3 1:1 0:1 4:2 2:1 5:1 0:1 3:2 1:2 0:1 6:1 2:2 0:2 4:1 5:1 0:1 7:3 3:2" },
};

const char* const groupNames[kSliceGroups] { "Spacious", "Dotted", "Quarters", "Eighths", "Driving", "Syncopated", "Tresillo", "Broken" };
const char* const feelNames[kFeels] { "Straight", "Dotted", "Triplet" };

struct Hit { int start, length, id; };

bool validPreset (int preset) { return preset >= 0 && preset < kPresets; }

// Preset hits in steps of the preset's own grid, plus its length in those steps.
std::vector<Hit> presetHits (int preset, int& length)
{
    std::vector<Hit> hits;
    length = 0;
    if (! validPreset (preset)) return hits;
    const auto& def = presets[preset];
    if (def.rhythm)
    {
        const char* s = def.text;
        bool holding = false;
        for (int i = 0; s[i] != 0; ++i)
        {
            if (s[i] == 'x')
            {
                hits.push_back ({ i, 1, (int) hits.size() });
                holding = true;
            }
            else if (s[i] == '-' && holding)
                ++hits.back().length;
            else
                holding = false;
            ++length;
        }
        return hits;
    }
    for (auto& tok : juce::StringArray::fromTokens (def.text, " ", ""))
    {
        const int id = tok.upToFirstOccurrenceOf (":", false, false).getIntValue() - 1;
        const int len = tok.fromFirstOccurrenceOf (":", false, false).getIntValue();
        if (id >= 0)
            hits.push_back ({ length, len, id });
        length += len;
    }
    return hits;
}

// The grids, coarse to fine, as the division control steps through them.
constexpr int divisionLadder[] { 4, 8, 12, 16, 24, 32 };

// Presets of one feel or group, sorted by complexity; ties keep the index order.
std::vector<int> sortedPresets (bool rhythm, int kind)
{
    std::vector<int> out;
    for (int i = 0; i < kPresets; ++i)
        if (presets[i].rhythm == rhythm && presets[i].kind == kind)
            out.push_back (i);
    std::stable_sort (out.begin(), out.end(), [] (int a, int b) { return presetComplexity (a) < presetComplexity (b); });
    return out;
}

template <typename Fn>
void forUnlocked (Project& pr, Fn&& fn)
{
    for (auto& c : pr.pattern.cells)
        if (! c.locked)
            fn (c);
}

// The sound of a cell: its slice, where in the slice it starts, and the modifiers.
void copyModifiers (const Cell& from, Cell& to)
{
    to.pid = from.pid;
    to.skip = from.skip;
    to.slide = from.slide;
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
static bool barFits (const Pattern& p, int division);

juce::String feelName (Feel f)  { return feelNames[juce::jlimit (0, kFeels - 1, (int) f)]; }
juce::String groupName (int g)  { return groupNames[juce::jlimit (0, kSliceGroups - 1, g)]; }
bool isRhythm (int preset)      { return validPreset (preset) && presets[preset].rhythm; }
Feel presetFeel (int preset)    { return isRhythm (preset) ? (Feel) presets[preset].kind : Feel::straight; }
int presetGroup (int preset)    { return validPreset (preset) && ! presets[preset].rhythm ? presets[preset].kind : -1; }
int presetDivision (int preset) { return validPreset (preset) ? presets[preset].division : 16; }
bool isTripletGrid (int division) { return division == 12 || division == 24; }

int presetHitCount (int preset)
{
    int length = 0;
    return (int) presetHits (preset, length).size();
}

int presetBars (int preset)
{
    int length = 0;
    presetHits (preset, length);
    return juce::jmax (1, length / presetDivision (preset));
}

int presetSliceCount (int preset)
{
    int length = 0, most = 0;
    for (auto& h : presetHits (preset, length))
        most = juce::jmax (most, h.id + 1);
    return most;
}

int presetComplexity (int preset)
{
    int length = 0;
    const auto hits = presetHits (preset, length);
    const int division = presetDivision (preset);
    // off-beat: not on an eighth note; on a triplet grid, not on a beat
    const int pulse = isTripletGrid (division) ? division / 4 : juce::jmax (1, division / 8);
    int offbeats = 0;
    for (auto& h : hits)
        if (h.start % pulse != 0) ++offbeats;
    return (int) hits.size() + 2 * presetSliceCount (preset) + offbeats;
}

std::vector<int> rhythmsOf (Feel f)
{
    // the design file's order: the plain ones first, then by character
    switch (f)
    {
        case Feel::straight: return { 0, 1, 2, 26, 27, 28, 29, 3, 4, 6, 7, 8, 9, 10, 12 };
        case Feel::dotted:   return { 5, 30, 31, 32, 33, 34, 11, 35 };
        case Feel::triplet:  return { 36, 37, 38, 39, 40, 41, 42, 43 };
    }
    return {};
}
std::vector<int> slicePatternsOf (int g)   { return sortedPresets (false, g); }

juce::String presetName (int preset)
{
    if (! validPreset (preset)) return "Custom";
    if (presets[preset].rhythm) return presets[preset].name;
    const auto list = slicePatternsOf (presets[preset].kind);
    const int rank = (int) (std::find (list.begin(), list.end(), preset) - list.begin()) + 1;
    return groupName (presets[preset].kind) + " " + juce::String (rank).paddedLeft ('0', 2);
}

juce::String presetSliceText (int preset)
{
    int length = 0;
    juce::StringArray ids;
    for (auto& h : presetHits (preset, length))
        ids.add (juce::String (h.id + 1));
    return ids.joinIntoString (" ");
}

int neighbourPreset (int preset, int delta)
{
    static const std::vector<int> order = []
    {
        std::vector<int> all;
        for (int f = 0; f < kFeels; ++f)
            for (int i : rhythmsOf ((Feel) f)) all.push_back (i);
        for (int g = 0; g < kSliceGroups; ++g)
            for (int i : slicePatternsOf (g)) all.push_back (i);
        return all;
    }();
    const int n = (int) order.size();
    const auto it = std::find (order.begin(), order.end(), preset);
    if (it == order.end()) return delta >= 0 ? order.front() : order.back();
    const int i = (int) (it - order.begin());
    return order[(size_t) (((i + delta) % n + n) % n)];
}

int randomPreset (const Project& pr, juce::Random& rng)
{
    // a triplet grid keeps to triplet rhythms, a straight one to the rest
    const bool triplet = isTripletGrid (pr.pattern.division);
    std::vector<int> pool;
    for (int i = 0; i < kPresets; ++i)
        if (isTripletGrid (presets[i].division) == triplet && i != pr.pattern.preset)
            pool.push_back (i);
    return pool.empty() ? 0 : pool[(size_t) rng.nextInt ((int) pool.size())];
}

std::vector<Cell> presetCells (int preset, const Pattern& shape)
{
    std::vector<Cell> cells;
    if (! validPreset (preset)) return cells;

    int length = 0;
    const auto hits = presetHits (preset, length);
    if (length <= 0) return cells;
    const int total = shape.totalSteps();
    const double scale = shape.division / (double) presetDivision (preset);
    const bool rhythm = presets[preset].rhythm;

    int idOffset = 0;
    for (int tile = 0; tile * length * scale < total && (int) cells.size() < kMaxCells; ++tile)
    {
        for (auto& h : hits)
        {
            const int a = juce::roundToInt ((tile * length + h.start) * scale);
            const int b = juce::jmin (total, juce::roundToInt ((tile * length + h.start + h.length) * scale));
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

// Moves the pattern onto a grid that `division` lands on: a triplet grid for triplet material,
// a straight one otherwise. A grid that already fits stays.
static void fitGrid (Project& pr, int division)
{
    auto& p = pr.pattern;
    const bool triplet = isTripletGrid (division);
    if (triplet == isTripletGrid (p.division) && (! triplet || p.division % division == 0)) return;
    for (int d : { division, triplet ? 24 : 32 })
        if (barFits (p, d))
        {
            changeDivision (pr, d);
            return;
        }
}

// New cells, pid = abstract slice number, go into the space the locked cells leave; every
// abstract slice gets a slice not in use yet.
static void placeCells (Project& pr, const std::vector<Cell>& fresh, juce::Random& rng)
{
    auto& p = pr.pattern;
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
    sanitize (p);
}

void applyPreset (Project& pr, int preset, juce::Random& rng)
{
    if (! validPreset (preset)) return;
    fitGrid (pr, presetDivision (preset));
    const auto fresh = presetCells (preset, pr.pattern);
    if (fresh.empty()) return;
    placeCells (pr, fresh, rng);
    pr.pattern.preset = preset;
}

void randomizeAll (Project& pr, juce::Random& rng)
{
    auto& p = pr.pattern;
    if (pr.loadedCount() == 0) return;

    const bool anyLocked = std::any_of (p.cells.begin(), p.cells.end(), [] (const Cell& c) { return c.locked; });
    const int preset = randomPreset (pr, rng);
    if (! p.lengthLocked && ! anyLocked)
        p.bars = rng.nextFloat() < 0.65f ? 1 : 2;

    applyPreset (pr, preset, rng);
    clearModifiers (pr);
    if (rng.nextFloat() < 0.35f) randomizeFades (pr, rng, true, true);
    if (rng.nextFloat() < 0.35f) randomizeGates (pr, rng);
    if (rng.nextFloat() < 0.30f) randomizeRepeats (pr, rng);
}

void randomRhythm (Project& pr, Feel feel, int hitsPerBar, juce::Random& rng)
{
    auto& p = pr.pattern;
    if (pr.loadedCount() == 0) return;

    const bool triplet = feel == Feel::triplet;
    fitGrid (pr, triplet ? (hitsPerBar > 8 ? 24 : 12) : 16);
    if (! triplet && p.division < 16 && barFits (p, 16))
        changeDivision (pr, 16);   // dotted and syncopated hits need sixteenths

    // Where hits go: beats first, then the feel's own pulse, then the rest.
    const int division = p.division, steps = p.stepsPerBar();
    const int beat = juce::jmax (1, division / juce::jmax (1, p.beatUnit));
    std::vector<float> weight ((size_t) steps, 1.f);
    for (int s = 0; s < steps; ++s)
    {
        auto& w = weight[(size_t) s];
        if (feel == Feel::dotted)
        {
            const bool onSixteenth = (s * 16) % division == 0;
            const int u = s * 16 / division;
            w = ! onSixteenth ? 0.5f : u % 3 == 0 ? 8.f : u % 4 == 0 ? 3.f : 1.f;
        }
        else if (triplet)
            w = s % beat == 0 ? 8.f : division == 24 && s % 2 != 0 ? 2.f : 4.f;
        else
            w = s % beat == 0 ? 8.f : division >= 8 && s % (division / 8) == 0 ? 4.f
              : division >= 16 && s % (division / 16) == 0 ? 2.f : 1.f;
    }

    // weighted picks without putting back; the downbeat always plays
    const int hits = juce::jlimit (1, steps, hitsPerBar);
    std::vector<int> chosen { 0 };
    weight[0] = 0.f;
    while ((int) chosen.size() < hits)
    {
        float sum = 0.f;
        for (float w : weight) sum += w;
        if (sum <= 0.f) break;
        float r = rng.nextFloat() * sum;
        int pick = -1;
        for (int s = 0; s < steps; ++s)
        {
            if (weight[(size_t) s] <= 0.f) continue;
            pick = s;
            r -= weight[(size_t) s];
            if (r < 0.f) break;
        }
        if (pick < 0) break;
        chosen.push_back (pick);
        weight[(size_t) pick] = 0.f;
    }
    std::sort (chosen.begin(), chosen.end());

    // the same bar every bar, every hit its own slice, held until the next one
    std::vector<int> starts;
    for (int bar = 0; bar < juce::jmax (1, p.bars); ++bar)
        for (int s : chosen)
            starts.push_back (bar * steps + s);
    std::vector<Cell> fresh;
    for (size_t i = 0; i < starts.size() && (int) fresh.size() < kMaxCells; ++i)
    {
        Cell c;
        c.start = starts[i];
        c.length = (i + 1 < starts.size() ? starts[i + 1] : p.totalSteps()) - c.start;
        c.pid = (int) i;
        fresh.push_back (c);
    }
    placeCells (pr, fresh, rng);
    p.preset = -1;
}

void freeSlices (Project& pr, juce::Random& rng)
{
    auto& p = pr.pattern;
    if (pr.loadedCount() == 0) return;

    std::vector<SliceRef> used;
    for (auto& c : p.cells)
        if (c.locked) used.push_back (refOf (pr, c));
    for (auto& c : p.cells)
    {
        if (c.locked) continue;
        const auto ref = freshRef (pr, rng, used);
        if (! ref.valid()) continue;
        used.push_back (ref);
        c.pid = newPid (p, ref);
        c.skip = c.slide = 0.f;
    }
    p.preset = -1;
    sanitize (p);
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

    std::vector<char> moved (p.pids.size(), 0);
    for (size_t i = 0; i < p.pids.size(); ++i)
    {
        if (! inUse[i] || fixed[i]) continue;
        const auto ref = freshRef (pr, rng, used);
        if (! ref.valid()) continue;
        p.pids[i] = ref;
        moved[i] = 1;
        used.push_back (ref);
    }

    // a cell that got another slice plays it from the start
    for (auto& c : p.cells)
        if (c.pid >= 0 && c.pid < (int) moved.size() && moved[(size_t) c.pid])
            c.skip = c.slide = 0.f;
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

double beatsPlayed (const Pattern& p, const Loop& l, double steps, double semis, double hostBpm)
{
    const double speed = l.stretch || hostBpm <= 1.0 ? 1.0 : l.tempo / hostBpm;
    return steps * p.ppqPerStep() * std::pow (2.0, semis / 12.0) * speed;
}

double sourceSamplesOf (const Loop& l, double beats)
{
    if (l.source == nullptr || l.tempo <= 0.0) return 0.0;
    return beats * 60.0 / l.tempo * l.source->sampleRate;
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
    if (step < 0 || step >= p.totalSteps() || (int) p.cells.size() >= kMaxCells || cellAt (p, step) >= 0) return -1;

    int end = p.totalSteps();
    for (auto& o : p.cells)
        if (o.start > step) end = juce::jmin (end, o.start);
    Cell c;
    c.start = step;
    c.length = juce::jmin (end - step, juce::jmax (1, p.division / 8));
    c.pid = newPid (p, randomRef (pr, rng));
    p.cells.push_back (c);
    p.preset = -1;
    sanitize (p);
    return cellAt (p, step);
}

int cutCell (Project& pr, int i, int step, double hostBpm)
{
    auto& p = pr.pattern;
    if (i < 0 || i >= (int) p.cells.size() || (int) p.cells.size() >= kMaxCells) return -1;
    const Cell whole = p.cells[(size_t) i];
    if (whole.locked || whole.pid < 0 || whole.pid >= (int) p.pids.size() || step <= whole.start || step >= whole.endStep())
        return -1;
    const auto ref = p.pids[(size_t) whole.pid];

    Cell left = whole, right = whole;
    left.length = step - whole.start;
    right.start = step;
    right.length = whole.endStep() - step;
    right.offset = 0.f;

    // the fades keep their place: the first part fades in, the second fades out
    left.fadeIn = juce::jmin (1.f, whole.fadeIn * (float) whole.length / (float) left.length);
    right.fadeOut = juce::jmin (1.f, whole.fadeOut * (float) whole.length / (float) right.length);
    left.fadeOut = left.curveOut = 0.f;
    right.fadeIn = right.curveIn = 0.f;

    // the second part plays on from where the first one stops; repeated hits all restart where the cell does
    if (whole.repeats == 1 && refExists (pr, ref))
    {
        const double played = beatsPlayed (p, pr.loops[(size_t) ref.loop], step - (whole.start + whole.offset), whole.pitch, hostBpm);
        right.skip = juce::jlimit (0.f, kMaxSkipBeats, whole.skip + (float) played);
    }
    right.pid = newPid (p, ref);

    p.cells[(size_t) i] = left;
    p.cells.push_back (right);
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

    c.skip = c.slide = 0.f;   // a slice put in a cell plays from its start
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
    c.skip = c.slide = 0.f;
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

int moveCell (Project& pr, int i, int step)
{
    auto& p = pr.pattern;
    if (i < 0 || i >= (int) p.cells.size() || step < 0 || step >= p.totalSteps()) return i;
    if (p.cells[(size_t) i].locked) return i;

    const int target = cellAt (p, step);
    if (target == i) return i;
    if (target >= 0)
    {
        if (p.cells[(size_t) target].locked) return i;
        swapCells (pr, i, target);
        return target;
    }

    int end = p.totalSteps();
    for (auto& o : p.cells)
        if (o.start > step) end = juce::jmin (end, o.start);
    Cell c = p.cells[(size_t) i];
    c.start = step;
    c.length = juce::jmin (c.length, end - step);
    c.offset = 0.f;
    p.cells.erase (p.cells.begin() + i);
    p.cells.push_back (c);
    p.preset = -1;
    sanitize (p);
    return cellAt (p, step);
}

void slideRange (const Project& pr, const Cell& c, float& lowest, float& highest)
{
    lowest = highest = 0.f;
    const auto ref = refOf (pr, c);
    if (! refExists (pr, ref)) return;
    const auto& l = pr.loops[(size_t) ref.loop];
    const double perBeat = sourceSamplesOf (l, 1.0);
    if (perBeat <= 0.0) return;
    const int n = (int) l.starts.size();
    const double from = l.starts[(size_t) ref.slice];
    const double to = ref.slice + 1 < n ? l.starts[(size_t) ref.slice + 1] : l.end;
    lowest = (float) juce::jmax ((double) -kMaxSlideBeats, -from / perBeat);
    highest = (float) juce::jmin ((double) kMaxSlideBeats, ((double) l.source->length() - to) / perBeat);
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

static int finerGrid (int division)
{
    switch (division) { case 4: return 8; case 8: return 16; case 16: return 32; case 12: return 24; default: return 0; }
}

static bool halves (const Pattern& p)
{
    if (p.totalSteps() % 2 != 0) return false;
    for (auto& c : p.cells)
        if (c.start % 2 != 0 || c.length % 2 != 0) return false;
    return true;
}

SpeedBlock speedBlock (const Pattern& p, bool faster)
{
    if (faster) return halves (p) || finerGrid (p.division) != 0 ? SpeedBlock::none : SpeedBlock::tooShort;
    return p.bars * 2 <= 8 ? SpeedBlock::none : SpeedBlock::tooLong;
}

void changeSpeed (Project& pr, bool faster)
{
    auto& p = pr.pattern;
    if (speedBlock (p, faster) != SpeedBlock::none) return;

    if (! faster)
    {
        // every step twice as long: positions double, and so does the length
        for (auto& c : p.cells)
        {
            c.start *= 2;
            c.length *= 2;
            c.offset *= 2.f;
            c.skip *= 2.f;      // a cut part starts twice as far into its slice
        }
        p.bars *= 2;
    }
    else
    {
        // in half the time: half the steps, or the same steps on a grid twice as fine
        if (halves (p))
            for (auto& c : p.cells)
            {
                c.start /= 2;
                c.length /= 2;
                c.offset *= 0.5f;
            }
        else
            p.division = finerGrid (p.division);
        for (auto& c : p.cells) c.skip *= 0.5f;

        // the pattern now fills the first half: fewer bars, or played twice in one bar
        if (p.bars > 1)
            p.bars /= 2;
        else
        {
            const int half = p.totalSteps() / 2;
            const auto first = p.cells;
            for (auto c : first)
            {
                c.start += half;
                if ((int) p.cells.size() < kMaxCells) p.cells.push_back (c);
            }
        }
    }
    p.preset = -1;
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
    if (std::find (std::begin (divisionLadder), std::end (divisionLadder), division) == std::end (divisionLadder)) return;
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
    // e.g. 7/8 on a 1/4 grid: the next finer grid of the same kind that a bar fits, else 1/32
    int division = p.division;
    while (! barFits (p, division) && division < 32) division *= 2;
    if (! barFits (p, division) || division > 32) division = 32;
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
        c.skip = std::isfinite (c.skip) ? juce::jlimit (0.f, kMaxSkipBeats, c.skip) : 0.f;
        c.slide = std::isfinite (c.slide) ? juce::jlimit (-kMaxSlideBeats, kMaxSlideBeats, c.slide) : 0.f;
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
