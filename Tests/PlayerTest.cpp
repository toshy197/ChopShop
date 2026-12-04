// Audio engine tests: sequencing, macros, MIDI, buses, guide and duck. Headless.
#include "TestUtil.h"
#include "Core/Engine.h"
#include "Core/Patterns.h"
#include "Core/Player.h"
#include <atomic>
#include <cstdlib>
#include <new>

using namespace cs;

// Counts C++ allocations while `counting` is set (does not see raw malloc calls).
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

constexpr int kSlice = 11025;      // 0.25 s
constexpr int kBar = 88200;        // one 4/4 bar at 120 bpm
constexpr double kStep = 5512.5;   // 1/16

// Four slices holding the constant values 0.1, 0.2, 0.3, 0.4, so output levels name the slice.
static Project makeProject()
{
    Project pr;
    auto s = std::make_shared<Sample>();
    s->sampleRate = kTestSr;
    s->audio.setSize (2, 4 * kSlice);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 4 * kSlice; ++i)
            s->audio.setSample (c, i, 0.1f * (float) (1 + i / kSlice));

    auto& l = pr.loops[0];
    l.source = s;
    l.id = 1;
    l.end = 4 * kSlice;
    l.starts = { 0, kSlice, 2 * kSlice, 3 * kSlice };
    l.slicing.declickMs = 0.f;
    for (int i = 0; i < 4; ++i)
        pr.keyMap[(size_t) (kRootNote + i)] = { 0, i };
    return pr;
}

static void addCell (Project& pr, int start, int length, int slice)
{
    Cell c;
    c.start = start;
    c.length = length;
    c.pid = (int) pr.pattern.pids.size();
    pr.pattern.pids.push_back ({ 0, slice });
    pr.pattern.cells.push_back (c);
}

static Project quarters()   // slices 0 1 2 3 on the beats, each 4 steps
{
    auto pr = makeProject();
    for (int i = 0; i < 4; ++i)
        addCell (pr, i * 4, 4, i);
    return pr;
}

struct Out
{
    juce::AudioBuffer<float> dry, send1, send2, guide;
    std::vector<float> duck;
    int hitsMaster = 0, hitsBus1 = 0;

    float at (int i) const { return dry.getSample (0, i); }
};

struct Note { int at, note; bool on; };

static Out run (const Project& pr, const Macros& m, int total, int block = 512, bool playing = true,
                std::vector<Note> notes = {}, Player* external = nullptr)
{
    Out o;
    for (auto* b : { &o.dry, &o.send1, &o.send2, &o.guide })
    {
        b->setSize (2, total);
        b->clear();
    }
    o.duck.assign ((size_t) total, 1.f);

    Player local;
    Player& p = external != nullptr ? *external : local;
    if (external == nullptr) p.prepare (kTestSr);
    juce::MidiBuffer midi;
    midi.ensureSize (256);

    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        midi.clear();
        for (auto& e : notes)
            if (e.at >= pos && e.at < pos + n)
                midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, 1.0f)
                                    : juce::MidiMessage::noteOff (1, e.note), e.at - pos);
        PlayerOutput out;
        for (int c = 0; c < 2; ++c)
        {
            out.dry[c] = o.dry.getWritePointer (c, pos);
            out.send1[c] = o.send1.getWritePointer (c, pos);
            out.send2[c] = o.send2.getWritePointer (c, pos);
            out.guide[c] = o.guide.getWritePointer (c, pos);
        }
        out.duck = o.duck.data() + pos;

        Transport t;
        t.playing = playing;
        t.bpm = 120.0;
        t.ppq = pos * 2.0 / kTestSr;
        counting = true;
        p.process (pr, m, t, midi, out, n);
        counting = false;
        o.hitsMaster += p.hits (2).count;
        o.hitsBus1 += p.hits (0).count;
    }
    return o;
}

static bool near (float a, float b) { return std::abs (a - b) < 0.005f; }

static bool identical (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumSamples() != b.getNumSamples()) return false;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < a.getNumSamples(); ++i)
            if (a.getSample (c, i) != b.getSample (c, i)) return false;
    return true;
}

static bool silent (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples()) == 0.f; }

static int beat (int i) { return (int) (i * 4 * kStep); }

static void testSequencer()
{
    const auto pr = quarters();
    auto o = run (pr, {}, kBar);
    bool ok = true;
    for (int i = 0; i < 4; ++i)
        ok = ok && near (o.at (beat (i) + 100), 0.1f * (float) (i + 1)) && near (o.at (beat (i) + kSlice - 200), 0.1f * (float) (i + 1));
    CHECK (ok, "sequence: each beat plays its slice");
    CHECK (o.at (beat (0) + kSlice + 200) == 0.f, "sequence: slice ends when its audio ends");
    CHECK (o.hitsMaster == 4 && o.hitsBus1 == 0, "sequence: hit list");
    CHECK (silent (run (pr, {}, 20000, 512, false).dry), "stopped transport is silent");

    auto two = run (pr, {}, 2 * kBar);
    CHECK (near (two.at (kBar + 100), 0.1f) && near (two.at (kBar + beat (3) + 100), 0.4f), "sequence: loops");

    auto empty = pr;
    empty.pattern.cells.clear();
    CHECK (silent (run (empty, {}, kBar).dry), "empty sequence is silent");
}

static void testBlockSizeIndependence()
{
    auto pr = quarters();
    pr.pattern.swing = 0.5f;
    pr.pattern.cells[1].repeats = 3;
    pr.pattern.cells[2].fadeOut = 0.5f;
    pr.pattern.cells[3].bus1 = true;
    pr.guide = { GuideType::DnB, 0.f, 0.8f };
    pr.loops[0].slicing.declickMs = 3.f;
    Macros m;
    m.nudge = 0.5f;
    m.chance = 0.8f;
    m.tight = 0.3f;
    m.rndPitch = 0.5f;

    const auto a = run (pr, m, 3 * kBar, 37), b = run (pr, m, 3 * kBar, 211), c = run (pr, m, 3 * kBar, 4096);
    CHECK (identical (a.dry, b.dry) && identical (a.dry, c.dry), "block size: dry identical");
    CHECK (identical (a.send1, b.send1) && identical (a.guide, c.guide), "block size: send and guide identical");
    CHECK (a.duck == b.duck && a.duck == c.duck, "block size: duck identical");
    CHECK (a.hitsMaster == c.hitsMaster, "block size: same hit count");

    bool differs = false;
    for (int i = 0; i < kBar && ! differs; ++i)
        differs = a.at (i) != a.at (kBar + i) || a.at (i) != a.at (2 * kBar + i);
    CHECK (differs, "random macros vary from lap to lap");
}

static void testCellFeatures()
{
    Macros m;
    auto pr = quarters();
    pr.pattern.cells[0].gate = 0.25f;                 // 4 steps -> 1 step
    auto o = run (pr, m, kBar);
    CHECK (near (o.at ((int) kStep - 100), 0.1f) && o.at ((int) kStep + 100) == 0.f, "gate shortens the hit");
    m.gate = 0.f;
    CHECK (near (run (pr, m, kBar).at ((int) kStep + 100), 0.1f), "gate macro off restores full length");
    m.gate = 0.5f;                                    // effective 0.625 of 22050 = 13781, slice is 11025
    CHECK (near (run (pr, m, kBar).at (kSlice - 200), 0.1f), "gate macro scales the strength");

    m = {};
    pr = quarters();
    pr.pattern.cells[1].repeats = 4;
    o = run (pr, m, kBar);
    CHECK (o.hitsMaster == 7, "repeats retrigger");
    pr.loops[0].slicing.declickMs = 3.f;
    o = run (pr, m, kBar);
    CHECK (o.at (beat (1) + (int) kStep) < 0.05f && near (o.at (beat (1) + (int) kStep + 400), 0.2f), "repeat boundary is de-clicked");

    pr = quarters();
    pr.pattern.cells[0].fadeIn = 0.5f;
    pr.pattern.cells[1].fadeOut = 0.5f;
    pr.pattern.cells[2].gainDb = -6.0206f;
    o = run (pr, m, kBar);
    CHECK (near (o.at (kSlice / 4), 0.05f), "fade in is halfway at its midpoint");
    CHECK (near (o.at (beat (1) + kSlice * 3 / 4), 0.1f), "fade out is halfway at its midpoint");
    CHECK (near (o.at (beat (2) + 100), 0.15f), "cell gain");
    pr.pattern.cells[0].curveIn = 0.5f;
    CHECK (near (run (pr, m, kBar).at (kSlice / 4), 0.025f), "fade curve bends the ramp");

    pr = quarters();
    m.tight = 1.f;                                    // right: fade in over the first half
    o = run (pr, m, kBar);
    CHECK (o.at (100) < 0.01f && near (o.at (kSlice / 2 + 100), 0.1f) && near (o.at (kSlice - 100), 0.1f), "tight right fades in only");
    m.tight = -1.f;                                   // left: ends at 40 %, fading out over its second half
    o = run (pr, m, kBar);
    CHECK (near (o.at (100), 0.1f) && o.at (kSlice * 2 / 5 - 100) < 0.01f && o.at (kSlice / 2) == 0.f, "tight left cuts and fades out early");

    m = {};
    pr = makeProject();
    addCell (pr, 1, 4, 0);
    pr.pattern.swing = 1.f;
    o = run (pr, m, kBar);
    const int expected = (int) std::ceil (1.33 * kStep);
    CHECK (o.at (expected - 3) == 0.f && o.at (expected + 3) > 0.05f, "swing delays an off step");

    pr = makeProject();
    addCell (pr, 0, 2, 3);                            // 2 steps = 11025: pitch up an octave halves it
    pr.pattern.cells[0].pitch = 12;
    o = run (pr, m, kBar);
    CHECK (near (o.at (kSlice / 2 - 200), 0.4f) && o.at (kSlice / 2 + 200) == 0.f, "cell pitch changes the rate");

    pr = makeProject();                               // overlapping long slice is choked by the next hit
    addCell (pr, 0, 1, 0);
    addCell (pr, 1, 1, 1);
    o = run (pr, m, kBar);
    CHECK (near (o.at ((int) kStep + 400), 0.2f), "next hit chokes the previous one");
}

static void testOffsets()
{
    auto pr = quarters();
    pr.pattern.cells[1].offset = 0.5f;               // half a step late
    auto o = run (pr, {}, kBar);
    const int late = beat (1) + (int) (kStep * 0.5);
    CHECK (o.at (late - 100) == 0.f && near (o.at (late + 100), 0.2f), "offset: a cell plays off the grid");

    pr = quarters();
    pr.pattern.cells[0].offset = -0.5f;              // the first cell of the next lap comes early
    o = run (pr, {}, 2 * kBar);
    const int early = kBar - (int) (kStep * 0.5);
    CHECK (o.at (100) == 0.f && near (o.at (early + 100), 0.1f), "offset: early hits cross the lap boundary");

    // a slice longer than its cell, followed by a late cell: it plays on until that one starts
    pr = makeProject();
    addCell (pr, 0, 1, 0);                           // slice 0 is 2 steps long
    addCell (pr, 1, 3, 1);
    pr.pattern.cells[1].offset = 0.5f;
    o = run (pr, {}, kBar);
    CHECK (near (o.at ((int) (kStep * 1.4)), 0.1f) && near (o.at ((int) (kStep * 1.5) + 100), 0.2f),
           "offset: the cell before a late one lasts until it starts");
}

// A cell cut into parts sounds like the whole cell: each part plays on from where the one before it
// stopped, and the two cross-fade at the cut instead of dipping.
static void testCutParts()
{
    auto pr = makeProject();
    auto s = std::make_shared<Sample>();             // one slice of a slow sine, two bars long
    s->sampleRate = kTestSr;
    s->audio.setSize (2, 2 * kBar);
    auto sine = [] (double i) { return 0.5f * (float) std::sin (kTwoPi * 110.25 * i / kTestSr); };
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 2 * kBar; ++i)
            s->audio.setSample (c, i, sine (i));
    auto& l = pr.loops[0];
    l.source = s;
    l.end = 2 * kBar;
    l.starts = { 0 };
    l.slicing.declickMs = 3.f;
    addCell (pr, 0, 16, 0);

    auto cut = [] (Project p, std::initializer_list<int> steps)
    {
        for (int step : steps)
            patterns::cutCell (p, patterns::cellAt (p.pattern, step), step, 120.0);
        return p;
    };
    auto worst = [] (const Out& a, const Out& b)
    {
        float w = 0.f;
        for (int i = 0; i < kBar; ++i) w = juce::jmax (w, std::abs (a.at (i) - b.at (i)));
        return w;
    };

    const auto whole = run (pr, {}, kBar);
    const auto beats = cut (pr, { 4, 8, 12 });
    CHECK (beats.pattern.cells.size() == 4, "cut parts: four parts");
    CHECK (worst (whole, run (beats, {}, kBar)) < 1.0e-4f, "cut parts: cuts on the beat are not heard");
    CHECK (identical (run (beats, {}, kBar, 37).dry, run (beats, {}, kBar, 4096).dry), "cut parts: block size makes no difference");

    // off the beat a hit lands on the next whole sample, up to one sample after the cut
    const auto odd = cut (pr, { 3, 5, 10 });
    CHECK (worst (whole, run (odd, {}, kBar)) < 0.01f, "cut parts: cuts off the beat are not heard");

    auto swung = pr;
    swung.pattern.swing = 1.f;
    const float swingError = worst (run (swung, {}, kBar), run (cut (swung, { 3, 5, 10 }), {}, kBar));
    std::printf ("cut parts with full swing: worst difference %.4f\n", swingError);
    CHECK (swingError < 0.01f, "cut parts: a swung part plays on from where the part before it is");

    auto pitched = pr;
    pitched.pattern.cells[0].pitch = 12;             // twice as fast: the two bars fill one
    CHECK (worst (run (pitched, {}, kBar), run (cut (pitched, { 4, 8, 12 }), {}, kBar)) < 1.0e-4f,
           "cut parts: a pitched cell plays on at its own speed");

    auto gated = beats;                              // a part that stops early leaves the cut as before
    gated.pattern.cells[0].gate = 0.5f;
    const auto g = run (gated, {}, kBar);
    CHECK (g.at ((int) (2 * kStep) + 100) == 0.f && std::abs (g.at (beat (1) + 200) - sine (beat (1) + 200)) < 1.0e-4f,
           "cut parts: a gated part ends, the next still plays on");

    auto beyond = pr;                                // nothing of the slice left: silent
    beyond.pattern.cells[0].skip = 9.f;
    CHECK (silent (run (beyond, {}, kBar).dry), "cut parts: a part past the end of its slice is silent");

    Player p;
    p.prepare (kTestSr);
    p.preview ({ 0, 0 }, 0.f, 0.f, false, false, 1.f);   // one beat into the slice
    const auto o = run (pr, {}, 4096, 512, false, {}, &p);
    CHECK (std::abs (o.at (300) - sine (beat (1) + 300)) < 1.0e-4f, "preview a cut part from its place in the slice");
}

// Cell::slide moves the audio a cell plays through the loop; Loop::drum lets hits ring past their cell.
static void testSlideAndDrum()
{
    auto pr = quarters();
    pr.pattern.cells[0].slide = 0.5f;                // a slice is half a beat: the next slice's audio
    pr.pattern.cells[1].slide = -0.5f;               // the previous one's
    pr.pattern.cells[3].slide = 0.5f;                // past the loop's end: stays where it is
    auto o = run (pr, {}, kBar);
    CHECK (near (o.at (100), 0.2f) && near (o.at (kSlice - 200), 0.2f) && o.at (kSlice + 200) == 0.f,
           "slide: a cell plays the audio half a beat later, for its slice's length");
    CHECK (near (o.at (beat (1) + 100), 0.1f), "slide: back into the slice before");
    CHECK (near (o.at (beat (3) + 100), 0.4f), "slide: kept inside the loop's audio");

    pr.pattern.cells[2].slide = 0.25f;               // across a slice boundary
    o = run (pr, {}, kBar);
    CHECK (near (o.at (beat (2) + 100), 0.3f) && near (o.at (beat (2) + kSlice / 2 + 100), 0.4f),
           "slide: plays across the slice boundary");
    CHECK (identical (run (pr, {}, kBar, 37).dry, run (pr, {}, kBar, 4096).dry), "slide: block size makes no difference");

    Player p;
    p.prepare (kTestSr);
    p.preview ({ 0, 0 }, 0.f, 0.f, false, false, 0.f, 0.5f);
    CHECK (near (run (pr, {}, 4096, 512, false, {}, &p).at (300), 0.2f), "slide: preview plays the moved audio");

    pr = makeProject();                              // one-step cells, slices two steps long
    addCell (pr, 0, 1, 0);
    addCell (pr, 8, 1, 2);
    o = run (pr, {}, kBar);
    CHECK (near (o.at ((int) kStep - 200), 0.1f) && o.at ((int) kStep + 200) == 0.f, "drum off: a hit stops with its cell");
    pr.loops[0].drum = true;
    o = run (pr, {}, kBar);
    CHECK (near (o.at ((int) kStep + 200), 0.1f) && near (o.at (kSlice - 200), 0.1f) && o.at (kSlice + 200) == 0.f,
           "drum: a hit rings to the end of its slice");
    pr.pattern.cells[0].gate = 0.5f;
    o = run (pr, {}, kBar);
    CHECK (o.at ((int) (kStep * 0.5) + 200) == 0.f, "drum: a gated hit still stops with its gate");

    pr = makeProject();                              // the next hit still cuts a ringing one
    pr.loops[0].drum = true;
    addCell (pr, 0, 1, 0);
    addCell (pr, 1, 1, 3);
    CHECK (near (run (pr, {}, kBar).at ((int) kStep + 400), 0.4f), "drum: the next hit cuts the ring");

    Player q;                                        // a whole loop being auditioned can be asked about and stopped
    q.prepare (kTestSr);
    q.preview ({ 0, -1 });
    run (pr, {}, 512, 512, false, {}, &q);
    CHECK (q.previewingLoop() == 0, "loop preview: reported while it plays");
    q.stopPreview();
    run (pr, {}, 1024, 512, false, {}, &q);
    CHECK (q.previewingLoop() == -1, "loop preview: stopped");
}

static void testMidiOnly()
{
    const auto pr = quarters();
    Macros m;
    m.sequence = false;
    CHECK (silent (run (pr, m, kBar).dry), "MIDI only: a playing transport leaves the sequence silent");
    const auto o = run (pr, m, 20000, 512, true, { { 100, kRootNote + 2, true } });
    CHECK (near (o.at (300), 0.3f), "MIDI only: notes still play");
}

static void testMacros()
{
    auto pr = quarters();
    Macros m;
    m.chance = 0.f;
    CHECK (silent (run (pr, m, kBar).dry), "chance 0 is silent");
    m.chance = 0.5f;
    const int hits = run (pr, m, 16 * kBar).hitsMaster;
    CHECK (hits > 16 && hits < 48, "chance 0.5 drops about half");

    m = {};
    m.nudge = 1.f;
    auto o = run (pr, m, 4 * kBar);
    bool allChanged = true;
    for (int lap = 0; lap < 4; ++lap)
        for (int i = 0; i < 4; ++i)
        {
            const float v = o.at (lap * kBar + beat (i) + 100);
            allChanged = allChanged && v > 0.05f && ! near (v, 0.1f * (float) (i + 1));
        }
    CHECK (allChanged, "nudge 1 always plays another slice");

    // loop 1 is 20 dB down, so its slices can be told apart from loop 0's
    pr.loops[1] = pr.loops[0];
    pr.loops[1].id = 2;
    pr.loops[1].gainDb = -20.f;
    for (const float amount : { 0.7f, 1.f })
    {
        m.nudge = amount;
        const auto n = run (pr, m, 32 * kBar);
        int changed = 0, neighbours = 0, other = 0;
        for (int lap = 0; lap < 32; ++lap)
            for (int i = 0; i < 4; ++i)
            {
                const float v = n.at (lap * kBar + beat (i) + 100);
                if (near (v, 0.1f * (float) (i + 1))) continue;
                ++changed;
                other += v < 0.05f ? 1 : 0;
                neighbours += near (v, 0.1f * (float) ((i + 1) % 4 + 1)) || near (v, 0.1f * (float) ((i + 3) % 4 + 1)) ? 1 : 0;
            }
        if (amount < 0.75f)
            CHECK (changed > 60 && neighbours == changed && other == 0, "nudge below 75 % takes a neighbouring slice");
        else
            CHECK (other > 20 && changed - neighbours > 20, "nudge above 75 % takes any slice of any loop");
    }
    pr = quarters();
    m.nudge = 1.f;
    o = run (pr, m, 4 * kBar);
    CHECK (identical (o.dry, run (pr, m, 4 * kBar).dry), "same run twice is identical");

    m = {};
    m.rndPitch = 0.5f;
    m.scale = patterns::kOctaves;
    m.bipolar = false;
    pr = makeProject();
    addCell (pr, 0, 16, 0);
    o = run (pr, m, 8 * kBar);
    int shortened = 0;
    for (int lap = 0; lap < 8; ++lap)
        shortened += o.at (lap * kBar + kSlice * 3 / 4) == 0.f ? 1 : 0;
    CHECK (shortened > 0 && shortened < 8, "random pitch varies per lap and only goes up");
}

static void testBusesAndMix()
{
    auto pr = quarters();
    pr.pattern.cells[0].bus1 = true;
    pr.pattern.cells[1].bus2 = true;
    auto o = run (pr, {}, kBar);
    CHECK (near (o.send1.getSample (0, 100), 0.1f) && near (o.at (100), 0.1f), "bus 1 gets a copy");
    CHECK (near (o.send2.getSample (0, beat (1) + 100), 0.2f) && o.send1.getSample (0, beat (1) + 100) == 0.f, "bus 2");
    CHECK (o.hitsBus1 == 1, "bus hit list");

    pr.loops[0].mute = true;
    CHECK (silent (run (pr, {}, kBar).dry), "mute");
    pr.loops[0].mute = false;
    pr.loops[1] = pr.loops[0];
    pr.loops[1].id = 2;
    pr.loops[1].solo = true;
    CHECK (silent (run (pr, {}, kBar).dry), "solo of another loop silences this one");
    pr.loops[0].solo = true;
    CHECK (! silent (run (pr, {}, kBar).dry), "soloed loop plays");

    pr = quarters();
    pr.loops[0].gainDb = -6.0206f;
    CHECK (near (run (pr, {}, kBar).at (100), 0.05f), "loop gain");

    pr = quarters();                                  // stretched audio takes over when present
    auto proc = std::make_shared<Sample> (*pr.loops[0].source);
    proc->audio.applyGain (2.f);
    pr.loops[0].processed = proc;
    pr.loops[0].pStarts = pr.loops[0].starts;
    pr.loops[0].pEnd = pr.loops[0].end;
    pr.loops[0].pId = 7;
    CHECK (near (run (pr, {}, kBar).at (100), 0.2f), "processed buffer is used");
}

static void testMidiAndPreview()
{
    const auto pr = quarters();
    auto o = run (pr, {}, 20000, 512, false, { { 100, kRootNote + 2, true } });
    CHECK (o.at (50) == 0.f && near (o.at (300), 0.3f), "midi note plays the mapped slice");
    o = run (pr, {}, 20000, 512, false, { { 0, kRootNote, true }, { 0, kRootNote + 1, true } });
    CHECK (near (o.at (300), 0.3f), "midi is polyphonic");
    o = run (pr, {}, 20000, 512, false, { { 0, kRootNote, true }, { 2000, kRootNote, false } });
    CHECK (near (o.at (1900), 0.1f) && o.at (2000 + 300) == 0.f && o.at (2000 + 100) > 0.f, "note off releases over 5 ms");
    o = run (pr, {}, 20000, 512, false, { { 0, kRootNote + 40, true }, { 0, 10, true } });
    CHECK (silent (o.dry), "unmapped notes are ignored");

    Player p;
    p.prepare (kTestSr);
    p.preview ({ 0, 3 });
    o = run (pr, {}, 4096, 512, false, {}, &p);
    CHECK (near (o.at (300), 0.4f) && o.hitsMaster == 0, "preview a slice");
    p.preview ({ 0, 3 }, 12.f, -6.0206f);            // a cell's pitch and gain: twice as fast, half as loud
    o = run (pr, {}, 20000, 512, false, {}, &p);
    CHECK (near (o.at (300), 0.2f) && near (o.at (kSlice / 2 - 300), 0.2f) && o.at (kSlice / 2 + 300) == 0.f,
           "preview with a cell's pitch and gain");
    p.preview ({ 0, 3 }, 0.f, 0.f, true, false);
    o = run (pr, {}, 4096, 512, false, {}, &p);
    CHECK (near (o.send1.getSample (0, 300), 0.4f) && o.send2.getSample (0, 300) == 0.f, "preview through the cell's bus");
    p.preview ({ 0, -1 });
    o = run (pr, {}, 3 * kSlice, 512, false, {}, &p);
    CHECK (near (o.at (2 * kSlice + 300), 0.3f), "preview the whole loop");
    p.stopPreview();
    o = run (pr, {}, 4096, 512, false, {}, &p);
    CHECK (o.at (1000) == 0.f && p.activeVoices() == 0, "preview stops");

    std::vector<Note> many;
    for (int i = 0; i < 40; ++i)
        many.push_back ({ i, kRootNote + i % 4, true });
    Player q;
    q.prepare (kTestSr);
    run (pr, {}, 512, 512, false, many, &q);
    CHECK (q.activeVoices() == kVoices, "voices are capped at 28");

    auto swapped = quarters();                        // audio replaced under playing voices
    swapped.loops[0].id = 99;
    o = run (swapped, {}, 512, 512, false, {}, &q);
    CHECK (q.activeVoices() == 0 && silent (o.dry), "replaced audio drops its voices");
}

static void testGuide()
{
    auto pr = makeProject();                          // no cells: only the guide sounds
    CHECK (silent (run (pr, {}, kBar).guide), "guide none is silent");

    for (auto type : { GuideType::Kick, GuideType::House, GuideType::DnB, GuideType::Dubstep, GuideType::DubstepComplex,
                       GuideType::Riddim, GuideType::Trap })
    {
        pr.guide = { type, 0.f, 1.f };
        const auto o = run (pr, {}, kBar);
        CHECK (rmsOf (o.guide, 0, 3000) > 0.1f, guideName (type));
        CHECK (silent (o.dry), "guide never enters the sampler output");
        bool kicksDuck = true;
        for (int step = 0; step < 16; ++step)
            if (guideHit (type, kDrumKick, step))
                kicksDuck = kicksDuck && o.duck[(size_t) ((int) (step * kStep) + 200)] < 0.1f;
        CHECK (kicksDuck, "duck dips on every kick");
    }

    pr.guide = { GuideType::Metronome, 0.f, 1.f };
    const auto click = run (pr, {}, kBar);
    bool everyBeat = true;
    for (int i = 0; i < 4; ++i)
        everyBeat = everyBeat && rmsOf (click.guide, beat (i), 400) > 0.05f && rmsOf (click.guide, beat (i) + 3000, 400) < 0.001f;
    CHECK (everyBeat, "metronome clicks on each beat only");
    CHECK (click.duck[200] == 1.f, "the metronome does not duck");

    pr.guide = { GuideType::Kick, 0.f, 1.f };
    auto o = run (pr, {}, kBar);
    CHECK (o.duck[(size_t) beat (1) - 100] > 0.9f, "duck recovers before the next kick");
    pr.guide.duck = 0.f;
    o = run (pr, {}, kBar);
    CHECK (o.duck[200] == 1.f, "duck 0 does nothing");
    pr.guide = { GuideType::None, 0.f, 1.f };
    CHECK (run (pr, {}, kBar).duck[200] == 1.f, "no guide, no duck");
    pr.guide = { GuideType::Kick, 0.f, 1.f };
    o = run (pr, {}, kBar, 512, false);
    CHECK (silent (o.guide) && o.duck[200] == 1.f, "guide waits for the transport");

    // The guide follows the pattern's time signature: each of its bars starts the groove again.
    auto upCrossings = [] (const juce::AudioBuffer<float>& b, int from)
    {
        int n = 0;
        for (int i = from + 1; i < from + 400; ++i)
            if (b.getSample (0, i - 1) < 0.f && b.getSample (0, i) >= 0.f) ++n;
        return n;
    };
    auto waltz = makeProject();
    waltz.pattern.beatsPerBar = 3;
    waltz.pattern.beatUnit = 4;
    waltz.guide = { GuideType::Metronome, 0.f, 1.f };
    const auto three = run (waltz, {}, 2 * kBar);
    // the accent beeps higher than the click
    CHECK (upCrossings (three.guide, beat (3)) == upCrossings (three.guide, beat (0))
               && upCrossings (three.guide, beat (3)) > upCrossings (three.guide, beat (1)) + 2
               && rmsOf (three.guide, beat (1), 400) > 0.05f && rmsOf (three.guide, beat (2), 400) > 0.05f,
           "guide in 3/4: the metronome accents every third beat");
    waltz.guide = { GuideType::DnB, 0.f, 1.f };       // kicks on steps 1 and 11 of each bar
    const auto dnb = run (waltz, {}, 2 * kBar);
    CHECK (dnb.duck[(size_t) ((int) (12 * kStep) + 200)] < 0.1f && dnb.duck[(size_t) ((int) (16 * kStep) + 200)] > 0.9f,
           "guide in 3/4: the groove starts again on bar 2");
    auto seven = makeProject();
    seven.pattern.beatsPerBar = 7;
    seven.pattern.beatUnit = 8;
    seven.guide = { GuideType::Metronome, 0.f, 1.f };
    const auto eighths = run (seven, {}, 2 * kBar);
    CHECK (rmsOf (eighths.guide, (int) (2 * kStep), 400) > 0.05f
               && upCrossings (eighths.guide, (int) (14 * kStep)) == upCrossings (eighths.guide, 0),
           "guide in 7/8: a click on every eighth, the accent on each bar");
}

static void testRenderAndSafety()
{
    auto pr = quarters();
    pr.guide = { GuideType::House, 0.f, 1.f };
    const auto s = renderMix (pr, {}, kTestSr, 120.0, 2, 0.5);   // no effects: the dry signal
    CHECK (s.getNumSamples() == 2 * kBar + (int) (0.5 * kTestSr), "render: length");
    CHECK (identical (s, [&] { auto o = run (pr, {}, 2 * kBar);
                               o.dry.setSize (2, s.getNumSamples(), true, true);
                               return o.dry; }()), "render: matches playback");
    CHECK (s.getMagnitude (2 * kBar + 200, 20000) == 0.f, "render: no third lap in the tail");

    Macros wild;
    wild.nudge = 1.f;
    wild.rndPitch = 1.f;
    wild.tight = -1.f;
    juce::Random rng (3);
    for (int round = 0; round < 40; ++round)
    {
        auto p = makeProject();
        p.pattern.bars = 1 + rng.nextInt (2);
        for (int i = 0; i < 6; ++i)
            patterns::randomizeAll (p, rng);
        p.pattern.swing = rng.nextFloat();
        const auto o = run (p, wild, 20000, 64 + rng.nextInt (700));
        bool finite = true;
        for (int i = 0; i < o.dry.getNumSamples(); ++i)
            finite = finite && std::isfinite (o.at (i)) && std::abs (o.at (i)) < 4.f;
        if (! finite || round == 39) CHECK (finite, "fuzz: output stays finite and bounded");
        if (! finite) break;
    }

    CHECK (allocations == 0, "process() makes no C++ allocations");
}

int main()
{
    testSequencer();
    testBlockSizeIndependence();
    testCellFeatures();
    testOffsets();
    testCutParts();
    testSlideAndDrum();
    testMidiOnly();
    testMacros();
    testBusesAndMix();
    testMidiAndPreview();
    testGuide();
    testRenderAndSafety();
    return testResult();
}
