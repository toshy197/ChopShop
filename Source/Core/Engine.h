#pragma once

#include "Fx.h"
#include "Player.h"

namespace cs
{
// The whole signal path, shared by live playback and the offline bounce:
//   player -> dry + send 1 chain + send 2 chain -> master chain -> guide duck -> + guide -> out gain
class Engine
{
public:
    static constexpr int kChunk = 512;

    void prepare (double sampleRate);
    void reset();

    // Overwrites the two output channels. No allocation or locking; hold the project lock around it.
    void process (const Project&, const Macros&, const Transport&, const juce::MidiBuffer&,
                  float* left, float* right, int numSamples);

    Player player;

private:
    double sr = 44100.0;
    FxRack rack;
    juce::AudioBuffer<float> scratch;   // dry, send 1, send 2, guide: 8 channels
    std::vector<float> duck;
    juce::MidiBuffer chunkMidi;
    int64_t freePosition = 0;           // timeline for the effects while stopped
};

// Offline bounce of `laps` passes of the sequence with effects and a tail. No guide. It starts at
// `startPpq` on the song timeline: random choices are hashed by position, so a bounce from the lap
// the host is on renders what played there.
juce::AudioBuffer<float> renderMix (const Project&, const Macros&, double sampleRate, double bpm,
                                    int laps, double tailSeconds, double startPpq = 0.0);
}
