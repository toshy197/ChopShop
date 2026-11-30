#pragma once

#include "EffectsView.h"
#include "KeyboardView.h"
#include "LibraryPanel.h"
#include "LoopPanel.h"
#include "MacroView.h"
#include "Orbs.h"
#include "SequenceView.h"
#include "TopBar.h"

namespace ui
{
enum class Tab { sequence = 0, keyboard, effects };

// Space, stars and the bottom bar, behind everything else. Not cached as an image: frames only
// redraw small regions, and a cached native image is slow to draw into a software context.
struct Backdrop : juce::Component
{
    std::vector<juce::Point<float>> stars;

    Backdrop()
    {
        juce::Random rng (5);
        for (int i = 0; i < 220; ++i)
            stars.push_back ({ rng.nextFloat() * kWidth, rng.nextFloat() * kBarTop });
        setOpaque (true);
        setInterceptsMouseClicks (false, false);
    }
    void paint (juce::Graphics&) override;
};

// The whole interface at its logical 1280 x 760 size.
struct Root : juce::Component, juce::DragAndDropContainer, juce::FileDragAndDropTarget
{
    Context ctx;
    Tab tab = Tab::sequence;
    Backdrop backdrop;
    TopBar top { ctx };
    Orbs orbs { ctx };
    Macros macros { ctx };
    LoopPanel loopPanel { ctx };
    WaveStrip strip { ctx, loopPanel };
    SequenceView sequence { ctx };
    KeyboardView keyboard { ctx };
    EffectsView effects { ctx };
    std::array<Btn, 3> tabs;
    Btn undo { "Undo", {} }, redo { "Redo", {} }, clear { "Clear All", {} };
    std::unique_ptr<Overlay> overlay;

    explicit Root (ChopShopProcessor& p);

    void showOverlay (std::unique_ptr<juce::Component> content, juce::Rectangle<int> where, bool shade);
    void closeOverlay();
    void dismissOverlay();
    void openLibrary (int slot);
    void openGuide();
    void openPresets();
    void openRndClear();
    void openScales();
    void selectLoop (int slot);
    void setTab (Tab);
    void refresh();
    void tick();

    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;
};
}

class ChopShopEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChopShopEditor (ChopShopProcessor&);
    ~ChopShopEditor() override;

    void resized() override;

    ui::LookAndFeel look;
    std::unique_ptr<ui::Root> root;

private:
    void timerCallback() override { root->tick(); }
    juce::TooltipWindow tooltips { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopShopEditor)
};
