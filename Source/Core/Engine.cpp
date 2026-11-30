#include "Engine.h"
#include <algorithm>
#include <cmath>

namespace cs
{
namespace
{
constexpr int kAttack = 64;    // samples of fade-in on every voice
constexpr int kTail = 64;      // samples of fade-out before a slice or gate ends
constexpr int kChoke = 256;    // release when a new step chokes the previous one

inline float hermite (const float* d, int n, double pos)
{
    const int i = (int) pos;
    const float f = (float) (pos - (double) i);
    auto at = [&] (int k) { return d[juce::jlimit (0, n - 1, k)]; };
    const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}
}

void Player::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    allocScratch (std::max (maxBlock, 64));
    busA.prepare (sr, scratchSize);
    busB.prepare (sr, scratchSize);
    reset();
}

void Player::allocScratch (int n)
{
    for (auto& b : bus) b.setSize (2, n, false, false, true);
    scratchSize = n;
}

void Player::reset()
{
    killAll();
    numPending = 0;
    wasPlaying = false;
    lastId = 0;
    busA.reset();
    busB.reset();
    step.store (-1);
}

void Player::killAll()
{
    for (auto& v : voices) v.active = false;
}

void Player::chokeSeq()
{
    for (auto& v : voices)
        if (v.active && v.seqLane && ! v.releasing)
        {
            v.releasing = true;
            v.relTotal = v.relLeft = kChoke;
        }
}

void Player::pushEv (std::array<Ev, kMaxEv>& arr, int& count, Ev e)
{
    if (count >= kMaxEv) return;
    e.seq = seqCounter++;
    arr[(size_t) count++] = e;
}

void Player::startVoice (const Model& m, int slice, float semis, double rateMul, float gain,
                         int maxLen, bool seqLane, int note)
{
    const auto& info = m.slices[(size_t) slice];

    Voice* v = nullptr;
    for (auto& x : voices)
        if (! x.active) { v = &x; break; }
    if (v == nullptr)
    {
        v = &voices[0];
        for (auto& x : voices)
            if (x.order < v->order) v = &x;
    }

    v->active = true;
    v->seqLane = seqLane;
    v->releasing = false;
    v->note = note;
    v->bus = juce::jlimit (0, 2, info.bus);
    v->smp = m.sample.get();
    v->start = info.start;
    v->end = m.sliceEnd (slice);
    v->pos = (double) v->start;
    v->rate = (m.sample->sampleRate / sr) * std::pow (2.0, (double) (semis + info.pitch) / 12.0) * rateMul;
    v->gain = gain;
    v->age = 0;
    v->maxLen = maxLen;
    v->fade = info.fade;

    double total = (double) (v->end - v->start) / v->rate;
    if (maxLen >= 0) total = std::min (total, (double) maxLen);
    v->totalOut = std::max (1.0, total);
    v->order = ++orderCounter;
}

void Player::renderVoices (int s0, int s1)
{
    if (s1 <= s0) return;
    for (auto& v : voices)
    {
        if (! v.active) continue;
        const int n = v.smp->length();
        const float* l = v.smp->audio.getReadPointer (0);
        const float* r = v.smp->audio.getReadPointer (1);
        float* outL = bus[(size_t) v.bus].getWritePointer (0);
        float* outR = bus[(size_t) v.bus].getWritePointer (1);

        for (int i = s0; i < s1; ++i)
        {
            if (v.pos >= (double) v.end || (v.maxLen >= 0 && v.age >= v.maxLen))
            {
                v.active = false;
                break;
            }

            float g = v.gain;
            if (v.age < kAttack) g *= (float) v.age / (float) kAttack;

            const double remain = std::min (((double) v.end - v.pos) / v.rate,
                                            v.maxLen >= 0 ? (double) (v.maxLen - v.age) : 1.0e18);
            if (remain < kTail) g *= (float) (remain / kTail);

            if (v.fade)
            {
                const float k = juce::jmax (0.f, 1.f - (float) v.age / (float) v.totalOut);
                g *= k * k;
            }
            if (v.releasing)
            {
                if (v.relLeft <= 0) { v.active = false; break; }
                g *= (float) v.relLeft / (float) v.relTotal;
                --v.relLeft;
            }

            outL[i] += hermite (l, n, v.pos) * g;
            outR[i] += hermite (r, n, v.pos) * g;
            v.pos += v.rate;
            ++v.age;
        }
    }
}

void Player::process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi,
                      const Model& m, const EngineParams& p, const Transport& t)
{
    const int n = out.getNumSamples();
    out.clear();
    if (n == 0) return;
    if (n > scratchSize) allocScratch (n);
    for (auto& b : bus) b.clear (0, n);

    if (m.sampleId != lastId)
    {
        killAll();
        numPending = 0;
        lastId = m.sampleId;
    }
    if (! m.sample || m.slices.empty())
    {
        killAll();
        step.store (-1);
        return;
    }

    const int numSlices = (int) m.slices.size();
    int count = 0;

    if (wasPlaying && ! t.playing) chokeSeq();
    wasPlaying = t.playing;
    if (! t.playing) step.store (-1);

    for (int i = 0; i < numPending; ++i)
        if (t.playing || pending[(size_t) i].kind != 0)
            pushEv (ev, count, pending[(size_t) i]);
    numPending = 0;

    // MIDI
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        Ev e;
        e.at = juce::jlimit (0, n - 1, meta.samplePosition);
        if (msg.isNoteOn())
        {
            const int idx = msg.getNoteNumber() - kRootNote;
            if (idx < 0 || idx >= numSlices) continue;
            e.kind = 1;
            e.slice = idx;
            e.note = msg.getNoteNumber();
            e.gain = msg.getFloatVelocity();
            pushEv (ev, count, e);
        }
        else if (msg.isNoteOff())
        {
            e.kind = 2;
            e.note = msg.getNoteNumber();
            pushEv (ev, count, e);
        }
    }

    // Sequencer
    if (t.playing && t.bpm > 1.0)
    {
        const double ppqPerSample = t.bpm / 60.0 / sr;
        const double blockEnd = t.ppq + n * ppqPerSample;
        const double stepPpq = 0.25;   // 1/16 note
        const int numSteps = juce::jlimit (1, kMaxSteps, p.numSteps);
        const double samplesPerStep = sr * 60.0 / t.bpm * stepPpq;
        const double srcBpm = p.sourceBpm > 0.0 ? p.sourceBpm : m.sample->bpm;
        const double tempoRatio = (p.repitchToHost && srcBpm > 0.0) ? t.bpm / srcBpm : 1.0;

        auto k = (int64_t) std::ceil (t.ppq / stepPpq - 1.0e-6);
        for (; (double) k * stepPpq < blockEnd - 1.0e-9 && (double) k * stepPpq < t.endPpq - 1.0e-9; ++k)
        {
            const int at = std::max (0, (int) std::llround (((double) k * stepPpq - t.ppq) / ppqPerSample));
            const int idx = (int) (((k % numSteps) + numSteps) % numSteps);
            step.store (idx);

            const auto& st = m.steps[(size_t) idx];
            if (st.slice < 0 || st.slice >= numSlices) continue;
            if (p.chance < 1.f && rng.nextFloat() >= p.chance) continue;

            const auto& info = m.slices[(size_t) st.slice];
            const int nudge = p.nudge > 0.f ? (int) (rng.nextFloat() * p.nudge * 0.04 * sr) : 0;

            float semis = 0.f;
            if (p.randomPitch > 0.f)
            {
                const int R = (int) std::lround (p.randomPitch * 12.f);
                if (R > 0) semis = (float) (rng.nextInt (2 * R + 1) - R);
            }

            const int ratch = juce::jlimit (1, 4, info.ratchet);
            const double sub = samplesPerStep / ratch;
            for (int j = 0; j < ratch; ++j)
            {
                Ev e;
                e.kind = 0;
                e.at = at + nudge + (int) std::lround (j * sub);
                e.slice = st.slice;
                e.semis = semis;
                e.rateMul = tempoRatio;
                e.gain = 1.f - 0.1f * (float) j;
                e.maxLen = p.tighten > 0.001f ? std::max (32, (int) (sub * (1.0 - 0.9 * p.tighten))) : -1;
                pushEv (ev, count, e);
            }
        }
    }

    std::sort (ev.begin(), ev.begin() + count, [] (const Ev& a, const Ev& b)
    {
        return a.at != b.at ? a.at < b.at : a.seq < b.seq;
    });

    int cursor = 0;
    for (int i = 0; i < count; ++i)
    {
        Ev e = ev[(size_t) i];
        if (e.at >= n)
        {
            if (numPending < kMaxPending)
            {
                e.at -= n;
                pending[(size_t) numPending++] = e;
            }
            continue;
        }

        renderVoices (cursor, e.at);
        cursor = e.at;

        if (e.kind == 0)
        {
            if (e.slice < numSlices)
            {
                chokeSeq();
                startVoice (m, e.slice, e.semis, e.rateMul, e.gain, e.maxLen, true, -1);
            }
        }
        else if (e.kind == 1)
        {
            if (e.slice < numSlices)
                startVoice (m, e.slice, 0.f, 1.0, e.gain, -1, false, e.note);
        }
        else if (p.gate)
        {
            for (auto& v : voices)
                if (v.active && ! v.seqLane && ! v.releasing && v.note == e.note)
                {
                    v.releasing = true;
                    v.relTotal = v.relLeft = 512;
                }
        }
    }
    renderVoices (cursor, n);

    busA.process (bus[1], n, p.a);
    busB.process (bus[2], n, p.b);

    const int chans = std::min (2, out.getNumChannels());
    for (int ch = 0; ch < chans; ++ch)
        for (auto& b : bus)
            out.addFrom (ch, 0, b, ch, 0, n, p.gain);
}
}
