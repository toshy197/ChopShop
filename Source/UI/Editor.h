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
// circles and how many loops there are.
struct LoopInfo : juce::Component
{
    Context& ctx;
    std::function<int()> focused;     // the loop to describe; -1: the first one loaded

    explicit LoopInfo (Context& c) : ctx (c)
    {
        setInterceptsMouseClicks (false, false);
    }

    int slot() const
    {
        const int f = focused ? focused() : -1;
        if (f >= 0 && ctx.view.loops[(size_t) f].loaded()) return f;
        for (int i = 0; i < cs::kMaxLoops; ++i)
            if (ctx.view.loops[(size_t) i].loaded()) return i;
        return -1;
    }

    void refresh() { repaint(); }
    void paint (juce::Graphics& g) override;
};

// "Add a sample": a 72 px circle left of the circles while fewer than four loops are loaded.
struct AddSample : juce::Component, juce::SettableTooltipClient
{
    std::function<void()> onClick;

    AddSample() { setTooltip ("Load another loop, up to four: from the Sound Lib, or drop a file outside the circles"); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (isMouseOver() ? col::panel.brighter (0.12f) : col::panel);
        g.fillEllipse (r);
        g.setColour (isMouseOver() ? col::line.brighter (0.3f) : col::line);
        g.drawEllipse (r, 1.f);
        const float cx = r.getCentreX(), cy = 26.f;   // the plus, 12 px across
        g.setColour (col::accent);
        g.fillRoundedRectangle (cx - 6.f, cy - 1.f, 12.f, 2.f, 1.f);
        g.fillRoundedRectangle (cx - 1.f, cy - 6.f, 2.f, 12.f, 1.f);
        drawLabel (g, "Add a sample", { 0, 46, getWidth(), 12 }, col::soft, 9.f, juce::Justification::centred);
    }
    bool hitTest (int x, int y) override
    {
        return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= (float) getWidth() * 0.5f;
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onClick && getLocalBounds().contains (e.getPosition())) onClick();
    }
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
    AddSample addSample;
    TopBar top { ctx };
    Orbs orbs { ctx };
    Macros macros { ctx };
    LoopPanel loopPanel { ctx };
    WaveStrip strip { ctx, loopPanel };
    SequenceView sequence { ctx };
    KeyboardView keyboard { ctx };
    EffectsView effects { ctx };
    std::array<TabBtn, 3> tabs;
    Btn undo { "Undo", {} }, redo { "Redo", {} }, clear { "Clear All", {} }, foldStrip;
    std::unique_ptr<Overlay> overlay;
    std::function<float()> scale;           // the interface size and theme, set by the editor
    std::function<void (float)> setScale;
    std::function<juce::String()> theme;
    std::function<void (const juce::String&)> setTheme;

    int panelTop() const { return ctx.selectedLoop < 0 ? kPanelTop : kTallPanelTop; }

    explicit Root (ChopShopProcessor& p);

    void showOverlay (std::unique_ptr<juce::Component> content, juce::Rectangle<int> where, bool shade);
    void closeOverlay();
    void dismissOverlay();
    void openLibrary (int slot);
    void openGuide();
    void openPresets();
    void openRndClear();
    void openScales();
    void openSettings();
    void togglePlay();                // the Play button, or Space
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
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;

    // The interface size, 0.5 to 3, and the colour theme, kept in a settings file for every project.
    // Tests turn the file off.
    float scale() const { return (float) getWidth() / (float) ui::kWidth; }
    void setScale (float s);
    void setTheme (const juce::String& name);   // every open window of the plugin takes it
    static inline bool rememberSettings = true;

    ui::LookAndFeel look;
    std::unique_ptr<ui::Root> root;

private:
    void timerCallback() override;
    void restyle();   // after a theme change
    static juce::PropertiesFile::Options settingsFile();
    static inline juce::Array<ChopShopEditor*> openEditors;
    bool spaceHeld = false;
    juce::TooltipWindow tooltips { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopShopEditor)
};
