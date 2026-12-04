#include "AudioFiles.h"

namespace cs
{
juce::String audioFileWildcard() { return "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"; }

bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }

std::shared_ptr<Sample> readAudioFile (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (file));
    if (r == nullptr || r->sampleRate <= 0.0 || r->lengthInSamples < 2 * kMinSliceSamples
        || r->lengthInSamples > (juce::int64) (r->sampleRate * kMaxLoopSeconds))
        return nullptr;

    auto s = std::make_shared<Sample>();
    const int n = (int) r->lengthInSamples;
    s->sampleRate = r->sampleRate;
    s->audio.setSize (2, n);
    s->audio.clear();
    if (! r->read (&s->audio, 0, n, 0, true, true))
        return nullptr;
    if (r->numChannels < 2)
        s->audio.copyFrom (1, 0, s->audio, 0, 0, n);
    return s;
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate)
{
    file.deleteFile();
    auto stream = file.createOutputStream();
    if (stream == nullptr) return false;

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (stream.get(), sampleRate,
                                                                     (unsigned) audio.getNumChannels(), 32, {}, 0));   // 32 bits: float
    if (w == nullptr) return false;
    stream.release();   // the writer owns it now
    return w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}
}
