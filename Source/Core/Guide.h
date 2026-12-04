#pragma once

#include "Types.h"

namespace cs
{
// Built-in reference drums, synthesised (no shipped audio). One 4/4 bar of 16 steps each; in other
// time signatures each bar starts the groove again, and the metronome follows the beats.
constexpr int kGuideTypes = 9;
enum { kDrumKick = 0, kDrumSnare, kDrumHat, kDrumAccent, kDrumClick, kDrums };   // last two: metronome

const char* guideName (GuideType);
GuideType guideAt (int menuIndex);     // 0..kGuideTypes-1, in menu order
// `step`: sixteenths since the start of the bar. `stepsPerBeat`: 4 for quarter-note beats, 2 for eighths.
bool guideHit (GuideType, int drum, int step, int stepsPerBeat = 4);
std::vector<float> synthDrum (int drum, double sampleRate);   // mono; allocates
}
