#pragma once

#include "Guide.h"
#include "Types.h"
#include <atomic>

namespace cs
{
constexpr int kVoices = 28;

// Sample offsets of the slice hits in the last block, per effect chain (bus 1, bus 2, master).
// Effects use them to retrigger envelopes.
struct HitList
{
    static constexpr int kMax = 64;
    int count = 0;
    int at[kMax] {};

    void add (int offset) noexcept
    {
        if (count < kMax) at[count++] = offset;
    }
};

// Where a block is written. dry / send1 / send2 are added to; guide and duck are overwritten.
struct PlayerOutput
{
    float* dry[2] {};
    float* send1[2] {};
    float* send2[2] {};
    float* guide[2] {};
    float* duck = nullptr;        // per-sample gain for the sampler output, 1 = no ducking
};

// Voices, step sequencer, macros, MIDI and guide drums.
// process() neither allocates nor locks; the caller holds the project lock around it.
// Every random choice is a hash of (lap, cell, repeat), so a render repeats exactly and does not
// depend on the block size.
class Player
{
public:
    void prepare (double sampleRate);
    void reset();

    void process (const Project&, const Macros&, const Transport&, const juce::MidiBuffer&,
                  const PlayerOutput&, int numSamples);

    // From any thread: audition a slice (slice < 0 plays the whole loop), optionally with a cell's
    // pitch, gain, bus sends, place in the slice (Cell::skip) and moved audio (Cell::slide).
    // stopPreview() ends it.
    void preview (SliceRef ref, float semis = 0.0f, float gainDb = 0.0f, bool bus1 = false, bool bus2 = false,
                  float skipBeats = 0.0f, float slideBeats = 0.0f) noexcept;
    void stopPreview() noexcept;

    const HitList& hits (int chain) const noexcept { return hitLists[(size_t) chain]; }

    // For the UI
    float playheadStep() const noexcept { return playhead.load(); }   // -1 when stopped
    int playingLoop() const noexcept    { return lastLoop.load(); }
    int playingSlice() const noexcept   { return lastSlice.load(); }
    int activeVoices() const noexcept   { return voicesActive.load(); }
    int previewingLoop() const noexcept { return loopPreviewing.load(); }   // a whole loop being auditioned, or -1

private:
    enum class Lane { sequencer, midi, preview };

    struct Voice
    {
        bool active = false;
        Lane lane = Lane::sequencer;
        int note = -1, loop = 0, slice = -1;
        uint64_t audioId = 0;
        const Sample* sample = nullptr;   // revalidated against the project every block
        double pos = 0.0, end = 0.0, rate = 1.0;
        int age = 0, length = 0;          // output samples
        int declick = 1, fadeIn = 0, fadeOut = 0, release = -1, releaseTotal = 1;
        float shapeIn = 1.0f, shapeOut = 1.0f, gain = 1.0f;
        bool bus1 = false, bus2 = false;
        bool joins = false;               // runs on into the cut part that follows and fades out under it
        uint32_t order = 0;
    };

    enum class EventKind { sequencer, noteOn, noteOff, previewStart, previewStop, drum };

    struct Event
    {
        int at = 0, order = 0;
        EventKind kind = EventKind::sequencer;
        SliceRef ref;
        int note = 0, drum = 0, length = 0;
        float semis = 0.0f, gain = 1.0f;
        float skip = 0.0f;                 // beats into the slice, as Cell::skip
        float slide = 0.0f;                // beats the slice's audio is moved by, as Cell::slide
        bool bus1 = false, bus2 = false;   // previews only; sequencer hits read their cell
        bool joins = false;                // sequencer: the next cell plays on from where this one stops
        const Cell* cell = nullptr;
    };

    struct DrumVoice { int drum = 0, pos = -1; };

    static constexpr int kMaxEvents = 2048;
    static constexpr int kDrumVoices = 8;

    void push (Event);
    void scheduleSequencer (const Project&, const Macros&, double bpm, double from, double ppqPerSample, int n);
    void scheduleGuide (const Project&, double from, double ppqPerSample, int n);
    void start (const Project&, const Macros&, const Event&);
    Voice& freeVoice();
    void release (Voice&, int samples) noexcept;
    void render (const Project&, const PlayerOutput&, int from, int to);
    void renderGuide (const Project&, const PlayerOutput&, int from, int to);

    double sr = 44100.0;
    std::array<Voice, kVoices> voices;
    std::array<Event, kMaxEvents> events;
    int numEvents = 0;
    uint32_t orderCounter = 0;
    std::array<HitList, kChains> hitLists;

    bool wasPlaying = false;
    double expectedPpq = 0.0;

    std::array<std::vector<float>, kDrums> drums;
    std::array<DrumVoice, kDrumVoices> drumVoices;
    int nextDrumVoice = 0;
    float duckEnv = 0.0f, duckTarget = 0.0f;

    std::atomic<int> previewRequest { 0 };
    std::atomic<float> previewSemis { 0.0f }, previewGain { 1.0f }, previewSkip { 0.0f }, previewSlide { 0.0f };
    std::atomic<int> previewSends { 0 };   // bit 0: bus 1, bit 1: bus 2
    std::atomic<float> playhead { -1.0f };
    std::atomic<int> lastLoop { -1 }, lastSlice { -1 }, voicesActive { 0 }, loopPreviewing { -1 };
};


}
