#include "Editor.h"
#include "../Core/AudioFiles.h"
#include "../Core/Hash.h"

namespace ui
{
Root::Root (ChopShopProcessor& p) : ctx (p)
{
    for (auto* comp : std::initializer_list<juce::Component*> { &backdrop, &info, &orbs, &top, &sequence, &keyboard, &effects, &strip,
                                                                &macros, &loopPanel, &undo, &redo, &clear })
        addAndMakeVisible (comp);
    addChildComponent (addSample);
    addChildComponent (foldStrip);
    foldStrip.glyph = &icons::chevronUp;
    foldStrip.glyphScale = 10.f / iconSize (icons::chevronUp).x;
    foldStrip.setTooltip ("Close the loop settings");
    foldStrip.onClick = [this] { selectLoop (-1); };
    addSample.onClick = [this] { openLibrary (-1); };
    undo.label = redo.label = {};
    undo.glyph = &icons::undo;
    redo.glyph = &icons::redo;
    undo.look = redo.look = Btn::Look::flat;
    undo.setTooltip ("Undo");
    redo.setTooltip ("Redo");
    clear.text (11.f);
    info.focused = [this] { return orbs.hoverSlot; };
    orbs.hoverChanged = [this] { info.repaint(); };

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
    top.openSettings = [this] { openSettings(); };
    orbs.openLibrary = [this] { openLibrary (-1); };
    orbs.selectLoop = [this] (int slot) { selectLoop (slot); };
    orbs.replaceLoop = [this] (int slot) { openLibrary (slot); };
    loopPanel.closed = [this] { selectLoop (-1); };
    loopPanel.layoutChanged = [this] { resized(); };
    loopPanel.chooseReplacement = [this] (int slot) { openLibrary (slot); };
    sequence.openPresets = [this] { openPresets(); };
    sequence.openRndClear = [this] { openRndClear(); };
    macros.openOptions = [this] { openScales(); };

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
    showOverlay (std::move (panel), { 130, 103, 1020, 552 }, true);
}

void Root::openGuide()
{
    showOverlay (std::make_unique<GuidePanel> (ctx), { 1030, 51, 234, 413 }, false);
}

void Root::openPresets()
{
    showOverlay (std::make_unique<PresetPanel> (ctx), { 16, 98, 416, 414 }, false);
}

void Root::openRndClear()
{
    showOverlay (std::make_unique<RndClearPanel> (ctx, sequence.fadeIn, sequence.fadeOut),
                 { 930, 160, 334, 350 }, false);
}

void Root::openScales()
{
    showOverlay (std::make_unique<ScalePanel> (ctx), { 888, 180, 376, 311 }, false);
}

void Root::openSettings()
{
    showOverlay (std::make_unique<SettingsPanel> (scale, setScale, theme, setTheme), { 16, 54, 360, SettingsPanel::preferredHeight() }, false);
}

void Root::togglePlay()
{
    ctx.proc.toggleInternalPlay();
    top.refresh();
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
    foldStrip.setVisible (editing);
    sequence.setVisible (! editing && tab == Tab::sequence);
    keyboard.setVisible (! editing && tab == Tab::keyboard);
    effects.setVisible (! editing && tab == Tab::effects);
    macros.setVisible (! editing);   // on every tab, as the design
    info.setVisible (! editing);

    // between the loop column on the left and the macro knobs on the right; left of the loop panel
    const int top_ = panelTop();
    // editing: the one circle at the size of the main screen, left of the loop panel
    orbs.layoutHeight = editing ? (float) (kPanelTop - kStageTop) : 0.f;
    const auto orbArea = editing ? juce::Rectangle<int> (0, kStageTop, 790, top_ - kStageTop)
                                 : juce::Rectangle<int> (290, kStageTop, 700, top_ - kStageTop);
    if (orbs.getBounds() != orbArea) orbs.setBounds (orbArea);
    // 290 wide: the hint at its foot, in Departure Mono, needs 255 px (1.7.1); Add a sample starts at 304
    if (info.getBounds() != juce::Rectangle<int> (0, 120, 290, top_ - 120)) info.setBounds (0, 120, 290, top_ - 120);
    backdrop.panelTop = top_;

    top.refresh();
    orbs.refresh();
    info.refresh();

    // "Add a sample" sits 43 px left of the first circle, a little below its centre (as the design)
    const int loaded = ctx.view.loadedCount();
    addSample.setVisible (! editing && loaded > 0 && loaded < cs::kMaxLoops);
    if (addSample.isVisible())
    {
        juce::Rectangle<float> first;   // the leftmost circle, in window pixels
        for (int i = 0; i < cs::kMaxLoops; ++i)
            if (ctx.view.loops[(size_t) i].loaded())
            {
                const auto r = orbs.orbBounds (i) + orbs.getPosition().toFloat();
                if (first.isEmpty() || r.getX() < first.getX()) first = r;
            }
        // the circle's centre; the label hangs under it
        const juce::Point<int> centre { juce::roundToInt (first.getX()) - 43 - AddSample::kCircle / 2, juce::roundToInt (first.getCentreY()) + 6 };
        const auto b = juce::Rectangle<int> (AddSample::kCircle, AddSample::kFullHeight).withPosition (centre - juce::Point<int> (AddSample::kCircle / 2, AddSample::kCircle / 2));
        if (addSample.getBounds() != b) addSample.setBounds (b);
    }
    if (editing) { loopPanel.refresh(); strip.refresh(); }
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

    // only what the audio thread or the host changed since the last frame
    top.tick();
    orbs.tick();
    if (sequence.isVisible()) sequence.tick();
    if (loopPanel.isVisible()) loopPanel.tick();
    if (keyboard.isVisible()) keyboard.tick();
    if (macros.isVisible()) macros.tick();
}

void Backdrop::paintHalftone (juce::Graphics& g, const Theme& theme, juce::Rectangle<float> area)
{
    if (theme.dots.empty()) return;
    constexpr float pitch = 7.f, fadeEdge = 48.f;
    struct Blob { juce::Point<float> at; float twoSigmaSquared, weight; juce::Colour colour; };
    const auto seed = (uint64_t) (uint32_t) theme.name.hashCode();
    std::array<Blob, 5> blobs;
    for (int k = 0; k < (int) blobs.size(); ++k)
    {
        const float sigma = area.getHeight() * (0.18f + 0.25f * cs::hashUnit (k, 3, 0, seed));
        blobs[(size_t) k] = { { area.getX() + area.getWidth() * (0.12f + 0.8f * cs::hashUnit (k, 1, 0, seed)),
                                area.getY() + area.getHeight() * (0.10f + 0.8f * cs::hashUnit (k, 2, 0, seed)) },
                              2.f * sigma * sigma, 0.6f + 0.4f * cs::hashUnit (k, 4, 0, seed),
                              theme.dots[(size_t) k % theme.dots.size()] };
    }
    for (float y = area.getY() + pitch * 0.5f; y < area.getBottom(); y += pitch)
    {
        const float edge = juce::jmin (y - area.getY(), area.getBottom() - y) / fadeEdge;
        const float fade = edge >= 1.f ? 1.f : edge * edge * (3.f - 2.f * edge);   // smoothstep
        for (float x = area.getX() + pitch * 0.5f; x < area.getRight(); x += pitch)
        {
            float sum = 0.f, red = 0.f, green = 0.f, blue = 0.f;
            for (const auto& b : blobs)
            {
                const float w = b.weight * std::exp (-b.at.getDistanceSquaredFrom ({ x, y }) / b.twoSigmaSquared);
                sum += w;
                red += w * b.colour.getFloatRed();
                green += w * b.colour.getFloatGreen();
                blue += w * b.colour.getFloatBlue();
            }
            // below 0.15 no dot, full size from 1: dense blobs, open space between them
            const float radius = pitch * 0.5f * std::sqrt (juce::jlimit (0.f, 1.f, (sum - 0.15f) / 0.85f) * fade);
            if (radius < 0.35f || sum <= 0.f) continue;
            g.setColour (juce::Colour::fromFloatRGBA (red / sum, green / sum, blue / sum, theme.dotAlpha));
            g.fillEllipse (x - radius, y - radius, radius * 2.f, radius * 2.f);
        }
    }
}

void Backdrop::paint (juce::Graphics& g)
{
    g.fillAll (col::space);
    if (activeTheme.dots.empty())
    {
        halftone = {};   // a theme without dots holds no picture
        halftoneTheme = {};
        g.setColour (col::star);
        for (size_t i = 0; i < stars.size(); ++i)
            g.fillRect (stars[i].x, stars[i].y, i % 7 == 0 ? 2.f : 1.f, i % 7 == 0 ? 2.f : 1.f);
    }
    else
    {
        const auto area = juce::Rectangle<float> (0.f, 0.f, (float) kWidth, (float) panelTop);
        const float scale = juce::jlimit (0.25f, 3.f, std::round (g.getInternalContext().getPhysicalPixelScaleFactor() * 100.f) / 100.f);
        if (halftone.isNull() || halftoneTheme != activeTheme.name || halftoneTop != panelTop || halftoneScale != scale)
        {
            halftone = juce::Image (juce::Image::ARGB, juce::roundToInt (area.getWidth() * scale), juce::roundToInt (area.getHeight() * scale), true);
            juce::Graphics field (halftone);
            field.addTransform (juce::AffineTransform::scale (scale));
            paintHalftone (field, activeTheme, area);
            halftoneTheme = activeTheme.name;
            halftoneTop = panelTop;
            halftoneScale = scale;
            ++halftoneBuilds;
        }
        g.drawImage (halftone, area);
    }

    g.setColour (col::lower);
    g.fillRect (0, panelTop, kWidth, kBarTop - panelTop);
    g.setColour (col::line);
    g.fillRect (0, panelTop, kWidth, 1);

    g.setColour (col::footer);
    g.fillRect (0, kBarTop, kWidth, kHeight - kBarTop);
    g.setColour (col::line);
    g.fillRect (0, kBarTop, kWidth, 1);
    drawIcon (g, icons::logo, { 16.f, 730.f, 26.f, 14.f }, col::accent);
    drawPixelText (g, "CHOPCORN", { 516.f, (float) kBarTop + 22.f }, 3.f, col::text);   // 162 x 21, where the 22 pt wordmark was
}

void LoopInfo::paint (juce::Graphics& g)
{
    const int s = slot();
    const int n = ctx.view.loadedCount();
    if (s >= 0)
    {
        const auto& l = ctx.view.loops[(size_t) s];
        static const char* modes[] { "Transient", "RMS", "Fixed", "Grid", "One Shot" };
        const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
        drawLabel (g, "LOOP 0" + juce::String (s + 1), { 24, 12, 200, 14 }, col::accent, 10.f, juce::Justification::centredLeft, Weight::semibold, 0.12f);
        drawLabel (g, l.name, { 24, 30, getWidth() - 30, 28 }, col::text, 19.f, juce::Justification::centredLeft, Weight::semibold);
        drawLabel (g, juce::String (juce::roundToInt (l.tempo)) + " BPM  /  " + cs::keyName (l.key, l.keyMajor), { 24, 62, 220, 16 },
                   col::dim, 11.f);
        g.setColour (sliceColour (s, 0.f));
        g.fillEllipse (24.f, 91.f, 6.f, 6.f);
        drawLabel (g, juce::String ((int) l.starts.size()) + " slices" + dot + modes[juce::jlimit (0, 4, (int) l.slicing.mode)],
                   { 38, 86, 200, 16 }, col::dim, 10.f);
        drawLabel (g, "Drag a slice to the sequence or keyboard", { 24, getHeight() - 55, 262, 14 }, col::dim, 10.f);
    }
    drawLabel (g, "0" + juce::String (n) + " / 0" + juce::String (cs::kMaxLoops) + " LOOPS", { 24, getHeight() - 33, 200, 12 },
               col::faint, 9.f, juce::Justification::centredLeft, Weight::medium, 0.02f);
}

void Root::resized()
{
    const int panel = panelTop();
    backdrop.setBounds (getLocalBounds());
    backdrop.panelTop = panel;
    top.setBounds (0, 0, kWidth, 116);
    top.setInterceptsMouseClicks (false, true);   // the circles behind its empty parts stay clickable
    loopPanel.setBounds (650, 113, 510, loopPanel.preferredHeight());
    foldStrip.setBounds (620, kTallPanelTop - 9, 40, 17);
    const juce::Rectangle<int> lower (0, panel, kWidth, kBarTop - panel);
    strip.setBounds (lower);
    sequence.setBounds (lower);
    keyboard.setBounds (lower);
    effects.setBounds (lower);
    macros.setBounds (982, 396, 290, 124);

    // footer, as the design
    tabs[0].setBounds (59, kBarTop, 106, kHeight - kBarTop);
    tabs[1].setBounds (165, kBarTop, 104, kHeight - kBarTop);
    tabs[2].setBounds (269, kBarTop, 88, kHeight - kBarTop);
    undo.setBounds (1086, kBarTop + 9, 32, 28);
    redo.setBounds (1123, kBarTop + 9, 32, 28);
    clear.setBounds (1174, kBarTop + 9, 90, 28);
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
    float s = 1.f;
    if (rememberSettings)
    {
        juce::PropertiesFile settings (settingsFile());
        s = juce::jlimit (0.5f, 3.f, (float) settings.getDoubleValue ("scale", 1.0));
        ui::setTheme (settings.getValue ("theme", ui::kDefaultTheme));
    }
    look.apply();
    setLookAndFeel (&look);
    openEditors.add (this);
    root = std::make_unique<ui::Root> (p);
    addAndMakeVisible (*root);
    setResizable (true, true);
    setResizeLimits (ui::kWidth / 2, ui::kHeight / 2, ui::kWidth * 3, ui::kHeight * 3);
    getConstrainer()->setFixedAspectRatio ((double) ui::kWidth / ui::kHeight);
    setSize (juce::roundToInt (ui::kWidth * s), juce::roundToInt (ui::kHeight * s));
    root->scale = [this] { return scale(); };
    root->setScale = [this] (float v) { setScale (v); };
    root->theme = [] { return ui::activeTheme.name; };
    root->setTheme = [this] (const juce::String& name) { setTheme (name); };

    // Space plays and stops from the plugin window. The editor takes the keyboard focus when clicked.
    setWantsKeyboardFocus (true);
    startTimerHz (30);
}

juce::PropertiesFile::Options ChopShopEditor::settingsFile()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Chopcorn";
    o.filenameSuffix = ".settings";
    o.folderName = "Chopcorn";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}

void ChopShopEditor::setScale (float s)
{
    s = juce::jlimit (0.5f, 3.f, s);
    setSize (juce::roundToInt (ui::kWidth * s), juce::roundToInt (ui::kHeight * s));
    if (! rememberSettings) return;
    juce::PropertiesFile settings (settingsFile());
    settings.setValue ("scale", (double) s);
    settings.saveIfNeeded();
}

void ChopShopEditor::setTheme (const juce::String& name)
{
    ui::setTheme (name);
    for (auto* e : openEditors) e->restyle();
    if (! rememberSettings) return;
    juce::PropertiesFile settings (settingsFile());
    settings.setValue ("theme", ui::activeTheme.name);
    settings.saveIfNeeded();
}

// The theme's colours into JUCE's widgets, then every component hears of it (the strip's start box
// takes its colours again) and repaints.
void ChopShopEditor::restyle()
{
    look.apply();
    sendLookAndFeelChange();
    repaint();
}

void ChopShopEditor::timerCallback()
{
    root->tick();
    // "The DAW took over, Play goes off" is the processor's rule (internalPlayOn), window open or not.
}

// Space starts and stops the sequence while the DAW is stopped. While the DAW plays, the key is
// left alone: JUCE passes keys nobody used on to the host window, so the DAW's own Space works.
bool ChopShopEditor::keyPressed (const juce::KeyPress& k)
{
    if (k != juce::KeyPress::spaceKey || root->ctx.proc.isHostPlaying()) return false;
    root->togglePlay();
    return true;
}

// Windows sends Space as key-down, character and key-up; claiming the key-down and key-up as well
// keeps the host from getting them too while the plugin handles Space.
bool ChopShopEditor::keyStateChanged (bool isKeyDown)
{
    const bool spaceDown = juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::spaceKey);
    if (isKeyDown && spaceDown && ! root->ctx.proc.isHostPlaying()) { spaceHeld = true; return true; }
    if (! isKeyDown && spaceHeld && ! spaceDown) { spaceHeld = false; return true; }
    return false;
}

ChopShopEditor::~ChopShopEditor()
{
    openEditors.removeFirstMatchingValue (this);
    stopTimer();
    root.reset();
    setLookAndFeel (nullptr);
}

void ChopShopEditor::resized()
{
    if (root != nullptr)
        root->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) ui::kWidth));
}
