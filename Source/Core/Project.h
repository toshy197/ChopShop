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
    // Audio that only the undo steps still hold (replaced or removed loops) is kept up to this many
    // bytes; past it the oldest steps go.
    static constexpr size_t kUndoAudioBytes = (size_t) 512 << 20;

    explicit SharedProject (size_t undoAudioBytes = kUndoAudioBytes);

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
    // `file` is the path it came from. Returns false, changing nothing, for audio too short to slice.
    bool setLoop (int slot, const juce::String& name, SamplePtr audio, double tempo = 0.0, int key = -2,
                  bool keyMajor = false, const juce::String& file = {}, bool undoable = true);
    void removeLoop (int slot);
    void reslice (int slot, const SliceSettings&);
    void addMarker (int slot, int sample);
    void removeMarker (int slot, int index);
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
    void trimUndo();                  // drops the oldest steps past the audio limit; writer mutex held
    void encodedAudio (int slot, const Loop&, juce::MemoryBlock& flac, double& gain) const;

    mutable juce::CriticalSection writer;
    std::deque<Project> undoStack, redoStack;
    std::vector<SamplePtr> retired;
    uint64_t idCounter = 0;
    size_t undoAudioLimit;

    // Each slot's audio as saved, so a save does not encode a loop again until its audio changes
    struct Encoded { uint64_t id = 0; juce::MemoryBlock flac; double gain = 1.0; };
    mutable juce::CriticalSection encodedLock;
    mutable std::array<Encoded, kMaxLoops> encoded;
};

Project makeDefaultProject();

int masterKey (const Project&);                        // key of the first loaded loop, -1 if none
bool masterKeyIsMajor (const Project&);
float totalSemitones (const Project&, int slot);       // global + loop pitch + key matching

// FLAC 24-bit round trip used by the plugin state.
bool encodeFlac (const juce::AudioBuffer<float>& audio, double sampleRate, juce::MemoryBlock& out);
std::shared_ptr<Sample> decodeFlac (const juce::MemoryBlock& data);
}
