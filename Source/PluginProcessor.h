#pragma once

#include "Core/Engine.h"
#include "Core/Library.h"
#include "Core/Project.h"
#include "Core/StretchWorker.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace ids
{
inline constexpr const char* gate = "gate";
inline constexpr const char* nudge = "nudge";
inline constexpr const char* chance = "chance";
inline constexpr const char* tight = "tight";
inline constexpr const char* rndPitch = "rndPitch";
inline constexpr const char* scale = "pitchScale";   // not "scale": that list was shorter and ordered differently
inline constexpr const char* notes = "scaleNotes";
inline constexpr const char* bipolar = "bipolar";
inline constexpr const char* gain = "gain";
inline constexpr const char* play = "play";
inline constexpr const char* bpm = "bpm";
inline constexpr const char* midiOnly = "midiOnly";
}

class ChopShopProcessor : public juce::AudioProcessor
{
public:
    // `settingsDir` holds the library cache and the remembered folder; tests pass a temp directory.
    explicit ChopShopProcessor (juce::File settingsDir = defaultSettingsDir());
    ~ChopShopProcessor() override;

    static juce::File defaultSettingsDir();   // %APPDATA%\Chopcorn, moved over from ChopShop's on the first start
    // Copies `from` to `to` when `to` does not exist yet; true if it did.
    static bool migrateSettings (const juce::File& from, const juce::File& to);

    // juce::AudioProcessor
    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                  { return true; }
    const juce::String getName() const override      { return "Chopcorn"; }
    bool acceptsMidi() const override                { return true; }
    bool producesMidi() const override               { return false; }
    double getTailLengthSeconds() const override     { return 4.0; }
    int getNumPrograms() override                    { return 1; }
    int getCurrentProgram() override                 { return 0; }
    void setCurrentProgram (int) override            {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Message-thread API for the editor
    cs::Macros macros() const;
    // Loads into `slot`; slot < 0 takes the first free one. Returns the slot, or -1 for a file that
    // cannot be read, is too short or is longer than kMaxLoopSeconds.
    int loadLoop (const juce::File&, int slot = -1, bool undoable = true);
    void randomizeAll();
    void randomizeSlices();
    void randomizeSamples();              // every loop gets another library file; the sequence stays; one undo step
    juce::Random& random() noexcept       { return rng; }

    void setLibraryFolder (const juce::File&);
    void previewFile (const juce::File&, bool stretchToTempo);
    void stopFilePreview();

    // Renders `laps` passes plus effect tail to a 32-bit float WAV for dragging into the DAW. It starts
    // at the lap the host (or the internal transport) is on, so it holds what played there.
    juce::File bounceToTempFile (int laps);

    double currentBpm() const noexcept    { return bpmNow.load(); }
    bool isRunning() const noexcept       { return running.load(); }
    bool isHostPlaying() const noexcept   { return hostRunning.load(); }   // the DAW's transport runs
    // Play (the internal transport) is on: the Play parameter, unless the DAW has played since Play
    // was last pressed. Stopping the DAW then does not set the sequence running on its own.
    bool internalPlayOn() const noexcept  { return value (ids::play) > 0.5f && ! hostTookOver.load(); }
    void toggleInternalPlay();            // the Play button and Space

    cs::SharedProject shared;
    cs::Engine engine;
    cs::StretchWorker worker { shared };
    cs::Library library;
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboard;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float value (const char* id) const noexcept;
    void mixFilePreview (juce::AudioBuffer<float>&);

    juce::File settings;
    juce::Random rng;

    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    std::atomic<double> bpmNow { 120.0 };
    std::atomic<double> ppqNow { 0.0 };               // where the song is: the host's play head, or Play's
    std::atomic<bool> running { false }, hostRunning { false };
    std::atomic<bool> hostTookOver { true };          // the DAW has played since Play was last pressed
    std::atomic<bool> lastPlay { false };             // the Play parameter in the last block
    bool prepared = false;

    juce::SpinLock previewLock;           // guards the three below
    cs::SamplePtr previewSample;
    double previewPos = 0.0;
    bool previewOn = false;

    int bounceCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopShopProcessor)
};
