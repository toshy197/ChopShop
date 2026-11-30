#pragma once

#include "Types.h"
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <deque>
#include <functional>

namespace cs
{
// Thread-safe owner of the Project.
//
// `lock` guards `project` against the audio thread, which only ever try-locks it and reads.
// Writers (message thread and stretch worker) serialise on a second mutex, prepare a copy and
// swap it in, so `lock` is held for a swap only. snapshot() copies under that second mutex and
// never touches `lock`.
class SharedProject
{
public:
    static constexpr int kUndoDepth = 60;

    SharedProject();

    juce::CriticalSection lock;
    Project project;
    std::atomic<int> version { 0 };   // bumped on every change; the UI and worker poll it

    Project snapshot() const;

    // All edits go through here. `undoable` records the state before the edit.
    void edit (const std::function<void (Project&)>& fn, bool undoable = true);
    void pushUndo();                  // before a drag made of many non-undoable edits
    bool undo();
    bool redo();
    bool canUndo() const;
    bool canRedo() const;

    // Loads or replaces a loop. tempo <= 0 and key < -1 mean "detect". The first loop also gets
    // a random sequence and a default keyboard map; replacing keeps the sequence and effects.
    void setLoop (int slot, const juce::String& name, SamplePtr audio, double tempo = 0.0, int key = -2,
                  bool keyMajor = false);
    void removeLoop (int slot);
    void reslice (int slot, const SliceSettings&);
    void addMarker (int slot, int sample);
    void removeMarker (int slot, int index);
    // Cuts the slice of `cell` at `sample` (a new marker) and the cell in two at the step where
    // that point sounds; the second part plays the new slice with an offset, so playback is unchanged.
    // False (nothing done) for a locked or repeated cell, one shorter than two steps, or a cut too
    // close to an end of the slice.
    bool splitCell (int cell, int sample);
    // Moves where slice `index` starts, kept at least kMinSliceSamples from its neighbours.
    void moveMarker (int slot, int index, int sample);
    void clearAll();

    // Result of the stretch worker. Ignored if the loop has changed since. Not undoable.
    void installProcessed (int slot, uint64_t loopId, SamplePtr processed, std::vector<int> starts,
                           int end, double bpm, float semis);

    // Drops buffers nothing else refers to any more, so they are never freed on the audio thread.
    // Call from the message thread now and then.
    void collectGarbage();

    juce::ValueTree toValueTree() const;
    bool fromValueTree (const juce::ValueTree&);

private:
    void commit (Project&& next);     // writer mutex must be held
    Project stripped() const;         // current state without worker buffers
    void restore (Project&& next);

    mutable juce::CriticalSection writer;
    std::deque<Project> undoStack, redoStack;
    std::vector<SamplePtr> retired;
    uint64_t idCounter = 0;
};

Project makeDefaultProject();

int masterKey (const Project&);                        // key of the first loaded loop, -1 if none
bool masterKeyIsMajor (const Project&);
float totalSemitones (const Project&, int slot);       // global + loop pitch + key matching

// FLAC 24-bit round trip used by the plugin state.
bool encodeFlac (const juce::AudioBuffer<float>& audio, double sampleRate, juce::MemoryBlock& out);
std::shared_ptr<Sample> decodeFlac (const juce::MemoryBlock& data);
}
