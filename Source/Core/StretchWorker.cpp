#include "StretchWorker.h"
#include "Stretch.h"
#include <cmath>

namespace cs
{
StretchWorker::StretchWorker (SharedProject& s) : juce::Thread ("Chopcorn stretch"), shared (s) {}
StretchWorker::~StretchWorker() { stop(); }

void StretchWorker::start() { startThread (juce::Thread::Priority::low); }
void StretchWorker::stop()  { stopThread (20000); }

StretchWorker::Job StretchWorker::wanted (const Project& p, int slot, double bpm)
{
    Job j;
    const auto& l = p.loops[(size_t) slot];
    if (! l.loaded()) return j;
    j.loopId = l.id;
    j.starts = l.starts;
    j.end = l.end;
    j.ratio = l.stretch && bpm > 1.0 ? juce::jlimit (0.25, 4.0, l.tempo / bpm) : 1.0;
    j.semis = totalSemitones (p, slot);
    return j;
}

bool StretchWorker::matches (const Project& p, int slot, const Job& j) const
{
    const auto& d = done[(size_t) slot];
    const auto& l = p.loops[(size_t) slot];
    return d.loopId == j.loopId && l.pId != 0 && l.pId == d.installedId && d.starts == j.starts && d.end == j.end
           && std::abs (d.ratio - j.ratio) < 1.0e-4 && std::abs (d.semis - j.semis) < 0.01f;
}

bool StretchWorker::upToDate (double bpm) const
{
    const juce::ScopedLock sl (busy);
    const auto p = shared.snapshot();
    for (int i = 0; i < kMaxLoops; ++i)
        if (p.loops[(size_t) i].loaded() && ! matches (p, i, wanted (p, i, bpm)))
            return false;
    return true;
}

void StretchWorker::update (double bpm)
{
    const juce::ScopedLock sl (busy);
    for (int i = 0; i < kMaxLoops; ++i)
    {
        const auto p = shared.snapshot();
        const auto& l = p.loops[(size_t) i];
        if (! l.loaded()) continue;
        auto j = wanted (p, i, bpm);
        if (matches (p, i, j)) continue;

        std::shared_ptr<Sample> out = stretchAndShift (*l.source, j.ratio, j.semis);
        std::vector<int> starts;
        int end = j.end;
        if (out != nullptr)
        {
            const double scale = juce::jlimit (0.25, 4.0, j.ratio);
            for (int s : j.starts)
                starts.push_back (juce::jmin (out->length() - 1, juce::roundToInt (s * scale)));
            end = juce::jmin (out->length(), juce::roundToInt (j.end * scale));
        }
        else
            starts = j.starts;   // neutral: play the source

        shared.installProcessed (i, j.loopId, out, std::move (starts), end, bpm, j.semis);
        j.installedId = shared.snapshot().loops[(size_t) i].pId;
        done[(size_t) i] = std::move (j);
    }
}

void StretchWorker::run()
{
    double last = 0.0;
    int stable = 0;
    while (! threadShouldExit())
    {
        // wait for the tempo to settle so a tempo ramp doesn't restretch on every step
        const double bpm = tempo.load();
        stable = std::abs (bpm - last) < 0.01 ? stable + 1 : 0;
        last = bpm;
        const int version = shared.version.load();
        if (stable >= 3 && (version != checkedVersion || bpm != checkedBpm))
        {
            update (bpm);           // its own installs bump the version: one more pass confirms
            checkedVersion = version;
            checkedBpm = bpm;
        }
        shared.collectGarbage();
        wait (60);
    }
}
}
