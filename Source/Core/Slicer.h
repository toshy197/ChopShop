#pragma once

#include "Types.h"

namespace cs
{
struct SliceResult
{
    std::vector<int> starts;   // sorted, first = range start
    int end = 0;               // range end
};

// `loopBpm` drives the min-gap note lengths and the grid when settings.gridBpm is 0.
SliceResult detectSlices (const juce::AudioBuffer<float>& audio, double sampleRate,
                          const SliceSettings& settings, double loopBpm);

// Assumes 1/2/4/8/16 bars of 4/4; the candidate closest to 130 inside 70..180, else 120.
double estimateBpm (int numSamples, double sampleRate);

// Krumhansl-Schmuckler on an FFT chromagram. Returns the tonic of the minor key (major keys are
// mapped to their relative minor), 0 = C. -1 for silence. `major` reports which of the two matched.
int detectKey (const juce::AudioBuffer<float>& audio, double sampleRate, bool* major = nullptr);

// Shortest signed distance in semitones, -6..+6. 0 if either key is unknown.
int semitonesBetween (int fromKey, int toKey);

// "A Min", or with `major` the relative major "C Maj".
juce::String keyName (int minorTonic, bool major = false);
}
