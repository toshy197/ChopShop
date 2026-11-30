#include "Guide.h"
#include <cmath>

namespace cs
{
namespace
{
//                                       kick                snare               hat
const char* const grooves[kGuideTypes][kDrums] {
    { "................", "................", "................" },   // None
    { "x...x...x...x...", "................", "................" },   // Kick
    { "x...x...x...x...", "....x.......x...", "..x...x...x...x." },   // House
    { "x.........x.....", "....x.......x...", "x.x.x.x.x.x.x.x." },   // Drum & Bass
    { "x..........x....", "........x.......", "x...x...x...x.x." },   // Dubstep (half time)
    { "x.....x...x.....", "....x..x....x..x", "xxxxxxxxxxxxxxxx" },   // Rhythm
};
}

const char* guideName (GuideType t)
{
    static const char* names[kGuideTypes] { "None", "Kick", "House", "Drum & Bass", "Dubstep", "Rhythm" };
    return names[juce::jlimit (0, kGuideTypes - 1, (int) t)];
}

bool guideHit (GuideType t, int drum, int step16)
{
    const int g = juce::jlimit (0, kGuideTypes - 1, (int) t);
    if (drum < 0 || drum >= kDrums) return false;
    return grooves[g][drum][((step16 % 16) + 16) % 16] == 'x';
}

std::vector<float> synthDrum (int drum, double sr)
{
    const double seconds = drum == kDrumKick ? 0.28 : drum == kDrumSnare ? 0.18 : 0.045;
    std::vector<float> out ((size_t) (seconds * sr), 0.f);
    juce::Random rng (100 + drum);
    double phase = 0.0;
    float last = 0.f;

    for (size_t i = 0; i < out.size(); ++i)
    {
        const double t = (double) i / sr;
        const float noise = rng.nextFloat() * 2.f - 1.f;
        double v = 0.0;
        if (drum == kDrumKick)
        {
            phase += (48.0 + 130.0 * std::exp (-t / 0.028)) / sr;
            v = 0.9 * std::sin (phase * juce::MathConstants<double>::twoPi) * std::exp (-t / 0.09);
        }
        else if (drum == kDrumSnare)
        {
            phase += 190.0 / sr;
            v = 0.35 * std::sin (phase * juce::MathConstants<double>::twoPi) * std::exp (-t / 0.05)
                + 0.4 * noise * std::exp (-t / 0.045);
        }
        else
        {
            v = 0.22 * (noise - last) * std::exp (-t / 0.012);   // differentiated noise: bright tick
        }
        last = noise;

        // short fades so the buffer never starts or ends with a step
        const double edge = 0.001 * sr;
        v *= juce::jmin (1.0, (double) i / (edge * 0.5), (double) (out.size() - 1 - i) / (edge * 4.0));
        out[i] = (float) v;
    }
    return out;
}
}
