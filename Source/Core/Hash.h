#pragma once

#include <cstdint>

namespace cs
{
// Uniform 0..1 from integer coordinates (splitmix64). Every random choice on the audio thread
// comes from here, so playback and renders repeat exactly and never depend on the block size.
inline float hashUnit (int64_t a, int64_t b, int64_t c, uint64_t salt) noexcept
{
    uint64_t x = (uint64_t) a * 0x9E3779B97F4A7C15ull
                 + (uint64_t) b * 0xC2B2AE3D27D4EB4Full
                 + (uint64_t) c * 0x165667B19E3779F9ull
                 + salt * 0xD6E8FEB86659FD93ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    x ^= x >> 31;
    return (float) (x >> 40) * (1.0f / 16777216.0f);
}

inline float hashUnit (int64_t index, uint64_t salt) noexcept { return hashUnit (index, 0, 0, salt); }
}
