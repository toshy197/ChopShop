#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

ChopShopProcessor::ChopShopProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    formats.registerBasicFormats();
    for (auto* id : { "sliceMode", "sliceAmt", "sliceSens" })
        apvts.addParameterListener (id, this);
    lastSliceParams = currentSliceParams();
}

ChopShopProcessor::~ChopShopProcessor()
{
    cancelPendingUpdate();
    for (auto* id : { "sliceMode", "sliceAmt", "sliceSens" })
        apvts.removeParameterListener (id, this);
}

AudioProcessorValueTreeState::ParameterLayout ChopShopProcessor::createLayout()
{
    using F = AudioParameterFloat;
    using C = AudioParameterChoice;
    using B = AudioParameterBool;
    using I = AudioParameterInt;
    auto pid = [] (const String& s) { return ParameterID { s, 1 }; };
    auto pct = [] (float v, int) { return String (roundToInt (v * 100.f)) + " %"; };

    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back (std::make_unique<F> (pid (ids::gain), "Output", NormalisableRange<float> (-24.f, 6.f, 0.1f), 0.f,
                                      AudioParameterFloatAttributes().withLabel ("dB")));
    p.push_back (std::make_unique<B> (pid (ids::play), "Internal Play", false));
    p.push_back (std::make_unique<F> (pid (ids::intBpm), "Internal BPM", NormalisableRange<float> (40.f, 240.f, 0.1f), 120.f));
    p.push_back (std::make_unique<B> (pid (ids::repitch), "Match Host Tempo", false));
    p.push_back (std::make_unique<F> (pid (ids::srcBpm), "Source BPM", NormalisableRange<float> (0.f, 240.f, 0.1f), 0.f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 1.f ? String ("Auto") : String (v, 1); })));
    p.push_back (std::make_unique<C> (pid (ids::steps), "Steps", StringArray { "8", "16", "32", "64" }, 1));
    p.push_back (std::make_unique<F> (pid (ids::chance), "Chance", NormalisableRange<float> (0.f, 1.f), 1.f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (pid (ids::nudge), "Nudge", NormalisableRange<float> (0.f, 1.f), 0.f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (pid (ids::rpitch), "Random Pitch", NormalisableRange<float> (0.f, 1.f), 0.f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (pid (ids::tighten), "Tighten", NormalisableRange<float> (0.f, 1.f), 0.f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<B> (pid (ids::gate), "MIDI Gate", false));

    p.push_back (std::make_unique<C> (pid (ids::sliceMode), "Slice Mode", StringArray { "Transient", "RMS", "Grid", "Count" }, 0));
    p.push_back (std::make_unique<I> (pid (ids::sliceAmt), "Slice Amount", 2, cs::kMaxSlices, 16));
    p.push_back (std::make_unique<F> (pid (ids::sliceSens), "Sensitivity", NormalisableRange<float> (0.f, 1.f), 0.5f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));

    p.push_back (std::make_unique<C> (pid (ids::aType), "A Filter Type", StringArray { "Low-pass", "Band-pass", "High-pass" }, 0));
    p.push_back (std::make_unique<F> (pid (ids::aCut), "A Cutoff", NormalisableRange<float> (20.f, 20000.f, 0.f, 0.25f), 20000.f,
                                      AudioParameterFloatAttributes().withLabel ("Hz")));
    p.push_back (std::make_unique<F> (pid (ids::aRes), "A Resonance", NormalisableRange<float> (0.5f, 10.f, 0.f, 0.5f), 0.7f));
    p.push_back (std::make_unique<F> (pid (ids::aDrive), "A Drive", NormalisableRange<float> (0.f, 1.f), 0.f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (pid (ids::aLevel), "A Level", NormalisableRange<float> (0.f, 1.5f), 1.f));

    p.push_back (std::make_unique<F> (pid (ids::bTime), "B Delay Time", NormalisableRange<float> (10.f, 1000.f, 0.f, 0.5f), 300.f,
                                      AudioParameterFloatAttributes().withLabel ("ms")));
    p.push_back (std::make_unique<F> (pid (ids::bFb), "B Feedback", NormalisableRange<float> (0.f, 0.95f), 0.4f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (pid (ids::bDelay), "B Delay Mix", NormalisableRange<float> (0.f, 1.f), 0.3f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (pid (ids::bRev), "B Reverb Mix", NormalisableRange<float> (0.f, 1.f), 0.3f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (pid (ids::bRoom), "B Room", NormalisableRange<float> (0.f, 1.f), 0.6f,
                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (pid (ids::bLevel), "B Level", NormalisableRange<float> (0.f, 1.5f), 1.f));

    return { p.begin(), p.end() };
}

cs::SliceParams ChopShopProcessor::currentSliceParams() const
{
    cs::SliceParams sp;
    sp.mode = (cs::SliceMode) roundToInt (get (ids::sliceMode));
    sp.amount = roundToInt (get (ids::sliceAmt));
    sp.sensitivity = get (ids::sliceSens);
    return sp;
}

cs::EngineParams ChopShopProcessor::currentEngineParams() const
{
    cs::EngineParams e;
    e.numSteps = 8 << roundToInt (get (ids::steps));
    e.chance = get (ids::chance);
    e.nudge = get (ids::nudge);
    e.randomPitch = get (ids::rpitch);
    e.tighten = get (ids::tighten);
    e.repitchToHost = get (ids::repitch) > 0.5f;
    e.sourceBpm = get (ids::srcBpm);
    e.gate = get (ids::gate) > 0.5f;
    e.gain = Decibels::decibelsToGain (get (ids::gain));
    e.a.type = roundToInt (get (ids::aType));
    e.a.cutoff = get (ids::aCut);
    e.a.res = get (ids::aRes);
    e.a.drive = get (ids::aDrive);
    e.a.level = get (ids::aLevel);
    e.b.timeMs = get (ids::bTime);
    e.b.feedback = get (ids::bFb);
    e.b.delayMix = get (ids::bDelay);
    e.b.reverbMix = get (ids::bRev);
    e.b.room = get (ids::bRoom);
    e.b.level = get (ids::bLevel);
    return e;
}

void ChopShopProcessor::parameterChanged (const String&, float) { triggerAsyncUpdate(); }

void ChopShopProcessor::handleAsyncUpdate()
{
    const auto sp = currentSliceParams();
    if (sp == lastSliceParams) return;   // e.g. a state restore that already carries matching slices
    lastSliceParams = sp;
    model.reslice (sp);
}

bool ChopShopProcessor::loadFile (const File& f)
{
    std::unique_ptr<AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples < 2048 || r->lengthInSamples > (int64) (r->sampleRate * 120.0))
        return false;

    auto s = std::make_shared<cs::Sample>();
    const int n = (int) r->lengthInSamples;
    s->audio.setSize (2, n);
    s->audio.clear();
    r->read (&s->audio, 0, n, 0, true, true);
    if (r->numChannels < 2)
        s->audio.copyFrom (1, 0, s->audio, 0, 0, n);
    s->sampleRate = r->sampleRate;
    s->name = f.getFileNameWithoutExtension();
    s->bpm = cs::estimateBpm (n, r->sampleRate);

    lastSliceParams = currentSliceParams();
    model.setSample (s, lastSliceParams);
    return true;
}

void ChopShopProcessor::prepareToPlay (double sr, int blockSize)
{
    sampleRate = sr;
    player.prepare (sr, blockSize);
    internalPpq = 0.0;
}

bool ChopShopProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void ChopShopProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyState.processNextMidiBuffer (midi, 0, n, true);

    const double internalBpm = get (ids::intBpm);
    cs::Transport t;
    t.bpm = internalBpm;

    bool hostDriven = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition())
                {
                    t.playing = true;
                    t.ppq = *ppq;
                    hostDriven = true;
                }
        }

    if (! hostDriven)
    {
        if (get (ids::play) > 0.5f)
        {
            t.bpm = internalBpm;
            t.playing = true;
            t.ppq = internalPpq;
            internalPpq += n * internalBpm / 60.0 / sampleRate;
        }
        else
            internalPpq = 0.0;
    }
    lastBpm.store (t.bpm);

    const auto params = currentEngineParams();

    ScopedTryLock sl (model.lock);
    if (! sl.isLocked())
    {
        buffer.clear();   // the editor is mid-edit; one silent block beats blocking the audio thread
        return;
    }
    player.process (buffer, midi, model.model, params, t);
    uiStep.store (t.playing ? player.currentStep() : -1);
}

File ChopShopProcessor::bounceToTempFile (int bars)
{
    const auto m = model.snapshot();
    if (m.sample == nullptr) return {};

    const double sr = jmax (8000.0, sampleRate);
    const auto audio = cs::renderPattern (m, currentEngineParams(), sr, lastBpm.load(), bars);
    auto name = m.sample->name.isEmpty() ? String ("loop") : m.sample->name;
    auto f = File::getSpecialLocation (File::tempDirectory)
                 .getChildFile ("ChopShop_" + name + "_" + String (++bounceCounter) + ".wav");
    return cs::writeWav (f, audio, sr) ? f : File();
}

void ChopShopProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("MODEL"), nullptr);
    state.addChild (model.toValueTree(), -1, nullptr);
    MemoryOutputStream mos (dest, false);
    state.writeToStream (mos);
}

void ChopShopProcessor::setStateInformation (const void* data, int size)
{
    auto tree = ValueTree::readFromData (data, (size_t) size);
    if (! tree.isValid()) return;

    cancelPendingUpdate();
    auto m = tree.getChildWithName ("MODEL");
    auto paramsOnly = tree.createCopy();
    paramsOnly.removeChild (paramsOnly.getChildWithName ("MODEL"), nullptr);
    apvts.replaceState (paramsOnly);

    lastSliceParams = currentSliceParams();   // the restored slices already match these
    model.fromValueTree (m);
}

AudioProcessorEditor* ChopShopProcessor::createEditor() { return new ChopShopEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChopShopProcessor(); }
