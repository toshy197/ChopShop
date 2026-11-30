#include "Model.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>

namespace cs
{
bool encodeFlac (const juce::AudioBuffer<float>& audio, double sr, juce::MemoryBlock& out)
{
    juce::FlacAudioFormat flac;
    auto* stream = new juce::MemoryOutputStream (out, false);
    std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (stream, sr, (unsigned) audio.getNumChannels(), 24, {}, 0));
    if (w == nullptr) { delete stream; return false; }
    const bool ok = w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    w.reset();   // flushes into `out`
    return ok;
}

std::shared_ptr<Sample> decodeFlac (const juce::MemoryBlock& data)
{
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (data, false), true));
    if (r == nullptr || r->lengthInSamples <= 0) return nullptr;

    auto s = std::make_shared<Sample>();
    s->sampleRate = r->sampleRate;
    s->audio.setSize (2, (int) r->lengthInSamples);
    r->read (&s->audio, 0, (int) r->lengthInSamples, 0, true, true);
    if (r->numChannels < 2)
        s->audio.copyFrom (1, 0, s->audio, 0, 0, s->audio.getNumSamples());
    return s;
}

void SharedModel::setSample (std::shared_ptr<const Sample> s, const SliceParams& sp)
{
    if (s == nullptr) return;
    const auto starts = detectSlices (s->audio, s->sampleRate, sp);

    juce::ScopedLock sl (lock);
    model.sample = std::move (s);
    model.sampleId = ++idCounter;
    model.slices.assign (starts.size(), SliceInfo {});
    for (size_t i = 0; i < starts.size(); ++i) model.slices[i].start = starts[i];
    for (int i = 0; i < kMaxSteps; ++i)
        model.steps[(size_t) i] = { i % (int) starts.size(), false };
    ++version;
}

void SharedModel::reslice (const SliceParams& sp)
{
    std::shared_ptr<const Sample> s;
    uint64_t id = 0;
    {
        juce::ScopedLock sl (lock);
        s = model.sample;
        id = model.sampleId;
    }
    if (s == nullptr) return;
    const auto starts = detectSlices (s->audio, s->sampleRate, sp);

    juce::ScopedLock sl (lock);
    if (model.sampleId != id) return;
    model.slices.assign (starts.size(), SliceInfo {});
    for (size_t i = 0; i < starts.size(); ++i) model.slices[i].start = starts[i];
    const int n = (int) starts.size();
    for (auto& st : model.steps)
        if (st.slice >= n) st.slice %= n;
    ++version;
}

void SharedModel::moveSliceStart (int i, int newStart)
{
    juce::ScopedLock sl (lock);
    const int n = (int) model.slices.size();
    if (i < 1 || i >= n) return;
    const int lo = model.slices[(size_t) i - 1].start + 256;
    const int hi = model.sliceEnd (i) - 256;
    if (hi < lo) return;
    model.slices[(size_t) i].start = juce::jlimit (lo, hi, newStart);
    ++version;
}

void SharedModel::splitSlice (int i)
{
    juce::ScopedLock sl (lock);
    const int n = (int) model.slices.size();
    if (i < 0 || i >= n || n >= kMaxSlices) return;
    const int a = model.slices[(size_t) i].start, b = model.sliceEnd (i);
    if (b - a < 1024) return;

    // snap the cut to the quietest sample near the middle so the split doesn't click
    const int mid = (a + b) / 2;
    const auto* d = model.sample->audio.getReadPointer (0);
    int best = mid;
    float bestAbs = std::abs (d[mid]);
    for (int k = std::max (a + 256, mid - 512); k <= std::min (b - 256, mid + 512); ++k)
        if (std::abs (d[k]) < bestAbs) { bestAbs = std::abs (d[k]); best = k; }

    auto copy = model.slices[(size_t) i];
    copy.start = best;
    model.slices.insert (model.slices.begin() + i + 1, copy);
    for (auto& st : model.steps)
        if (st.slice > i) ++st.slice;
    ++version;
}

void SharedModel::editSlice (int i, const std::function<void (SliceInfo&)>& fn)
{
    juce::ScopedLock sl (lock);
    if (i < 0 || i >= (int) model.slices.size()) return;
    auto& s = model.slices[(size_t) i];
    fn (s);
    s.pitch = juce::jlimit (-24.f, 24.f, s.pitch);
    s.ratchet = juce::jlimit (1, 4, s.ratchet);
    s.bus = juce::jlimit (0, 2, s.bus);
    ++version;
}

void SharedModel::setStep (int i, int slice)
{
    juce::ScopedLock sl (lock);
    if (i < 0 || i >= kMaxSteps) return;
    model.steps[(size_t) i].slice = juce::jlimit (-1, (int) model.slices.size() - 1, slice);
    ++version;
}

void SharedModel::toggleLock (int i)
{
    juce::ScopedLock sl (lock);
    if (i < 0 || i >= kMaxSteps) return;
    model.steps[(size_t) i].locked = ! model.steps[(size_t) i].locked;
    ++version;
}

void SharedModel::reroll (int seed)
{
    juce::ScopedLock sl (lock);
    const int n = (int) model.slices.size();
    if (n == 0) return;
    juce::Random rng (seed);
    int prev = -1;
    for (int i = 0; i < kMaxSteps; ++i)
    {
        auto& st = model.steps[(size_t) i];
        if (! st.locked)
        {
            if (rng.nextFloat() < 0.06f)
                st.slice = -1;
            else if (prev >= 0 && rng.nextFloat() < 0.3f)
                st.slice = (prev + 1) % n;
            else
                st.slice = rng.nextInt (n);
        }
        prev = st.slice;
    }
    ++version;
}

void SharedModel::originalOrder()
{
    juce::ScopedLock sl (lock);
    const int n = (int) model.slices.size();
    if (n == 0) return;
    for (int i = 0; i < kMaxSteps; ++i)
        if (! model.steps[(size_t) i].locked)
            model.steps[(size_t) i].slice = i % n;
    ++version;
}

Model SharedModel::snapshot() const
{
    juce::ScopedLock sl (lock);
    return model;
}

juce::ValueTree SharedModel::toValueTree() const
{
    const Model model = snapshot();   // encode outside the lock so a save never blocks the audio thread
    juce::ValueTree t ("MODEL");
    if (model.sample == nullptr) return t;

    juce::MemoryBlock flac;
    if (encodeFlac (model.sample->audio, model.sample->sampleRate, flac))
        t.setProperty ("audio", flac, nullptr);
    t.setProperty ("sr", model.sample->sampleRate, nullptr);
    t.setProperty ("name", model.sample->name, nullptr);
    t.setProperty ("bpm", model.sample->bpm, nullptr);

    juce::StringArray sl2, st2;
    for (auto& s : model.slices)
        sl2.add (juce::String (s.start) + "," + juce::String (s.pitch) + "," + juce::String (s.ratchet)
                 + "," + juce::String (s.fade ? 1 : 0) + "," + juce::String (s.bus));
    for (auto& s : model.steps)
        st2.add (juce::String (s.slice) + ":" + juce::String (s.locked ? 1 : 0));
    t.setProperty ("slices", sl2.joinIntoString (";"), nullptr);
    t.setProperty ("steps", st2.joinIntoString (";"), nullptr);
    return t;
}

bool SharedModel::fromValueTree (const juce::ValueTree& t)
{
    if (! t.isValid() || ! t.hasProperty ("audio")) return false;
    auto* block = t.getProperty ("audio").getBinaryData();
    if (block == nullptr) return false;

    auto s = decodeFlac (*block);
    if (s == nullptr) return false;
    s->name = t.getProperty ("name").toString();
    s->bpm = (double) t.getProperty ("bpm", 120.0);

    const int len = s->length();
    std::vector<SliceInfo> slices;
    for (auto& tok : juce::StringArray::fromTokens (t.getProperty ("slices").toString(), ";", ""))
    {
        auto f = juce::StringArray::fromTokens (tok, ",", "");
        if (f.size() < 5) continue;
        SliceInfo si;
        si.start = f[0].getIntValue();
        si.pitch = juce::jlimit (-24.f, 24.f, f[1].getFloatValue());
        si.ratchet = juce::jlimit (1, 4, f[2].getIntValue());
        si.fade = f[3].getIntValue() != 0;
        si.bus = juce::jlimit (0, 2, f[4].getIntValue());
        slices.push_back (si);
    }

    bool valid = ! slices.empty() && slices.size() <= (size_t) kMaxSlices && slices[0].start == 0;
    for (size_t i = 1; valid && i < slices.size(); ++i)
        valid = slices[i].start > slices[i - 1].start && slices[i].start < len;
    if (! valid) { slices.assign (1, SliceInfo {}); }

    std::array<Step, kMaxSteps> steps {};
    int i = 0;
    for (auto& tok : juce::StringArray::fromTokens (t.getProperty ("steps").toString(), ";", ""))
    {
        if (i >= kMaxSteps) break;
        auto f = juce::StringArray::fromTokens (tok, ":", "");
        if (f.size() < 2) continue;
        int sl = f[0].getIntValue();
        if (sl >= (int) slices.size()) sl %= (int) slices.size();
        steps[(size_t) i++] = { juce::jmax (-1, sl), f[1].getIntValue() != 0 };
    }
    for (; i < kMaxSteps; ++i) steps[(size_t) i] = { i % (int) slices.size(), false };

    juce::ScopedLock sl (lock);
    model.sample = std::move (s);
    model.sampleId = ++idCounter;
    model.slices = std::move (slices);
    model.steps = steps;
    ++version;
    return true;
}
}
