// Plugin processor, stretch worker and library, without a host or a window.
#include "TestUtil.h"
#include "PluginProcessor.h"
#include "Core/AudioFiles.h"
#include "Core/Fx.h"
#include "Core/Patterns.h"

using namespace cs;
using juce::File;

constexpr double kSr = 48000.0;

struct Head : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = true;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (playing);
        return p;
    }
};

static void set (ChopShopProcessor& p, const char* id, float v)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (v));
}

static juce::AudioBuffer<float> run (ChopShopProcessor& p, int total, int block = 256, Head* head = nullptr,
                                     const juce::MidiMessage* note = nullptr)
{
    juce::AudioBuffer<float> out (2, total);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
        juce::MidiBuffer midi;
        if (note != nullptr && pos == 0) midi.addEvent (*note, 0);
        if (head != nullptr) head->ppq = pos * head->bpm / 60.0 / kSr;
        p.processBlock (view, midi);
    }
    return out;
}

static float peak (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples()); }

static File makeLibrary (const File& root)
{
    auto write = [&] (const char* path, int hits, double seconds)
    {
        const auto f = root.getChildFile (path);
        f.getParentDirectory().createDirectory();
        auto s = makeHits (hits, seconds, kSr);
        writeWav (f, s->audio, kSr);
        return f;
    };
    write ("Perc/hits_a.wav", 8, 2.0);
    write ("Perc/hits_b.wav", 4, 2.0);
    write ("Bass/long.wav", 16, 4.0);
    write ("top.wav", 8, 240.0 / 150.0);
    root.getChildFile ("Perc/notes.txt").replaceWithText ("not audio");
    root.getChildFile ("Perc/broken.wav").replaceWithText ("not audio either");
    return root;
}

static void testLibrary (const File& dir, const File& temp)
{
    const auto cacheFile = temp.getChildFile ("cache.xml");
    Library lib (cacheFile);
    lib.setFolder (dir);
    CHECK (lib.size() == 5, "library: audio files listed, text skipped");
    CHECK (lib.waitUntilAnalysed (30000), "library: analysis finishes");
    CHECK (lib.categories() == juce::StringArray ("Bass", "Other", "Perc"), "library: categories from folders");
    CHECK (lib.entries ("Perc").size() == 3 && lib.entries ({}, "HITS").size() == 2, "library: filter and search");

    LibraryEntry e;
    CHECK (lib.find (dir.getChildFile ("top.wav"), e) && e.analysed && std::abs (e.bpm - 150.0) < 0.1
           && (int) e.peaks.size() == Library::kPeaks, "library: bpm and thumbnail");
    CHECK (lib.find (dir.getChildFile ("Perc/broken.wav"), e) && ! e.analysed, "library: broken file stays unanalysed");

    juce::Random rng (1);
    juce::Array<File> avoid;
    for (int i = 0; i < 5; ++i)
    {
        const auto f = lib.randomFile (rng, avoid);
        CHECK (f != File() && ! avoid.contains (f), "library: random avoids");
        avoid.add (f);
    }
    CHECK (lib.randomFile (rng, avoid) == File(), "library: random runs out");

    CHECK (cacheFile.existsAsFile(), "library: cache written");
    Library again (cacheFile);
    again.setFolder (dir);
    CHECK (again.find (dir.getChildFile ("top.wav"), e) && e.analysed, "library: cache reused at once");
}

static void testProcessor (const File& dir, const File& temp)
{
    const auto settings = temp.getChildFile ("settings");
    auto p = std::make_unique<ChopShopProcessor> (settings);
    p->setLibraryFolder (dir);
    CHECK (p->library.waitUntilAnalysed (30000), "processor: library ready");

    auto layout = p->getBusesLayout();
    CHECK (p->isBusesLayoutSupported (layout), "layout: stereo");
    layout.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
    CHECK (! p->isBusesLayoutSupported (layout), "layout: not mono");

    p->setPlayConfigDetails (0, 2, kSr, 256);
    p->prepareToPlay (kSr, 256);
    CHECK (peak (run (*p, 4096)) == 0.f, "empty plugin is silent");

    CHECK (p->loadLoop (dir.getChildFile ("Perc/hits_a.wav")) == 0, "load into the first free slot");
    CHECK (p->loadLoop (dir.getChildFile ("Perc/broken.wav")) == -1, "broken file rejected");
    CHECK (! p->shared.snapshot().pattern.cells.empty(), "first loop creates a sequence");

    CHECK (peak (run (*p, 4800)) == 0.f, "stopped: silent");
    set (*p, ids::play, 1.f);
    set (*p, ids::bpm, 120.f);
    CHECK (peak (run (*p, 96000)) > 0.05f && p->isRunning(), "internal play");
    set (*p, ids::chance, 0.f);
    run (*p, 48000);
    CHECK (peak (run (*p, 48000)) < 0.02f, "chance macro reaches the engine");
    set (*p, ids::chance, 1.f);
    set (*p, ids::play, 0.f);
    run (*p, 96000);

    const auto note = juce::MidiMessage::noteOn (1, kRootNote, 1.0f);
    CHECK (peak (run (*p, 4800, 256, nullptr, &note)) > 0.05f, "midi note plays while stopped");
    run (*p, 48000);                                  // let it ring out
    {
        set (*p, ids::midiOnly, 1.f);
        Head host;
        p->setPlayHead (&host);
        CHECK (peak (run (*p, 48000, 256, &host)) < 1.0e-4f, "MIDI only: the host plays, the sequence stays silent");
        CHECK (peak (run (*p, 4800, 256, &host, &note)) > 0.05f, "MIDI only: notes still play");
        p->setPlayHead (nullptr);
        set (*p, ids::midiOnly, 0.f);
        run (*p, 48000);
    }

    Head head;
    head.bpm = 150.0;
    p->setPlayHead (&head);
    CHECK (peak (run (*p, 96000, 256, &head)) > 0.05f && std::abs (p->currentBpm() - 150.0) < 0.01, "follows the host");
    CHECK (peak (run (*p, 8192, 4096, &head)) >= 0.f, "blocks larger than prepared");

    p->worker.update (150.0);
    {
        const auto pr = p->shared.snapshot();
        const auto& l = pr.loops[0];
        const int expected = juce::roundToInt (l.source->length() * l.tempo / 150.0);
        CHECK (l.processed != nullptr && std::abs (l.processed->length() - expected) <= 2, "worker stretches to the host tempo");
        CHECK (l.pStarts.size() == l.starts.size() && l.pStarts.back() < l.processed->length(), "stretched slice starts");
        CHECK (p->worker.upToDate (150.0) && ! p->worker.upToDate (160.0), "worker knows what is current");
    }
    p->shared.edit ([] (Project& pr) { pr.loops[0].stretch = false; });
    p->worker.update (150.0);
    CHECK (p->shared.snapshot().loops[0].processed == nullptr && p->worker.upToDate (150.0), "stretch off, no pitch: plays the source");
    p->shared.edit ([] (Project& pr) { pr.loops[0].stretch = true; pr.loops[0].pitch = 3; });

    // an offline render brings the stretch up to date itself
    head.bpm = 100.0;
    p->setNonRealtime (true);
    run (*p, 2048, 256, &head);
    p->setNonRealtime (false);
    CHECK (p->worker.upToDate (100.0), "non-realtime processing stretches inline");
    p->setPlayHead (nullptr);

    // state round trip
    set (*p, ids::tight, 0.4f);
    set (*p, ids::gain, -3.f);
    CHECK (p->loadLoop (dir.getChildFile ("Bass/long.wav")) == 1, "second loop");
    p->randomizeAll();
    juce::MemoryBlock state;
    p->getStateInformation (state);

    auto q = std::make_unique<ChopShopProcessor> (temp.getChildFile ("settings2"));
    q->setStateInformation (state.getData(), (int) state.getSize());
    CHECK (std::abs (q->macros().tight - 0.4f) < 1.0e-4f && std::abs (q->macros().outGainDb + 3.f) < 0.05f, "state: parameters");
    CHECK (q->shared.toValueTree().isEquivalentTo (p->shared.toValueTree()), "state: project");
    CHECK (q->library.folder() == dir, "state: library folder");
    q->setStateInformation ("junk", 4);
    CHECK (q->shared.snapshot().loadedCount() == 2, "state: junk is ignored");

    // bounce
    set (*p, ids::bpm, 100.f);
    p->worker.update (p->currentBpm());
    set (*p, ids::midiOnly, 1.f);                     // the bounce renders the sequence anyway
    const auto wav = p->bounceToTempFile (2);
    set (*p, ids::midiOnly, 0.f);
    CHECK (wav.existsAsFile(), "bounce: file written");
    if (wav.existsAsFile())
    {
        const auto s = readAudioFile (wav);
        const auto& pattern = p->shared.snapshot().pattern;
        const double lap = pattern.totalSteps() * pattern.ppqPerStep() * 60.0 / p->currentBpm();
        CHECK (s != nullptr && std::abs (s->length() / kSr - (2 * lap + 2.0)) < 0.01, "bounce: two laps and a tail");
        CHECK (s != nullptr && peak (s->audio) > 0.05f, "bounce: has audio");
        wav.deleteFile();
    }

    // samples button
    const auto before = p->shared.snapshot();
    p->randomizeSamples();
    const auto after = p->shared.snapshot();
    CHECK (after.loops[0].name != before.loops[0].name && after.loops[1].name != before.loops[1].name, "samples: new files");
    CHECK (after.pattern.cells.size() == before.pattern.cells.size(), "samples: sequence kept");

    // library preview
    p->previewFile (dir.getChildFile ("top.wav"), true);
    CHECK (peak (run (*p, 4800)) > 0.05f, "file preview is heard");
    p->stopFilePreview();
    run (*p, 96000);
    CHECK (peak (run (*p, 4800)) < 0.02f, "file preview stops");

    ChopShopProcessor remembered (settings);
    CHECK (remembered.library.folder() == dir, "library folder is remembered");
}

// Effects heard through processBlock: a send to bus 1, and an effect on the master chain.
static void testEffectsThroughProcessor (const File& dir, const File& temp)
{
    auto render = [&] (const std::function<void (Project&)>& setup, bool keys)
    {
        auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("fx_settings"));
        p->setPlayConfigDetails (0, 2, kSr, 256);
        p->prepareToPlay (kSr, 256);
        p->loadLoop (dir.getChildFile ("Perc/hits_a.wav"));
        p->shared.edit ([&] (Project& pr)
        {
            juce::Random rng (5);                     // the same sequence in every render
            pr.pattern.bars = 1;
            patterns::applyPreset (pr, 0, rng);
            setup (pr);
        });
        p->worker.update (120.0);
        Head head;
        if (keys)
        {
            const auto note = juce::MidiMessage::noteOn (1, kRootNote + 2, 1.0f);
            return run (*p, (int) (2 * kSr), 256, nullptr, &note);
        }
        p->setPlayHead (&head);
        auto out = run (*p, (int) (2 * kSr), 256, &head);
        p->setPlayHead (nullptr);
        return out;
    };
    auto difference = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        float worst = 0.f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < a.getNumSamples(); ++i)
                worst = juce::jmax (worst, std::abs (a.getSample (c, i) - b.getSample (c, i)));
        return worst;
    };

    const auto plain = render ([] (Project&) {}, false);
    const auto sent = render ([] (Project& pr) { for (auto& c : pr.pattern.cells) c.bus1 = true; }, false);
    const auto master = render ([] (Project& pr) { pr.chains[2].slots[0] = defaultSlot (FxType::Distortion); }, false);
    std::printf ("effects through processBlock: send to bus 1 %.4f, distortion on master %.4f\n",
                 difference (plain, sent), difference (plain, master));
    CHECK (peak (plain) > 0.05f && difference (plain, sent) > 0.01f, "processor: a send to bus 1 is heard");
    CHECK (difference (plain, master) > 0.01f, "processor: a master effect is heard");

    const auto keyPlain = render ([] (Project&) {}, true);
    const auto keyMaster = render ([] (Project& pr) { pr.chains[2].slots[0] = defaultSlot (FxType::Distortion); }, true);
    const auto keySent = render ([] (Project& pr) { for (auto& c : pr.pattern.cells) c.bus1 = true; }, true);
    std::printf ("keys: master effect %.4f, cells sent to bus 1 %.4f\n", difference (keyPlain, keyMaster), difference (keyPlain, keySent));
}

int main()
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("chopshop_test_" + juce::Uuid().toString());
    temp.createDirectory();
    const auto lib = makeLibrary (temp.getChildFile ("lib"));

    testLibrary (lib, temp);
    testProcessor (lib, temp);
    testEffectsThroughProcessor (lib, temp);

    temp.deleteRecursively();
    return testResult();
}
