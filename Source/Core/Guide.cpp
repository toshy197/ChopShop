#include "Guide.h"
#include <cmath>

namespace cs
{
namespace
{
// Rows follow the GuideType values.   kick                snare               hat                 accent              click
const char* const grooves[kGuideTypes][kDrums] {
    { "................", "................", "................", "................", "................" },   // None
    { "x...x...x...x...", "................", "................", "................", "................" },   // Kick
    { "x...x...x...x...", "....x.......x...", "..x...x...x...x.", "................", "................" },   // House
    { "x.........x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "................", "................" },   // Drum & Bass
    { "x..........x....", "........x.......", "x...x...x...x.x.", "................", "................" },   // Dubstep Simple (half time)
    { "x......x..x.....", "........x.......", "x.x.x.x.x.x.x.x.", "................", "................" },   // Riddim
    { "x......x..x..x..", "........x......x", "xxx.x.xxx.x.xxxx", "................", "................" },   // Dubstep Complex
    { "x.....x...x..x..", "........x.......", "xxxxxxxxxxxxxxxx", "................", "................" },   // Trap
    { "................", "................", "................", "x...............", "....x...x...x..." },   // Metronome (4/4; see guideHit)
};
}

GuideType guideAt (int menuIndex)
{
    static constexpr GuideType order[kGuideTypes] {
        GuideType::None, GuideType::Kick, GuideType::House, GuideType::DnB, GuideType::Dubstep,
        GuideType::DubstepComplex, GuideType::Riddim, GuideType::Trap, GuideType::Metronome };
    return order[juce::jlimit (0, kGuideTypes - 1, menuIndex)];
}

const char* guideName (GuideType t)
{
    static const char* names[kGuideTypes] { "None", "Kick", "House", "Drum & Bass", "Dubstep Simple", "Riddim",
                                             "Dubstep Complex", "Trap", "Metronome" };
    return names[juce::jlimit (0, kGuideTypes - 1, (int) t)];
}

bool guideHit (GuideType t, int drum, int step, int stepsPerBeat)
{
    const int g = juce::jlimit (0, kGuideTypes - 1, (int) t);
    if (drum < 0 || drum >= kDrums || step < 0) return false;
    if (t == GuideType::Metronome)   // the accent on the bar, a click on each other beat
        return drum == kDrumAccent ? step == 0
                                   : drum == kDrumClick && step > 0 && step % juce::jmax (1, stepsPerBeat) == 0;
    return grooves[g][drum][step % 16] == 'x';
}

std::vector<float> synthDrum (int drum, double sr)
{
    const double seconds = drum == kDrumKick ? 0.28 : drum == kDrumSnare ? 0.18 : drum == kDrumHat ? 0.045 : 0.04;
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
        else if (drum == kDrumHat)
        {
            v = 0.22 * (noise - last) * std::exp (-t / 0.012);   // differentiated noise: bright tick
        }
        else                                                     // metronome beep, higher on the downbeat
        {
            phase += (drum == kDrumAccent ? 1600.0 : 1000.0) / sr;
            v = 0.45 * std::sin (phase * juce::MathConstants<double>::twoPi) * std::exp (-t / 0.012);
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
