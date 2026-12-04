#include "Library.h"
#include "AudioFiles.h"
#include "Slicer.h"
#include <algorithm>
#include <map>

namespace cs
{
namespace
{
constexpr int kMaxFiles = 5000;

juce::String stamp (const juce::File& f)
{
    return juce::String (f.getSize()) + "/" + juce::String (f.getLastModificationTime().toMilliseconds());
}
}

Library::Library (juce::File cacheFile) : juce::Thread ("Chopcorn library"), cache (std::move (cacheFile)) {}
Library::~Library() { stopThread (10000); }

bool Library::analyse (LibraryEntry& e)
{
    const auto s = readAudioFile (e.file);
    if (s == nullptr) return false;
    const int n = s->length();
    e.seconds = n / s->sampleRate;
    e.bpm = estimateBpm (n, s->sampleRate);
    e.key = detectKey (s->audio, s->sampleRate, &e.keyMajor);
    e.peaks.assign (kPeaks, 0.f);
    for (int i = 0; i < kPeaks; ++i)
    {
        const int a = (int) ((juce::int64) n * i / kPeaks), b = (int) ((juce::int64) n * (i + 1) / kPeaks);
        e.peaks[(size_t) i] = juce::jmin (1.f, s->audio.getMagnitude (a, juce::jmax (1, b - a)));
    }
    e.analysed = true;
    return true;
}

void Library::setFolder (const juce::File& f)
{
    {
        const juce::ScopedLock sl (lock);
        if (f == root) return;
        root = f;
    }
    rescan();
}

juce::File Library::folder() const
{
    const juce::ScopedLock sl (lock);
    return root;
}

void Library::rescan()
{
    stopThread (10000);
    const auto dir = folder();
    std::vector<LibraryEntry> found;

    if (dir.isDirectory())
        for (const auto& item : juce::RangedDirectoryIterator (dir, true, "*", juce::File::findFiles))
        {
            const auto f = item.getFile();
            if (! isAudioFile (f)) continue;
            LibraryEntry e;
            e.file = f;
            e.name = f.getFileNameWithoutExtension();
            const auto rel = f.getRelativePathFrom (dir).replaceCharacter ('\\', '/');
            e.category = rel.containsChar ('/') ? rel.upToFirstOccurrenceOf ("/", false, false) : juce::String ("Other");
            found.push_back (std::move (e));
            if ((int) found.size() >= kMaxFiles) break;
        }

    std::sort (found.begin(), found.end(), [] (const LibraryEntry& a, const LibraryEntry& b)
    {
        return a.name.compareNatural (b.name) < 0;
    });

    {
        const juce::ScopedLock sl (lock);
        items = std::move (found);
    }
    loadCache();
    ++version;
    analysing = true;
    startThread (juce::Thread::Priority::background);
}

void Library::run()
{
    int sinceSave = 0;
    for (size_t i = 0; ! threadShouldExit(); ++i)
    {
        LibraryEntry e;
        {
            const juce::ScopedLock sl (lock);
            if (i >= items.size()) break;
            e = items[i];
        }
        if (e.analysed || ! analyse (e)) continue;
        {
            const juce::ScopedLock sl (lock);
            if (i < items.size() && items[i].file == e.file) items[i] = std::move (e);
        }
        ++version;
        if (++sinceSave >= 50) { saveCache(); sinceSave = 0; }
    }
    if (sinceSave > 0) saveCache();
    analysing = false;
}

void Library::loadCache()
{
    if (cache == juce::File() || ! cache.existsAsFile()) return;
    const auto xml = juce::parseXML (cache);
    if (xml == nullptr) return;

    std::map<juce::String, const juce::XmlElement*> known;
    for (auto* x : xml->getChildIterator())
        known[x->getStringAttribute ("path")] = x;

    const juce::ScopedLock sl (lock);
    for (auto& e : items)
    {
        const auto it = known.find (e.file.getFullPathName());
        if (it == known.end() || it->second->getStringAttribute ("stamp") != stamp (e.file)) continue;
        const auto& x = *it->second;
        e.bpm = x.getDoubleAttribute ("bpm");
        e.seconds = x.getDoubleAttribute ("seconds");
        e.key = x.getIntAttribute ("key", -1);
        e.keyMajor = x.getBoolAttribute ("major");
        e.peaks.clear();
        for (auto& t : juce::StringArray::fromTokens (x.getStringAttribute ("peaks"), ",", ""))
            e.peaks.push_back (t.getFloatValue());
        e.analysed = (int) e.peaks.size() == kPeaks;
    }
}

void Library::saveCache() const
{
    if (cache == juce::File()) return;
    juce::XmlElement xml ("LIBRARY");
    {
        const juce::ScopedLock sl (lock);
        for (auto& e : items)
        {
            if (! e.analysed) continue;
            auto* x = xml.createNewChildElement ("F");
            x->setAttribute ("path", e.file.getFullPathName());
            x->setAttribute ("stamp", stamp (e.file));
            x->setAttribute ("bpm", e.bpm);
            x->setAttribute ("seconds", e.seconds);
            x->setAttribute ("key", e.key);
            x->setAttribute ("major", e.keyMajor);
            juce::StringArray p;
            for (float v : e.peaks) p.add (juce::String (v, 3));
            x->setAttribute ("peaks", p.joinIntoString (","));
        }
    }
    cache.getParentDirectory().createDirectory();
    xml.writeTo (cache);
}

std::vector<LibraryEntry> Library::entries (const juce::String& category, const juce::String& search) const
{
    const juce::ScopedLock sl (lock);
    std::vector<LibraryEntry> out;
    for (auto& e : items)
        if ((category.isEmpty() || e.category == category) && (search.isEmpty() || e.name.containsIgnoreCase (search)))
            out.push_back (e);
    return out;
}

juce::StringArray Library::categories() const
{
    const juce::ScopedLock sl (lock);
    juce::StringArray c;
    for (auto& e : items) c.addIfNotAlreadyThere (e.category);
    c.sortNatural();
    return c;
}

juce::Array<int> Library::countsOf (const juce::StringArray& wanted) const
{
    juce::Array<int> counts;
    counts.insertMultiple (0, 0, wanted.size());
    const juce::ScopedLock sl (lock);
    for (auto& e : items)
        if (const int i = wanted.indexOf (e.category); i >= 0)
            counts.set (i, counts[i] + 1);
    return counts;
}

int Library::size() const
{
    const juce::ScopedLock sl (lock);
    return (int) items.size();
}

juce::File Library::randomFile (juce::Random& rng, const juce::Array<juce::File>& avoid) const
{
    const juce::ScopedLock sl (lock);
    std::vector<const LibraryEntry*> pool;
    for (auto& e : items)
        if (! avoid.contains (e.file)) pool.push_back (&e);
    return pool.empty() ? juce::File() : pool[(size_t) rng.nextInt ((int) pool.size())]->file;
}

bool Library::find (const juce::File& f, LibraryEntry& out) const
{
    const juce::ScopedLock sl (lock);
    for (auto& e : items)
        if (e.file == f) { out = e; return true; }
    return false;
}

bool Library::waitUntilAnalysed (int timeoutMs) const
{
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (analysing.load())
    {
        if (juce::Time::getMillisecondCounter() > until) return false;
        juce::Thread::sleep (10);
    }
    return true;
}
}
