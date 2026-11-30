#include "Render.h"
#include "Engine.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace cs
{
juce::AudioBuffer<float> renderPattern (const Model& m, const EngineParams& p, double sr,
                                        double bpm, int bars, double tailSeconds)
{
    constexpr int block = 512;
    bars = juce::jlimit (1, 16, bars);
    bpm = juce::jmax (20.0, bpm);

    const double bodySeconds = bars * 4.0 * 60.0 / bpm;
    const int total = (int) std::ceil ((bodySeconds + tailSeconds) * sr);
    juce::AudioBuffer<float> result (2, total);
    result.clear();

    Player player;
    player.prepare (sr, block);
    player.seed (1234);

    juce::MidiBuffer noMidi;
    Transport t;
    t.playing = true;
    t.bpm = bpm;
    t.ppq = 0.0;
    t.endPpq = bars * 4.0;

    for (int pos = 0; pos < total; pos += block)
    {
        const int len = juce::jmin (block, total - pos);
        juce::AudioBuffer<float> view (result.getArrayOfWritePointers(), 2, pos, len);
        player.process (view, noMidi, m, p, t);
        t.ppq += len * bpm / 60.0 / sr;
    }
    return result;
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double sr)
{
    file.deleteFile();
    auto stream = file.createOutputStream();
    if (stream == nullptr) return false;

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (stream.get(), sr, (unsigned) audio.getNumChannels(), 24, {}, 0));
    if (w == nullptr) return false;
    stream.release();   // the writer owns it now
    return w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}
}
