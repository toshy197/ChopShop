#include "Fx.h"
#include "Hash.h"
#include <algorithm>
#include <cmath>

namespace cs
{
namespace
{
constexpr double kBufferSeconds = 4.0;
constexpr float kTwoPiF = 6.2831853f;
constexpr double kTwoPi = 6.283185307179586;
constexpr double kDivisionBeats[] { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75,
                                    1.0, 1.5, 2.0, 4.0 };

double divisionBeats (float v) noexcept { return kDivisionBeats[juce::jlimit (0, 11, juce::roundToInt (v * 11.f))]; }
float lin (float v, float lo, float hi) noexcept { return lo + (hi - lo) * v; }
float expo (float v, float lo, float hi) noexcept { return lo * std::pow (hi / lo, v); }
float dbGain (float db) noexcept { return std::pow (10.f, db / 20.f); }

bool isSilent (const float* l, const float* r, int n) noexcept
{
    constexpr float kSilence = 1.0e-6f;   // -120 dB
    for (int i = 0; i < n; ++i)
        if (std::abs (l[i]) > kSilence || std::abs (r[i]) > kSilence) return false;
    return true;
}

// one-pole coefficient for a time constant in seconds
float smoothCoef (double seconds, double sr) noexcept
{
    return seconds <= 0.0 ? 1.f : (float) (1.0 - std::exp (-1.0 / (seconds * sr)));
}

float lowpassCoef (float hz, double sr) noexcept
{
    return 1.f - std::exp (-kTwoPiF * juce::jmin (hz, (float) (sr * 0.45)) / (float) sr);
}

// Stereo ring buffer addressed by an ever-increasing write position.
struct Ring
{
    std::vector<float> data[2];
    int size = 0, write = 0;

    void prepare (int samples)
    {
        size = samples;
        for (auto& d : data) d.assign ((size_t) samples, 0.f);
        write = 0;
    }
    void clear()
    {
        for (auto& d : data) std::fill (d.begin(), d.end(), 0.f);
        write = 0;
    }
    void push (float l, float r) noexcept
    {
        data[0][(size_t) write] = l;
        data[1][(size_t) write] = r;
        if (++write >= size) write = 0;
    }
    // `delay` samples behind the write position, linearly interpolated
    float read (int channel, double delay) const noexcept
    {
        double p = (double) write - juce::jlimit (1.0, (double) size - 2.0, delay);
        if (p < 0.0) p += size;
        const int i = (int) p;
        const float f = (float) (p - i);
        const auto& d = data[channel];
        return d[(size_t) i] * (1.f - f) + d[(size_t) (i + 1 >= size ? 0 : i + 1)] * f;
    }
};

// Delay-line pitch shifter: two crossfading read taps.
struct Shifter
{
    Ring ring;
    double phase = 0.0;
    int window = 2048;

    void prepare (double sr)
    {
        window = (int) (0.06 * sr);
        ring.prepare (window * 2);
        phase = 0.0;
    }
    void clear() { ring.clear(); phase = 0.0; }

    void process (float& l, float& r, double ratio) noexcept
    {
        ring.push (l, r);
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        double p2 = phase + 0.5;
        p2 -= std::floor (p2);
        const float w1 = 1.f - std::abs (2.f * (float) phase - 1.f), w2 = 1.f - w1;
        l = ring.read (0, 2.0 + phase * window) * w1 + ring.read (0, 2.0 + p2 * window) * w2;
        r = ring.read (1, 2.0 + phase * window) * w1 + ring.read (1, 2.0 + p2 * window) * w2;
    }
};

struct Svf
{
    float ic1[2] {}, ic2[2] {};
    void clear() { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.f; }
};

// Feed-forward dynamics detector for one band.
struct Detector
{
    float env = 0.f;
    float run (float level, float attack, float release) noexcept
    {
        env += (level > env ? attack : release) * (level - env);
        return env;
    }
};
}

//==============================================================================
void ImpulseResponses::prepare (double sr)
{
    static constexpr double seconds[kCount] { 0.4, 0.9, 1.2, 0.35, 0.8, 2.5 };
    juce::dsp::FFT fft (9);   // 2 * kBlock
    std::vector<float> work ((size_t) kBlock * 4, 0.f);
    maxCount = 0;

    for (int ir = 0; ir < kCount; ++ir)
    {
        const int len = (int) (seconds[ir] * sr);
        const int parts = (len + kBlock - 1) / kBlock;
        counts[(size_t) ir] = parts;
        maxCount = juce::jmax (maxCount, parts);

        for (int ch = 0; ch < 2; ++ch)
        {
            juce::Random rng (1000 + ir * 2 + ch);
            std::vector<float> h ((size_t) (parts * kBlock), 0.f);
            float lp = 0.f;
            const float bright = ir == 5 ? 0.25f : ir == 0 ? 0.7f : 0.45f;

            for (int i = 0; i < len; ++i)
            {
                const double t = (double) i / len;
                float v = rng.nextFloat() * 2.f - 1.f;
                float env = (float) std::exp (-6.9 * t);               // -60 dB at the end
                if (ir == 2)                                           // spring: decaying chirps
                {
                    const double cycle = std::fmod ((double) i / sr, 0.037 + 0.002 * ch);
                    v = (float) std::sin (kTwoPi * (900.0 * cycle + 40000.0 * cycle * cycle)) * (float) std::exp (-cycle / 0.012)
                        + 0.25f * v;
                }
                if (ir == 3) env = t < 0.85 ? 0.7f : (float) ((1.0 - t) / 0.15) * 0.7f;   // gated
                if (ir == 4) env = (float) (t * t * (t > 0.97 ? (1.0 - t) / 0.03 : 1.0));  // reverse
                lp += bright * (v - lp);
                h[(size_t) i] = lp * env;
            }

            double energy = 0.0;
            for (float v : h) energy += (double) v * v;
            const float norm = energy > 0.0 ? (float) (0.5 / std::sqrt (energy)) : 0.f;

            auto& out = data[(size_t) ir][(size_t) ch];
            out.assign ((size_t) parts * kBins * 2, 0.f);
            for (int p = 0; p < parts; ++p)
            {
                std::fill (work.begin(), work.end(), 0.f);
                for (int i = 0; i < kBlock; ++i)
                    work[(size_t) i] = h[(size_t) (p * kBlock + i)] * norm;
                fft.performRealOnlyForwardTransform (work.data(), true);
                std::copy_n (work.begin(), kBins * 2, out.begin() + p * kBins * 2);
            }
        }
    }
}

//==============================================================================
struct FxProcessor::State
{
    double sr = 44100.0;
    const ImpulseResponses* irs = nullptr;
    FxType type = FxType::None;
    int mode = 0;
    int64_t seed = 0;          // the slot's place in the rack: two slots never make the same random choices

    Ring ring;                 // delay line, glitch history, grain source, pre-delay
    Shifter shifter;
    juce::Reverb reverb;
    juce::dsp::FFT fft { 9 };

    // delay
    double delaySamples = -1.0, lfo = 0.0;
    float lp[2] {}, hp[2] {}, duckEnv = 0.f, noiseEnv = 0.f;

    // reverb
    float shimmer[2] {};
    std::vector<float> fdl[2];
    float inBlock[2][ImpulseResponses::kBlock * 2] {};
    float outBlock[2][ImpulseResponses::kBlock] {};
    float work[ImpulseResponses::kBlock * 4] {};
    float sum[ImpulseResponses::kBlock * 4] {};
    int convFill = 0, fdlPos = 0;

    // dynamics
    Detector band[3], comp;
    juce::dsp::LinkwitzRileyFilter<float> xLow, xHigh;

    // distortion
    float tone[2] {}, dcIn[2] {}, dcOut[2] {}, held[2] {};
    double holdPhase = 1.0;

    // filter
    Svf svf;
    float env = 0.f, a1 = 0, a2 = 0, a3 = 0, k = 1.f;
    bool coefsValid = false;

    // glitch
    int64_t segment = -1;
    int action = 0, segLength = 1, segPos = 0;
    double readPos = 0.0, readRate = 1.0;
    float blend = 0.f;

    // grains
    struct Grain { bool on = false; double delay = 0, step = 0; int age = 0, length = 1; float panL = 1, panR = 1; };
    static constexpr int kGrains = 24;
    Grain grains[kGrains];
    int64_t spawnSlot = -1, spawnAt = -1;

    // shaper
    float shaperGain = 1.f;

    void clear()
    {
        ring.clear();
        shifter.clear();
        reverb.reset();
        delaySamples = -1.0;
        lfo = 0.0;
        lp[0] = lp[1] = hp[0] = hp[1] = duckEnv = noiseEnv = 0.f;
        shimmer[0] = shimmer[1] = 0.f;
        for (auto& f : fdl) std::fill (f.begin(), f.end(), 0.f);
        std::fill (&inBlock[0][0], &inBlock[0][0] + sizeof (inBlock) / sizeof (float), 0.f);
        std::fill (&outBlock[0][0], &outBlock[0][0] + sizeof (outBlock) / sizeof (float), 0.f);
        convFill = fdlPos = 0;
        for (auto& b : band) b.env = 0.f;
        comp.env = 0.f;
        xLow.reset();
        xHigh.reset();
        for (int c = 0; c < 2; ++c) tone[c] = dcIn[c] = dcOut[c] = held[c] = 0.f;
        holdPhase = 1.0;
        svf.clear();
        env = 0.f;
        coefsValid = false;
        segment = -1;
        action = 0;
        segPos = 0;
        blend = 0.f;
        for (auto& g : grains) g.on = false;
        spawnSlot = spawnAt = -1;
        shaperGain = 1.f;
    }

    //==========================================================================
    // Delay and reverb keep the dry signal at unity up to half way, then fade it out.
    static void sendMix (float& out, float dry, float wet, float mix) noexcept
    {
        out = dry * juce::jmin (1.f, 2.f - 2.f * mix) + wet * juce::jmin (1.f, 2.f * mix);
    }

    void delay (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const bool tape = mode == 1, pingPong = mode == 2, ambient = mode == 3;
        const double target = juce::jlimit (16.0, (double) ring.size - 64.0,
                                            divisionBeats (s.p[0]) * 60.0 / ctx.bpm * sr);
        if (delaySamples < 0.0) delaySamples = target;
        const float glide = smoothCoef (tape ? 0.15 : 0.03, sr);
        const float fb = lin (s.p[1], 0.f, 0.95f);
        const float lpCo = lowpassCoef (expo (s.p[2], 200.f, 20000.f) * (tape ? 0.6f : 1.f), sr);
        const float hpCo = lowpassCoef (expo (s.p[3], 20.f, 4000.f), sr);
        const double depth = (s.p[4] * 0.004 + (tape ? 0.0004 : 0.0)) * sr;
        const float duck = s.p[5], mix = s.p[kMixParam];
        const float envAtt = smoothCoef (0.002, sr), envRel = smoothCoef (0.25, sr);

        for (int i = 0; i < n; ++i)
        {
            delaySamples += glide * (target - delaySamples);
            lfo += (tape ? 5.3 : 0.9) / sr;
            lfo -= std::floor (lfo);
            const double wobble = depth * (1.0 + std::sin (kTwoPi * lfo));

            float wet[2] { ring.read (0, delaySamples + wobble), ring.read (1, delaySamples + wobble) };
            float loop[2] { wet[0], wet[1] };
            if (ambient)
            {
                float sl = loop[0], sr2 = loop[1];
                shifter.process (sl, sr2, 2.0);
                loop[0] = 0.65f * loop[0] + 0.45f * sl;
                loop[1] = 0.65f * loop[1] + 0.45f * sr2;
            }
            for (int c = 0; c < 2; ++c)
            {
                lp[c] += lpCo * (loop[c] - lp[c]);
                hp[c] += hpCo * (lp[c] - hp[c]);
                loop[c] = lp[c] - hp[c];
                if (tape) loop[c] = std::tanh (loop[c]);
            }

            const float inL = l[i], inR = r[i];
            const float level = juce::jmax (std::abs (inL), std::abs (inR));
            if (pingPong)
                ring.push (0.5f * (inL + inR) + loop[1] * fb, loop[0] * fb);
            else
                ring.push (inL + loop[0] * fb, inR + loop[1] * fb);

            duckEnv += (level > duckEnv ? envAtt : envRel) * (level - duckEnv);
            const float duckGain = 1.f - duck * juce::jmin (1.f, duckEnv * 4.f);

            if (tape)   // hiss that follows the echoes, so silence stays silent
            {
                const float w = std::abs (wet[0]) + std::abs (wet[1]);
                noiseEnv += (w > noiseEnv ? envAtt : envRel) * (w - noiseEnv);
                if (noiseEnv > 1.0e-4f)
                {
                    const float hiss = (hashUnit (ctx.position + i, seed, 0, 11) - 0.5f) * 0.006f * juce::jmin (1.f, noiseEnv * 5.f);
                    wet[0] += hiss;
                    wet[1] += hiss;
                }
            }

            sendMix (l[i], inL, wet[0] * duckGain, mix);
            sendMix (r[i], inR, wet[1] * duckGain, mix);
        }
    }

    //==========================================================================
    void convolveBlock (int ir)
    {
        constexpr int B = ImpulseResponses::kBlock, bins = ImpulseResponses::kBins * 2;
        const int history = irs->maxPartitions();
        const int parts = irs->partitions (ir);

        for (int ch = 0; ch < 2; ++ch)
        {
            std::copy_n (inBlock[ch], B * 2, work);
            std::fill (work + B * 2, work + B * 4, 0.f);
            fft.performRealOnlyForwardTransform (work, true);
            std::copy_n (work, bins, fdl[ch].data() + (size_t) fdlPos * bins);

            std::fill (sum, sum + B * 4, 0.f);
            for (int p = 0; p < parts; ++p)
            {
                const float* x = fdl[ch].data() + (size_t) ((fdlPos - p + history) % history) * bins;
                const float* h = irs->spectrum (ir, ch, p);
                for (int b = 0; b < bins; b += 2)
                {
                    sum[b]     += x[b] * h[b]     - x[b + 1] * h[b + 1];
                    sum[b + 1] += x[b] * h[b + 1] + x[b + 1] * h[b];
                }
            }
            fft.performRealOnlyInverseTransform (sum);
            std::copy_n (sum + B, B, outBlock[ch]);           // overlap-save: keep the second half
            std::copy_n (inBlock[ch] + B, B, inBlock[ch]);
        }
        fdlPos = (fdlPos + 1) % history;
    }

    void reverbProcess (const FxSlot& s, float* l, float* r, int n)
    {
        const bool conv = mode >= 3, plate = mode == 1, shim = mode == 2;
        const double pre = juce::jmax (1.0, lin (s.p[1], 0.f, 0.2f) * sr);
        const float hpCo = lowpassCoef (expo (s.p[3], 20.f, 1000.f), sr);
        const float width = s.p[4], mix = s.p[kMixParam];

        if (! conv)
        {
            juce::Reverb::Parameters rp;
            rp.roomSize = plate ? 0.4f + 0.55f * s.p[0] : 0.55f + 0.44f * s.p[0];
            rp.damping = plate ? s.p[2] * 0.6f : 0.2f + 0.8f * s.p[2];
            rp.wetLevel = 0.33f;
            rp.dryLevel = 0.f;
            rp.width = width;
            reverb.setParameters (rp);
        }

        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = r[i];
            ring.push (inL, inR);
            float wl = ring.read (0, pre + 1.0), wr = ring.read (1, pre + 1.0);
            hp[0] += hpCo * (wl - hp[0]);
            hp[1] += hpCo * (wr - hp[1]);
            wl -= hp[0];
            wr -= hp[1];

            if (conv)
            {
                constexpr int B = ImpulseResponses::kBlock;
                inBlock[0][B + convFill] = wl;
                inBlock[1][B + convFill] = wr;
                wl = outBlock[0][convFill];
                wr = outBlock[1][convFill];
                if (++convFill == B)
                {
                    convolveBlock (juce::jlimit (0, ImpulseResponses::kCount - 1, mode - 3));
                    convFill = 0;
                }
                const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * width;
                wl = mid + side;
                wr = mid - side;
            }
            else
            {
                if (shim)
                {
                    wl += shimmer[0] * s.p[5] * 0.55f;
                    wr += shimmer[1] * s.p[5] * 0.55f;
                }
                reverb.processStereo (&wl, &wr, 1);
                if (shim)
                {
                    float a = wl, b = wr;
                    shifter.process (a, b, 2.0);
                    shimmer[0] = std::tanh (a);
                    shimmer[1] = std::tanh (b);
                }
            }

            sendMix (l[i], inL, wl, mix);
            sendMix (r[i], inR, wr, mix);
        }
    }

    //==========================================================================
    void dynamics (const FxSlot& s, float* l, float* r, int n)
    {
        const float mix = s.p[kMixParam];
        if (mode == 3) { ott (s, l, r, n, mix); return; }

        const float thresh = lin (s.p[0], -48.f, 0.f);
        const float ratio = lin (s.p[1], 1.f, 20.f);
        const double attScale = mode == 0 ? 2.5 : mode == 1 ? 1.0 : 1.5;
        const double relScale = mode == 0 ? 1.8 : mode == 1 ? 0.7 : 1.0;
        const float att = smoothCoef (lin (s.p[2], 0.1f, 100.f) * 0.001 * attScale, sr);
        const float rel = smoothCoef (lin (s.p[3], 10.f, 600.f) * 0.001 * relScale, sr);
        const float knee = mode == 0 ? 12.f : mode == 1 ? 1.f : 6.f;
        const bool clip = s.p[5] >= 0.5f;
        const float slope = 1.f - 1.f / ratio;
        const float makeup = lin (s.p[4], -18.f, 18.f) + (s.p[6] >= 0.5f ? -thresh * slope * 0.5f : 0.f);

        for (int i = 0; i < n; ++i)
        {
            const float level = juce::jmax (std::abs (l[i]), std::abs (r[i]));
            const float db = 20.f * std::log10 (comp.run (level, att, rel) + 1.0e-9f);
            const float over = db - thresh;
            float reduction = 0.f;
            if (over >= knee * 0.5f)       reduction = over * slope;
            else if (over > -knee * 0.5f)  reduction = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.f * knee);
            const float g = dbGain (makeup - reduction);

            float wl = l[i] * g, wr = r[i] * g;
            if (clip) { wl = juce::jlimit (-1.f, 1.f, wl); wr = juce::jlimit (-1.f, 1.f, wr); }
            l[i] += mix * (wl - l[i]);
            r[i] += mix * (wr - r[i]);
        }
    }

    // Three bands, each squashed from both sides towards a target level.
    void ott (const FxSlot& s, float* l, float* r, int n, float mix)
    {
        const float depth = s.p[0];
        const double time = 0.25 + 2.0 * s.p[1];
        const float att = smoothCoef (0.006 * time, sr), rel = smoothCoef (0.09 * time, sr);
        const float gains[3] { dbGain (lin (s.p[2], -12.f, 12.f)), dbGain (lin (s.p[3], -12.f, 12.f)),
                               dbGain (lin (s.p[4], -12.f, 12.f)) };
        const float output = dbGain (lin (s.p[5], -18.f, 18.f));

        for (int i = 0; i < n; ++i)
        {
            float bands[3][2];
            const float in[2] { l[i], r[i] };
            for (int c = 0; c < 2; ++c)
            {
                float low, rest;
                xLow.processSample (c, in[c], low, rest);
                bands[0][c] = low;
                xHigh.processSample (c, rest, bands[1][c], bands[2][c]);
            }

            float wl = 0.f, wr = 0.f;
            for (int b = 0; b < 3; ++b)
            {
                const float level = juce::jmax (std::abs (bands[b][0]), std::abs (bands[b][1]));
                // never boost on a stale envelope: a fresh transient counts at once
                const float tracked = juce::jmax (band[b].run (level, att, rel), 0.7f * level);
                const float db = 20.f * std::log10 (tracked + 1.0e-9f);
                float gainDb = 0.f;
                if (db > -18.f)      gainDb = (-18.f - db) * 0.75f;                                   // downward
                else if (db > -70.f) gainDb = juce::jmin (24.f, (-30.f - db) > 0.f ? (-30.f - db) * 0.6f : 0.f);  // upward
                const float g = dbGain (gainDb * depth) * gains[b];
                wl += bands[b][0] * g;
                wr += bands[b][1] * g;
            }
            wl *= output;
            wr *= output;
            l[i] += mix * (wl - l[i]);
            r[i] += mix * (wr - r[i]);
        }
        xLow.snapToZero();
        xHigh.snapToZero();
    }

    //==========================================================================
    void distortion (const FxSlot& s, float* l, float* r, int n)
    {
        const float mix = s.p[kMixParam];
        const bool crush = mode == 5;
        const float drive = dbGain (s.p[0] * 36.f);
        const float toneCo = lowpassCoef (expo (crush ? s.p[2] : s.p[1], 500.f, 20000.f), sr);
        const float bias = crush ? 0.f : (s.p[2] - 0.5f) * 0.8f;
        const float output = dbGain (lin (s.p[3], -18.f, 18.f));
        const float steps = std::pow (2.f, lin (s.p[0], 16.f, 2.f) - 1.f);
        const double holdRate = std::pow (2.0, -(double) s.p[1] * 6.0);

        for (int i = 0; i < n; ++i)
        {
            float* io[2] { l + i, r + i };
            bool take = false;
            if (crush)
            {
                holdPhase += holdRate;
                if (holdPhase >= 1.0) { holdPhase -= std::floor (holdPhase); take = true; }
            }
            for (int c = 0; c < 2; ++c)
            {
                const float dry = *io[c];
                float x;
                if (crush)
                {
                    if (take) held[c] = std::round (dry * steps) / steps;
                    x = held[c];
                }
                else
                {
                    x = dry * drive + bias;
                    switch (mode)
                    {
                        case 0:  x = std::tanh (x); break;
                        case 1:  x = juce::jlimit (-1.f, 1.f, x); break;
                        case 2:  x = x >= 0.f ? 1.f - std::exp (-3.f * x) : -(1.f - std::exp (6.f * x)) * 0.7f; break;
                        case 3:  x = std::sin (x * 1.5707963f); break;
                        default: x = std::tanh (x) * 0.7f + juce::jlimit (-0.3f, 0.3f, x * 2.f) + 0.1f * std::sin (x * 9.f) * juce::jmin (1.f, std::abs (x)); break;
                    }
                    // remove the DC the bias and asymmetric curves add
                    const float y = x - dcIn[c] + 0.9985f * dcOut[c];
                    dcIn[c] = x;
                    dcOut[c] = y;
                    x = y;
                }
                tone[c] += toneCo * (x - tone[c]);
                *io[c] = dry + mix * (tone[c] * output - dry);
            }
        }
    }

    //==========================================================================
    void filter (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const float base = std::log2 (expo (s.p[0], 30.f, 20000.f));
        const float res = s.p[1], morph = s.p[2] * 2.f;
        const float envAmount = (s.p[3] - 0.5f) * 12.f;                                  // octaves
        const float envDecay = std::exp (-1.f / (float) (lin (s.p[4], 20.f, 800.f) * 0.001 * sr));
        const double period = juce::jmax (16.0, divisionBeats (s.p[5]) * 60.0 / ctx.bpm * sr);
        const float lfoAmount = s.p[6] * 5.f;
        const float mix = s.p[kMixParam];
        int nextHit = 0;

        for (int i = 0; i < n; ++i)
        {
            if (ctx.hits != nullptr)
                while (nextHit < ctx.hits->count && ctx.hits->at[nextHit] <= i) { env = 1.f; ++nextHit; }

            const int64_t at = ctx.position + i;
            if (! coefsValid || (at & 15) == 0)
            {
                const float ph = (float) (std::fmod ((double) at, period) / period);
                const float wave = mode == 0 ? std::sin (kTwoPiF * ph)
                                 : mode == 1 ? 1.f - 4.f * std::abs (ph - 0.5f)
                                 : mode == 2 ? 1.f - 2.f * ph
                                             : (ph < 0.5f ? 1.f : -1.f);
                const float hz = juce::jlimit (20.f, (float) (sr * 0.45), std::pow (2.f, base + envAmount * env + lfoAmount * wave * 0.5f));
                const float g = std::tan (3.14159265f * hz / (float) sr);
                k = 2.f - 1.92f * res;
                a1 = 1.f / (1.f + g * (g + k));
                a2 = g * a1;
                a3 = g * a2;
                coefsValid = true;
            }
            env *= envDecay;

            float* io[2] { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                const float x = *io[c];
                const float v3 = x - svf.ic2[c];
                const float v1 = a1 * svf.ic1[c] + a2 * v3;
                const float v2 = svf.ic2[c] + a2 * svf.ic1[c] + a3 * v3;
                svf.ic1[c] = 2.f * v1 - svf.ic1[c];
                svf.ic2[c] = 2.f * v2 - svf.ic2[c];
                const float hpOut = x - k * v1 - v2;
                const float y = morph <= 1.f ? v2 + (v1 - v2) * morph : v1 + (hpOut - v1) * (morph - 1.f);
                *io[c] = x + mix * (y - x);
            }
        }
    }

    //==========================================================================
    void glitch (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const bool sync = mode == 1;
        // free: 1..16 events a second; sync: a note value
        const double seconds = sync ? divisionBeats (s.p[4]) * 60.0 / ctx.bpm : 1.0 / expo (s.p[4], 1.f, 16.f);
        const int period = juce::jlimit (64, ring.size / 3, (int) std::lround (seconds * sr));
        const float mix = s.p[kMixParam];
        const float fade = smoothCoef (0.001, sr);

        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = r[i];
            ring.push (inL, inR);

            const int64_t at = ctx.position + i;
            const int64_t index = at / period;
            if (index != segment)
            {
                segment = index;
                segLength = period;
                segPos = (int) (at % period);
                const float roll = hashUnit (index, seed, 0, 21);
                float edge = s.p[0];
                action = roll < edge ? 1
                       : roll < (edge += s.p[1]) ? 2
                       : roll < (edge += s.p[2]) ? 3
                       : roll < (edge += s.p[3]) ? 4 : 0;
                const int divisions = 2 << (int) (hashUnit (index, seed, 0, 22) * 3.f);   // 2, 4, 8
                readRate = action == 4 ? (hashUnit (index, seed, 0, 23) < 0.5f ? 2.0 : 0.5) : 1.0;
                readPos = action == 1 ? (double) (period / divisions) : 0.0;
            }

            float wl = inL, wr = inR;
            double delay = 1.0;
            float gain = 1.f;
            switch (action)
            {
                case 1:   // stutter: repeat the chunk just before the segment
                {
                    const int chunk = juce::jmax (32, (int) readPos);
                    delay = (double) (chunk + segPos - segPos % chunk) + 1.0;
                    const int in = segPos % chunk;
                    gain = juce::jmin (1.f, (float) in / 64.f, (float) (chunk - in) / 64.f);
                    break;
                }
                case 2:   // drop: tape-stop style dive into silence
                {
                    const double x = (double) segPos / segLength;
                    delay = 1.0 + segLength * 0.5 * x * x;
                    gain = (float) juce::jmax (0.0, 1.0 - x);
                    break;
                }
                case 3:   // reverse
                    delay = 1.0 + 2.0 * segPos;
                    gain = juce::jmin (1.f, (float) segPos / 64.f, (float) (segLength - segPos) / 64.f);
                    break;
                case 4:   // octave up (loops the last half) or down
                    delay = readRate > 1.0 ? (double) (segLength - segPos % juce::jmax (1, segLength / 2)) + 1.0
                                           : 1.0 + 0.5 * segPos;
                    gain = juce::jmin (1.f, (float) segPos / 64.f, (float) (segLength - segPos) / 64.f);
                    break;
                default:
                    break;
            }
            if (action != 0)
            {
                wl = ring.read (0, delay) * gain;
                wr = ring.read (1, delay) * gain;
            }
            blend += fade * ((action != 0 ? 1.f : 0.f) - blend);
            l[i] = inL + mix * (action != 0 ? (wl - inL) * juce::jmax (blend, 0.f) : 0.f);
            r[i] = inR + mix * (action != 0 ? (wr - inR) * juce::jmax (blend, 0.f) : 0.f);
            ++segPos;
        }
    }

    //==========================================================================
    void granular (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const bool sync = mode == 1;
        const double interval = juce::jmax (32.0, sync ? divisionBeats (s.p[0]) * 60.0 / ctx.bpm * sr
                                                       : sr / expo (1.f - s.p[0], 2.f, 60.f));
        const double size = lin (s.p[2], 10.f, 400.f) * 0.001 * sr;
        const double semis = std::round (lin (s.p[4], -12.f, 12.f));
        const float fb = s.p[6] * 0.9f, mix = s.p[kMixParam];

        for (int i = 0; i < n; ++i)
        {
            // One grain in each slot of a grid on the song timeline, placed in its slot by a hash of
            // the slot (Spawn Rnd). Grains depend on the song position only, so a bounce from any
            // bar spawns what played there, however long the effect has been running.
            const int64_t at = ctx.position + i;
            const auto gridSlot = (int64_t) std::floor ((double) at / interval);
            if (gridSlot != spawnSlot)
            {
                spawnSlot = gridSlot;
                spawnAt = (int64_t) std::ceil ((double) gridSlot * interval
                                               + interval * 0.8 * s.p[1] * hashUnit (gridSlot, seed, 0, 31));
            }

            if (at == spawnAt)
            {
                const int64_t id = gridSlot;
                for (auto& g : grains)
                {
                    if (g.on) continue;
                    double pitch = semis;
                    if (hashUnit (id, seed, 0, 32) < s.p[5]) pitch += hashUnit (id, seed, 0, 33) < 0.5f ? 12.0 : -12.0;
                    const double ratio = std::pow (2.0, pitch / 12.0);
                    g.on = true;
                    g.age = 0;
                    g.length = juce::jmax (64, (int) (size * (1.0 + s.p[3] * (hashUnit (id, seed, 0, 34) * 1.6 - 0.8))));
                    g.step = 1.0 - ratio;      // change of the delay per sample
                    // start far enough back that a fast grain never catches the write head
                    g.delay = 64.0 + juce::jmax (0.0, ratio - 1.0) * g.length + hashUnit (id, seed, 0, 35) * 0.15 * sr;
                    const float pan = hashUnit (id, seed, 0, 36);
                    g.panL = std::cos (pan * 1.5707963f) * 1.2f;
                    g.panR = std::sin (pan * 1.5707963f) * 1.2f;
                    break;
                }
            }

            float wl = 0.f, wr = 0.f;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const float x = (float) g.age / (float) g.length;
                const float w = 0.5f - 0.5f * std::cos (kTwoPiF * x);
                wl += ring.read (0, g.delay) * w * g.panL;
                wr += ring.read (1, g.delay) * w * g.panR;
                g.delay += g.step;
                if (++g.age >= g.length) g.on = false;
            }
            wl *= 0.7f;
            wr *= 0.7f;

            const float inL = l[i], inR = r[i];
            ring.push (inL + std::tanh (wl) * fb, inR + std::tanh (wr) * fb);
            l[i] = inL + mix * (wl - inL);
            r[i] = inR + mix * (wr - inR);
        }
    }

    //==========================================================================
    static float curveAt (const std::vector<ShapePoint>& pts, float x) noexcept
    {
        if (pts.empty()) return 1.f;
        if (x <= pts.front().x) return pts.front().y;
        for (size_t i = 1; i < pts.size(); ++i)
            if (x < pts[i].x)
            {
                const auto& a = pts[i - 1];
                const auto& b = pts[i];
                return a.y + (b.y - a.y) * (x - a.x) / juce::jmax (1.0e-6f, b.x - a.x);
            }
        return pts.back().y;
    }

    void shaper (const FxSlot& s, float* l, float* r, int n, const FxContext& ctx)
    {
        const bool custom = mode == fxModeCount (FxType::Shaper) - 1;
        const auto& pts = custom ? s.points : shaperPreset (mode);
        const double period = juce::jmax (16.0, divisionBeats (s.p[0]) * 60.0 / ctx.bpm * sr);
        const float depth = s.p[1], phase = s.p[3], mix = s.p[kMixParam];
        const float co = smoothCoef (lin (s.p[2], 0.f, 40.f) * 0.001 * 0.5, sr);

        for (int i = 0; i < n; ++i)
        {
            double ph = std::fmod ((double) (ctx.position + i), period) / period + phase;
            ph -= std::floor (ph);
            const float target = 1.f - depth * (1.f - curveAt (pts, (float) ph));
            shaperGain += co * (target - shaperGain);
            const float g = 1.f + mix * (shaperGain - 1.f);
            l[i] *= g;
            r[i] *= g;
        }
    }
};

//==============================================================================
FxProcessor::FxProcessor() : state (std::make_unique<State>()) {}
FxProcessor::~FxProcessor() = default;

void FxProcessor::prepare (double sr, const ImpulseResponses& irs, int seed)
{
    auto& s = *state;
    s.sr = sr;
    s.irs = &irs;
    s.seed = seed;
    shaperPreset (0);                 // build the static tables now, not on the audio thread
    fxModeCount (FxType::None);
    s.ring.prepare ((int) (kBufferSeconds * sr));
    s.shifter.prepare (sr);
    s.reverb.setSampleRate (sr);
    for (auto& f : s.fdl)
        f.assign ((size_t) irs.maxPartitions() * ImpulseResponses::kBins * 2, 0.f);

    const juce::dsp::ProcessSpec spec { sr, 512, 2 };
    s.xLow.prepare (spec);
    s.xHigh.prepare (spec);
    s.xLow.setCutoffFrequency (120.f);
    s.xHigh.setCutoffFrequency (2500.f);
    reset();
}

void FxProcessor::reset()
{
    state->clear();
    state->type = FxType::None;
}

void FxProcessor::process (const FxSlot& slot, float* l, float* r, int n, const FxContext& ctx)
{
    auto& s = *state;
    if (slot.type == FxType::None || ! slot.on)
    {
        s.type = FxType::None;   // start clean when it comes back
        return;
    }
    // a mode this build does not have (a newer version's) plays as the last one, without a reset per block
    const int mode = juce::jlimit (0, fxModeCount (slot.type) - 1, slot.mode);
    if (slot.type != s.type || mode != s.mode)
    {
        s.clear();
        s.type = slot.type;
        s.mode = mode;
    }

    FxContext c = ctx;
    c.bpm = juce::jlimit (20.0, 400.0, c.bpm);
    c.position = juce::jmax ((int64_t) 0, c.position);

    switch (slot.type)
    {
        case FxType::Delay:      s.delay (slot, l, r, n, c); break;
        case FxType::Reverb:     s.reverbProcess (slot, l, r, n); break;
        case FxType::Dynamics:   s.dynamics (slot, l, r, n); break;
        case FxType::Distortion: s.distortion (slot, l, r, n); break;
        case FxType::Filter:     s.filter (slot, l, r, n, c); break;
        case FxType::Glitch:     s.glitch (slot, l, r, n, c); break;
        case FxType::Grains:     s.granular (slot, l, r, n, c); break;
        case FxType::Shaper:     s.shaper (slot, l, r, n, c); break;
        case FxType::None:       break;
    }

    bool finite = true;
    for (int i = 0; i < n && finite; ++i)
        finite = std::isfinite (l[i]) && std::isfinite (r[i]);
    if (! finite)   // never pass a broken block on
    {
        s.clear();
        std::fill_n (l, n, 0.f);
        std::fill_n (r, n, 0.f);
    }
}

//==============================================================================
void FxRack::prepare (double sr)
{
    irs.prepare (sr);
    for (int c = 0; c < kChains; ++c)
        for (int i = 0; i < kFxSlots; ++i)
            slots[(size_t) c][(size_t) i].prepare (sr, irs, c * kFxSlots + i);
    sleepAfter = (int64_t) (kBufferSeconds * sr);
    quiet.fill (sleepAfter);
}

void FxRack::reset()
{
    for (auto& chain : slots)
        for (auto& s : chain)
            s.reset();
    quiet.fill (sleepAfter);
}

bool FxRack::process (int chain, const FxChain& cfg, float* l, float* r, int n, const FxContext& ctx)
{
    bool any = false;
    for (auto& s : cfg.slots)
        any = any || (s.type != FxType::None && s.on);

    // Asleep: input and output have been silent for longer than any effect remembers (the
    // delay line), so processing silence would give silence. Idle effects then cost nothing.
    auto& silentFor = quiet[(size_t) chain];
    const bool silentIn = isSilent (l, r, n);
    if (any && silentIn && silentFor >= sleepAfter)
        return true;

    for (int i = 0; i < kFxSlots; ++i)
        slots[(size_t) chain][(size_t) i].process (cfg.slots[(size_t) i], l, r, n, ctx);

    if (! any)
        silentFor = sleepAfter;   // nothing holds a tail; a slot switched on later starts clean
    else
        silentFor = silentIn && isSilent (l, r, n) ? silentFor + n : 0;
    return any;
}
}
