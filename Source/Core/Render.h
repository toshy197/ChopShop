#pragma once

#include "Types.h"

namespace cs
{
// Offline bounce of the current pattern, FX tails included. Deterministic (fixed RNG seed).
juce::AudioBuffer<float> renderPattern (const Model& m, const EngineParams& p, double sampleRate,
                                        double bpm, int bars, double tailSeconds = 2.0);

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate);
}
