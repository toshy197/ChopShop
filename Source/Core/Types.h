#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace cs
{
constexpr int kMaxLoops  = 4;
constexpr int kMaxCells  = 256;
constexpr int kMaxSlices = 288;
constexpr int kFxSlots   = 4;
constexpr int kChains    = 3;    // bus 1, bus 2, master
constexpr int kKeys      = 128;  // one per MIDI note: keyMap is indexed by note number
constexpr int kRootNote  = 0;    // where the default key map starts: C0, MIDI note 0
constexpr int kLegacyFirstKey = 36;   // projects saved before 0.8 kept 48 keys from here (C3)
constexpr int kFxParams  = 8;
constexpr int kMinSliceSamples = 256;

struct Sample
{
    juce::AudioBuffer<float> audio;   // always 2 channels
    double sampleRate = 44100.0;

    int length() const noexcept { return audio.getNumSamples(); }
};

using SamplePtr = std::shared_ptr<const Sample>;

enum class SliceMode { Transient = 0, Rms, Fixed, Grid, OneShot };

struct SliceSettings
{
    SliceMode mode = SliceMode::Transient;
    float sensitivity = 0.5f;     // Transient / Rms: higher = more slices
    int minGap = 0;               // Transient only: 0 off, 1 = 1/32, 2 = 1/16, 3 = 1/8, 4 = 1/4
    double rangeStart = 0.0;      // seconds
    double rangeEnd = 0.0;        // seconds, 0 = end of file
    float declickMs = 3.0f;
    int fixedCount = 16;
    int gridDiv = 8;              // note value: 4, 8, 16, 32
    double gridBpm = 0.0;         // 0 = the loop's tempo
};

struct Loop
{
    juce::String name;
    juce::String file;            // full path of the file it was loaded from; empty if not known
    SamplePtr source;             // empty slot when null
    SliceSettings slicing;
    double tempo = 120.0;
    int key = -1;                 // minor tonic 0..11 (0 = C), -1 unknown
    bool keyMajor = false;        // naming only: key stays the relative minor
    int pitch = 0;                // user semitones
    float gainDb = 0.0f;
    bool stretch = true, mute = false, solo = false;
    bool drum = false;            // sequence hits ring to the end of their slice instead of the cell's end
    std::vector<int> starts;     // slice starts in source samples
    int end = 0;                  // end of the sliced range
    uint64_t id = 0;              // changes whenever the audio changes

    // filled by the stretch worker; playback falls back to `source` while null
    SamplePtr processed;
    std::vector<int> pStarts;
    int pEnd = 0;
    double pBpm = 0.0;
    float pSemis = 0.0f;
    uint64_t pId = 0;

    bool loaded() const noexcept { return source != nullptr; }
};

struct SliceRef
{
    int loop = -1, slice = -1;
    bool valid() const noexcept { return loop >= 0 && slice >= 0; }
    bool operator== (const SliceRef& o) const noexcept { return loop == o.loop && slice == o.slice; }
    bool operator!= (const SliceRef& o) const noexcept { return ! (*this == o); }
};

// How far a cell may sound before or after its grid step. Only projects laid out "In order" by
// versions 0.5 to 0.8.1 hold such offsets; they still play as saved, nothing makes new ones.
constexpr float kMinCellOffset = -16.0f, kMaxCellOffset = 1.0f;
constexpr float kMaxSkipBeats = 1024.0f;
constexpr float kMaxSlideBeats = 1024.0f;   // either way

struct Cell
{
    int start = 0, length = 1;    // grid steps
    float offset = 0.0f;          // steps off the grid (kMinCellOffset..kMaxCellOffset), see above
    float skip = 0.0f;            // beats of the loop's own tempo: where in its slice the cell starts.
                                  // The second part of a cut cell plays on from the cut.
    float slide = 0.0f;           // beats of the loop's own tempo the slice's audio is moved by: the cell
                                  // plays the same length of audio from that much later (or earlier) in
                                  // the loop, across slice boundaries; kept inside the loop's audio.
    int pid = -1;                // index into Pattern::pids; -1 = empty (a locked gap)
    bool locked = false;
    float gate = 1.0f;            // 0..1 of the cell that sounds
    int repeats = 1;              // 1..8
    float fadeIn = 0.0f, fadeOut = 0.0f;   // fraction of a hit
    float curveIn = 0.0f, curveOut = 0.0f; // -1..1
    float gainDb = 0.0f;
    int pitch = 0;
    bool bus1 = false, bus2 = false;

    int endStep() const noexcept { return start + length; }
};

struct Pattern
{
    int bars = 1;
    int beatsPerBar = 4;
    int beatUnit = 4;             // 1, 2, 4, 8, 16
    int division = 16;            // grid step note value: 4, 8, 16, 32
    float swing = 0.0f;           // 0..1
    bool lengthLocked = false;    // randomise keeps `bars`
    int preset = -1;              // last applied preset, -1 = custom
    std::vector<Cell> cells;     // sorted by start, never overlapping
    std::vector<SliceRef> pids;   // abstract slice id -> concrete slice

    int stepsPerBar() const noexcept { return juce::jmax (1, beatsPerBar * division / juce::jmax (1, beatUnit)); }
    int totalSteps() const noexcept  { return juce::jmax (1, bars) * stepsPerBar(); }
    double ppqPerStep() const noexcept { return 4.0 / juce::jmax (1, division); }
};

enum class FxType { None = 0, Delay, Reverb, Dynamics, Distortion, Filter, Glitch, Grains, Shaper };

struct ShapePoint { float x = 0.0f, y = 1.0f; };

struct FxSlot
{
    FxType type = FxType::None;
    int mode = 0;
    bool on = true;
    std::array<float, kFxParams> p {};   // 0..1
    std::vector<ShapePoint> points;      // shaper only: drawn curve, sorted by x
};

struct FxChain
{
    std::array<FxSlot, kFxSlots> slots;
    float level = 1.0f;
};

// Values are saved in the project: append only. The menu order is guideAt() in Guide.h.
enum class GuideType { None = 0, Kick, House, DnB, Dubstep, Riddim, DubstepComplex, Trap, Metronome };

struct Guide
{
    GuideType type = GuideType::None;
    float volumeDb = 0.0f;
    float duck = 0.0f;            // 0..1, sidechain from the guide kick onto the sampler output
};

struct Project
{
    std::array<Loop, kMaxLoops> loops;
    Pattern pattern;
    std::array<SliceRef, kKeys> keyMap;
    std::array<FxChain, kChains> chains;
    Guide guide;
    int globalPitch = 0;

    int loadedCount() const noexcept
    {
        int n = 0;
        for (auto& l : loops) n += l.loaded() ? 1 : 0;
        return n;
    }
};

struct Macros
{
    float gate = 1.0f;            // strength of the per-cell gates
    float nudge = 0.0f;           // chance a step swaps slice: a neighbour, any slice past 0.75
    float chance = 1.0f;          // chance a step plays at all
    float tight = 0.0f;           // -1..0 fades out early, 0..1 fades in
    float rndPitch = 0.0f;        // 0..1 -> 0..2 octaves
    int scale = 0;
    bool bipolar = true;
    int notes = 0xfff;            // the Custom scale: one bit per semitone
    bool sequence = true;         // false (MIDI only): the step sequence stays silent, MIDI still plays
    float outGainDb = 0.0f;
};

struct Transport
{
    bool playing = false;
    double ppq = 0.0;
    double bpm = 120.0;
};
}
