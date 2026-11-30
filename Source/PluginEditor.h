#pragma once

#include "PluginProcessor.h"

class WaveformView : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit WaveformView (ChopShopProcessor& p) : proc (p) {}

    void refresh (const cs::Model& m, int playingSlice);
    void paint (juce::Graphics&) override;
    void resized() override { cacheWidth = -1; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    std::function<void (int)> onSelect;
    int selected = 0;

private:
    int sampleToX (int s) const;
    int xToSample (int x) const;
    void rebuildPeaks();

    ChopShopProcessor& proc;
    cs::Model snap;
    std::vector<std::pair<float, float>> peaks;
    int cacheWidth = -1, playing = -1, dragging = -1, auditionNote = -1;
    uint64_t cachedId = 0;
};

class StepStrip : public juce::Component
{
public:
    explicit StepStrip (ChopShopProcessor& p) : proc (p) {}

    void refresh (const cs::Model& m, int numSteps, int playingStep);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> cell (int i) const;
    int cellAt (juce::Point<float>) const;

    ChopShopProcessor& proc;
    cs::Model snap;
    int numSteps = 16, playingStep = -1;
};

class DragHandle : public juce::Component
{
public:
    explicit DragHandle (ChopShopProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    int bars = 2;

private:
    ChopShopProcessor& proc;
    juce::File ready;
};

class ChopShopEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChopShopEditor (ChopShopProcessor&);
    ~ChopShopEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    void timerCallback() override;
    void addKnob (Knob& k, const juce::String& paramId, const juce::String& text);
    void selectSlice (int i);
    void syncSlicePanel();
    void chooseFile();

    ChopShopProcessor& proc;

    WaveformView wave { proc };
    StepStrip strip { proc };
    DragHandle handle { proc };

    juce::TextButton loadButton { "Load" }, rerollButton { "Re-roll" }, originalButton { "Original" },
        splitButton { "Split" };
    juce::ToggleButton playButton { "Play" }, matchButton { "Match tempo" }, gateButton { "MIDI gate" },
        fadeButton { "Fade" };
    juce::ComboBox modeBox, stepsBox, sendBox, aTypeBox, barsBox;
    juce::Label sampleLabel, sliceLabel;
    juce::Slider amountSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight },
        sensSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight },
        bpmSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight },
        srcSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight },
        pitchSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight },
        ratchetSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Label bpmLabel, srcLabel, amountLabel, sensLabel, pitchLabel, ratchetLabel, sendLabel;

    Knob chance, nudge, rpitch, tighten, gain;
    Knob aCut, aRes, aDrive, aLevel;
    Knob bTime, bFb, bDelay, bRev, bRoom, bLevel;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::vector<std::unique_ptr<SA>> sliderAttachments;
    std::vector<std::unique_ptr<BA>> buttonAttachments;
    std::vector<std::unique_ptr<CA>> comboAttachments;

    std::unique_ptr<juce::FileChooser> chooser;
    int selectedSlice = 0, lastVersion = -1, lastNumSteps = 16, rerollSeed = 1;
    bool syncing = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopShopEditor)
};
