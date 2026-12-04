#include "Project.h"
#include "Fx.h"
#include "Patterns.h"
#include "Slicer.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>

namespace cs
{
namespace
{
void clearProcessed (Loop& l)
{
    l.processed.reset();
    l.pStarts.clear();
    l.pEnd = 0;
    l.pBpm = 0.0;
    l.pSemis = 0.f;
    l.pId = 0;
}

void sliceLoop (Loop& l)
{
    const auto r = detectSlices (l.source->audio, l.source->sampleRate, l.slicing, l.tempo);
    l.starts = r.starts;
    l.end = r.end;
}

bool slotOk (int slot) { return slot >= 0 && slot < kMaxLoops; }

juce::String join (std::initializer_list<juce::var> values)
{
    juce::StringArray a;
    for (auto& v : values) a.add (v.toString());
    return a.joinIntoString (",");
}

juce::StringArray split (const juce::String& s) { return juce::StringArray::fromTokens (s, ",", ""); }
}

Project makeDefaultProject()
{
    Project p;
    p.chains[0].slots[0] = defaultSlot (FxType::Delay, 0, true);
    p.chains[1].slots[0] = defaultSlot (FxType::Reverb, 0, true);
    return p;
}

int masterKey (const Project& p)
{
    for (auto& l : p.loops)
        if (l.loaded())
            return l.key;
    return -1;
}

bool masterKeyIsMajor (const Project& p)
{
    for (auto& l : p.loops)
        if (l.loaded())
            return l.keyMajor;
    return false;
}

float totalSemitones (const Project& p, int slot)
{
    if (! slotOk (slot) || ! p.loops[(size_t) slot].loaded()) return 0.f;
    const auto& l = p.loops[(size_t) slot];
    return (float) (p.globalPitch + l.pitch + semitonesBetween (l.key, masterKey (p)));
}

bool encodeFlac (const juce::AudioBuffer<float>& audio, double sr, juce::MemoryBlock& out)
{
    juce::FlacAudioFormat flac;
    auto* stream = new juce::MemoryOutputStream (out, false);
    std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (stream, sr, (unsigned) audio.getNumChannels(), 24, {}, 0));
    if (w == nullptr) { delete stream; return false; }
    // Round to 24 bits ourselves: JUCE's float path truncates, so every save / load cycle would
    // drift by one step.
    constexpr int block = 8192;
    const int nc = juce::jmin (2, audio.getNumChannels());
    std::vector<int> ints ((size_t) block * 2);
    const int* channels[3] { ints.data(), nc > 1 ? ints.data() + block : nullptr, nullptr };
    bool ok = true;
    for (int pos = 0; ok && pos < audio.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, audio.getNumSamples() - pos);
        for (int c = 0; c < nc; ++c)
        {
            const float* in = audio.getReadPointer (c, pos);
            for (int i = 0; i < n; ++i)
                ints[(size_t) (c * block + i)] = juce::jlimit (-8388608, 8388607,
                                                               juce::roundToInt (in[i] * 8388608.0f)) * 256;
        }
        ok = w->write (channels, n);
    }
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

//==============================================================================
SharedProject::SharedProject (size_t undoAudioBytes) : project (makeDefaultProject()), undoAudioLimit (undoAudioBytes) {}

Project SharedProject::snapshot() const
{
    // `project` only changes inside commit(), which needs `writer`, so holding `writer` is enough
    // for a consistent copy. Copying under `lock` would make the audio thread drop a block.
    const juce::ScopedLock wl (writer);
    return project;
}

void SharedProject::commit (Project&& next)
{
    // keep the outgoing buffers alive here so the audio thread never holds the last reference
    for (auto& l : project.loops)
        for (auto& s : { l.source, l.processed })
            if (s != nullptr && std::find (retired.begin(), retired.end(), s) == retired.end())
                retired.push_back (s);
    {
        const juce::ScopedLock sl (lock);
        std::swap (project, next);
    }
    ++version;
}

Project SharedProject::stripped() const
{
    Project p = snapshot();
    for (auto& l : p.loops)
        clearProcessed (l);
    return p;
}

void SharedProject::edit (const std::function<void (Project&)>& fn, bool undoable)
{
    const juce::ScopedLock wl (writer);
    if (undoable) pushUndo();
    auto next = snapshot();
    fn (next);
    commit (std::move (next));
    if (undoable) trimUndo();
}

void SharedProject::pushUndo()
{
    const juce::ScopedLock wl (writer);
    undoStack.push_back (stripped());
    if ((int) undoStack.size() > kUndoDepth) undoStack.pop_front();
    redoStack.clear();
    trimUndo();
}

// Audio the undo steps hold that the project no longer uses: loops replaced or removed since. Past the
// limit the oldest steps go, but the last step always stays.
void SharedProject::trimUndo()
{
    auto held = [this]
    {
        std::vector<const Sample*> counted;
        for (auto& l : project.loops)
            if (l.loaded()) counted.push_back (l.source.get());
        size_t bytes = 0;
        for (auto& p : undoStack)
            for (auto& l : p.loops)
                if (l.loaded() && std::find (counted.begin(), counted.end(), l.source.get()) == counted.end())
                {
                    counted.push_back (l.source.get());
                    bytes += (size_t) l.source->audio.getNumChannels() * (size_t) l.source->length() * sizeof (float);
                }
        return bytes;
    };
    while (undoStack.size() > 1 && held() > undoAudioLimit)
        undoStack.pop_front();
}

void SharedProject::restore (Project&& next)
{
    // reuse the stretched audio when the loop and its slices are unchanged
    const auto now = snapshot();
    for (int i = 0; i < kMaxLoops; ++i)
    {
        const auto& cur = now.loops[(size_t) i];
        auto& l = next.loops[(size_t) i];
        if (l.id != cur.id || l.starts != cur.starts || l.end != cur.end) continue;
        l.processed = cur.processed;
        l.pStarts = cur.pStarts;
        l.pEnd = cur.pEnd;
        l.pBpm = cur.pBpm;
        l.pSemis = cur.pSemis;
        l.pId = cur.pId;
    }
    commit (std::move (next));
}

bool SharedProject::undo()
{
    const juce::ScopedLock wl (writer);
    if (undoStack.empty()) return false;
    redoStack.push_back (stripped());
    auto p = std::move (undoStack.back());
    undoStack.pop_back();
    restore (std::move (p));
    return true;
}

bool SharedProject::redo()
{
    const juce::ScopedLock wl (writer);
    if (redoStack.empty()) return false;
    undoStack.push_back (stripped());
    auto p = std::move (redoStack.back());
    redoStack.pop_back();
    restore (std::move (p));
    return true;
}

bool SharedProject::canUndo() const { const juce::ScopedLock wl (writer); return ! undoStack.empty(); }
bool SharedProject::canRedo() const { const juce::ScopedLock wl (writer); return ! redoStack.empty(); }

bool SharedProject::setLoop (int slot, const juce::String& name, SamplePtr audio, double tempo, int key,
                             bool keyMajor, const juce::String& file, bool undoable)
{
    if (! slotOk (slot) || audio == nullptr || audio->length() < 2 * kMinSliceSamples) return false;

    // analyse before taking any lock
    Loop l;
    l.name = name;
    l.file = file;
    l.source = std::move (audio);
    l.tempo = tempo > 0.0 ? tempo : estimateBpm (l.source->length(), l.source->sampleRate);
    l.keyMajor = keyMajor;
    l.key = key >= -1 ? key : detectKey (l.source->audio, l.source->sampleRate, &l.keyMajor);

    const juce::ScopedLock wl (writer);
    const auto before = snapshot();
    const auto& old = before.loops[(size_t) slot];
    if (old.loaded())
    {
        // replacing: keep the slicing choice, but not a range meant for other audio
        l.slicing = old.slicing;
        l.slicing.rangeStart = l.slicing.rangeEnd = 0.0;
        l.slicing.gridBpm = 0.0;
    }
    l.id = ++idCounter;
    sliceLoop (l);
    const bool first = before.loadedCount() == 0;

    edit ([&] (Project& p)
    {
        p.loops[(size_t) slot] = l;
        if (first && p.pattern.cells.empty())
        {
            juce::Random rng (42);
            patterns::randomizeAll (p, rng);
        }
        if (first)
            patterns::assignDefaultKeys (p);
        patterns::repairRefs (p);
    }, undoable);
    return true;
}

void SharedProject::removeLoop (int slot)
{
    if (! slotOk (slot) || ! snapshot().loops[(size_t) slot].loaded()) return;
    edit ([slot] (Project& p)
    {
        p.loops[(size_t) slot] = Loop {};
        patterns::repairRefs (p);
    });
}

void SharedProject::reslice (int slot, const SliceSettings& settings)
{
    if (! slotOk (slot)) return;
    const juce::ScopedLock wl (writer);
    auto l = snapshot().loops[(size_t) slot];
    if (! l.loaded()) return;
    l.slicing = settings;
    sliceLoop (l);
    clearProcessed (l);

    edit ([&] (Project& p)
    {
        p.loops[(size_t) slot] = l;
        patterns::repairRefs (p);
    });
}

void SharedProject::addMarker (int slot, int sample)
{
    if (! slotOk (slot)) return;
    const juce::ScopedLock wl (writer);
    auto l = snapshot().loops[(size_t) slot];
    if (! l.loaded() || (int) l.starts.size() >= kMaxSlices) return;

    auto it = std::upper_bound (l.starts.begin(), l.starts.end(), sample);
    if (it == l.starts.begin()) return;
    const int next = it == l.starts.end() ? l.end : *it;
    if (sample - *(it - 1) < kMinSliceSamples || next - sample < kMinSliceSamples) return;
    const int inserted = (int) (it - l.starts.begin());
    l.starts.insert (it, sample);
    clearProcessed (l);

    edit ([&] (Project& p)
    {
        p.loops[(size_t) slot] = l;
        // keep every existing reference on the same piece of audio
        auto bump = [&] (SliceRef& r) { if (r.loop == slot && r.slice >= inserted) ++r.slice; };
        for (auto& r : p.pattern.pids) bump (r);
        for (auto& r : p.keyMap) bump (r);
    });
}

void SharedProject::removeMarker (int slot, int index)
{
    if (! slotOk (slot)) return;
    const juce::ScopedLock wl (writer);
    auto l = snapshot().loops[(size_t) slot];
    if (! l.loaded() || index < 1 || index >= (int) l.starts.size()) return;
    l.starts.erase (l.starts.begin() + index);
    clearProcessed (l);

    edit ([&] (Project& p)
    {
        p.loops[(size_t) slot] = l;
        auto drop = [&] (SliceRef& r) { if (r.loop == slot && r.slice >= index) --r.slice; };
        for (auto& r : p.pattern.pids) drop (r);
        for (auto& r : p.keyMap) drop (r);
    });
}

void SharedProject::moveMarker (int slot, int index, int sample)
{
    if (! slotOk (slot)) return;
    const juce::ScopedLock wl (writer);
    auto l = snapshot().loops[(size_t) slot];
    const int n = (int) l.starts.size();
    if (! l.loaded() || index < 0 || index >= n) return;
    const int lo = index > 0 ? l.starts[(size_t) index - 1] + kMinSliceSamples : 0;
    const int hi = (index + 1 < n ? l.starts[(size_t) index + 1] : l.end) - kMinSliceSamples;
    if (hi < lo) return;
    const int at = juce::jlimit (lo, hi, sample);
    if (at == l.starts[(size_t) index]) return;
    l.starts[(size_t) index] = at;
    clearProcessed (l);
    edit ([&] (Project& p) { p.loops[(size_t) slot] = l; });
}

void SharedProject::clearAll()
{
    edit ([] (Project& p) { p = makeDefaultProject(); });
}

void SharedProject::installProcessed (int slot, uint64_t loopId, SamplePtr processed, std::vector<int> starts,
                                      int end, double bpm, float semis)
{
    if (! slotOk (slot)) return;
    const juce::ScopedLock wl (writer);
    auto next = snapshot();
    auto& l = next.loops[(size_t) slot];
    if (! l.loaded() || l.id != loopId) return;
    if (processed != nullptr && starts.size() != l.starts.size()) return;   // resliced meanwhile
    l.processed = std::move (processed);
    l.pStarts = std::move (starts);
    l.pEnd = end;
    l.pBpm = bpm;
    l.pSemis = semis;
    l.pId = ++idCounter;
    commit (std::move (next));
}

void SharedProject::collectGarbage()
{
    const juce::ScopedLock wl (writer);
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [] (const SamplePtr& s) { return s.use_count() == 1; }),
                   retired.end());
}

//==============================================================================
// A loop's audio as saved: FLAC, encoded once per buffer (the loop id changes with the audio). Audio
// louder than 0 dBFS is scaled down by a power of two, which is exact, and `gain` brings it back.
void SharedProject::encodedAudio (int slot, const Loop& l, juce::MemoryBlock& flac, double& gain) const
{
    const juce::ScopedLock cl (encodedLock);
    auto& e = encoded[(size_t) slot];
    if (e.id != l.id || e.flac.isEmpty())
    {
        const auto& audio = l.source->audio;
        const float peak = audio.getMagnitude (0, audio.getNumSamples());
        double g = 1.0;
        while (peak > g && g < 65536.0) g *= 2.0;
        juce::MemoryBlock block;
        bool ok = false;
        if (g == 1.0)
            ok = encodeFlac (audio, l.source->sampleRate, block);
        else
        {
            juce::AudioBuffer<float> scaled (audio);
            scaled.applyGain ((float) (1.0 / g));
            ok = encodeFlac (scaled, l.source->sampleRate, block);
        }
        e = ok ? Encoded { l.id, std::move (block), g } : Encoded {};
    }
    flac = e.flac;
    gain = e.gain;
}

juce::ValueTree SharedProject::toValueTree() const
{
    const Project p = snapshot();   // encode outside the lock so a save never blocks the audio thread
    juce::ValueTree t ("PROJECT");
    t.setProperty ("version", 2, nullptr);
    t.setProperty ("pitch", p.globalPitch, nullptr);
    t.setProperty ("guide", join ({ (int) p.guide.type, p.guide.volumeDb, p.guide.duck }), nullptr);

    for (int i = 0; i < kMaxLoops; ++i)
    {
        const auto& l = p.loops[(size_t) i];
        if (! l.loaded())
        {
            const juce::ScopedLock cl (encodedLock);   // an emptied slot lets its saved audio go
            encoded[(size_t) i] = {};
            continue;
        }
        juce::MemoryBlock flac;
        double gain = 1.0;
        encodedAudio (i, l, flac, gain);
        if (flac.isEmpty()) continue;

        juce::ValueTree lt ("LOOP");
        lt.setProperty ("slot", i, nullptr);
        lt.setProperty ("name", l.name, nullptr);
        lt.setProperty ("file", l.file, nullptr);
        lt.setProperty ("audio", flac, nullptr);
        if (gain != 1.0) lt.setProperty ("gain", gain, nullptr);
        const auto& s = l.slicing;
        lt.setProperty ("slicing", join ({ (int) s.mode, s.sensitivity, s.minGap, s.rangeStart, s.rangeEnd,
                                           s.declickMs, s.fixedCount, s.gridDiv, s.gridBpm }), nullptr);
        lt.setProperty ("mix", join ({ l.tempo, l.key, l.pitch, l.gainDb, (int) l.stretch, (int) l.mute, (int) l.solo,
                                       (int) l.keyMajor, (int) l.drum }), nullptr);
        juce::StringArray starts;
        for (int v : l.starts) starts.add (juce::String (v));
        lt.setProperty ("starts", starts.joinIntoString (","), nullptr);
        lt.setProperty ("end", l.end, nullptr);
        t.appendChild (lt, nullptr);
    }

    const auto& pat = p.pattern;
    juce::ValueTree pt ("PATTERN");
    pt.setProperty ("shape", join ({ pat.bars, pat.beatsPerBar, pat.beatUnit, pat.division, pat.swing,
                                     (int) pat.lengthLocked, pat.preset }), nullptr);
    juce::StringArray pids, cells, keys;
    for (auto& r : pat.pids) pids.add (juce::String (r.loop) + ":" + juce::String (r.slice));
    for (auto& c : pat.cells)
        cells.add (join ({ c.start, c.length, c.pid, (int) c.locked, c.gate, c.repeats, c.fadeIn, c.fadeOut,
                           c.curveIn, c.curveOut, c.gainDb, c.pitch, (int) c.bus1, (int) c.bus2, c.offset, c.skip, c.slide }));
    for (auto& r : p.keyMap) keys.add (juce::String (r.loop) + ":" + juce::String (r.slice));
    pt.setProperty ("pids", pids.joinIntoString (";"), nullptr);
    pt.setProperty ("cells", cells.joinIntoString (";"), nullptr);
    pt.setProperty ("keys", keys.joinIntoString (";"), nullptr);
    t.appendChild (pt, nullptr);

    for (int c = 0; c < kChains; ++c)
    {
        juce::ValueTree ct ("CHAIN");
        ct.setProperty ("index", c, nullptr);
        ct.setProperty ("level", p.chains[(size_t) c].level, nullptr);
        for (int i = 0; i < kFxSlots; ++i)
        {
            const auto& s = p.chains[(size_t) c].slots[(size_t) i];
            juce::StringArray f { juce::String ((int) s.type), juce::String (s.mode), juce::String ((int) s.on) };
            for (float v : s.p) f.add (juce::String (v));
            juce::StringArray pts;
            for (auto& pnt : s.points) pts.add (juce::String (pnt.x) + ":" + juce::String (pnt.y));
            ct.setProperty ("s" + juce::String (i), f.joinIntoString (","), nullptr);
            ct.setProperty ("pts" + juce::String (i), pts.joinIntoString (","), nullptr);
        }
        t.appendChild (ct, nullptr);
    }
    return t;
}

bool SharedProject::fromValueTree (const juce::ValueTree& t)
{
    if (! t.hasType ("PROJECT")) return false;
    const juce::ScopedLock wl (writer);

    Project p = makeDefaultProject();
    p.globalPitch = juce::jlimit (-24, 24, (int) t.getProperty ("pitch", 0));
    const auto g = split (t.getProperty ("guide").toString());
    if (g.size() >= 3)
    {
        p.guide.type = (GuideType) juce::jlimit (0, (int) GuideType::Metronome, g[0].getIntValue());
        p.guide.volumeDb = juce::jlimit (-60.f, 12.f, g[1].getFloatValue());
        p.guide.duck = juce::jlimit (0.f, 1.f, g[2].getFloatValue());
    }

    for (auto child : t)
    {
        if (child.hasType ("LOOP"))
        {
            const int slot = child.getProperty ("slot", -1);
            auto* block = child.getProperty ("audio").getBinaryData();
            if (! slotOk (slot) || block == nullptr) continue;
            auto audio = decodeFlac (*block);
            if (audio == nullptr || audio->length() < 2 * kMinSliceSamples) continue;
            const double gain = juce::jlimit (1.0, 65536.0, (double) child.getProperty ("gain", 1.0));   // 1.5.0
            if (gain != 1.0) audio->audio.applyGain ((float) gain);

            auto& l = p.loops[(size_t) slot];
            l.name = child.getProperty ("name").toString();
            l.file = child.getProperty ("file").toString();   // 1.5.0
            l.source = audio;
            l.id = ++idCounter;
            {
                const juce::ScopedLock cl (encodedLock);   // saving again re-uses the block just read
                encoded[(size_t) slot] = { l.id, *block, gain };
            }

            const auto s = split (child.getProperty ("slicing").toString());
            if (s.size() >= 9)
            {
                l.slicing.mode = (SliceMode) juce::jlimit (0, (int) SliceMode::OneShot, s[0].getIntValue());
                l.slicing.sensitivity = s[1].getFloatValue();
                l.slicing.minGap = juce::jlimit (0, 4, s[2].getIntValue());
                l.slicing.rangeStart = s[3].getDoubleValue();
                l.slicing.rangeEnd = s[4].getDoubleValue();
                l.slicing.declickMs = juce::jlimit (0.f, 50.f, s[5].getFloatValue());
                l.slicing.fixedCount = s[6].getIntValue();
                l.slicing.gridDiv = s[7].getIntValue();
                l.slicing.gridBpm = s[8].getDoubleValue();
            }
            const auto m = split (child.getProperty ("mix").toString());
            if (m.size() >= 7)
            {
                l.tempo = juce::jlimit (20.0, 400.0, m[0].getDoubleValue());
                l.key = juce::jlimit (-1, 11, m[1].getIntValue());
                l.pitch = juce::jlimit (-24, 24, m[2].getIntValue());
                l.gainDb = juce::jlimit (-60.f, 24.f, m[3].getFloatValue());
                l.stretch = m[4].getIntValue() != 0;
                l.mute = m[5].getIntValue() != 0;
                l.solo = m[6].getIntValue() != 0;
                l.keyMajor = m.size() > 7 && m[7].getIntValue() != 0;
                l.drum = m.size() > 8 && m[8].getIntValue() != 0;   // 1.2.0
            }

            const int len = audio->length();
            l.end = juce::jlimit (0, len, (int) child.getProperty ("end", len));
            for (auto& v : split (child.getProperty ("starts").toString()))
            {
                const int at = v.getIntValue();
                if (at >= 0 && at < l.end && (l.starts.empty() || at > l.starts.back())
                    && (int) l.starts.size() < kMaxSlices)
                    l.starts.push_back (at);
            }
            if (l.starts.empty()) sliceLoop (l);
        }
        else if (child.hasType ("PATTERN"))
        {
            auto& pat = p.pattern;
            const auto s = split (child.getProperty ("shape").toString());
            if (s.size() >= 7)
            {
                pat.bars = juce::jlimit (1, 8, s[0].getIntValue());
                pat.beatsPerBar = juce::jlimit (1, 16, s[1].getIntValue());
                pat.beatUnit = juce::jlimit (1, 16, s[2].getIntValue());
                const int division = s[3].getIntValue();
                pat.division = division == 4 || division == 8 || division == 12 || division == 24 || division == 32 ? division : 16;
                pat.swing = juce::jlimit (0.f, 1.f, s[4].getFloatValue());
                pat.lengthLocked = s[5].getIntValue() != 0;
                pat.preset = juce::jlimit (-1, patterns::kPresets - 1, s[6].getIntValue());
            }
            auto ref = [] (const juce::String& tok)
            {
                return SliceRef { tok.upToFirstOccurrenceOf (":", false, false).getIntValue(),
                                  tok.fromFirstOccurrenceOf (":", false, false).getIntValue() };
            };
            for (auto& tok : juce::StringArray::fromTokens (child.getProperty ("pids").toString(), ";", ""))
                pat.pids.push_back (ref (tok));
            for (auto& tok : juce::StringArray::fromTokens (child.getProperty ("cells").toString(), ";", ""))
            {
                const auto f = split (tok);
                if (f.size() < 14) continue;
                Cell c;
                c.start = juce::jmax (0, f[0].getIntValue());
                c.length = juce::jlimit (1, 4096, f[1].getIntValue());
                c.pid = f[2].getIntValue();
                c.locked = f[3].getIntValue() != 0;
                c.gate = juce::jlimit (0.f, 1.f, f[4].getFloatValue());
                c.repeats = juce::jlimit (1, 8, f[5].getIntValue());
                c.fadeIn = juce::jlimit (0.f, 1.f, f[6].getFloatValue());
                c.fadeOut = juce::jlimit (0.f, 1.f, f[7].getFloatValue());
                c.curveIn = juce::jlimit (-1.f, 1.f, f[8].getFloatValue());
                c.curveOut = juce::jlimit (-1.f, 1.f, f[9].getFloatValue());
                c.gainDb = juce::jlimit (-60.f, 24.f, f[10].getFloatValue());
                c.pitch = juce::jlimit (-36, 36, f[11].getIntValue());
                c.bus1 = f[12].getIntValue() != 0;
                c.bus2 = f[13].getIntValue() != 0;
                c.offset = f.size() > 14 ? juce::jlimit (kMinCellOffset, kMaxCellOffset, f[14].getFloatValue()) : 0.f;
                c.skip = f.size() > 15 ? juce::jlimit (0.f, kMaxSkipBeats, f[15].getFloatValue()) : 0.f;   // 0.8.2
                c.slide = f.size() > 16 ? juce::jlimit (-kMaxSlideBeats, kMaxSlideBeats, f[16].getFloatValue()) : 0.f;   // 1.2.0
                pat.cells.push_back (c);
            }
            const auto keys = juce::StringArray::fromTokens (child.getProperty ("keys").toString(), ";", "");
            const int first = keys.size() == 48 ? kLegacyFirstKey : 0;   // before 0.8 the map held 48 keys from C3
            for (int i = 0; i < keys.size() && first + i < kKeys; ++i)
                p.keyMap[(size_t) (first + i)] = ref (keys[i]);
        }
        else if (child.hasType ("CHAIN"))
        {
            const int c = child.getProperty ("index", -1);
            if (c < 0 || c >= kChains) continue;
            auto& chain = p.chains[(size_t) c];
            chain.level = juce::jlimit (0.f, 2.f, (float) child.getProperty ("level", 1.0));
            for (int i = 0; i < kFxSlots; ++i)
            {
                const auto f = split (child.getProperty ("s" + juce::String (i)).toString());
                if (f.size() < 3 + kFxParams) continue;
                auto& s = chain.slots[(size_t) i];
                s.type = (FxType) juce::jlimit (0, (int) FxType::Shaper, f[0].getIntValue());
                s.mode = juce::jlimit (0, fxModeCount (s.type) - 1, f[1].getIntValue());
                s.on = f[2].getIntValue() != 0;
                for (int k = 0; k < kFxParams; ++k)
                    s.p[(size_t) k] = juce::jlimit (0.f, 1.f, f[3 + k].getFloatValue());
                s.points.clear();
                for (auto& tok : split (child.getProperty ("pts" + juce::String (i)).toString()))
                    if (tok.containsChar (':'))
                        s.points.push_back ({ juce::jlimit (0.f, 1.f, tok.upToFirstOccurrenceOf (":", false, false).getFloatValue()),
                                              juce::jlimit (0.f, 1.f, tok.fromFirstOccurrenceOf (":", false, false).getFloatValue()) });
            }
        }
    }

    patterns::sanitize (p.pattern);
    undoStack.clear();
    redoStack.clear();
    commit (std::move (p));
    return true;
}
}
