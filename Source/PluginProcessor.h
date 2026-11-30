#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Core/Engine.h"
#include "Core/Model.h"
#include "Core/Render.h"

namespace ids
{
inline const juce::String gain { "gain" }, repitch { "repitch" }, srcBpm { "srcBpm" }, steps { "steps" },
    chance { "chance" }, nudge { "nudge" }, rpitch { "rpitch" }, tighten { "tighten" }, gate { "gate" },
    play { "play" }, intBpm { "intBpm" }, sliceMode { "sliceMode" }, sliceAmt { "sliceAmt" }, sliceSens { "sliceSens" },
    aType { "aType" }, aCut { "aCut" }, aRes { "aRes" }, aDrive { "aDrive" }, aLevel { "aLevel" },
    bTime { "bTime" }, bFb { "bFb" }, bDelay { "bDelay" }, bRev { "bRev" }, bRoom { "bRoom" }, bLevel { "bLevel" };
}

class ChopShopProcessor : public juce::AudioProcessor,
                          private juce::AsyncUpdater,
                          private juce::AudioProcessorValueTreeState::Listener
{
public:
    ChopShopProcessor();
    ~ChopShopProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ChopShop"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor ----
    bool loadFile (const juce::File& f);
    cs::SliceParams currentSliceParams() const;
    cs::EngineParams currentEngineParams() const;
    juce::File bounceToTempFile (int bars);   // offline render of the current pattern; empty File on failure

    juce::AudioProcessorValueTreeState apvts;
    cs::SharedModel model;
    juce::MidiKeyboardState keyState;
    std::atomic<int> uiStep { -1 };
    std::atomic<double> lastBpm { 120.0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float) override;
    void handleAsyncUpdate() override;
    float get (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    cs::Player player;
    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    cs::SliceParams lastSliceParams;
    juce::AudioFormatManager formats;
    int bounceCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopShopProcessor)
};
