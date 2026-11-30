#pragma once

#include "Types.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace cs
{
constexpr double kMaxLoopSeconds = 120.0;

// wav, aiff, flac, ogg, mp3
juce::String audioFileWildcard();
bool isAudioFile (const juce::File&);

// Stereo copy of a file; nullptr if unreadable, too short or longer than kMaxLoopSeconds.
std::shared_ptr<Sample> readAudioFile (const juce::File&);

// 24-bit WAV
bool writeWav (const juce::File&, const juce::AudioBuffer<float>&, double sampleRate);
}
