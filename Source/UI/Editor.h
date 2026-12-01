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

// Space, stars, the lower panel and the footer, behind everything else. Not cached as an image:
// frames only redraw small regions, and a cached native image is slow to draw into a software context.
struct Backdrop : juce::Component
{
    std::vector<juce::Point<float>> stars;
    int panelTop = kPanelTop;

    Backdrop()
    {
        juce::Random rng (5);
        for (int i = 0; i < 90; ++i)
            stars.push_back ({ rng.nextFloat() * kWidth, rng.nextFloat() * kBarTop });
        setOpaque (true);
        setInterceptsMouseClicks (false, false);
    }
    void paint (juce::Graphics&) override;
};

// The left column of the stage: the loop under the pointer (or the first one), how to use the
// circles, how many loops there are, and a button to add another.
struct LoopInfo : juce::Component
{
    Context& ctx;
    Btn add { "+ Add loop", {} };
    std::function<int()> focused;     // the loop to describe; -1: the first one loaded
    std::function<void()> openLibrary;

    explicit LoopInfo (Context& c) : ctx (c)
    {
        add.text (10.f, col::soft);
        add.onClick = [this] { if (openLibrary) openLibrary(); };
        add.setTooltip ("Load another loop, up to four: from the Sound Lib, or drop a file outside the circles");
        addChildComponent (add);
        setInterceptsMouseClicks (false, true);
    }

    int slot() const
    {
        const int f = focused ? focused() : -1;
        if (f >= 0 && ctx.view.loops[(size_t) f].loaded()) return f;
        for (int i = 0; i < cs::kMaxLoops; ++i)
            if (ctx.view.loops[(size_t) i].loaded()) return i;
        return -1;
    }

    void refresh()
    {
        const int n = ctx.view.loadedCount();
        add.setVisible (n > 0 && n < cs::kMaxLoops);
        repaint();
    }

    void paint (juce::Graphics& g) override;
    void resized() override { add.setBounds (24, 112, 92, 24); }
};

// A footer tab: plain text, raised with an accent line on top when chosen.
struct TabBtn : Btn
{
    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        if (on)
        {
            g.setColour (col::panel);
            g.fillRect (getLocalBounds());
            g.setColour (col::accent);
            g.fillRect (20, 0, getWidth() - 40, 2);
        }
        drawLabel (g, label, getLocalBounds(), on ? col::text : (isMouseOver() ? col::soft : col::dim), 12.f,
                   juce::Justification::centred, on ? Weight::medium : Weight::regular);
    }
};

// The whole interface at its logical 1280 x 760 size.
struct Root : juce::Component, juce::DragAndDropContainer, juce::FileDragAndDropTarget
{
    Context ctx;
    Tab tab = Tab::sequence;
    Backdrop backdrop;
    LoopInfo info { ctx };
    TopBar top { ctx };
    Orbs orbs { ctx };
    Macros macros { ctx };
    LoopPanel loopPanel { ctx };
    WaveStrip strip { ctx, loopPanel };
    SequenceView sequence { ctx };
    KeyboardView keyboard { ctx };
    EffectsView effects { ctx };
    std::array<TabBtn, 3> tabs;
    Btn undo { "Undo", {} }, redo { "Redo", {} }, clear { "Clear All", {} };
    std::unique_ptr<Overlay> overlay;

    int panelTop() const { return tab == Tab::sequence && ctx.selectedLoop < 0 ? kPanelTop : kTallPanelTop; }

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
