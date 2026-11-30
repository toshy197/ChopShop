// Slicing, tempo, key and stretch tests. Headless.
#include "TestUtil.h"
#include "Core/Slicer.h"
#include "Core/Stretch.h"

using namespace cs;

static bool wellFormed (const SliceResult& r)
{
    if (r.starts.empty() || (int) r.starts.size() > kMaxSlices) return false;
    for (size_t i = 0; i < r.starts.size(); ++i)
    {
        const int next = i + 1 < r.starts.size() ? r.starts[i + 1] : r.end;
        if (next - r.starts[i] < kMinSliceSamples) return false;
    }
    return true;
}

static bool onHits (const SliceResult& r, int hits, int spacing)
{
    if ((int) r.starts.size() != hits) return false;
    for (int i = 0; i < hits; ++i)
        if (std::abs (r.starts[(size_t) i] - i * spacing) > 600) return false;
    return true;
}

static void testSlicing()
{
    auto loop = makeHits();                    // 8 hits, 0.25 s apart (1/8 notes at 120 bpm)
    const int len = loop->length(), spacing = len / 8;
    auto run = [&] (SliceSettings s) { return detectSlices (loop->audio, loop->sampleRate, s, 120.0); };

    SliceSettings s;
    auto r = run (s);
    CHECK (wellFormed (r), "transient: well formed");
    CHECK (onHits (r, 8, spacing), "transient: one slice per hit");
    CHECK (r.end == len, "transient: ends at file end");

    s.minGap = 4;                              // 1/4 note: every second hit
    r = run (s);
    CHECK (wellFormed (r) && (int) r.starts.size() == 4, "transient: 1/4 min gap halves the hits");
    s.minGap = 3;
    CHECK ((int) run (s).starts.size() == 8, "transient: 1/8 min gap keeps all hits");

    s = {};
    s.mode = SliceMode::Rms;
    r = run (s);
    CHECK (wellFormed (r) && onHits (r, 8, spacing), "rms: one slice per hit");

    s = {};
    s.mode = SliceMode::Fixed;
    s.fixedCount = 16;
    r = run (s);
    CHECK (wellFormed (r) && r.starts.size() == 16 && r.starts[8] == len / 2, "fixed: 16 equal slices");
    s.fixedCount = 100000;
    CHECK (wellFormed (run (s)), "fixed: huge count is clamped");

    s = {};
    s.mode = SliceMode::Grid;
    s.gridDiv = 16;
    r = run (s);
    CHECK (wellFormed (r) && r.starts.size() == 16, "grid: 1/16 at 120 bpm over 2 s");
    s.gridBpm = 240.0;
    CHECK (run (s).starts.size() == 32, "grid: bpm override");

    s = {};
    s.mode = SliceMode::OneShot;
    CHECK (run (s).starts.size() == 1, "one shot");

    s = {};
    s.mode = SliceMode::Fixed;
    s.fixedCount = 4;
    s.rangeStart = 0.5;
    s.rangeEnd = 1.5;
    r = run (s);
    CHECK (r.starts.front() == (int) (0.5 * kTestSr) && r.end == (int) (1.5 * kTestSr), "range: bounds");
    CHECK (r.starts.size() == 4 && wellFormed (r), "range: slices inside");
    s.rangeStart = 99.0;
    CHECK (wellFormed (run (s)), "range: out of file is clamped");

    auto lng = makeHits (500, 60.0);
    s = {};
    s.mode = SliceMode::Grid;
    s.gridDiv = 32;
    r = detectSlices (lng->audio, lng->sampleRate, s, 150.0);
    CHECK ((int) r.starts.size() == kMaxSlices, "cap at 288 slices");

    juce::AudioBuffer<float> silence (2, 44100);
    silence.clear();
    CHECK (detectSlices (silence, kTestSr, {}, 120.0).starts.size() == 1, "silence: single slice");
    juce::AudioBuffer<float> tiny (2, 10);
    tiny.clear();
    CHECK (detectSlices (tiny, kTestSr, {}, 120.0).starts.size() == 1, "tiny buffer: single slice");
}

static void testTempoAndKey()
{
    CHECK (std::abs (estimateBpm ((int) (2.0 * kTestSr), kTestSr) - 120.0) < 0.01, "bpm: 1 bar of 120");
    CHECK (std::abs (estimateBpm ((int) (240.0 * 4 / 140.0 * kTestSr), kTestSr) - 140.0) < 0.05, "bpm: 4 bars of 140");
    CHECK (estimateBpm (0, kTestSr) == 120.0, "bpm: empty falls back");

    // C=0 ... A=9
    auto aMin = makeChord ({ 57, 60, 64, 69 });
    CHECK (detectKey (aMin->audio, aMin->sampleRate) == 9, "key: A minor triad");
    auto cMaj = makeChord ({ 60, 64, 67, 72 });
    CHECK (detectKey (cMaj->audio, cMaj->sampleRate) == 9, "key: C major maps to A minor");
    bool major = false;
    detectKey (cMaj->audio, cMaj->sampleRate, &major);
    CHECK (major, "key: C major is reported as major");
    detectKey (aMin->audio, aMin->sampleRate, &major);
    CHECK (! major, "key: A minor is reported as minor");
    CHECK (keyName (9) == "A Min" && keyName (9, true) == "C Maj" && keyName (-1, true) == "-", "key: names");
    auto eMin = makeChord ({ 52, 55, 59, 64 });
    CHECK (detectKey (eMin->audio, eMin->sampleRate) == 4, "key: E minor triad");

    juce::AudioBuffer<float> silence (2, 44100);
    silence.clear();
    CHECK (detectKey (silence, kTestSr) == -1, "key: silence is unknown");

    CHECK (semitonesBetween (2, 5) == 3, "shift: D to F is +3");
    CHECK (semitonesBetween (11, 1) == 2, "shift: wraps upward");
    CHECK (semitonesBetween (1, 11) == -2, "shift: wraps downward");
    CHECK (semitonesBetween (-1, 5) == 0, "shift: unknown key");
}

static int firstAbove (const juce::AudioBuffer<float>& b, float level)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > level) return i;
    return -1;
}

static void testStretch()
{
    auto loop = makeHits();
    CHECK (stretchAndShift (*loop, 1.0, 0.f) == nullptr, "stretch: neutral returns null");

    for (double ratio : { 0.75, 1.25, 2.0 })
    {
        auto out = stretchAndShift (*loop, ratio, 0.f);
        CHECK (out != nullptr && out->length() == juce::roundToInt (loop->length() * ratio), "stretch: length");
        if (out == nullptr) continue;
        const int onset = firstAbove (out->audio, 0.1f);
        CHECK (onset >= 0 && onset < (int) (0.03 * kTestSr), "stretch: first transient stays at the start");
        // fifth hit should land near 4/8 of the new length
        const int at = out->length() / 2;
        CHECK (rmsOf (out->audio, at, 1500) > 3.f * rmsOf (out->audio, at - 2500, 1500),
               "stretch: later transient stays in time");
    }

    auto tone = makeChord ({ 69 }, 1.0);
    auto up = stretchAndShift (*tone, 1.0, 12.f);
    CHECK (up != nullptr && up->length() == tone->length(), "pitch: length unchanged");
    if (up != nullptr)
    {
        int crossings = 0;
        const int a = up->length() / 4, b = a + (int) (0.5 * kTestSr);
        for (int i = a + 1; i < b; ++i)
            if (up->audio.getSample (0, i - 1) < 0.f && up->audio.getSample (0, i) >= 0.f) ++crossings;
        CHECK (std::abs (crossings * 2 - 880) < 20, "pitch: +12 st doubles the frequency");
    }

    // Timing: every hit must start where its slice marker will be (source position x ratio).
    for (const auto& [ratio, semis] : std::initializer_list<std::pair<double, float>> {
             { 0.75, 0.f }, { 0.95, 0.f }, { 1.002, 0.f }, { 1.05, 0.f }, { 1.25, 0.f }, { 1.0, 3.f }, { 1.05, -2.f } })
    {
        auto out = stretchAndShift (*loop, ratio, semis);
        if (out == nullptr) continue;
        double worst = 0.0, sum = 0.0;
        for (int h = 1; h < 8; ++h)
        {
            const int expected = juce::roundToInt (h * loop->length() / 8 * ratio);
            const int from = expected - (int) (0.05 * kTestSr);
            float peak = 0.f;
            for (int i = from; i < expected + (int) (0.05 * kTestSr); ++i)
                peak = juce::jmax (peak, std::abs (out->audio.getSample (0, i)));
            int onset = from;
            while (std::abs (out->audio.getSample (0, onset)) < 0.25f * peak) ++onset;
            const double ms = (onset - expected) * 1000.0 / kTestSr;
            worst = juce::jmax (worst, std::abs (ms));
            sum += ms;
        }
        std::printf ("stretch timing ratio %.3f, %+.0f st: mean %+.2f ms, worst %.2f ms\n", ratio, semis, sum / 7.0, worst);
        CHECK (worst < 3.0, "stretch: hits land on their slice markers");
    }

    auto a = stretchAndShift (*loop, 1.1, 2.f), b = stretchAndShift (*loop, 1.1, 2.f);
    bool same = a != nullptr && b != nullptr && a->length() == b->length();
    for (int i = 0; same && i < a->length(); ++i)
        same = a->audio.getSample (0, i) == b->audio.getSample (0, i);
    CHECK (same, "stretch: deterministic");
}

int main()
{
    testSlicing();
    testTempoAndKey();
    testStretch();
    return testResult();
}
