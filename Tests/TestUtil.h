#pragma once

#include "Core/Types.h"
#include <cmath>
#include <cstdio>

inline int failures = 0, checks = 0;

#define CHECK(cond, msg) do { ++checks; if (! (cond)) { ++failures; \
    std::printf ("FAIL  %s  (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

inline int testResult()
{
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

constexpr double kTestSr = 44100.0;
constexpr double kTwoPi = 6.283185307179586;

// `hits` decaying bursts spaced evenly over `seconds`, each with its own pitch.
inline std::shared_ptr<cs::Sample> makeHits (int hits = 8, double seconds = 2.0, double sr = kTestSr)
{
    auto s = std::make_shared<cs::Sample>();
    const int len = (int) (seconds * sr);
    s->audio.setSize (2, len);
    s->audio.clear();
    s->sampleRate = sr;
    juce::Random rng (7);
    const double spacing = seconds / hits;
    for (int h = 0; h < hits; ++h)
    {
        const int start = (int) (h * spacing * sr);
        const double f = 120.0 * (1.0 + 0.5 * h);
        for (int i = 0; i < (int) (spacing * 0.88 * sr) && start + i < len; ++i)
        {
            const double env = std::exp (-i / (0.05 * sr));
            const float v = (float) (env * (0.6 * std::sin (kTwoPi * f * i / sr)
                                            + 0.3 * (rng.nextFloat() * 2.f - 1.f)));
            s->audio.setSample (0, start + i, v);
            s->audio.setSample (1, start + i, v);
        }
    }
    return s;
}

// Steady chord made of the given MIDI notes.
inline std::shared_ptr<cs::Sample> makeChord (std::initializer_list<int> notes, double seconds = 3.0, double sr = kTestSr)
{
    auto s = std::make_shared<cs::Sample>();
    const int len = (int) (seconds * sr);
    s->audio.setSize (2, len);
    s->audio.clear();
    s->sampleRate = sr;
    for (int note : notes)
    {
        const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
        for (int i = 0; i < len; ++i)
        {
            const float v = (float) (0.2 * std::sin (kTwoPi * f * i / sr));
            s->audio.addSample (0, i, v);
            s->audio.addSample (1, i, v);
        }
    }
    return s;
}

inline float rmsOf (const juce::AudioBuffer<float>& b, int from, int len)
{
    double s = 0.0;
    int n = 0;
    for (int i = juce::jmax (0, from); i < from + len && i < b.getNumSamples(); ++i, ++n)
        s += (double) b.getSample (0, i) * b.getSample (0, i);
    return n > 0 ? (float) std::sqrt (s / n) : 0.f;
}
