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
    double bpm = 120.0, ppq = 0.0, from = 0.0;   // `from`: where run() starts the song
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
        if (head != nullptr) head->ppq = head->from + pos * head->bpm / 60.0 / kSr;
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

// 1.7: the settings move from the ChopShop folder to the Chopcorn one, once; the old folder stays
static void testMigrateSettings (const File& temp)
{
    const auto from = temp.getChildFile ("AppData/ChopShop"), to = temp.getChildFile ("AppData/Chopcorn");
    CHECK (! ChopShopProcessor::migrateSettings (from, to) && ! to.exists(), "settings: nothing to move, nothing made");

    from.createDirectory();
    from.getChildFile ("ChopShop.settings").replaceWithText ("<PROPERTIES><VALUE name=\"theme\" val=\"Akane\"/></PROPERTIES>");
    from.getChildFile ("folder.txt").replaceWithText ("D:\Samples");
    from.getChildFile ("library.xml").replaceWithText ("<LIBRARY/>");
    CHECK (ChopShopProcessor::migrateSettings (from, to), "settings: the old folder is moved over");
    CHECK (to.getChildFile ("Chopcorn.settings").loadFileAsString().contains ("Akane") && ! to.getChildFile ("ChopShop.settings").exists()
               && to.getChildFile ("folder.txt").loadFileAsString() == "D:\Samples" && to.getChildFile ("library.xml").existsAsFile(),
           "settings: the window's settings renamed, the library folder and cache kept");
    CHECK (from.getChildFile ("ChopShop.settings").existsAsFile() && from.getChildFile ("folder.txt").existsAsFile(),
           "settings: the old folder stays for older versions");

    to.getChildFile ("folder.txt").replaceWithText ("E:\New");
    CHECK (! ChopShopProcessor::migrateSettings (from, to) && to.getChildFile ("folder.txt").loadFileAsString() == "E:\New",
           "settings: moved only once; later changes are kept");
}

static void testProcessor (const File& dir, const File& temp)
{
    const auto settings = temp.getChildFile ("settings");
    auto p = std::make_unique<ChopShopProcessor> (settings);
    p->setLibraryFolder (dir);
    CHECK (p->library.waitUntilAnalysed (30000), "processor: library ready");
    CHECK (p->getName() == "Chopcorn", "the plugin is called Chopcorn");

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
    CHECK (wav.getFileName().startsWith ("Chopcorn_"), "bounce: the file is named after Chopcorn");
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
    CHECK (after.loops[0].file.isNotEmpty() && after.loops[0].file != before.loops[0].file, "samples: each loop knows its file");
    {
        const bool undone = p->shared.undo();
        const auto back = p->shared.snapshot();
        CHECK (undone && back.loops[0].name == before.loops[0].name && back.loops[1].name == before.loops[1].name
                   && back.loops[0].file == before.loops[0].file,
               "samples: one undo brings every loop back");
        p->shared.redo();
    }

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

// Drag to DAW renders from the lap the DAW is on, so Chance and the rest choose what played there,
// and writes floats, so a mix above 0 dBFS is not clipped.
static void testBounce (const File& dir, const File& temp)
{
    auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("bounce_settings"));
    p->setPlayConfigDetails (0, 2, kSr, 512);
    p->prepareToPlay (kSr, 512);
    p->loadLoop (dir.getChildFile ("Perc/hits_a.wav"));
    p->shared.edit ([] (Project& pr)
    {
        juce::Random rng (5);
        pr.pattern.bars = 1;
        patterns::applyPreset (pr, 1, rng);           // eighths
    });
    set (*p, ids::chance, 0.5f);

    Head head;
    const auto pattern = p->shared.snapshot().pattern;
    const double lapPpq = pattern.totalSteps() * pattern.ppqPerStep();
    const int lap = (int) std::lround (lapPpq * 60.0 / head.bpm * kSr);
    head.from = 5 * lapPpq;
    p->worker.update (head.bpm);
    p->setPlayHead (&head);
    const auto live = run (*p, lap, 512, &head);
    head.playing = false;                             // the DAW stops at the start of that lap
    run (*p, 512, 512, &head);
    const auto wav = p->bounceToTempFile (1);
    p->setPlayHead (nullptr);
    const auto s = readAudioFile (wav);
    wav.deleteFile();
    float worst = 1.f;
    if (s != nullptr && s->length() >= lap)
    {
        worst = 0.f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < lap; ++i)
                worst = juce::jmax (worst, std::abs (s->audio.getSample (c, i) - live.getSample (c, i)));
    }
    std::printf ("bounce from lap 5 against what played there: worst difference %.6f\n", worst);
    CHECK (peak (live) > 0.05f && worst < 1.0e-4f, "bounce: starts at the lap the DAW is on");

    set (*p, ids::gain, 12.f);
    p->shared.edit ([] (Project& pr) { pr.loops[0].gainDb = 12.f; });
    const auto hot = p->bounceToTempFile (1);
    const auto h = readAudioFile (hot);
    hot.deleteFile();
    CHECK (h != nullptr && peak (h->audio) > 1.05f, "bounce: a mix above 0 dBFS is written unclipped");
}

// Once the DAW has played, stopping it does not set the sequence running at the internal tempo:
// Play has to be pressed again. The processor keeps this rule, whether the window is open or not.
static void testHostTakesOver (const File& dir, const File& temp)
{
    auto p = std::make_unique<ChopShopProcessor> (temp.getChildFile ("takeover_settings"));
    p->setPlayConfigDetails (0, 2, kSr, 256);
    p->prepareToPlay (kSr, 256);
    p->loadLoop (dir.getChildFile ("Perc/hits_a.wav"));
    p->toggleInternalPlay();
    run (*p, 4800);
    CHECK (p->isRunning() && p->internalPlayOn(), "Play starts the internal transport");

    Head head;
    p->setPlayHead (&head);
    run (*p, 48000, 256, &head);
    head.playing = false;
    run (*p, 48000, 256, &head);
    CHECK (! p->isRunning() && ! p->internalPlayOn(), "the DAW played and stopped: the sequence stays stopped");
    p->setPlayHead (nullptr);
    run (*p, 4800);
    CHECK (! p->isRunning(), "and stays stopped without a play head");

    p->toggleInternalPlay();
    run (*p, 4800);
    CHECK (p->isRunning() && p->internalPlayOn(), "Play pressed again starts it");
    p->toggleInternalPlay();
    run (*p, 4800);
    CHECK (! p->isRunning() && ! p->internalPlayOn(), "and Play again stops it");

    // a state saved while Play was on does not start the sequence when it is loaded
    set (*p, ids::play, 1.f);
    run (*p, 256);
    CHECK (p->isRunning(), "the Play parameter switched on starts it");
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = std::make_unique<ChopShopProcessor> (temp.getChildFile ("takeover_settings2"));
    q->setPlayConfigDetails (0, 2, kSr, 256);
    q->prepareToPlay (kSr, 256);
    q->setStateInformation (state.getData(), (int) state.getSize());
    run (*q, 4800);
    CHECK (! q->isRunning() && ! q->internalPlayOn(), "a loaded state does not start the sequence");
}

int main()
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("chopshop_test_" + juce::Uuid().toString());
    temp.createDirectory();
    const auto lib = makeLibrary (temp.getChildFile ("lib"));

    testLibrary (lib, temp);
    testMigrateSettings (temp);
    testProcessor (lib, temp);
    testEffectsThroughProcessor (lib, temp);
    testBounce (lib, temp);
    testHostTakesOver (lib, temp);

    temp.deleteRecursively();
    return testResult();
}
