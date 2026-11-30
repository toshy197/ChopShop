#pragma once

#include "Types.h"

namespace cs
{
// Offline time-stretch and pitch shift. Output length is round(input * lengthRatio).
// Returns nullptr when there is nothing to do (ratio 1 and 0 semitones) or the input is empty.
// Allocates and runs long: never call from the audio thread.
std::shared_ptr<Sample> stretchAndShift (const Sample& src, double lengthRatio, float semitones);
}
