#pragma once

#include "Types.h"
#include <juce_core/juce_core.h>

namespace cs
{
struct LibraryEntry
{
    juce::File file;
    juce::String name, category;     // category = first folder under the root, "Other" at the top
    double bpm = 0.0, seconds = 0.0;
    int key = -1;
    bool keyMajor = false;
    std::vector<float> peaks;        // thumbnail, 0..1
    bool analysed = false;
};

// A user-chosen folder of loops. Nothing is shipped with the plugin.
// Listing is immediate; tempo, key and thumbnails are filled in on a background thread and cached.
class Library : private juce::Thread
{
public:
    static constexpr int kPeaks = 120;

    // `cacheFile` may be invalid to disable caching.
    explicit Library (juce::File cacheFile = {});
    ~Library() override;

    void setFolder (const juce::File&);
    juce::File folder() const;
    void rescan();

    std::vector<LibraryEntry> entries (const juce::String& category = {}, const juce::String& search = {}) const;
    juce::StringArray categories() const;
    juce::Array<int> countsOf (const juce::StringArray& categories) const;
    int size() const;
    // A random entry that is none of `avoid`; an invalid File if the library is too small.
    juce::File randomFile (juce::Random&, const juce::Array<juce::File>& avoid) const;
    bool find (const juce::File&, LibraryEntry& out) const;

    bool waitUntilAnalysed (int timeoutMs) const;
    std::atomic<int> version { 0 };

    static bool analyse (LibraryEntry&);   // reads the file; false if unreadable

private:
    void run() override;
    void loadCache();
    void saveCache() const;

    juce::File cache, root;
    mutable juce::CriticalSection lock;
    std::vector<LibraryEntry> items;
    std::atomic<bool> analysing { false };
};
}
