// Effect and signal-path tests. Headless.
#include "TestUtil.h"
#include "Core/Engine.h"
#include "Core/Patterns.h"
#include "Core/Project.h"
#include "Core/StretchWorker.h"
#include <atomic>
#include <cstdlib>
#include <new>

using namespace cs;

static std::atomic<bool> counting { false };
static std::atomic<int> allocations { 0 };

void* operator new (std::size_t n)
{
    if (counting) ++allocations;
    if (void* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

using Buffer = juce::AudioBuffer<float>;

// 0.5 s of noise and tone, then silence.
static Buffer burst (int total)
{
    Buffer b (2, total);
    b.clear();
    juce::Random rng (5);
    for (int i = 0; i < juce::jmin (total, (int) (0.5 * kTestSr)); ++i)
    {
        const float v = 0.3f * (float) std::sin (kTwoPi * 220.0 * i / kTestSr) + 0.2f * (rng.nextFloat() * 2.f - 1.f);
        b.setSample (0, i, v);
        b.setSample (1, i, v * 0.8f);
    }
    return b;
}

static void runSlot (FxProcessor& fx, const FxSlot& slot, Buffer& b, int block = 512)
{
    HitList hits;
    hits.add (0);
    for (int pos = 0; pos < b.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, b.getNumSamples() - pos);
        FxContext ctx;
        ctx.bpm = 120.0;
        ctx.position = pos;
        ctx.hits = pos == 0 ? &hits : nullptr;
        counting = true;
        fx.process (slot, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, ctx);
        counting = false;
    }
}

static bool finite (const Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static float difference (const Buffer& a, const Buffer& b)
{
    float worst = 0.f;
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = 0; i < a.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (a.getSample (c, i) - b.getSample (c, i)));
    return worst;
}

static void testEveryMode()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    const int len = (int) (4 * kTestSr);

    for (int t = 1; t < kFxTypes; ++t)
    {
        const auto type = (FxType) t;
        for (int mode = 0; mode < fxModeCount (type); ++mode)
        {
            const juce::String id = juce::String (fxName (type)) + " / " + fxInfo (type, mode).name;
            auto slot = defaultSlot (type, mode);
            slot.p[kMixParam] = 1.f;
            if (type == FxType::Shaper && mode == fxModeCount (type) - 1)
                slot.points = { { 0.f, 0.f }, { 0.5f, 1.f }, { 1.f, 0.f } };
            auto check = [&] (bool ok, const char* what) { CHECK (ok, (id + ": " + what).toRawUTF8()); };

            Buffer silence (2, 44100);
            silence.clear();
            fx.reset();
            runSlot (fx, slot, silence);
            check (silence.getMagnitude (0, silence.getNumSamples()) < 1.0e-6f, "silence in, silence out");

            const auto dry = burst (len);
            auto wet = dry;
            fx.reset();
            runSlot (fx, slot, wet);
            check (finite (wet) && wet.getMagnitude (0, len) < 8.f, "finite and bounded");
            check (difference (wet, dry) > 0.01f, "does something");
            // cathedral and shimmer ring longest
            check (wet.getMagnitude (len - 4410, 4410) < 0.06f, "tail decays");

            auto again = dry;
            fx.reset();
            runSlot (fx, slot, again, 173);
            check (difference (again, wet) < 2.0e-3f, "independent of block size");

            auto bypass = dry;
            auto offSlot = slot;
            offSlot.on = false;
            runSlot (fx, offSlot, bypass);
            check (difference (bypass, dry) == 0.f, "bypass is transparent");

            bool extremesOk = true;
            for (float v : { 0.f, 1.f })
            {
                auto s = slot;
                s.p.fill (v);
                auto b = burst (len / 2);
                fx.reset();
                runSlot (fx, s, b);
                extremesOk = extremesOk && finite (b) && b.getMagnitude (0, b.getNumSamples()) < 40.f;
            }
            check (extremesOk, "extreme knobs stay finite");

            bool named = fxModeCount (type) > 0;
            for (int p = 0; p < kFxParams; ++p)
                if (fxInfo (type, mode).params[(size_t) p].name != nullptr)
                    named = named && fxValueText (type, mode, p, 0.5f).isNotEmpty();
            check (named, "knobs have value text");
        }
    }

    auto empty = defaultSlot (FxType::None);
    auto b = burst (4096);
    const auto dry = b;
    runSlot (fx, empty, b);
    CHECK (difference (b, dry) == 0.f, "empty slot is transparent");

    // dry stays at unity on a half-mixed delay
    auto slot = defaultSlot (FxType::Delay);
    slot.p[kMixParam] = 0.3f;
    fx.reset();
    auto m = burst (2000);
    const auto md = m;
    runSlot (fx, slot, m);
    CHECK (difference (m, md) < 1.0e-6f, "delay mix keeps the dry signal until the first echo");
}

static Project engineProject()
{
    Project pr = makeDefaultProject();
    auto& l = pr.loops[0];
    auto audio = makeHits();
    l.source = audio;
    l.id = 1;
    l.end = audio->length();
    for (int i = 0; i < 8; ++i)
        l.starts.push_back (i * audio->length() / 8);
    juce::Random rng (2);
    pr.pattern.lengthLocked = true;
    patterns::applyPreset (pr, 1, rng);      // eighths
    for (auto& c : pr.pattern.cells)
        c.bus1 = c.bus2 = true;
    return pr;
}

static Buffer runEngine (Engine& e, const Project& pr, const Macros& m, int total, int block,
                         double bpm = 120.0, double startPpq = 0.0)
{
    Buffer b (2, total);
    b.clear();
    const juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        Transport t;
        t.playing = true;
        t.bpm = bpm;
        t.ppq = startPpq + pos * bpm / 60.0 / kTestSr;
        counting = true;
        e.process (pr, m, t, midi, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n);
        counting = false;
    }
    return b;
}

static void testEngine()
{
    const int bar = 88200;
    auto engine = std::make_unique<Engine>();
    engine->prepare (kTestSr);
    auto fresh = [&] (const Project& pr, const Macros& m, int total, int block)
    {
        engine->reset();
        return runEngine (*engine, pr, m, total, block);
    };

    auto pr = engineProject();
    const auto withFx = fresh (pr, {}, bar, 512);
    CHECK (finite (withFx) && withFx.getMagnitude (0, bar) > 0.1f, "engine: plays");

    auto bare = pr;
    for (auto& c : bare.chains) c = FxChain {};
    const auto noFx = fresh (bare, {}, bar, 512);
    CHECK (difference (withFx, noFx) > 0.01f, "engine: send effects are heard");

    auto noSend = bare;
    for (auto& c : noSend.pattern.cells) c.bus1 = c.bus2 = false;
    CHECK (difference (fresh (noSend, {}, bar, 512), noFx) == 0.f, "engine: an empty bus adds nothing");

    auto quiet = pr;
    quiet.chains[0].level = quiet.chains[1].level = 0.f;
    CHECK (difference (fresh (quiet, {}, bar, 512), noFx) < 1.0e-6f, "engine: bus level 0 removes the sends");

    Macros quietOut;
    quietOut.outGainDb = -6.0206f;
    auto half = fresh (bare, quietOut, bar, 512);
    half.applyGain (2.f);
    CHECK (difference (half, noFx) < 1.0e-4f, "engine: output gain");

    // every effect type in use at once, all random macros on
    auto all = pr;
    int t = 1;
    for (int c = 0; c < kChains; ++c)
        for (int s = 0; s < kFxSlots && t < kFxTypes; ++s)
            all.chains[(size_t) c].slots[(size_t) s] = defaultSlot ((FxType) t++, 0, c < 2);
    all.guide = { GuideType::House, 0.f, 0.7f };
    Macros wild;
    wild.nudge = 0.5f;
    wild.rndPitch = 0.3f;
    auto heavy = all;                                    // plus the longest convolution on top
    heavy.chains[2].slots[3] = defaultSlot (FxType::Reverb, fxModeCount (FxType::Reverb) - 1);
    const auto started = juce::Time::getMillisecondCounterHiRes();
    fresh (heavy, wild, 4 * bar, 512);
    const double load = (juce::Time::getMillisecondCounterHiRes() - started) / (4.0 * bar / kTestSr * 10.0);
    std::printf ("full rack load: %.1f %% of one core at %.0f Hz\n", load, kTestSr);
    CHECK (load < 60.0, "engine: faster than real time with margin");
    const auto a = fresh (all, wild, 2 * bar, 512);
    const auto b = fresh (all, wild, 2 * bar, 97);
    const auto c = fresh (all, wild, 2 * bar, 2048);
    CHECK (finite (a) && a.getMagnitude (0, 2 * bar) < 8.f, "engine: full rack stays bounded");
    CHECK (difference (a, b) < 2.0e-3f && difference (a, c) < 2.0e-3f, "engine: full rack independent of block size");

    // duck pushes the whole sampler output down at each kick
    auto ducked = bare;
    ducked.guide = { GuideType::Kick, -60.f, 1.f };      // guide itself muted
    const auto d = fresh (ducked, {}, bar, 512);
    CHECK (rmsOf (d, 200, 800) < 0.2f * rmsOf (noFx, 200, 800), "engine: duck");

    const auto offline = renderMix (pr, {}, kTestSr, 120.0, 2, 1.0);
    CHECK (offline.getNumSamples() == 2 * bar + (int) kTestSr, "render: length");
    auto live = fresh (pr, {}, 2 * bar, 512);
    Buffer head (2, 2 * bar);
    for (int ch = 0; ch < 2; ++ch) head.copyFrom (ch, 0, offline, ch, 0, 2 * bar);
    CHECK (difference (head, live) < 1.0e-5f, "render: matches playback");
    CHECK (offline.getMagnitude (2 * bar + 200, 8000) > 1.0e-4f, "render: effect tail is kept");

    auto guided = pr;
    guided.guide = { GuideType::House, 0.f, 1.f };
    CHECK (difference (renderMix (guided, {}, kTestSr, 120.0, 1, 0.0), renderMix (pr, {}, kTestSr, 120.0, 1, 0.0)) == 0.f,
           "render: no guide, no duck");

    // effects asleep through 5 s of silence wake up as if fresh
    engine->reset();
    Buffer block (2, 512);
    const juce::MidiBuffer none;
    for (int pos = 0; pos < (int) (5 * kTestSr); pos += 512)
        engine->process (pr, {}, Transport {}, none, block.getWritePointer (0), block.getWritePointer (1), 512);
    const auto woken = runEngine (*engine, pr, {}, bar, 512);
    CHECK (difference (woken, fresh (pr, {}, bar, 512)) < 1.0e-6f, "engine: sleeping effects wake up clean");
}

// CPU of the engine with nothing to do: stopped, and playing with nothing sent to the buses.
static void testIdleCost()
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (kTestSr);
    const juce::MidiBuffer midi;
    Buffer b (2, 512);
    constexpr double seconds = 20.0;
    const int total = (int) (seconds * kTestSr);

    auto measure = [&] (const Project& pr, bool playing)
    {
        engine->reset();
        float peak = 0.f;
        const auto started = juce::Time::getMillisecondCounterHiRes();
        for (int pos = 0; pos < total; pos += 512)
        {
            Transport t;
            t.playing = playing;
            t.bpm = 120.0;
            t.ppq = pos * 2.0 / kTestSr;
            engine->process (pr, {}, t, midi, b.getWritePointer (0), b.getWritePointer (1), 512);
            peak = juce::jmax (peak, b.getMagnitude (0, 512));
        }
        return std::make_pair ((juce::Time::getMillisecondCounterHiRes() - started) / (seconds * 10.0), peak);
    };

    const auto stopped = measure (makeDefaultProject(), false);
    std::printf ("idle load, stopped: %.3f %% of one core\n", stopped.first);
    CHECK (stopped.second == 0.f, "idle: a stopped engine is silent");

    auto noSends = engineProject();
    for (auto& c : noSends.pattern.cells) c.bus1 = c.bus2 = false;
    const auto playing = measure (noSends, true);
    std::printf ("load, playing without sends: %.3f %% of one core\n", playing.first);
    CHECK (playing.second > 0.1f, "idle: playing without sends still plays");
}

// A continuous vocal-like loop in one long cell, cut into parts on and off the beat, renders like
// the uncut cell: as recorded and time-stretched.
static void testCutIsSeamless()
{
    const double bpm = 152.0;
    const int len = (int) std::round (2 * 4 * 60.0 / bpm * kTestSr);   // two bars
    auto s = std::make_shared<Sample>();
    s->sampleRate = kTestSr;
    s->audio.setSize (2, len);
    juce::Random rng (11);
    float env = 0.f;
    int next = 0;
    double f = 200.0, ph = 0.0;
    for (int i = 0; i < len; ++i)
    {
        if (i >= next) { env = 1.f; next = i + (int) ((0.08 + 0.22 * rng.nextFloat()) * kTestSr); f = 150.0 + 300.0 * rng.nextFloat(); }
        env = 0.25f + (env - 0.25f) * 0.9995f;   // syllables that never go quiet
        ph += f / kTestSr;
        const float v = env * 0.5f * (float) std::sin (kTwoPi * ph);
        s->audio.setSample (0, i, v);
        s->audio.setSample (1, i, v);
    }

    for (const double host : { 152.0, 150.0 })            // as recorded, and time-stretched
    {
        SharedProject sp;
        sp.setLoop (0, "vocal", s, bpm, 0);
        auto settings = sp.snapshot().loops[0].slicing;
        settings.mode = SliceMode::OneShot;                // the whole loop is one slice
        sp.reslice (0, settings);
        sp.edit ([] (Project& p)
        {
            patterns::clearSequence (p);
            p.pattern.bars = 2;
            p.pattern.division = 16;
            p.pattern.swing = 0.f;
            Cell c;
            c.length = p.pattern.totalSteps();
            c.pid = 0;
            p.pattern.pids.push_back ({ 0, 0 });
            p.pattern.cells.push_back (c);
        });
        StretchWorker worker (sp);
        worker.update (host);
        const auto whole = renderMix (sp.snapshot(), {}, kTestSr, host, 1, 0.0);

        sp.edit ([host] (Project& p)
        {
            for (int step : { 3, 8, 13, 16, 21, 27 })
                patterns::cutCell (p, patterns::cellAt (p.pattern, step), step, host);
        });
        worker.update (host);
        const auto pr = sp.snapshot();
        const auto parts = renderMix (pr, {}, kTestSr, host, 1, 0.0);

        int longest = 0, run = 0;
        double error = 0.0, level = 0.0;
        for (int i = 0; i < parts.getNumSamples(); ++i)
        {
            run = std::abs (parts.getSample (0, i)) < 1.0e-3f ? run + 1 : 0;
            longest = juce::jmax (longest, run);
            const double d = parts.getSample (0, i) - whole.getSample (0, i);
            error += d * d;
            level += (double) whole.getSample (0, i) * whole.getSample (0, i);
        }
        const double relative = std::sqrt (error / juce::jmax (1.0e-9, level));
        std::printf ("cut into %d parts, host %.0f bpm: longest quiet run %.2f ms, difference from the uncut cell %.1f dB\n",
                     (int) pr.pattern.cells.size(), host, longest * 1000.0 / kTestSr, juce::Decibels::gainToDecibels (relative, -200.0));
        CHECK (pr.pattern.cells.size() == 7 && (pr.loops[0].processed == nullptr) == (host == bpm),
               "cut: seven parts; the stretched audio plays when the host tempo differs");
        // what is left is the hit landing on a whole sample: up to one sample after the cut
        CHECK (longest < (int) (0.001 * kTestSr) && relative < 0.05, "cut: a continuous loop cut into parts plays back unbroken");
    }
}

// A cell's pitch is heard in the bounce, on the time-stretched audio too.
static void testCellPitchIsHeard()
{
    auto tone = makeChord ({ 57 }, 2.0);                 // A3, 220 Hz
    for (const double host : { 120.0, 100.0 })           // the loop's own tempo, and stretched
    {
        SharedProject sp;
        sp.setLoop (0, "tone", tone, 120.0, 9);
        auto settings = sp.snapshot().loops[0].slicing;
        settings.mode = SliceMode::Fixed;
        settings.fixedCount = 4;
        sp.reslice (0, settings);
        sp.edit ([] (Project& p)
        {
            patterns::clearSequence (p);
            p.pattern.bars = 1;
            for (int i = 0; i < 4; ++i)                  // the four slices on the beats, where they were recorded
            {
                Cell c;
                c.start = 4 * i;
                c.length = 4;
                c.pid = i;
                p.pattern.pids.push_back ({ 0, i });
                p.pattern.cells.push_back (c);
            }
            p.pattern.cells[1].pitch = 12;
        });
        StretchWorker worker (sp);
        worker.update (host);
        const auto pr = sp.snapshot();
        const auto out = renderMix (pr, {}, kTestSr, host, 1, 0.0);

        // count rising zero crossings over 0.1 s inside the first two cells
        const double beat = 60.0 / host * kTestSr;
        auto hz = [&] (double startBeat)
        {
            const int a = (int) (startBeat * beat + 0.1 * beat), b = a + (int) (0.1 * kTestSr);
            int n = 0;
            for (int i = a + 1; i < b; ++i)
                if (out.getSample (0, i - 1) < 0.f && out.getSample (0, i) >= 0.f) ++n;
            return n * 10.0;
        };
        const double plain = hz (0.0), raised = hz (1.0);    // four slices of one beat each
        std::printf ("cell pitch at %.0f bpm: cell 1 %.0f Hz, cell 2 (+12 st) %.0f Hz\n", host, plain, raised);
        CHECK (std::abs (plain - 220.0) < 20.0 && std::abs (raised - 440.0) < 30.0, "a cell's pitch is heard in the sequence");
    }
}

// A saved slot whose mode this build does not have (a newer version's) plays as the last mode. It was
// reset on every block, which wiped a delay's echoes.
static void testModeOutOfRange()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fx;
    fx.prepare (kTestSr, irs);
    const int len = (int) (2 * kTestSr);
    auto last = defaultSlot (FxType::Delay, fxModeCount (FxType::Delay) - 1);
    last.p[kMixParam] = 1.f;
    auto past = last;
    past.mode = fxModeCount (FxType::Delay);
    auto a = burst (len), b = burst (len);
    fx.reset();
    runSlot (fx, last, a);
    fx.reset();
    runSlot (fx, past, b);
    CHECK (a.getMagnitude (len / 2, len / 2) > 0.01f && difference (a, b) < 1.0e-6f,
           "fx: a mode past the last one plays as the last mode");
}

// Host tempos outside 20..400 BPM: the chunks inside a big host block sit where the host's own tempo
// puts them, so the block size changes nothing.
static void testExtremeHostTempo()
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (kTestSr);
    const auto pr = engineProject();
    for (const double bpm : { 450.0, 15.0 })
    {
        const int total = (int) (3 * kTestSr);
        engine->reset();
        const auto small = runEngine (*engine, pr, {}, total, 512, bpm);
        engine->reset();
        const auto big = runEngine (*engine, pr, {}, total, 2048, bpm);
        CHECK (small.getMagnitude (0, total) > 0.1f && difference (small, big) < 2.0e-3f,
               bpm > 400.0 ? "engine: 450 BPM from the host, any block size" : "engine: 15 BPM from the host, any block size");
    }
}

// A bounce from a later lap is what the engine plays there: Chance, Nudge, Rnd Pitch, Glitch and
// Grains all choose by song position.
static void testRenderFromLap()
{
    auto pr = engineProject();
    pr.chains[0].slots[1] = defaultSlot (FxType::Glitch, 0, true);
    pr.chains[1].slots[1] = defaultSlot (FxType::Grains, 0, true);
    Macros m;
    m.chance = 0.5f;
    m.nudge = 0.3f;
    m.rndPitch = 0.3f;
    const double lapPpq = pr.pattern.totalSteps() * pr.pattern.ppqPerStep();
    const double from = 3 * lapPpq;
    const int lap = (int) std::lround (lapPpq * 60.0 / 120.0 * kTestSr);

    auto engine = std::make_unique<Engine>();
    engine->prepare (kTestSr);
    const auto live = runEngine (*engine, pr, m, lap, 512, 120.0, from);
    const auto bounce = renderMix (pr, m, kTestSr, 120.0, 1, 0.0, from);
    const auto fromTop = renderMix (pr, m, kTestSr, 120.0, 1, 0.0);
    CHECK (bounce.getNumSamples() == lap && live.getMagnitude (0, lap) > 0.1f && difference (live, bounce) < 1.0e-5f
               && difference (live, fromTop) > 0.01f,
           "render: a bounce from a later lap matches what played there");
}

// Grains spawn by song position: a slot started part way through (a bounce from bar 17 starts fresh)
// spawns the same grains as one that ran from the top, once its history has filled.
static void testGrainsFollowPosition()
{
    ImpulseResponses irs;
    irs.prepare (kTestSr);
    FxProcessor fromTop, fresh;
    fromTop.prepare (kTestSr, irs);
    fresh.prepare (kTestSr, irs);
    const int total = (int) (6 * kTestSr), late = (int) (2 * kTestSr) + 123, compareFrom = (int) (4 * kTestSr);

    Buffer input (2, total);
    juce::Random rng (9);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < total; ++i)
            input.setSample (c, i, 0.3f * (rng.nextFloat() * 2.f - 1.f));

    for (int mode = 0; mode < fxModeCount (FxType::Grains); ++mode)
    {
        auto slot = defaultSlot (FxType::Grains, mode);
        slot.p[1] = 0.6f;                 // spawn jitter
        slot.p[6] = 0.f;                  // no feedback: the history is only the input
        slot.p[kMixParam] = 1.f;
        auto run = [&] (FxProcessor& fx, Buffer& b, int from)
        {
            fx.reset();
            for (int pos = from; pos < total; pos += 512)
            {
                const int n = juce::jmin (512, total - pos);
                FxContext ctx;
                ctx.bpm = 120.0;
                ctx.position = pos;
                fx.process (slot, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, ctx);
            }
        };
        auto a = input, b = input;
        run (fromTop, a, 0);
        run (fresh, b, late);
        float worst = 0.f;
        for (int c = 0; c < 2; ++c)
            for (int i = compareFrom; i < total; ++i)
                worst = juce::jmax (worst, std::abs (a.getSample (c, i) - b.getSample (c, i)));
        CHECK (worst < 1.0e-5f, mode == 0 ? "grains (Free): spawns follow the song position" : "grains (Sync): spawns follow the song position");
    }
}

// The same Glitch or Grains on two chains makes its own choices.
static void testSlotsIndependent()
{
    FxRack rack;
    rack.prepare (kTestSr);
    for (const auto type : { FxType::Glitch, FxType::Grains })
    {
        FxChain chain;
        chain.slots[0] = defaultSlot (type, 1);
        chain.slots[0].p[kMixParam] = 1.f;
        const int len = (int) (0.5 * kTestSr);
        auto a = burst (len), b = a;
        rack.reset();
        for (int pos = 0; pos < len; pos += 512)
        {
            const int n = juce::jmin (512, len - pos);
            FxContext ctx;
            ctx.bpm = 120.0;
            ctx.position = pos;
            rack.process (0, chain, a.getWritePointer (0, pos), a.getWritePointer (1, pos), n, ctx);
            rack.process (1, chain, b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, ctx);
        }
        CHECK (difference (a, b) > 0.01f, type == FxType::Glitch ? "glitch: two slots make their own choices"
                                                                 : "grains: two slots make their own choices");
    }
}

// Free modes read their knob in Hz; Sync modes as a note value.
static void testFreeKnobLabels()
{
    CHECK (fxValueText (FxType::Glitch, 0, 4, 0.f) == "1 Hz" && fxValueText (FxType::Glitch, 0, 4, 1.f) == "16 Hz"
               && fxValueText (FxType::Glitch, 1, 4, 0.f) == "1/32",
           "glitch: Free rate in Hz, Sync rate as a note value");
    CHECK (fxValueText (FxType::Grains, 0, 0, 0.f) == "60 Hz" && fxValueText (FxType::Grains, 0, 0, 1.f) == "2 Hz"
               && fxValueText (FxType::Grains, 1, 0, 0.f) == "1/32",
           "grains: Free spawn in Hz, Sync spawn as a note value");
}

int main()
{
    testCellPitchIsHeard();
    testCutIsSeamless();
    testEveryMode();
    testEngine();
    testModeOutOfRange();
    testExtremeHostTempo();
    testRenderFromLap();
    testGrainsFollowPosition();
    testSlotsIndependent();
    testFreeKnobLabels();
    testIdleCost();
    CHECK (allocations == 0, "no C++ allocations while processing");
    return testResult();
}
