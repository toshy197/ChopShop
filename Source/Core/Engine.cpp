#include "Engine.h"
#include <cmath>

namespace cs
{
void Engine::prepare (double sampleRate)
{
    sr = sampleRate;
    player.prepare (sr);
    rack.prepare (sr);
    scratch.setSize (8, kChunk);
    duck.assign ((size_t) kChunk, 1.f);
    chunkMidi.ensureSize (65536);   // dense MIDI (CC streams) in a big host block, without growing here
    freePosition = 0;
}

void Engine::reset()
{
    player.reset();
    rack.reset();
    freePosition = 0;
}

void Engine::process (const Project& pr, const Macros& m, const Transport& t, const juce::MidiBuffer& midi,
                      float* left, float* right, int numSamples)
{
    // Positions follow the host's own tempo, whatever it is, so the chunks of a big block sit where
    // the player expects them. The effects hold their rates to 20..400 BPM themselves.
    const double bpm = t.bpm > 1.0 ? t.bpm : 120.0;
    const double pps = bpm / 60.0 / sr;

    for (int pos = 0; pos < numSamples; pos += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - pos);
        scratch.clear();

        const juce::MidiBuffer* events = &midi;
        if (numSamples > kChunk)
        {
            chunkMidi.clear();
            chunkMidi.addEvents (midi, pos, n, -pos);
            events = &chunkMidi;
        }

        auto ch = scratch.getArrayOfWritePointers();
        PlayerOutput out;
        for (int c = 0; c < 2; ++c)
        {
            out.dry[c] = ch[c];
            out.send1[c] = ch[2 + c];
            out.send2[c] = ch[4 + c];
            out.guide[c] = ch[6 + c];
        }
        out.duck = duck.data();

        Transport chunk = t;
        chunk.ppq = t.ppq + pos * pps;
        player.process (pr, m, chunk, *events, out, n);

        FxContext ctx;
        ctx.bpm = bpm;
        ctx.position = t.playing ? (int64_t) std::llround (chunk.ppq / pps) : freePosition;
        freePosition += n;

        // sends run in parallel and are mixed back at their chain level
        for (int bus = 0; bus < 2; ++bus)
        {
            float* l = ch[2 + 2 * bus];
            float* r = ch[3 + 2 * bus];
            ctx.hits = &player.hits (bus);
            if (rack.process (bus, pr.chains[(size_t) bus], l, r, n, ctx))
            {
                const float level = pr.chains[(size_t) bus].level;
                juce::FloatVectorOperations::addWithMultiply (ch[0], l, level, n);
                juce::FloatVectorOperations::addWithMultiply (ch[1], r, level, n);
            }
        }

        ctx.hits = &player.hits (2);
        rack.process (2, pr.chains[2], ch[0], ch[1], n, ctx);

        const float outGain = juce::Decibels::decibelsToGain (m.outGainDb, -60.f);
        const float master = pr.chains[2].level;
        for (int i = 0; i < n; ++i)
        {
            left[pos + i]  = (ch[0][i] * master * duck[(size_t) i] + ch[6][i]) * outGain;
            right[pos + i] = (ch[1][i] * master * duck[(size_t) i] + ch[7][i]) * outGain;
        }
    }
}

juce::AudioBuffer<float> renderMix (const Project& project, const Macros& macros, double sr, double bpm,
                                    int laps, double tailSeconds, double startPpq)
{
    Project pr = project;
    pr.guide.type = GuideType::None;
    bpm = juce::jlimit (20.0, 400.0, bpm);
    laps = juce::jlimit (1, 64, laps);
    startPpq = juce::jmax (0.0, startPpq);

    const double lapPpq = pr.pattern.totalSteps() * pr.pattern.ppqPerStep();
    const int body = juce::roundToInt (laps * lapPpq * 60.0 / bpm * sr);
    const int total = body + juce::roundToInt (juce::jmax (0.0, tailSeconds) * sr);

    juce::AudioBuffer<float> result (2, total);
    result.clear();
    auto engine = std::make_unique<Engine>();
    engine->prepare (sr);
    const juce::MidiBuffer noMidi;

    for (int pos = 0; pos < total;)
    {
        const int limit = pos < body ? body : total;   // never start another lap
        const int n = juce::jmin (Engine::kChunk, limit - pos);
        Transport t;
        t.playing = pos < body;
        t.bpm = bpm;
        t.ppq = startPpq + pos * bpm / 60.0 / sr;
        engine->process (pr, macros, t, noMidi, result.getWritePointer (0, pos), result.getWritePointer (1, pos), n);
        pos += n;
    }
    return result;
}
}
