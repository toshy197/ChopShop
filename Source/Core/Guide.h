#pragma once

#include "Types.h"

namespace cs
{
// Built-in reference drums, synthesised (no shipped audio). One bar of 16 steps each.
constexpr int kGuideTypes = 6;
enum { kDrumKick = 0, kDrumSnare, kDrumHat, kDrums };

const char* guideName (GuideType);
bool guideHit (GuideType, int drum, int step16);
std::vector<float> synthDrum (int drum, double sampleRate);   // mono; allocates
}
