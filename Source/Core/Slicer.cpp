#include "Slicer.h"
#include <algorithm>
#include <cmath>

namespace cs
{
namespace
{
constexpr int kHop = 256;
constexpr int kWin = 512;

struct Onset { int sample; float score; };

std::vector<float> toMono (const juce::AudioBuffer<float>& a)
{
    const int n = a.getNumSamples(), nc = a.getNumChannels();
    std::vector<float> m ((size_t) n, 0.f);
    for (int c = 0; c < nc; ++c)
    {
        auto* d = a.getReadPointer (c);
        for (int i = 0; i < n; ++i) m[(size_t) i] += d[i];
    }
    if (nc > 1)
        for (auto& v : m) v /= (float) nc;
    return m;
}

struct Frames { std::vector<float> e; float peak = 0.f; };

Frames energyFrames (const std::vector<float>& x)
{
    Frames f;
    const int n = (int) x.size();
    if (n < kWin) return f;
    const int frames = (n - kWin) / kHop + 1;
    f.e.resize ((size_t) frames);
    for (int i = 0; i < frames; ++i)
    {
        double s = 0.0;
        const float* p = x.data() + (size_t) i * kHop;
        for (int k = 0; k < kWin; ++k) s += (double) p[k] * p[k];
        f.e[(size_t) i] = (float) (s / kWin);
        f.peak = std::max (f.peak, f.e[(size_t) i]);
    }
    return f;
}

// Walk forward from a detected frame to the first sample that actually rises, then back up a touch
// so the attack isn't clipped.
int refineOnset (const std::vector<float>& x, int frame, int lowerBound)
{
    const int n = (int) x.size();
    const int a = std::max (lowerBound, frame * kHop - 3 * kHop);
    const int b = std::min (n, frame * kHop + kWin);
    if (b <= a) return std::max (0, std::min (a, n - 1));
    float m = 0.f;
    for (int i = a; i < b; ++i) m = std::max (m, std::abs (x[(size_t) i]));
    if (m <= 0.f) return a;
    int i = a;
    while (i < b && std::abs (x[(size_t) i]) < 0.15f * m) ++i;
    return std::max (lowerBound, i - 48);
}

std::vector<Onset> findOnsets (const std::vector<float>& x, double sr, float minRiseDb, double minGapSec)
{
    auto fr = energyFrames (x);
    const int F = (int) fr.e.size();
    if (F < 4 || fr.peak <= 1.0e-9f) return {};

    std::vector<float> db ((size_t) F), odf ((size_t) F, 0.f);
    for (int f = 0; f < F; ++f)
        db[(size_t) f] = 10.f * std::log10 (std::max (fr.e[(size_t) f], fr.peak * 1.0e-8f));

    const float floorE = fr.peak * 1.0e-4f;   // ignore anything 40 dB under the loudest frame
    for (int f = 2; f < F; ++f)
        if (fr.e[(size_t) f] > floorE)
            odf[(size_t) f] = std::max (0.f, db[(size_t) f] - std::min (db[(size_t) f - 1], db[(size_t) f - 2]));

    const int minGap = (int) (minGapSec * sr);
    std::vector<Onset> out;
    for (int f = 1; f < F; ++f)
    {
        const float v = odf[(size_t) f];
        if (v < minRiseDb) continue;

        bool isMax = true;
        for (int k = -3; k <= 3 && isMax; ++k)
        {
            const int g = f + k;
            if (k == 0 || g < 0 || g >= F) continue;
            const float w = odf[(size_t) g];
            if (w > v || (w == v && g < f)) isMax = false;
        }
        if (! isMax) continue;

        const int lb = out.empty() ? 0 : out.back().sample + 1;
        const int s = refineOnset (x, f, lb);
        if (! out.empty() && s - out.back().sample < minGap)
        {
            if (v > out.back().score)
            {
                const int lb2 = out.size() > 1 ? out[out.size() - 2].sample + 1 : 0;
                out.back() = { refineOnset (x, f, lb2), v };
            }
            continue;
        }
        out.push_back ({ s, v });
    }
    return out;
}

std::vector<Onset> rmsOnsets (const std::vector<float>& x, double sr, float sens, double minGapSec)
{
    auto fr = energyFrames (x);
    const int F = (int) fr.e.size();
    if (F < 4 || fr.peak <= 1.0e-9f) return {};

    const float peakRms = std::sqrt (fr.peak);
    const float open = peakRms * juce::jmap (sens, 0.03f, 0.5f);
    const float close = open * 0.5f;
    const int minGap = (int) (minGapSec * sr);

    std::vector<Onset> out;
    bool isOpen = false;
    for (int f = 0; f < F; ++f)
    {
        const float r = std::sqrt (fr.e[(size_t) f]);
        if (! isOpen && r > open)
        {
            isOpen = true;
            const int lb = out.empty() ? 0 : out.back().sample + 1;
            const int s = refineOnset (x, f, lb);
            if (out.empty() || s - out.back().sample >= minGap)
                out.push_back ({ s, r });
        }
        else if (isOpen && r < close)
            isOpen = false;
    }
    return out;
}

void keepStrongest (std::vector<Onset>& on, size_t k)
{
    if (on.size() > k)
    {
        std::nth_element (on.begin(), on.begin() + (std::ptrdiff_t) k, on.end(),
                          [] (const Onset& a, const Onset& b) { return a.score > b.score; });
        on.resize (k);
        std::sort (on.begin(), on.end(), [] (const Onset& a, const Onset& b) { return a.sample < b.sample; });
    }
}
}

std::vector<int> detectSlices (const juce::AudioBuffer<float>& audio, double sr, const SliceParams& sp)
{
    const int len = audio.getNumSamples();
    std::vector<int> starts { 0 };
    if (len < 2048) return starts;

    const auto x = toMono (audio);
    const float sens = juce::jlimit (0.f, 1.f, sp.sensitivity);

    switch (sp.mode)
    {
        case SliceMode::Grid:
        {
            const int n = juce::jlimit (1, kMaxSlices, sp.amount);
            for (int i = 1; i < n; ++i)
                starts.push_back ((int) ((int64_t) len * i / n));
            break;
        }
        case SliceMode::Transient:
        {
            auto on = findOnsets (x, sr, juce::jmap (sens, 14.f, 4.f), 0.04);
            keepStrongest (on, (size_t) kMaxSlices - 1);
            for (auto& o : on) starts.push_back (o.sample);
            break;
        }
        case SliceMode::Rms:
        {
            auto on = rmsOnsets (x, sr, sens, 0.03);
            keepStrongest (on, (size_t) kMaxSlices - 1);
            for (auto& o : on) starts.push_back (o.sample);
            break;
        }
        case SliceMode::Count:
        {
            const int want = juce::jlimit (1, kMaxSlices, sp.amount);
            auto on = findOnsets (x, sr, 3.f, 0.03);
            keepStrongest (on, (size_t) (want - 1));
            for (auto& o : on) starts.push_back (o.sample);
            std::sort (starts.begin(), starts.end());
            starts.erase (std::unique (starts.begin(), starts.end()), starts.end());

            while ((int) starts.size() < want)
            {
                int best = -1, bestGap = 0;
                for (size_t i = 0; i < starts.size(); ++i)
                {
                    const int e = i + 1 < starts.size() ? starts[i + 1] : len;
                    if (e - starts[i] > bestGap) { bestGap = e - starts[i]; best = (int) i; }
                }
                if (best < 0 || bestGap < 1024) break;
                starts.insert (starts.begin() + best + 1, starts[(size_t) best] + bestGap / 2);
            }
            break;
        }
    }

    std::sort (starts.begin(), starts.end());
    std::vector<int> clean { 0 };
    for (int s : starts)
        if (s - clean.back() >= 256 && len - s >= 256)
            clean.push_back (s);
    return clean;
}

double estimateBpm (int numSamples, double sr)
{
    if (numSamples <= 0 || sr <= 0.0) return 120.0;
    const double sec = numSamples / sr;
    double best = 120.0, bestDist = 1.0e9;
    for (int bars : { 1, 2, 4, 8, 16 })
    {
        const double bpm = 240.0 * bars / sec;
        if (bpm < 70.0 || bpm > 180.0) continue;
        const double d = std::abs (std::log (bpm / 130.0));
        if (d < bestDist) { bestDist = d; best = bpm; }
    }
    return best;
}
}
