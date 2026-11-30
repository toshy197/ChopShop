#include "Editor.h"
#include "../Core/AudioFiles.h"

namespace ui
{
Root::Root (ChopShopProcessor& p) : ctx (p)
{
    for (auto* comp : std::initializer_list<juce::Component*> { &orbs, &top, &sequence, &keyboard, &effects, &strip,
                                                                &macros, &loopPanel, &undo, &redo, &clear })
        addAndMakeVisible (comp);

    const char* names[] { "Sequence", "Keyboard", "Effects" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = tabs[(size_t) i];
        b.label = names[i];
        b.isOn = [this, i] { return ctx.selectedLoop < 0 && (int) tab == i; };
        b.onClick = [this, i] { setTab ((Tab) i); };
        addAndMakeVisible (b);
    }
    undo.isEnabledNow = [this] { return ctx.proc.shared.canUndo(); };
    redo.isEnabledNow = [this] { return ctx.proc.shared.canRedo(); };
    undo.onClick = [this] { ctx.proc.shared.undo(); ctx.sync(); };
    redo.onClick = [this] { ctx.proc.shared.redo(); ctx.sync(); };
    clear.onClick = [this]
    {
        ctx.selectedLoop = ctx.selectedCell = -1;
        ctx.proc.shared.clearAll();
        ctx.sync();
    };

    top.openLibrary = [this] { openLibrary (-1); };
    top.openGuide = [this] { openGuide(); };
    orbs.openLibrary = [this] { openLibrary (-1); };
    orbs.selectLoop = [this] (int slot) { selectLoop (slot); };
    orbs.replaceLoop = [this] (int slot) { openLibrary (slot); };
    loopPanel.closed = [this] { selectLoop (-1); };
    loopPanel.chooseReplacement = [this] (int slot) { openLibrary (slot); };
    sequence.openPresets = [this] { openPresets(); };
    sequence.openRndClear = [this] { openRndClear(); };
    macros.openOptions = [this] { openScales(); };

    juce::Random rng (5);
    for (int i = 0; i < 220; ++i)
        stars.push_back ({ rng.nextFloat() * kWidth, rng.nextFloat() * kBarTop });

    setSize (kWidth, kHeight);
    ctx.changed = [this] { refresh(); };
    ctx.sync();
}

void Root::showOverlay (std::unique_ptr<juce::Component> content, juce::Rectangle<int> where, bool shade)
{
    closeOverlay();
    overlay = std::make_unique<Overlay> (std::move (content), where, shade);
    const juce::Component::SafePointer<Root> self (this);
    overlay->close = [self] { if (self != nullptr) self->dismissOverlay(); };
    addAndMakeVisible (*overlay);
    overlay->setBounds (getLocalBounds());
}

void Root::closeOverlay() { overlay.reset(); }

// For use from the overlay's own callbacks: hide now, delete once the callback has returned.
void Root::dismissOverlay()
{
    if (overlay == nullptr) return;
    overlay->setVisible (false);
    const juce::Component::SafePointer<Root> self (this);
    const juce::Component::SafePointer<juce::Component> which (overlay.get());
    juce::MessageManager::callAsync ([self, which]
    {
        if (self != nullptr && which != nullptr && self->overlay.get() == which.getComponent())
            self->closeOverlay();
    });
}

void Root::openLibrary (int slot)
{
    if (slot < 0 && ctx.view.loadedCount() >= cs::kMaxLoops) return;
    auto panel = std::make_unique<LibraryPanel> (ctx, slot);
    const juce::Component::SafePointer<Root> self (this);
    panel->done = [self] { if (self != nullptr) self->dismissOverlay(); };
    showOverlay (std::move (panel), { 190, 90, 900, 580 }, true);
}

void Root::openGuide()
{
    showOverlay (std::make_unique<GuidePanel> (ctx), { kWidth - 206, 46, 190, 288 }, false);
}

void Root::openPresets()
{
    auto panel = std::make_unique<PresetPanel> (ctx);
    const juce::Component::SafePointer<Root> self (this);
    panel->done = [self] { if (self != nullptr) self->dismissOverlay(); };
    showOverlay (std::move (panel), { 8, kPanelTop - 340, 620, 344 }, false);
}

void Root::openRndClear()
{
    showOverlay (std::make_unique<RndClearPanel> (ctx, sequence.fadeIn, sequence.fadeOut),
                 { kWidth - 296, kPanelTop - 246, 288, 250 }, false);
}

void Root::openScales()
{
    auto panel = std::make_unique<ScalePanel> (ctx);
    const juce::Component::SafePointer<Root> self (this);
    panel->done = [self] { if (self != nullptr) self->dismissOverlay(); };
    showOverlay (std::move (panel), { kWidth - 348, kPanelTop - 336, 336, 244 }, false);
}

void Root::selectLoop (int slot)
{
    ctx.selectedLoop = slot >= 0 && ctx.view.loops[(size_t) slot].loaded() ? slot : -1;
    refresh();
    resized();
}

void Root::setTab (Tab t)
{
    tab = t;
    ctx.selectedLoop = -1;
    refresh();
    resized();
}

void Root::refresh()
{
    const bool editing = ctx.selectedLoop >= 0;
    loopPanel.setVisible (editing);
    strip.setVisible (editing);
    sequence.setVisible (! editing && tab == Tab::sequence);
    keyboard.setVisible (! editing && tab == Tab::keyboard);
    effects.setVisible (! editing && tab == Tab::effects);
    macros.setVisible (! editing && tab == Tab::sequence);

    // on the sequence tab the macro knobs sit bottom right, so the circles keep clear of them
    auto orbArea = juce::Rectangle<int> (180, 96, 920, kPanelTop - 100);
    if (editing) orbArea = { 0, 100, 830, kPanelTop - 104 };
    else if (tab == Tab::sequence)
        orbArea = ctx.view.loadedCount() >= 3 ? juce::Rectangle<int> (20, 96, 904, kPanelTop - 100)
                                              : juce::Rectangle<int> (340, 96, 600, kPanelTop - 100);
    if (orbs.getBounds() != orbArea) orbs.setBounds (orbArea);

    top.refresh();
    orbs.refresh();
    if (editing) { loopPanel.refresh(); strip.repaint(); }
    if (sequence.isVisible()) sequence.refresh();
    if (keyboard.isVisible()) keyboard.repaint();
    if (effects.isVisible()) effects.refresh();
    macros.repaint();
    for (auto& t : tabs) t.repaint();
    undo.repaint();
    redo.repaint();
    if (overlay != nullptr) { overlay->content->repaint(); for (auto* c : overlay->content->getChildren()) c->repaint(); }
    repaint();
}

void Root::tick()
{
    if (ctx.seenVersion != ctx.proc.shared.version.load()
        && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        ctx.sync();
    if (overlay != nullptr)
        if (auto* lib = dynamic_cast<LibraryPanel*> (overlay->content.get()))
            lib->poll();

    top.refresh();
    orbs.repaint();
    if (sequence.isVisible()) sequence.grid.repaint();
    if (keyboard.isVisible()) keyboard.repaint();
    if (macros.isVisible()) macros.repaint();
}

void Root::paint (juce::Graphics& g)
{
    g.fillAll (col::space);
    g.setGradientFill ({ juce::Colour (0xff1a0b3a), { kWidth * 0.5f, 270.f }, col::space, { 80.f, 270.f }, true });
    g.fillRect (0, 0, kWidth, kPanelTop);
    g.setColour (col::accent.withAlpha (0.35f));
    for (size_t i = 0; i < stars.size(); ++i)
        g.fillRect (stars[i].x, stars[i].y, i % 11 == 0 ? 2.f : 1.f, i % 11 == 0 ? 2.f : 1.f);

    g.setColour (col::panel);
    g.fillRect (0, kBarTop, kWidth, kHeight - kBarTop);
    drawText (g, "C H O P S H O P", { 0, kBarTop, kWidth, kHeight - kBarTop }, col::text, 18.f, juce::Justification::centred, true);
}

void Root::resized()
{
    top.setBounds (0, 0, kWidth, 116);
    top.setInterceptsMouseClicks (false, true);   // the circles behind its empty parts stay clickable
    loopPanel.setBounds (838, 122, 434, kPanelTop - 126);
    const juce::Rectangle<int> lower (0, kPanelTop, kWidth, kBarTop - kPanelTop);
    strip.setBounds (lower);
    sequence.setBounds (lower);
    keyboard.setBounds (lower);
    effects.setBounds (lower);
    macros.setBounds (kWidth - 350, kPanelTop - 92, 340, 90);

    for (int i = 0; i < 3; ++i)
        tabs[(size_t) i].setBounds (12 + i * 102, kBarTop + 6, 98, 26);
    clear.setBounds (kWidth - 108, kBarTop + 6, 80, 26);   // clear of the resize corner
    redo.setBounds (kWidth - 172, kBarTop + 6, 58, 26);
    undo.setBounds (kWidth - 234, kBarTop + 6, 58, 26);
    if (sequence.isVisible()) sequence.refresh();
    if (effects.isVisible()) effects.refresh();
}

bool Root::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (cs::isAudioFile (juce::File (f))) return true;
    return false;
}

void Root::filesDropped (const juce::StringArray& files, int x, int y)
{
    // onto a circle replaces that loop; anywhere else fills the free slots
    const auto inOrbs = juce::Point<int> (x, y) - orbs.getPosition();
    int slot = orbs.orbAt (inOrbs.toFloat());
    for (auto& path : files)
    {
        const juce::File f (path);
        if (! cs::isAudioFile (f)) continue;
        ctx.proc.loadLoop (f, slot);
        slot = -1;
    }
    closeOverlay();
    ctx.sync();
    resized();
}
}

//==============================================================================
ChopShopEditor::ChopShopEditor (ChopShopProcessor& p) : AudioProcessorEditor (p)
{
    setLookAndFeel (&look);
    root = std::make_unique<ui::Root> (p);
    addAndMakeVisible (*root);
    setResizable (true, true);
    setResizeLimits (ui::kWidth * 3 / 5, ui::kHeight * 3 / 5, ui::kWidth * 2, ui::kHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) ui::kWidth / ui::kHeight);
    setSize (ui::kWidth, ui::kHeight);
    startTimerHz (30);
}

ChopShopEditor::~ChopShopEditor()
{
    stopTimer();
    root.reset();
    setLookAndFeel (nullptr);
}

void ChopShopEditor::resized()
{
    if (root != nullptr)
        root->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) ui::kWidth));
}
