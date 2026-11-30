#pragma once

#include "Types.h"

namespace cs
{
// Built-in reference drums, synthesised (no shipped audio). One bar of 16 steps each.
constexpr int kGuideTypes = 9;
enum { kDrumKick = 0, kDrumSnare, kDrumHat, kDrumAccent, kDrumClick, kDrums };   // last two: metronome

const char* guideName (GuideType);
GuideType guideAt (int menuIndex);     // 0..kGuideTypes-1, in menu order
bool guideHit (GuideType, int drum, int step16);
std::vector<float> synthDrum (int drum, double sampleRate);   // mono; allocates
}
