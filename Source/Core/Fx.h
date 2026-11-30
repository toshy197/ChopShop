#pragma once

#include "Types.h"
#include <juce_dsp/juce_dsp.h>

namespace cs
{
// Bus A: resonant multimode filter into a tanh drive.
class BusA
{
public:
    void prepare (double sr, int maxBlock)
    {
        sampleRate = sr;
        juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };
        filter.prepare (spec);
        reset();
    }

    void reset() { filter.reset(); }

    void process (juce::AudioBuffer<float>& b, int n, const BusAParams& p)
    {
        using T = juce::dsp::StateVariableTPTFilterType;
        filter.setType (p.type == 0 ? T::lowpass : p.type == 1 ? T::bandpass : T::highpass);
        filter.setCutoffFrequency (juce::jlimit (20.f, (float) (sampleRate * 0.45), p.cutoff));
        filter.setResonance (juce::jmax (0.1f, p.res));

        juce::dsp::AudioBlock<float> block (b.getArrayOfWritePointers(), 2, (size_t) n);
        filter.process (juce::dsp::ProcessContextReplacing<float> (block));

        if (p.drive > 0.001f)
        {
            const float g = 1.f + p.drive * 9.f;
            const float norm = 1.f / std::tanh (g);
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* d = b.getWritePointer (ch);
                for (int i = 0; i < n; ++i) d[i] = std::tanh (g * d[i]) * norm;
            }
        }
        b.applyGain (0, n, p.level);
    }

private:
    juce::dsp::StateVariableTPTFilter<float> filter;
    double sampleRate = 44100.0;
};

// Bus B: stereo feedback delay (damped) into a reverb.
class BusB
{
public:
    void prepare (double sr, int maxBlock)
    {
        juce::ignoreUnused (maxBlock);
        sampleRate = sr;
        size = (int) (sr * 1.25) + 4;
        for (auto& l : line) l.assign ((size_t) size, 0.f);
        reverb.setSampleRate (sr);
        reset();
    }

    void reset()
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.f);
        writePos = 0;
        damp[0] = damp[1] = 0.f;
        reverb.reset();
    }

    void process (juce::AudioBuffer<float>& b, int n, const BusBParams& p)
    {
        const float delaySamples = juce::jlimit (1.f, (float) (size - 3), (float) (p.timeMs * 0.001 * sampleRate));
        const float fb = juce::jlimit (0.f, 0.95f, p.feedback);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = b.getWritePointer (ch);
            auto& buf = line[(size_t) ch];
            int wp = writePos;
            float lp = damp[ch];
            for (int i = 0; i < n; ++i)
            {
                float rp = (float) wp - delaySamples;
                if (rp < 0.f) rp += (float) size;
                const int i0 = (int) rp;
                const int i1 = i0 + 1 >= size ? 0 : i0 + 1;
                const float fr = rp - (float) i0;
                const float echo = buf[(size_t) i0] * (1.f - fr) + buf[(size_t) i1] * fr;

                lp += 0.5f * (echo - lp);
                const float x = d[i];
                buf[(size_t) wp] = x + lp * fb;
                d[i] = x + echo * p.delayMix;
                if (++wp >= size) wp = 0;
            }
            damp[ch] = lp;
            if (ch == 1) writePos = wp;
        }

        juce::Reverb::Parameters rp;
        rp.roomSize = p.room;
        rp.damping = 0.5f;
        rp.wetLevel = p.reverbMix;
        rp.dryLevel = 1.f - 0.5f * p.reverbMix;
        rp.width = 1.f;
        reverb.setParameters (rp);
        reverb.processStereo (b.getWritePointer (0), b.getWritePointer (1), n);

        b.applyGain (0, n, p.level);
    }

private:
    std::array<std::vector<float>, 2> line;
    int size = 0, writePos = 0;
    float damp[2] { 0.f, 0.f };
    double sampleRate = 44100.0;
    juce::Reverb reverb;
};
}
