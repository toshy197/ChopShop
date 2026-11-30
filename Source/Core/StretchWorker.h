#pragma once

#include "Project.h"
#include <juce_core/juce_core.h>

namespace cs
{
// Keeps every loop's `processed` buffer stretched to the host tempo and pitched to the master key.
class StretchWorker : private juce::Thread
{
public:
    explicit StretchWorker (SharedProject&);
    ~StretchWorker() override;

    void start();
    void stop();
    void setTempo (double bpm) noexcept { tempo.store (bpm); }

    // Brings every loop up to date on the calling thread. Not for a real-time thread.
    void update (double bpm);
    bool upToDate (double bpm) const;

private:
    struct Job
    {
        uint64_t loopId = 0, installedId = 0;
        std::vector<int> starts;
        int end = 0;
        double ratio = 0.0;
        float semis = 0.0f;
    };

    static Job wanted (const Project&, int slot, double bpm);
    bool matches (const Project&, int slot, const Job&) const;
    void run() override;

    SharedProject& shared;
    std::atomic<double> tempo { 120.0 };
    juce::CriticalSection busy;
    std::array<Job, kMaxLoops> done;
    int checkedVersion = -1;      // project version and tempo the last update saw
    double checkedBpm = 0.0;
};
}
