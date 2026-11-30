// Console tests for the ChopShop core. No GUI, no audio device.
#include "../Source/Core/Engine.h"
#include "../Source/Core/Model.h"
#include "../Source/Core/Render.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <cstdio>

using namespace cs;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::printf ("FAIL  %s  (%s:%d)\n", msg, __FILE__, __LINE__); } \
                              else std::printf ("ok    %s\n", msg); } while (0)

static constexpr double SR = 44100.0;

// 2 s loop at 120 bpm: a decaying hit every 0.25 s, each with its own pitch.
static std::shared_ptr<Sample> makeLoop()
{
    auto s = std::make_shared<Sample>();
    const int len = (int) (2.0 * SR);
    s->audio.setSize (2, len);
    s->audio.clear();
    s->sampleRate = SR;
    s->name = "synthetic";
    juce::Random rng (7);
    for (int h = 0; h < 8; ++h)
    {
        const int start = (int) (h * 0.25 * SR);
        const double f = 120.0 * (1.0 + 0.5 * h);
        for (int i = 0; i < (int) (0.22 * SR) && start + i < len; ++i)
        {
            const double env = std::exp (-i / (0.05 * SR));
            const float v = (float) (env * (0.6 * std::sin (2.0 * juce::MathConstants<double>::pi * f * i / SR)
                                            + 0.3 * (rng.nextFloat() * 2.f - 1.f)));
            s->audio.setSample (0, start + i, v);
            s->audio.setSample (1, start + i, v);
        }
    }
    s->bpm = estimateBpm (len, SR);
    return s;
}

static float rms (const juce::AudioBuffer<float>& b, int from, int len)
{
    double s = 0;
    for (int i = from; i < from + len && i < b.getNumSamples(); ++i)
        s += b.getSample (0, i) * b.getSample (0, i);
    return (float) std::sqrt (s / len);
}

static void fillModel (SharedModel& sm, SliceMode mode = SliceMode::Transient, int amount = 8)
{
    SliceParams sp; sp.mode = mode; sp.amount = amount;
    sm.setSample (makeLoop(), sp);
}

int main()
{
    auto loop = makeLoop();

    // ---- slicing --------------------------------------------------------------------------
    {
        SliceParams sp;
        auto t = detectSlices (loop->audio, SR, sp);
        CHECK (t.size() == 8, "transient: finds 8 hits");
        bool near = t.size() == 8;
        for (size_t i = 0; near && i < t.size(); ++i)
            near = std::abs (t[i] - (int) (i * 0.25 * SR)) < (int) (0.015 * SR);
        CHECK (near, "transient: every slice start within 15 ms of the hit");

        sp.mode = SliceMode::Grid; sp.amount = 16;
        auto g = detectSlices (loop->audio, SR, sp);
        CHECK (g.size() == 16 && g[8] == loop->length() / 2, "grid: 16 equal slices");

        sp.mode = SliceMode::Count; sp.amount = 6;
        auto c = detectSlices (loop->audio, SR, sp);
        CHECK (c.size() == 6, "count: exactly 6 slices");
        sp.amount = 20;
        CHECK (detectSlices (loop->audio, SR, sp).size() == 20, "count: fills up to 20 slices");

        sp.mode = SliceMode::Rms; sp.sensitivity = 0.4f;
        auto r = detectSlices (loop->audio, SR, sp);
        CHECK (r.size() >= 6 && r.size() <= 10, "rms: roughly one slice per hit");

        CHECK (std::abs (estimateBpm (loop->length(), SR) - 120.0) < 0.01, "bpm estimate: 2 s loop -> 120");
    }

    // ---- sequencer timing -----------------------------------------------------------------
    EngineParams ep;
    {
        SharedModel sm; fillModel (sm);
        auto m = sm.snapshot();
        auto out = renderPattern (m, ep, SR, 120.0, 1, 0.5);
        const int step = (int) (SR * 60.0 / 120.0 / 4.0);   // 1/16 = 5512 samples
        CHECK (out.getNumSamples() > (int) (2.0 * SR), "render: length = bars + tail");
        CHECK (rms (out, 0, 2000) > 0.05f, "render: step 0 sounds immediately");
        CHECK (rms (out, step - 1500, 1000) > 0.0f && rms (out, step + 100, 1000) > 0.05f, "render: step 1 sounds on the grid");
        bool finite = true;
        for (int i = 0; i < out.getNumSamples(); ++i) finite = finite && std::isfinite (out.getSample (0, i));
        CHECK (finite, "render: no NaN/inf");
        // original order at 1/16 steps plays the first 0.125 s of each 0.25 s slice, so the loop's
        // quiet gap (no gap in this source) isn't hit; instead check retrigger: energy near each step start is high
        bool allSteps = true;
        for (int s = 0; s < 16; ++s) allSteps = allSteps && rms (out, s * step + 200, 800) > 0.03f;
        CHECK (allSteps, "render: all 16 steps trigger");
    }
    {
        SharedModel sm; fillModel (sm);
        auto m = sm.snapshot();
        EngineParams p0 = ep; p0.chance = 0.f;
        auto out = renderPattern (m, p0, SR, 120.0, 1, 0.1);
        CHECK (out.getMagnitude (0, out.getNumSamples()) == 0.f, "chance 0: silence");
    }
    {
        SharedModel sm; fillModel (sm);
        for (int i = 0; i < 16; ++i) sm.setStep (i, i % 2 == 0 ? 0 : -1);
        auto m = sm.snapshot();
        const int step = (int) (SR * 60.0 / 120.0 / 4.0);
        auto out = renderPattern (m, ep, SR, 120.0, 1, 0.1);
        CHECK (rms (out, step + 3000, 1000) < 0.02f && rms (out, 2 * step + 200, 800) > 0.05f,
               "rests: odd steps silent after the choke release, even steps sound");
    }
    {   // ratchet
        SharedModel sm; fillModel (sm);
        sm.editSlice (0, [] (SliceInfo& s) { s.ratchet = 2; });
        for (int i = 0; i < 16; ++i) sm.setStep (i, i == 0 ? 0 : -1);
        auto m = sm.snapshot();
        auto out = renderPattern (m, ep, SR, 120.0, 1, 0.1);
        const int half = (int) (SR * 60.0 / 120.0 / 4.0 / 2.0);
        // second hit restarts the slice -> attack ramp from near zero at `half`
        float before = rms (out, half - 200, 100), after = rms (out, half + 200, 100);
        CHECK (after > 0.05f && before > 0.0f, "ratchet 2: second hit lands at half a step");
        // hit 2 replays the slice start: compare with first hit's body
        CHECK (std::abs (rms (out, half + 1000, 500) - rms (out, 1000, 500)) < 0.1f * rms (out, 1000, 500) + 0.02f,
               "ratchet 2: second hit repeats the slice from its start");
    }

    // ---- per-slice edits ------------------------------------------------------------------
    {
        SharedModel sm; fillModel (sm);
        sm.splitSlice (0);
        auto m = sm.snapshot();
        CHECK (m.slices.size() == 9 && m.slices[1].start > 0 && m.slices[1].start < m.slices[2].start, "split: 8 -> 9 slices, boundary between neighbours");
        CHECK (m.steps[1].slice == 2, "split: later pattern steps shifted by one");

        SharedModel sm2; fillModel (sm2);
        for (int i = 0; i < 16; ++i) sm2.setStep (i, i == 0 ? 0 : -1);
        auto mm = sm2.snapshot();
        auto base = renderPattern (mm, ep, SR, 120.0, 1, 0.1);
        sm2.editSlice (0, [] (SliceInfo& s) { s.pitch = 12.f; });
        mm = sm2.snapshot();
        auto up = renderPattern (mm, ep, SR, 120.0, 1, 0.1);
        // octave up plays the slice twice as fast -> it ends around half as late
        auto lastLoud = [] (const juce::AudioBuffer<float>& b)
        {
            int last = 0;
            for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > 0.01f) last = i;
            return last;
        };
        CHECK (lastLoud (up) < lastLoud (base) * 0.7, "repitch +12: slice plays faster");

        sm2.editSlice (0, [] (SliceInfo& s) { s.pitch = 0.f; s.fade = true; });
        mm = sm2.snapshot();
        auto faded = renderPattern (mm, ep, SR, 120.0, 1, 0.1);
        CHECK (rms (faded, 3000, 500) < rms (base, 3000, 500) * 0.8f, "fade: quieter late in the slice");
    }

    // ---- feel -----------------------------------------------------------------------------
    {
        SharedModel sm; fillModel (sm);
        auto m = sm.snapshot();
        EngineParams p = ep; p.tighten = 1.f;
        auto tight = renderPattern (m, p, SR, 120.0, 1, 0.1);
        const int step = (int) (SR * 60.0 / 120.0 / 4.0);
        CHECK (rms (tight, step - 800, 400) < rms (renderPattern (m, ep, SR, 120.0, 1, 0.1), step - 800, 400) * 0.6f,
               "tighten: gates each slice before the next step");

        p = ep; p.randomPitch = 1.f;
        auto a = renderPattern (m, p, SR, 120.0, 1, 0.1), b = renderPattern (m, p, SR, 120.0, 1, 0.1);
        bool same = true;
        for (int i = 0; i < a.getNumSamples(); ++i) same = same && a.getSample (0, i) == b.getSample (0, i);
        CHECK (same, "random pitch: offline render is deterministic");
    }

    // ---- tempo repitch --------------------------------------------------------------------
    {
        SharedModel sm; fillModel (sm);
        for (int i = 0; i < 16; ++i) sm.setStep (i, i == 0 ? 0 : -1);
        auto m = sm.snapshot();
        EngineParams p = ep; p.repitchToHost = true;
        auto fast = renderPattern (m, p, SR, 240.0, 1, 0.1);   // host at 2x the source tempo -> 2x rate
        auto norm = renderPattern (m, ep, SR, 240.0, 1, 0.1);
        auto lastLoud = [] (const juce::AudioBuffer<float>& b)
        {
            int last = 0;
            for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > 0.01f) last = i;
            return last;
        };
        CHECK (lastLoud (fast) < lastLoud (norm) * 0.65, "repitch-to-host: 240 bpm host plays a 120 bpm loop at 2x");
    }

    // ---- MIDI -----------------------------------------------------------------------------
    {
        SharedModel sm; fillModel (sm);
        auto m = sm.snapshot();
        Player pl; pl.prepare (SR, 512);
        juce::MidiBuffer mb;
        mb.addEvent (juce::MidiMessage::noteOn (1, kRootNote + 3, 1.0f), 100);
        juce::AudioBuffer<float> buf (2, 512);
        Transport t;   // stopped
        pl.process (buf, mb, m, ep, t);
        CHECK (rms (buf, 0, 90) == 0.f && rms (buf, 200, 200) > 0.05f, "midi: note 39 starts slice 4 at sample 100");
        juce::MidiBuffer none;
        pl.process (buf, none, m, ep, t);
        CHECK (rms (buf, 0, 512) > 0.05f, "midi: voice keeps sounding across blocks");
    }

    // ---- buses ----------------------------------------------------------------------------
    {
        SharedModel sm; fillModel (sm);
        sm.editSlice (0, [] (SliceInfo& s) { s.bus = 2; });
        for (int i = 0; i < 16; ++i) sm.setStep (i, i == 0 ? 0 : -1);
        auto m = sm.snapshot();
        EngineParams p = ep; p.b.delayMix = 0.8f; p.b.timeMs = 500.f; p.b.reverbMix = 0.f;
        auto wet = renderPattern (m, p, SR, 120.0, 1, 1.0);
        auto dry = renderPattern (m, ep, SR, 120.0, 1, 1.0);
        CHECK (rms (wet, (int) (0.5 * SR) + 3000, 2000) > rms (dry, (int) (0.5 * SR) + 3000, 2000) + 0.01f,
               "bus B: delay adds an echo ~500 ms after the hit");
    }
    {
        SharedModel sm; fillModel (sm);
        sm.editSlice (0, [] (SliceInfo& s) { s.bus = 1; });
        for (int i = 0; i < 16; ++i) sm.setStep (i, i == 0 ? 0 : -1);
        auto m = sm.snapshot();
        // slice 0 is a 120 Hz sine plus noise: a 60 Hz low-pass should remove most of both,
        // a 6 kHz high-pass should remove the sine and leave only part of the noise
        EngineParams p = ep; p.a.type = 0; p.a.cutoff = 60.f;
        auto lp = renderPattern (m, p, SR, 120.0, 1, 0.1);
        auto open = renderPattern (m, ep, SR, 120.0, 1, 0.1);
        const float rOpen = open.getRMSLevel (0, 0, 10000), rLp = lp.getRMSLevel (0, 0, 10000);
        std::printf ("      bus A rms open %.4f  lp60 %.4f\n", rOpen, rLp);
        CHECK (rLp < rOpen * 0.5f, "bus A: low-pass at 60 Hz removes most energy");
        p.a.type = 2; p.a.cutoff = 6000.f;
        auto hp = renderPattern (m, p, SR, 120.0, 1, 0.1);
        std::printf ("      bus A rms hp6k %.4f\n", hp.getRMSLevel (0, 0, 10000));
        CHECK (hp.getRMSLevel (0, 0, 10000) < rOpen * 0.5f, "bus A: high-pass at 6 kHz removes the sine");
    }

    // ---- state ----------------------------------------------------------------------------
    {
        SharedModel sm; fillModel (sm);
        sm.editSlice (2, [] (SliceInfo& s) { s.pitch = -5.f; s.ratchet = 3; s.fade = true; s.bus = 1; });
        sm.toggleLock (4);
        sm.setStep (5, -1);
        auto tree = sm.toValueTree();
        juce::MemoryOutputStream mos;
        tree.writeToStream (mos);
        auto back = juce::ValueTree::readFromData (mos.getData(), mos.getDataSize());

        SharedModel sm2;
        CHECK (sm2.fromValueTree (back), "state: restores from binary ValueTree");
        auto a = sm.snapshot(), b = sm2.snapshot();
        bool same = a.slices.size() == b.slices.size() && a.sample->length() == b.sample->length();
        for (size_t i = 0; same && i < a.slices.size(); ++i)
            same = a.slices[i].start == b.slices[i].start && a.slices[i].pitch == b.slices[i].pitch
                   && a.slices[i].ratchet == b.slices[i].ratchet && a.slices[i].fade == b.slices[i].fade
                   && a.slices[i].bus == b.slices[i].bus;
        for (int i = 0; same && i < kMaxSteps; ++i)
            same = a.steps[(size_t) i].slice == b.steps[(size_t) i].slice && a.steps[(size_t) i].locked == b.steps[(size_t) i].locked;
        CHECK (same, "state: slices and pattern identical");
        float maxErr = 0;
        for (int i = 0; same && i < a.sample->length(); ++i)
            maxErr = std::max (maxErr, std::abs (a.sample->audio.getSample (0, i) - b.sample->audio.getSample (0, i)));
        CHECK (maxErr < 1.0e-5f, "state: embedded audio round-trips (24-bit FLAC)");

        // lock survives re-roll
        const int s4 = sm.snapshot().steps[4].slice;
        sm.reroll (99);
        CHECK (sm.snapshot().steps[4].slice == s4, "re-roll: locked step unchanged");
    }

    // ---- wav export -----------------------------------------------------------------------
    {
        SharedModel sm; fillModel (sm);
        auto m = sm.snapshot();
        auto out = renderPattern (m, ep, SR, 120.0, 2, 0.5);
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("chopshop_test.wav");
        CHECK (writeWav (f, out, SR) && f.getSize() > 100000, "wav: bounce written");
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true));
        CHECK (r != nullptr && r->lengthInSamples == out.getNumSamples() && r->numChannels == 2, "wav: reads back stereo at the same length");
        f.deleteFile();
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
