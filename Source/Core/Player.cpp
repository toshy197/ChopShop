#include "Player.h"
#include "Hash.h"
#include "Patterns.h"
#include <algorithm>
#include <cmath>

namespace cs
{
namespace
{
constexpr int kNoPreview = 0, kStopPreview = -1;

enum Salt : uint64_t { saltChance = 1, saltNudge, saltSlice, saltPitch };


float hermite (const float* d, int n, double pos) noexcept
{
    const int i = (int) pos;
    const float f = (float) (pos - (double) i);
    auto at = [&] (int k) { return d[k < 0 ? 0 : k >= n ? n - 1 : k]; };
    const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

// The audio a loop currently plays from: the stretched copy when there is one.
struct Source
{
    const Sample* sample = nullptr;
    const std::vector<int>* starts = nullptr;
    int end = 0;
    uint64_t id = 0;
};

Source sourceOf (const Loop& l) noexcept
{
    if (l.processed != nullptr && l.pStarts.size() == l.starts.size())
        return { l.processed.get(), &l.pStarts, l.pEnd, l.pId };
    return { l.source.get(), &l.starts, l.end, l.id };
}

float loopGain (const Project& pr, int slot) noexcept
{
    const auto& l = pr.loops[(size_t) slot];
    bool anySolo = false;
    for (auto& o : pr.loops) anySolo = anySolo || (o.loaded() && o.solo);
    if (l.mute || (anySolo && ! l.solo)) return 0.f;
    return juce::Decibels::decibelsToGain (l.gainDb, -60.f);
}

// Grid position in steps with swing applied to the off-beats.
double swung (int step, int total, float swing) noexcept
{
    return (double) step + ((step & 1) != 0 && step < total ? 0.33 * swing : 0.0);
}

// Offset in this block of something happening at `ppq`; outside [0, n) means another block.
int offsetOf (double ppq, double from, double ppqPerSample) noexcept
{
    return (int) std::ceil ((ppq - from) / ppqPerSample - 1.0e-3);
}

float shaped (float x, float exponent) noexcept
{
    if (x <= 0.f) return 0.f;
    if (x >= 1.f) return 1.f;
    return exponent == 1.f ? x : std::pow (x, exponent);
}

constexpr float kNudgeAnywhere = 0.75f;

// The slice Nudge puts in place of `ref`; `pick` is 0..1. A neighbour in the same loop, or with
// `anywhere` any other slice of any loaded loop. Returns `ref` when there is nothing else.
SliceRef swapped (const Project& pr, SliceRef ref, bool anywhere, float pick) noexcept
{
    const int own = (int) pr.loops[(size_t) ref.loop].starts.size();
    if (! anywhere)
    {
        if (own > 1)
            ref.slice = (ref.slice + (pick < 0.5f ? 1 : own - 1)) % own;
        return ref;
    }

    int total = 0, current = 0;
    for (int l = 0; l < kMaxLoops; ++l)
    {
        if (! pr.loops[(size_t) l].loaded()) continue;
        if (l == ref.loop) current = total + ref.slice;
        total += (int) pr.loops[(size_t) l].starts.size();
    }
    if (total < 2) return ref;

    int index = juce::jmin (total - 2, (int) (pick * (float) (total - 1)));
    if (index >= current) ++index;
    for (int l = 0; l < kMaxLoops; ++l)
    {
        if (! pr.loops[(size_t) l].loaded()) continue;
        const int count = (int) pr.loops[(size_t) l].starts.size();
        if (index < count) return { l, index };
        index -= count;
    }
    return ref;
}
}

//==============================================================================
void Player::prepare (double sampleRate)
{
    sr = sampleRate;
    for (int d = 0; d < kDrums; ++d)
        drums[(size_t) d] = synthDrum (d, sr);
    reset();
}

void Player::reset()
{
    for (auto& v : voices) v.active = false;
    for (auto& d : drumVoices) d.pos = -1;
    for (auto& h : hitLists) h.count = 0;
    numEvents = 0;
    wasPlaying = false;
    duckEnv = duckTarget = 0.f;
    previewRequest = kNoPreview;
    playhead = -1.f;
    lastLoop = -1;
    lastSlice = -1;
    voicesActive = 0;
    loopPreviewing = -1;
}

void Player::preview (SliceRef ref, float semis, float gainDb, bool bus1, bool bus2, float skipBeats, float slideBeats) noexcept
{
    if (ref.loop < 0) return;
    previewSemis = semis;
    previewSkip = skipBeats;
    previewSlide = slideBeats;
    previewGain = juce::Decibels::decibelsToGain (gainDb, -60.f);
    previewSends = (bus1 ? 1 : 0) | (bus2 ? 2 : 0);
    previewRequest = 1 + ref.loop + kMaxLoops * (juce::jmax (-1, ref.slice) + 1);
}

void Player::stopPreview() noexcept { previewRequest = kStopPreview; }


void Player::push (Event e)
{
    if (numEvents >= kMaxEvents) return;
    e.order = numEvents;
    events[(size_t) numEvents++] = e;
}

void Player::scheduleSequencer (const Project& pr, const Macros& m, double bpm, double from, double pps, int n)
{
    const auto& pat = pr.pattern;
    const int total = pat.totalSteps();
    const double stepPpq = pat.ppqPerStep();
    const double lapPpq = total * stepPpq;
    const double to = from + n * pps;

    // The slice a cell plays in a lap after Chance and Nudge; invalid when the hit is dropped.
    auto heard = [&] (int64_t lap, const Cell& c, bool& nudged)
    {
        nudged = false;
        if (c.pid < 0 || c.pid >= (int) pat.pids.size() || c.start >= total) return SliceRef {};
        if (m.chance < 1.f && hashUnit (lap, c.start, 0, saltChance) >= m.chance) return SliceRef {};
        SliceRef ref = pat.pids[(size_t) c.pid];
        if (! patterns::refExists (pr, ref)) return SliceRef {};
        if (m.nudge > 0.f && hashUnit (lap, c.start, 0, saltNudge) < m.nudge)
        {
            const auto other = swapped (pr, ref, m.nudge > kNudgeAnywhere, hashUnit (lap, c.start, 0, saltSlice));
            nudged = other != ref;
            ref = other;
        }
        return ref;
    };

    const auto& cells = pat.cells;
    // offsets can move a hit across lap boundaries: look at the laps that could reach this block
    const double early = -kMinCellOffset * stepPpq, late = kMaxCellOffset * stepPpq;
    for (auto lap = (int64_t) std::floor ((from - late) / lapPpq - 1.0e-9) - 1; (double) lap * lapPpq - early < to; ++lap)
    {
        if (lap < 0) continue;
        for (size_t ci = 0; ci < cells.size(); ++ci)
        {
            const auto& c = cells[ci];
            if (c.pid < 0 || c.pid >= (int) pat.pids.size() || c.start >= total) continue;

            // the cell right after this one, if they touch
            const Cell* next = nullptr;
            auto nextLap = lap;
            if (ci + 1 < cells.size())
            {
                if (cells[ci + 1].start == c.endStep()) next = &cells[ci + 1];
            }
            else if (c.endStep() >= total && cells.front().start == 0)
            {
                next = &cells.front();
                nextLap = lap + 1;
            }

            // a cell lasts until the next one really starts, so slices placed off the grid join up
            const float nextOffset = next != nullptr ? next->offset : 0.f;
            const double a = swung (c.start, total, pat.swing) + juce::jlimit (kMinCellOffset, kMaxCellOffset, c.offset);
            const double b = swung (juce::jmin (total, c.endStep()), total, pat.swing) + juce::jlimit (kMinCellOffset, kMaxCellOffset, nextOffset);
            if (b <= a) continue;
            const int repeats = juce::jlimit (1, 8, c.repeats);
            const double hitPpq = (b - a) * stepPpq / repeats;
            const double cellPpq = (double) lap * lapPpq + a * stepPpq;
            if (cellPpq >= to || cellPpq + repeats * hitPpq < from - pps) continue;

            bool nudged = false;
            const auto ref = heard (lap, c, nudged);
            if (! ref.valid()) continue;

            float semis = (float) c.pitch;
            if (m.rndPitch > 0.f)
                semis += (float) patterns::pickPitch (m.scale, juce::roundToInt (m.rndPitch * 24.f), m.bipolar,
                                                      hashUnit (lap, c.start, 0, saltPitch), m.notes);

            // A cut part plays on from its place in the slice. Swing or an offset that starts it late
            // moves that place on as well, so it stays with the part before it.
            float skip = 0.f;
            if (c.skip > 0.f && ! nudged)
                skip = c.skip + (float) patterns::beatsPlayed (pat, pr.loops[(size_t) ref.loop], a - c.start, semis, bpm);

            // and the hit before such a part runs on under it, so the two cross-fade without a dip
            bool joins = false;
            if (repeats == 1 && next != nullptr && next->skip > 0.f && next->repeats == 1)
            {
                bool nextNudged = false;
                joins = heard (nextLap, *next, nextNudged) == ref && ! nextNudged && next->slide == c.slide;
            }

            for (int r = 0; r < repeats; ++r)
            {
                const int at = offsetOf (cellPpq + r * hitPpq, from, pps);
                if (at < 0 || at >= n) continue;
                Event e;
                e.kind = EventKind::sequencer;
                e.at = at;
                e.ref = ref;
                e.cell = &c;
                e.semis = semis;
                e.skip = skip;
                e.slide = nudged ? 0.f : c.slide;
                e.joins = joins;
                e.length = juce::jmax (1, juce::roundToInt (hitPpq / pps));
                push (e);
            }
        }
    }
}

void Player::scheduleGuide (const Project& pr, double from, double pps, int n)
{
    if (pr.guide.type == GuideType::None) return;
    constexpr double stepPpq = 0.25;
    // Each bar of the pattern's time signature starts the groove again; the metronome clicks its beats.
    const auto& pat = pr.pattern;
    const int unit = pat.beatUnit == 1 || pat.beatUnit == 2 || pat.beatUnit == 8 || pat.beatUnit == 16 ? pat.beatUnit : 4;
    const int perBeat = 16 / unit;                                     // sixteenths in a beat
    const int perBar = juce::jmax (1, juce::jlimit (1, 16, pat.beatsPerBar) * perBeat);
    for (auto k = (int64_t) std::floor (from / stepPpq - 1.0e-9); (double) k * stepPpq < from + n * pps; ++k)
    {
        const int at = offsetOf ((double) k * stepPpq, from, pps);
        if (k < 0 || at < 0 || at >= n) continue;
        for (int d = 0; d < kDrums; ++d)
            if (guideHit (pr.guide.type, d, (int) (k % perBar), perBeat))
            {
                Event e;
                e.kind = EventKind::drum;
                e.at = at;
                e.drum = d;
                push (e);
            }
    }
}

//==============================================================================
void Player::release (Voice& v, int samples) noexcept
{
    if (v.release >= 0) return;
    v.release = v.releaseTotal = juce::jmax (1, samples);
}

Player::Voice& Player::freeVoice()
{
    for (auto& v : voices)
        if (! v.active) return v;
    auto* oldest = &voices[0];
    for (auto& v : voices)
        if (v.order < oldest->order) oldest = &v;
    return *oldest;
}

void Player::start (const Project& pr, const Macros& m, const Event& e)
{
    const auto& loop = pr.loops[(size_t) e.ref.loop];
    const auto src = sourceOf (loop);
    if (src.sample == nullptr || src.starts->empty()) return;

    int begin = src.starts->front(), end = src.end;
    if (e.ref.slice >= 0)
    {
        if (e.ref.slice >= (int) src.starts->size()) return;
        begin = (*src.starts)[(size_t) e.ref.slice];
        if (e.ref.slice + 1 < (int) src.starts->size())
            end = (*src.starts)[(size_t) e.ref.slice + 1];
    }
    end = juce::jmin (end, src.sample->length());
    if (begin < 0 || end - begin < 2) return;

    // Beats of the loop's own audio to samples of the audio played, which is the stretched copy when
    // there is one: the same share of the slice.
    double perBeat = 0.0;
    if (e.ref.slice >= 0)
    {
        const int s = e.ref.slice, count = (int) loop.starts.size();
        const double length = (s + 1 < count ? loop.starts[(size_t) s + 1] : loop.end) - loop.starts[(size_t) s];
        perBeat = patterns::sourceSamplesOf (loop, 1.0) / juce::jmax (1.0, length) * (end - begin);
    }

    // A cell whose audio is moved (Cell::slide) plays as much audio from elsewhere in the loop,
    // across slice boundaries, never outside the loop's audio.
    if (e.slide != 0.f && perBeat > 0.0)
    {
        const int shift = juce::jlimit (-begin, src.sample->length() - end, juce::roundToInt (e.slide * perBeat));
        begin += shift;
        end += shift;
    }

    // A cell that starts inside its slice (Cell::skip)
    double pos = begin;
    if (e.skip > 0.f && perBeat > 0.0)
    {
        pos += e.skip * perBeat;
        if ((double) end - pos < 2.0) return;   // nothing of the slice left to play
    }

    Voice v;
    v.active = true;
    v.loop = e.ref.loop;
    v.slice = e.ref.slice;
    v.audioId = src.id;
    v.sample = src.sample;
    v.pos = pos;
    v.end = end;
    v.rate = src.sample->sampleRate / sr * std::pow (2.0, (double) e.semis / 12.0);
    v.gain = e.gain;
    v.order = ++orderCounter;
    v.length = juce::jmax (1, (int) std::ceil ((end - pos) / v.rate));
    v.declick = juce::jmax (1, juce::roundToInt (loop.slicing.declickMs * 0.001 * sr));

    if (e.kind == EventKind::sequencer)
    {
        const auto& c = *e.cell;
        v.lane = Lane::sequencer;
        const float gate = 1.f - juce::jlimit (0.f, 1.f, m.gate) * (1.f - juce::jlimit (0.f, 1.f, c.gate));
        const int gated = juce::jmax (1, juce::roundToInt ((float) e.length * gate));

        // Tight: left of centre ends the hit early and fades it out, right of centre fades it in
        const float tight = juce::jlimit (-1.f, 1.f, m.tight);
        const float early = juce::jmax (0.f, -tight), late = juce::jmax (0.f, tight);

        // A hit that the next cut part plays on from runs on by the de-click time and fades out while
        // that part fades in, so the two add up to the unbroken sound.
        v.joins = e.joins && gated >= e.length && early <= 0.f;
        // Drum: an ungated hit keeps its whole tail, to the end of its slice; the next hit still stops it
        const bool rings = loop.drum && gate >= 1.f && c.repeats == 1;
        if (! rings) v.length = juce::jmin (v.length, gated + (v.joins ? v.declick : 0));
        v.length = juce::jmax (1, juce::roundToInt ((float) v.length * (1.f - 0.6f * early)));
        v.fadeIn = juce::roundToInt ((float) v.length * juce::jmin (1.f, c.fadeIn + 0.5f * late));
        v.fadeOut = juce::roundToInt ((float) v.length * juce::jmin (1.f, c.fadeOut + 0.5f * early));
        v.shapeIn = std::pow (2.f, 2.f * c.curveIn);
        v.shapeOut = std::pow (2.f, 2.f * c.curveOut);
        v.gain *= juce::Decibels::decibelsToGain (c.gainDb, -60.f);
        v.bus1 = c.bus1;
        v.bus2 = c.bus2;
        if (gate <= 0.f) return;

        for (auto& o : voices)
            if (o.active && o.lane == Lane::sequencer && ! o.joins)
                release (o, juce::roundToInt (0.002 * sr));
    }
    else if (e.kind == EventKind::noteOn)
    {
        v.lane = Lane::midi;
        v.note = e.note;
    }
    else
    {
        v.lane = Lane::preview;
        v.bus1 = e.bus1;
        v.bus2 = e.bus2;
    }

    freeVoice() = v;

    if (v.lane != Lane::preview)
    {
        if (v.bus1) hitLists[0].add (e.at);
        if (v.bus2) hitLists[1].add (e.at);
        hitLists[2].add (e.at);
    }
    lastLoop = e.ref.loop;
    lastSlice = e.ref.slice;
}

//==============================================================================
void Player::render (const Project& pr, const PlayerOutput& out, int from, int to)
{
    if (to <= from) return;
    for (auto& v : voices)
    {
        if (! v.active) continue;
        const float gain = v.gain * (v.lane == Lane::preview ? juce::Decibels::decibelsToGain (pr.loops[(size_t) v.loop].gainDb, -60.f)
                                                             : loopGain (pr, v.loop));
        const float* l = v.sample->audio.getReadPointer (0);
        const float* r = v.sample->audio.getReadPointer (1);
        const int n = v.sample->length();

        for (int i = from; i < to; ++i)
        {
            if (v.age >= v.length || v.pos >= v.end || v.release == 0)
            {
                v.active = false;
                break;
            }

            float g = gain;
            if (v.age < v.declick)             g *= (float) v.age / (float) v.declick;
            const int left = v.length - v.age;
            if (left < v.declick)              g *= (float) left / (float) v.declick;
            if (v.age < v.fadeIn)              g *= shaped ((float) v.age / (float) v.fadeIn, v.shapeIn);
            if (left < v.fadeOut)              g *= shaped ((float) left / (float) v.fadeOut, v.shapeOut);
            if (v.release > 0)                 g *= (float) v.release-- / (float) v.releaseTotal;

            const float a = hermite (l, n, v.pos) * g;
            const float b = hermite (r, n, v.pos) * g;
            out.dry[0][i] += a;
            out.dry[1][i] += b;
            if (v.bus1) { out.send1[0][i] += a; out.send1[1][i] += b; }
            if (v.bus2) { out.send2[0][i] += a; out.send2[1][i] += b; }

            v.pos += v.rate;
            ++v.age;
        }
    }
}

void Player::renderGuide (const Project& pr, const PlayerOutput& out, int from, int to)
{
    const float level = juce::Decibels::decibelsToGain (pr.guide.volumeDb, -60.f);
    const float depth = juce::jlimit (0.f, 1.f, pr.guide.duck);
    const float attack = (float) (1.0 / (0.002 * sr));
    const float decay = (float) std::exp (-1.0 / (0.09 * sr));

    for (int i = from; i < to; ++i)
    {
        float s = 0.f;
        for (auto& d : drumVoices)
        {
            if (d.pos < 0) continue;
            const auto& buf = drums[(size_t) d.drum];
            s += buf[(size_t) d.pos];
            if (++d.pos >= (int) buf.size()) d.pos = -1;
        }
        out.guide[0][i] = out.guide[1][i] = s * level;

        // sidechain envelope: quick attack after a kick, then an exponential recovery
        if (duckTarget > 0.f)
        {
            duckEnv = juce::jmin (1.f, duckEnv + attack);
            if (duckEnv >= 1.f) duckTarget = 0.f;
        }
        else
            duckEnv = duckEnv < 1.0e-4f ? 0.f : duckEnv * decay;
        out.duck[i] = 1.f - depth * duckEnv;
    }
}

//==============================================================================
void Player::process (const Project& pr, const Macros& m, const Transport& t, const juce::MidiBuffer& midi,
                      const PlayerOutput& out, int n)
{
    for (auto& h : hitLists) h.count = 0;
    numEvents = 0;
    if (n <= 0) return;

    // drop voices whose audio has been replaced since the last block
    for (auto& v : voices)
    {
        if (! v.active) continue;
        const auto src = sourceOf (pr.loops[(size_t) v.loop]);
        if (src.sample != v.sample || src.id != v.audioId) v.active = false;
    }

    // preview requests from the UI
    const int request = previewRequest.exchange (kNoPreview);
    if (request != kNoPreview)
    {
        Event stop;
        stop.kind = EventKind::previewStop;
        push (stop);
        if (request > 0)
        {
            Event e;
            e.kind = EventKind::previewStart;
            e.ref = { (request - 1) % kMaxLoops, (request - 1) / kMaxLoops - 1 };
            e.semis = previewSemis.load();
            e.gain = previewGain.load();
            e.skip = previewSkip.load();
            e.slide = previewSlide.load();
            const int sends = previewSends.load();
            e.bus1 = (sends & 1) != 0;
            e.bus2 = (sends & 2) != 0;
            if (pr.loops[(size_t) e.ref.loop].loaded())
                push (e);
        }
    }

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        Event e;
        e.at = juce::jlimit (0, n - 1, meta.samplePosition);
        e.note = msg.getNoteNumber();
        const int key = e.note;
        if (msg.isNoteOn())
        {
            if (key < 0 || key >= kKeys) continue;
            e.kind = EventKind::noteOn;
            e.ref = pr.keyMap[(size_t) key];
            e.gain = msg.getFloatVelocity();
            if (patterns::refExists (pr, e.ref)) push (e);
        }
        else if (msg.isNoteOff())
        {
            e.kind = EventKind::noteOff;
            push (e);
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            for (auto& v : voices)
                if (v.active && v.lane == Lane::midi)
                    release (v, juce::roundToInt (0.005 * sr));
        }
    }

    const bool playing = t.playing && t.bpm > 1.0;
    if (playing)
    {
        const double pps = t.bpm / 60.0 / sr;
        // continue from where the last block ended unless the host really jumped
        const double from = wasPlaying && std::abs (t.ppq - expectedPpq) < 4.0 * pps ? expectedPpq : t.ppq;
        expectedPpq = from + n * pps;

        if (m.sequence)
            scheduleSequencer (pr, m, t.bpm, from, pps, n);
        scheduleGuide (pr, from, pps, n);

        const double lap = pr.pattern.totalSteps() * pr.pattern.ppqPerStep();
        double within = std::fmod (juce::jmax (0.0, from), lap);
        playhead = m.sequence ? (float) (within / pr.pattern.ppqPerStep()) : -1.f;
    }
    else
    {
        if (wasPlaying)
        {
            for (auto& v : voices)
                if (v.active && v.lane == Lane::sequencer)
                    release (v, juce::roundToInt (0.002 * sr));
            duckTarget = 0.f;
        }
        playhead = -1.f;
    }
    wasPlaying = playing;

    std::sort (events.begin(), events.begin() + numEvents, [] (const Event& a, const Event& b)
    {
        return a.at != b.at ? a.at < b.at : a.order < b.order;
    });

    int cursor = 0;
    for (int i = 0; i < numEvents; ++i)
    {
        const auto& e = events[(size_t) i];
        render (pr, out, cursor, e.at);
        renderGuide (pr, out, cursor, e.at);
        cursor = e.at;

        switch (e.kind)
        {
            case EventKind::sequencer:
            case EventKind::noteOn:
            case EventKind::previewStart:
                start (pr, m, e);
                break;
            case EventKind::noteOff:
                for (auto& v : voices)
                    if (v.active && v.lane == Lane::midi && v.note == e.note)
                        release (v, juce::roundToInt (0.005 * sr));
                break;
            case EventKind::previewStop:
                for (auto& v : voices)
                    if (v.active && v.lane == Lane::preview)
                        release (v, juce::roundToInt (0.005 * sr));
                break;
            case EventKind::drum:
                drumVoices[(size_t) nextDrumVoice] = { e.drum, 0 };
                nextDrumVoice = (nextDrumVoice + 1) % kDrumVoices;
                if (e.drum == kDrumKick) duckTarget = 1.f;
                break;
        }
    }
    render (pr, out, cursor, n);
    renderGuide (pr, out, cursor, n);

    int active = 0, wholeLoop = -1;
    for (auto& v : voices)
    {
        active += v.active ? 1 : 0;
        if (v.active && v.lane == Lane::preview && v.slice < 0 && v.release < 0) wholeLoop = v.loop;
    }
    voicesActive = active;
    loopPreviewing = wholeLoop;
}
}
