#include "PluginProcessor.h"
#include "Core/AudioFiles.h"
#include "Core/Patterns.h"
#include "Core/Stretch.h"
#include "UI/Editor.h"
#include <cmath>

using namespace juce;

File ChopShopProcessor::defaultSettingsDir()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("ChopShop");
}

ChopShopProcessor::ChopShopProcessor (File settingsDir)
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      library (settingsDir.getChildFile ("library.xml")),
      apvts (*this, nullptr, "PARAMS", createLayout()),
      settings (std::move (settingsDir))
{
    rng.setSeedRandomly();
    const auto remembered = settings.getChildFile ("folder.txt").loadFileAsString().trim();
    if (File::isAbsolutePath (remembered) && File (remembered).isDirectory())
        library.setFolder (File (remembered));
}

ChopShopProcessor::~ChopShopProcessor()
{
    worker.stop();
}

AudioProcessorValueTreeState::ParameterLayout ChopShopProcessor::createLayout()
{
    auto pid = [] (const char* s) { return ParameterID { s, 1 }; };
    auto percent = AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return String (roundToInt (v * 100.f)) + " %"; });
    auto knob = [&] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (pid (id), name, NormalisableRange<float> (0.f, 1.f), def, percent);
    };

    StringArray scales;
    for (int i = 0; i < cs::patterns::kScales; ++i)
        scales.add (cs::patterns::scaleName (i));

    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (knob (ids::gate, "Gate", 1.f),
                knob (ids::nudge, "Nudge", 0.f),
                knob (ids::chance, "Chance", 1.f),
                std::make_unique<AudioParameterFloat> (pid (ids::tight), "Tight", NormalisableRange<float> (-1.f, 1.f), 0.f, percent),
                knob (ids::rndPitch, "Rnd Pitch", 0.f),
                std::make_unique<AudioParameterChoice> (pid (ids::scale), "Pitch Scale", scales, cs::patterns::kOctaves),
                std::make_unique<AudioParameterInt> (pid (ids::notes), "Custom Scale Notes", 1, 0xfff, 0xfff),
                std::make_unique<AudioParameterBool> (pid (ids::bipolar), "Pitch Up And Down", true),
                std::make_unique<AudioParameterFloat> (pid (ids::gain), "Output", NormalisableRange<float> (-48.f, 12.f, 0.1f), 0.f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")),
                std::make_unique<AudioParameterBool> (pid (ids::play), "Play", false),
                std::make_unique<AudioParameterBool> (pid (ids::midiOnly), "MIDI Only", false),
                std::make_unique<AudioParameterFloat> (pid (ids::bpm), "Internal BPM", NormalisableRange<float> (40.f, 240.f, 0.1f), 130.f));
    return layout;
}

float ChopShopProcessor::value (const char* id) const noexcept { return apvts.getRawParameterValue (id)->load(); }

cs::Macros ChopShopProcessor::macros() const
{
    cs::Macros m;
    m.gate = value (ids::gate);
    m.nudge = value (ids::nudge);
    m.chance = value (ids::chance);
    m.tight = value (ids::tight);
    m.rndPitch = value (ids::rndPitch);
    m.scale = roundToInt (value (ids::scale));
    m.bipolar = value (ids::bipolar) >= 0.5f;
    m.notes = roundToInt (value (ids::notes));
    m.sequence = value (ids::midiOnly) < 0.5f;
    m.outGainDb = value (ids::gain);
    return m;
}

//==============================================================================
void ChopShopProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    engine.prepare (sr);   // works in fixed chunks, so any host block size is fine
    internalPpq = 0.0;
    prepared = true;
    worker.start();
}

bool ChopShopProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void ChopShopProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyboard.processNextMidiBuffer (midi, 0, n, true);
    if (! prepared || n == 0 || buffer.getNumChannels() < 2)
    {
        buffer.clear();
        return;
    }

    cs::Transport t;
    t.bpm = value (ids::bpm);
    bool hostDriven = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition())
                {
                    t.playing = hostDriven = true;
                    t.ppq = *ppq;
                }
        }

    if (hostDriven || value (ids::play) < 0.5f)
        internalPpq = 0.0;
    else
    {
        t.playing = true;
        t.ppq = internalPpq;
        internalPpq += n * t.bpm / 60.0 / sampleRate;
    }

    bpmNow.store (t.bpm);
    running.store (t.playing);
    hostRunning.store (hostDriven);
    worker.setTempo (t.bpm);
    if (isNonRealtime())
        worker.update (t.bpm);   // an offline bounce must not race the worker thread

    {
        const ScopedTryLock sl (shared.lock);
        if (sl.isLocked())
            engine.process (shared.project, macros(), t, midi, buffer.getWritePointer (0), buffer.getWritePointer (1), n);
        else
            buffer.clear();      // the editor is swapping the project in; never block here
    }
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);
    mixFilePreview (buffer);
    midi.clear();
}

void ChopShopProcessor::mixFilePreview (AudioBuffer<float>& buffer)
{
    const SpinLock::ScopedTryLockType sl (previewLock);
    if (! sl.isLocked() || ! previewOn || previewSample == nullptr) return;

    const double rate = previewSample->sampleRate / sampleRate;
    const int len = previewSample->length();
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const int at = (int) previewPos;
        if (at >= len - 1) { previewOn = false; break; }
        const float f = (float) (previewPos - at);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* d = previewSample->audio.getReadPointer (ch);
            buffer.addSample (ch, i, d[at] + f * (d[at + 1] - d[at]));
        }
        previewPos += rate;
    }
}

//==============================================================================
int ChopShopProcessor::loadLoop (const File& file, int slot)
{
    if (slot < 0)
    {
        const auto p = shared.snapshot();
        for (int i = 0; i < cs::kMaxLoops && slot < 0; ++i)
            if (! p.loops[(size_t) i].loaded()) slot = i;
    }
    if (slot < 0 || slot >= cs::kMaxLoops) return -1;

    auto audio = cs::readAudioFile (file);
    if (audio == nullptr) return -1;

    cs::LibraryEntry known;
    const bool analysed = library.find (file, known) && known.analysed;
    shared.setLoop (slot, file.getFileNameWithoutExtension(), std::move (audio),
                    analysed ? known.bpm : 0.0, analysed ? known.key : -2, analysed && known.keyMajor);
    loopFiles[(size_t) slot] = file;
    return slot;
}

void ChopShopProcessor::randomizeAll()
{
    shared.edit ([this] (cs::Project& p) { cs::patterns::randomizeAll (p, rng); });
}

void ChopShopProcessor::randomizeSlices()
{
    shared.edit ([this] (cs::Project& p) { cs::patterns::randomizeSlices (p, rng); });
}

void ChopShopProcessor::randomizeSamples()
{
    const auto p = shared.snapshot();
    Array<File> avoid;
    for (int i = 0; i < cs::kMaxLoops; ++i)
        if (p.loops[(size_t) i].loaded())
            avoid.add (loopFiles[(size_t) i]);

    for (int i = 0; i < cs::kMaxLoops; ++i)
    {
        if (! p.loops[(size_t) i].loaded()) continue;
        for (int attempt = 0; attempt < 8; ++attempt)   // skip over unreadable files
        {
            const auto next = library.randomFile (rng, avoid);
            if (next == File()) break;
            avoid.add (next);
            if (loadLoop (next, i) >= 0) break;
        }
    }
}

void ChopShopProcessor::setLibraryFolder (const File& folder)
{
    library.setFolder (folder);
    settings.createDirectory();
    settings.getChildFile ("folder.txt").replaceWithText (folder.getFullPathName());
}

void ChopShopProcessor::previewFile (const File& file, bool stretchToTempo)
{
    std::shared_ptr<cs::Sample> s = cs::readAudioFile (file);
    if (s == nullptr) return;
    if (stretchToTempo)
    {
        cs::LibraryEntry e;
        const double bpm = library.find (file, e) && e.analysed ? e.bpm : 0.0;
        if (bpm > 0.0)
            if (auto stretched = cs::stretchAndShift (*s, bpm / currentBpm(), 0.f))
                s = stretched;
    }

    cs::SamplePtr next = s;
    {
        const SpinLock::ScopedLockType sl (previewLock);
        previewSample.swap (next);
        previewPos = 0.0;
        previewOn = true;
    }
    // `next` now holds the old buffer and frees it here, off the audio thread
}

void ChopShopProcessor::stopFilePreview()
{
    const SpinLock::ScopedLockType sl (previewLock);
    previewOn = false;
}

File ChopShopProcessor::bounceToTempFile (int laps)
{
    const double bpm = currentBpm();
    worker.update (bpm);
    const auto p = shared.snapshot();
    if (p.loadedCount() == 0 || p.pattern.cells.empty()) return {};

    const double sr = jmax (8000.0, sampleRate);
    auto m = macros();
    m.sequence = true;               // the bounce is of the sequence, whatever MIDI only says
    const auto audio = cs::renderMix (p, m, sr, bpm, laps, 2.0);

    String name = "loop";
    for (auto& l : p.loops)
        if (l.loaded()) { name = File::createLegalFileName (l.name); break; }
    const auto f = File::getSpecialLocation (File::tempDirectory)
                       .getNonexistentChildFile ("ChopShop_" + name + "_" + String (roundToInt (bpm)) + "bpm_" + String (++bounceCounter), ".wav");
    return cs::writeWav (f, audio, sr) ? f : File();
}

//==============================================================================
void ChopShopProcessor::getStateInformation (MemoryBlock& dest)
{
    ValueTree root ("CHOPSHOP");
    root.setProperty ("folder", library.folder().getFullPathName(), nullptr);
    for (int i = 0; i < cs::kMaxLoops; ++i)
        root.setProperty ("file" + String (i), loopFiles[(size_t) i].getFullPathName(), nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (shared.toValueTree(), nullptr);

    MemoryOutputStream out (dest, false);
    root.writeToStream (out);
}

void ChopShopProcessor::setStateInformation (const void* data, int size)
{
    const auto root = ValueTree::readFromData (data, (size_t) size);
    if (! root.hasType ("CHOPSHOP")) return;

    const auto params = root.getChildWithName ("PARAMS");
    if (params.isValid())
        apvts.replaceState (params.createCopy());
    shared.fromValueTree (root.getChildWithName ("PROJECT"));

    for (int i = 0; i < cs::kMaxLoops; ++i)
    {
        const auto path = root.getProperty ("file" + String (i)).toString();
        loopFiles[(size_t) i] = File::isAbsolutePath (path) ? File (path) : File();
    }
    const auto folder = root.getProperty ("folder").toString();
    if (library.folder() == File() && File::isAbsolutePath (folder) && File (folder).isDirectory())
        library.setFolder (File (folder));
}

AudioProcessorEditor* ChopShopProcessor::createEditor()
{
    return new ChopShopEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChopShopProcessor(); }
