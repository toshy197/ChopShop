#pragma once

#include "Types.h"
#include "Fx.h"
#include <atomic>

namespace cs
{
// Voices + step sequencer + two FX buses. Owns no model data; it reads a Model each block.
class Player
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void seed (int64_t s) { rng.setSeed (s); }

    // Clears and fills `out`. `midi` is read, not modified.
    void process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi,
                  const Model& m, const EngineParams& p, const Transport& t);

    int currentStep() const noexcept { return step.load(); }

private:
    struct Voice
    {
        bool active = false, seqLane = false, releasing = false, fade = false;
        int note = -1, bus = 0, start = 0, end = 0, age = 0, maxLen = -1, relLeft = 0, relTotal = 1;
        const Sample* smp = nullptr;
        double pos = 0.0, rate = 1.0, totalOut = 1.0;
        float gain = 1.f;
        uint32_t order = 0;
    };

    struct Ev
    {
        int at = 0;
        int kind = 0;          // 0 sequencer hit, 1 note on, 2 note off
        int slice = 0, note = 0, maxLen = -1;
        float semis = 0.f, gain = 1.f;
        double rateMul = 1.0;
        uint32_t seq = 0;
    };

    static constexpr int kVoices = 32;
    static constexpr int kMaxEv = 2048;
    static constexpr int kMaxPending = 512;

    void allocScratch (int n);
    void killAll();
    void chokeSeq();
    void pushEv (std::array<Ev, kMaxEv>&, int& count, Ev e);
    void startVoice (const Model& m, int slice, float semis, double rateMul, float gain, int maxLen, bool seqLane, int note);
    void renderVoices (int s0, int s1);

    double sr = 44100.0;
    int scratchSize = 0;
    std::array<Voice, kVoices> voices;
    std::array<juce::AudioBuffer<float>, 3> bus;
    BusA busA;
    BusB busB;

    std::array<Ev, kMaxEv> ev;
    std::array<Ev, kMaxPending> pending;
    int numPending = 0;
    uint32_t seqCounter = 0, orderCounter = 0;
    uint64_t lastId = 0;
    bool wasPlaying = false;
    juce::Random rng { 1234 };
    std::atomic<int> step { -1 };
};
}
