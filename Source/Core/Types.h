#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <array>
#include <memory>
#include <vector>

namespace cs
{
constexpr int kMaxSlices = 64;
constexpr int kMaxSteps = 64;
constexpr int kRootNote = 36;   // C1 plays slice 1, C#1 slice 2, ...

struct Sample
{
    juce::AudioBuffer<float> audio;   // always 2 channels
    double sampleRate = 44100.0;
    juce::String name;
    double bpm = 120.0;               // estimated at load time

    int length() const noexcept { return audio.getNumSamples(); }
};

struct SliceInfo
{
    int start = 0;
    float pitch = 0.f;   // semitones
    int ratchet = 1;     // 1..4 hits per step
    bool fade = false;   // fade the slice out over its played length
    int bus = 0;         // 0 dry, 1 bus A, 2 bus B
};

struct Step
{
    int slice = -1;      // -1 = rest
    bool locked = false; // survives re-roll
};

struct Model
{
    std::shared_ptr<const Sample> sample;
    uint64_t sampleId = 0;
    std::vector<SliceInfo> slices;
    std::array<Step, kMaxSteps> steps {};

    int sliceEnd (int i) const noexcept
    {
        return i + 1 < (int) slices.size() ? slices[(size_t) i + 1].start
                                           : (sample ? sample->length() : 0);
    }
};

struct BusAParams
{
    int type = 0;            // 0 LP, 1 BP, 2 HP
    float cutoff = 20000.f;
    float res = 0.7f;
    float drive = 0.f;
    float level = 1.f;
};

struct BusBParams
{
    float timeMs = 300.f;
    float feedback = 0.4f;
    float delayMix = 0.3f;
    float reverbMix = 0.3f;
    float room = 0.6f;
    float level = 1.f;
};

struct EngineParams
{
    int numSteps = 16;
    float chance = 1.f;
    float nudge = 0.f;
    float randomPitch = 0.f;
    float tighten = 0.f;
    bool repitchToHost = false;
    double sourceBpm = 0.0;   // 0 = use the estimate stored in the sample
    bool gate = false;        // MIDI notes stop on note-off
    float gain = 1.f;
    BusAParams a;
    BusBParams b;
};

struct Transport
{
    bool playing = false;
    double ppq = 0.0;
    double bpm = 120.0;
    double endPpq = 1.0e300;  // steps at or beyond this position are not triggered (offline render)
};
}
