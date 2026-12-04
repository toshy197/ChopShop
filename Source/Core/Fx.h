#pragma once

#include "Player.h"
#include "Types.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

namespace cs
{
constexpr int kFxTypes = 9;          // including None
constexpr int kMixParam = 7;         // every effect keeps dry / wet in the last knob
constexpr int kMaxShapePoints = 32;

enum class FxUnit { none, percent, bipolar, hz, ms, seconds, db, semis, division, ratio, toggle, bits };

struct FxParamInfo
{
    const char* name = nullptr;      // nullptr: knob unused
    float def = 0.5f;
    FxUnit unit = FxUnit::percent;
    float lo = 0.0f, hi = 1.0f;      // displayed range; hz is exponential between them
};

struct FxModeInfo
{
    const char* name = "";
    std::array<FxParamInfo, kFxParams> params;
};

const char* fxName (FxType);
int fxModeCount (FxType);
const FxModeInfo& fxInfo (FxType, int mode);
juce::String fxValueText (FxType, int mode, int param, float value);

// A slot with the default knobs. On a send bus delay and reverb start fully wet.
FxSlot defaultSlot (FxType, int mode = 0, bool onSendBus = false);

// Shaper curve of a preset mode (the last mode is "Custom" and uses FxSlot::points).
const std::vector<ShapePoint>& shaperPreset (int mode);

struct FxContext
{
    double bpm = 120.0;
    int64_t position = 0;            // sample index of the block start on the song timeline
    const HitList* hits = nullptr;   // slice starts in this block
};

class ImpulseResponses;

// One effect slot. All memory is allocated by prepare(); process() neither allocates nor locks.
class FxProcessor
{
public:
    FxProcessor();
    ~FxProcessor();

    // `seed` salts the slot's random choices (Glitch, Grains, delay hiss); the rack passes the slot's place.
    void prepare (double sampleRate, const ImpulseResponses&, int seed = 0);
    void reset();
    // Leaves the buffer untouched when the slot is empty or off.
    void process (const FxSlot&, float* left, float* right, int numSamples, const FxContext&);

private:
    struct State;
    std::unique_ptr<State> state;
};

// Synthesised impulse responses for the convolution modes, shared by all slots.
class ImpulseResponses
{
public:
    static constexpr int kCount = 6, kBlock = 256, kBins = kBlock + 1;

    void prepare (double sampleRate);

    int partitions (int ir) const noexcept       { return counts[(size_t) ir]; }
    int maxPartitions() const noexcept           { return maxCount; }
    // interleaved re / im, kBins complex values
    const float* spectrum (int ir, int channel, int partition) const noexcept
    {
        return data[(size_t) ir][(size_t) channel].data() + (size_t) partition * kBins * 2;
    }

private:
    std::array<std::array<std::vector<float>, 2>, kCount> data;
    std::array<int, kCount> counts {};
    int maxCount = 0;
};

// Three chains of four slots: send 1, send 2, master.
class FxRack
{
public:
    void prepare (double sampleRate);
    void reset();

    // Runs one chain in place. Returns false if it holds no active effect. A chain that has gone
    // quiet is skipped until sound arrives again.
    bool process (int chain, const FxChain&, float* left, float* right, int numSamples, const FxContext&);

private:
    ImpulseResponses irs;
    std::array<std::array<FxProcessor, kFxSlots>, kChains> slots;
    std::array<int64_t, kChains> quiet {};   // samples of silence going in and coming out
    int64_t sleepAfter = 0;
};
}
