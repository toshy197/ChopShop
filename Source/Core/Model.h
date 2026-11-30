#pragma once

#include "Types.h"
#include "Slicer.h"
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <functional>

namespace cs
{
// Thread-safe holder for the editable state (sample, slices, pattern).
// Mutators run on the message thread. The audio thread try-locks `lock` and reads `model`.
class SharedModel
{
public:
    juce::CriticalSection lock;
    Model model;
    std::atomic<int> version { 0 };   // bumped on every change; the UI polls it

    void setSample (std::shared_ptr<const Sample> s, const SliceParams& sp);
    void reslice (const SliceParams& sp);   // resets per-slice edits, keeps step locks

    void moveSliceStart (int index, int newStart);
    void splitSlice (int index);
    void editSlice (int index, const std::function<void (SliceInfo&)>& fn);

    void setStep (int index, int slice);
    void toggleLock (int index);
    void reroll (int seed);           // randomises every unlocked step
    void originalOrder();             // unlocked step i plays slice i % n

    Model snapshot() const;

    juce::ValueTree toValueTree() const;
    bool fromValueTree (const juce::ValueTree& t);

private:
    uint64_t idCounter = 0;
};

// FLAC round-trip used by plugin state; exposed for tests.
bool encodeFlac (const juce::AudioBuffer<float>& audio, double sr, juce::MemoryBlock& out);
std::shared_ptr<Sample> decodeFlac (const juce::MemoryBlock& data);
}
