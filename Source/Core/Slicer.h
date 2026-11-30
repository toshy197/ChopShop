#pragma once

#include "Types.h"

namespace cs
{
enum class SliceMode { Transient = 0, Rms = 1, Grid = 2, Count = 3 };

struct SliceParams
{
    SliceMode mode = SliceMode::Transient;
    float sensitivity = 0.5f;   // Transient / Rms
    int amount = 16;            // Grid / Count

    bool operator== (const SliceParams& o) const noexcept
    {
        return mode == o.mode && amount == o.amount && std::abs (sensitivity - o.sensitivity) < 1.0e-6f;
    }
    bool operator!= (const SliceParams& o) const noexcept { return ! (*this == o); }
};

// Sorted slice start positions in samples. First entry is always 0.
std::vector<int> detectSlices (const juce::AudioBuffer<float>& audio, double sampleRate, const SliceParams& sp);

// Assumes the audio is a loop of 1..16 whole 4/4 bars; returns the tempo closest to 130 inside 70..180, else 120.
double estimateBpm (int numSamples, double sampleRate);
}
