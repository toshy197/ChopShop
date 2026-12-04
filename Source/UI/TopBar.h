#pragma once

#include "Theme.h"
#include "../Core/Guide.h"
#include "../Core/Slicer.h"

namespace ui
{
// Drag this onto a DAW track: renders the sequence to a WAV first.
struct DragAudioButton : juce::Component, juce::SettableTooltipClient
{
    Context& ctx;
    int laps = 1;
    bool dragging = false;

    explicit DragAudioButton (Context& c) : ctx (c)
    {
        setTooltip ("Drag onto a track in your DAW: the sequence with its effects as a WAV file. Right-click or the arrow: how many passes.");
    }

    void paint (juce::Graphics& g) override
    {
        const bool usable = ctx.view.loadedCount() > 0;
        rbox (g, getLocalBounds().toFloat(), isMouseOver() && usable ? col::panel.brighter (0.12f) : col::panel);
        drawIconAt (g, icons::drag, iconArea().getCentre(), usable ? col::accent : col::faint);
        drawLabel (g, laps > 1 ? "Drag to DAW " + juce::String::fromUTF8 ("\xc3\x97") + juce::String (laps) : juce::String ("Drag Audio to DAW"),
                   labelArea(), usable ? col::text : col::faint, 10.f, juce::Justification::centredLeft, Weight::medium);
    }
    // the icon centred 16 px from the right; the text from 12 px, ending 6 px before the icon
    juce::Rectangle<float> iconArea() const
    {
        const auto size = iconSize (icons::drag);
        return juce::Rectangle<float> (size.x, size.y).withCentre ({ (float) getWidth() - 16.f, (float) getHeight() * 0.5f });
    }
    juce::Rectangle<int> labelArea() const
    {
        return getLocalBounds().withLeft (12).withRight ((int) std::floor (iconArea().getX()) - 6);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    void showPasses()
    {
        juce::PopupMenu m;
        for (int n : { 1, 2, 4, 8 })
            m.addItem (n, juce::String (n) + (n == 1 ? " pass" : " passes"), true, n == laps);
        const juce::Component::SafePointer<DragAudioButton> self (this);
        m.setLookAndFeel (&getLookAndFeel());   // the theme's colours, not JUCE's default
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [self] (int r)
        {
            if (self != nullptr && r > 0) { self->laps = r; self->repaint(); }
        });
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (! e.mods.isPopupMenu()) return;
        showPasses();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6) return;
        dragging = true;
        const auto file = ctx.proc.bounceToTempFile (laps);
        if (file.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
};

//==============================================================================
// Settings, from the button beside Drag Audio: the interface size in fixed steps, and the colour
// theme. Both are remembered for every project.
// A theme in the list: its palette as a strip of colour, then its name.
struct ThemeChip : Btn
{
    std::vector<juce::Colour> swatch;

    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const auto r = getLocalBounds().toFloat();
        rbox (g, r, on ? col::on : (isMouseOver() ? col::panel.brighter (0.08f) : col::panel), on ? col::accent : col::line);
        const auto strip = juce::Rectangle<float> (10.f, r.getCentreY() - 5.f, 30.f, 10.f);
        if (swatch.size() > 1)
        {
            juce::ColourGradient fill (swatch.front(), strip.getX(), 0.f, swatch.back(), strip.getRight(), 0.f, false);
            for (size_t i = 1; i + 1 < swatch.size(); ++i)
                fill.addColour ((double) i / (double) (swatch.size() - 1), swatch[i]);
            g.setGradientFill (fill);
            g.fillRoundedRectangle (strip, 3.f);
        }
        g.setColour (col::line);
        g.drawRoundedRectangle (strip.expanded (0.5f), 3.5f, 1.f);
        drawLabel (g, label, getLocalBounds().withTrimmedLeft (50).withTrimmedRight (6), on ? col::hot : col::soft, 10.5f);
    }
};

struct SettingsPanel : Popover
{
    static constexpr float kSizes[] { 0.5f, 0.75f, 1.f, 1.25f, 1.5f, 1.75f, 2.f, 2.5f, 3.f };
    static constexpr int kThemesTop = 172;   // the first row of themes
    std::array<Btn, 9> sizes;   // one per entry of kSizes
    juce::OwnedArray<ThemeChip> themeChips;   // one per entry of themes()
    std::function<float()> scale;
    std::function<void (float)> setScale;
    std::function<juce::String()> theme;
    std::function<void (const juce::String&)> chooseTheme;

    // the panel's height for every theme in two columns, and the version line under them
    static int preferredHeight() { return kThemesTop + 34 * (((int) themes().size() + 1) / 2) + 10 + 24; }

    SettingsPanel (std::function<float()> current, std::function<void (float)> apply,
                   std::function<juce::String()> currentTheme, std::function<void (const juce::String&)> applyTheme)
        : Popover ("Settings", false), scale (std::move (current)), setScale (std::move (apply)),
          theme (std::move (currentTheme)), chooseTheme (std::move (applyTheme))
    {
        for (size_t i = 0; i < sizes.size(); ++i)
        {
            auto& b = sizes[i];
            const float s = kSizes[i];
            b.label = juce::String (juce::roundToInt (s * 100.f)) + "%";
            b.look = Btn::Look::chip;
            b.text (10.5f, col::soft);
            b.isOn = [this, s] { return scale && std::abs (scale() - s) < 0.01f; };
            b.onClick = [this, s] { if (setScale) setScale (s); for (auto& o : sizes) o.repaint(); };
            addAndMakeVisible (b);
        }
        for (const auto& t : themes())
        {
            auto* b = themeChips.add (new ThemeChip());
            const auto name = t.name;
            b->label = name;
            b->swatch = t.swatch;
            b->setTooltip ("Colour theme: " + name);
            b->isOn = [this, name] { return theme && theme().equalsIgnoreCase (name); };
            b->onClick = [this, name] { if (chooseTheme) chooseTheme (name); };
            addAndMakeVisible (b);
        }
    }
    void paint (juce::Graphics& g) override
    {
        Popover::paint (g);
        drawLabel (g, "Interface size", { 16, 48, 200, 16 }, col::dim, 10.f);
        g.setColour (col::divider);
        g.fillRect (16, 140, getWidth() - 32, 1);
        drawLabel (g, "Theme", { 16, 148, 200, 16 }, col::dim, 10.f);
        g.setColour (col::divider);
        g.fillRect (16, getHeight() - 34, getWidth() - 32, 1);
        drawLabel (g, versionText(), { 16, getHeight() - 26, 200, 14 }, col::dim, 9.5f);
    }
    void resized() override
    {
        placeClose (14.f, 18, 16);
        for (size_t i = 0; i < sizes.size(); ++i)
            sizes[i].setBounds (16 + 66 * (int) (i % 5), 72 + 34 * (int) (i / 5), 60, 26);
        const int w = (getWidth() - 32 - 8) / 2;
        for (int i = 0; i < themeChips.size(); ++i)
            themeChips[i]->setBounds (16 + (w + 8) * (i % 2), kThemesTop + 34 * (i / 2), w, 28);
    }
};
// The Guide menu: 234 x 413 under the Guide dropdown, as the design.
struct GuidePanel : Popover
{
    Context& ctx;
    std::array<Btn, cs::kGuideTypes> types;
    Drag volume, duck;

    explicit GuidePanel (Context& c) : Popover ("GUIDE DRUM", true), ctx (c)
    {
        for (int i = 0; i < cs::kGuideTypes; ++i)
        {
            auto& b = types[(size_t) i];
            const auto type = cs::guideAt (i);
            b.look = Btn::Look::row;
            b.label = cs::guideName (type);
            b.isOn = [this, type] { return ctx.view.guide.type == type; };
            b.onClick = [this, type] { ctx.edit ([type] (cs::Project& p) { p.guide.type = type; }, false); repaint(); };
            addAndMakeVisible (b);
        }
        volume.style = duck.style = Drag::Style::slider;
        volume.name = "Volume";
        volume.def = 30.f / 36.f;
        volume.get = [this] { return (ctx.view.guide.volumeDb + 30.f) / 36.f; };
        volume.set = [this] (float v, const juce::ModifierKeys&) { ctx.edit ([v] (cs::Project& p) { p.guide.volumeDb = v * 36.f - 30.f; }, false); };
        volume.show = [] (float v) { return juce::String (v * 36.f - 30.f, 1) + " dB"; };
        duck.name = "Duck";
        duck.def = 0.f;
        duck.show = [] (float v) { return juce::String (juce::roundToInt (v * 100.f)) + "%"; };
        duck.get = [this] { return ctx.view.guide.duck; };
        duck.set = [this] (float v, const juce::ModifierKeys&) { ctx.edit ([v] (cs::Project& p) { p.guide.duck = v; }, false); };
        addAndMakeVisible (volume);
        addAndMakeVisible (duck);
    }
    void paint (juce::Graphics& g) override
    {
        Popover::paint (g);
        g.setColour (col::divider);
        g.fillRect (16, 306, getWidth() - 32, 1);
    }
    void resized() override
    {
        placeClose (14.f, 18, 14);
        for (size_t i = 0; i < types.size(); ++i)
            types[i].setBounds (8, 43 + 28 * (int) i, getWidth() - 16, 28);
        volume.setBounds (16, 322, getWidth() - 32, 32);
        duck.setBounds (16, 366, getWidth() - 32, 32);
    }
};

//==============================================================================
// An on / off switch with its label, as "MIDI only" in the design.
struct Switch : Btn
{
    using Btn::Btn;
    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const juce::Rectangle<float> track (3.f, (float) getHeight() * 0.5f - 6.f, 24.f, 12.f);
        g.setColour (on ? col::on : col::raised);
        g.fillRoundedRectangle (track, 6.f);
        if (on) { g.setColour (col::accent.withAlpha (0.6f)); g.drawRoundedRectangle (track.reduced (0.5f), 6.f, 1.f); }
        g.setColour (on ? col::accent : (isMouseOver() ? col::soft : col::dim));
        g.fillEllipse (juce::Rectangle<float> (8.f, 8.f).withCentre ({ on ? track.getRight() - 6.f : track.getX() + 6.f, track.getCentreY() }));
        drawLabel (g, label, getLocalBounds().withTrimmedLeft (34), on ? col::text : col::dim, 10.f);
    }
};

//==============================================================================
struct TopBar : juce::Component
{
    Context& ctx;
    DragAudioButton drag;
    Btn passes, refresh_, library { "Sound Lib", {} }, play, randomize { "Randomize", {} }, samples { "Samples", {} },
        slices { "Slices", {} }, guide;
    Switch midiOnly { "MIDI only", {} };
    Drag pitch, out;
    std::function<void()> openLibrary, openGuide, openSettings;
    int shownBpm = -1;
    bool shownOn = false, shownStop = false;
    float shownGain = -1.f;
    bool shownMidiOnly = false;

    explicit TopBar (Context& c) : ctx (c), drag (c)
    {
        passes.glyph = &icons::chevronDown;
        passes.onClick = [this] { drag.showPasses(); };
        passes.setTooltip ("How many passes Drag Audio renders");
        refresh_.glyph = &icons::refresh;   // the design's icon; it opens the settings
        refresh_.setTooltip ("Settings");

        library.glyph = &icons::music;
        library.look = randomize.look = Btn::Look::flat;
        library.text (13.f).padLeft = 15;   // icon boxes and gaps as in the design file
        library.gap = 8;
        randomize.glyph = &icons::sparkle;
        randomize.glyphAfter = true;
        randomize.text (13.f).padLeft = 32;
        randomize.padRight = 16;
        samples.glyph = slices.glyph = &icons::shuffle;
        samples.glyphScale = slices.glyphScale = 13.f / 15.f;
        samples.text (11.f).padLeft = 8;
        slices.text (11.f).padLeft = 10;
        slices.gap = 11;
        guide.glyph = &icons::chevronDown;
        guide.glyphAfter = true;
        guide.text (11.f).padLeft = 12;
        guide.padRight = 8;
        midiOnly.text (10.f, col::dim);

        library.onClick = [this] { if (openLibrary) openLibrary(); };
        refresh_.onClick = [this] { if (openSettings) openSettings(); };
        play.look = Btn::Look::bare;
        play.onClick = [this] { ctx.proc.toggleInternalPlay(); refresh(); };
        play.isOn = [this] { return ctx.proc.internalPlayOn() || ctx.proc.isRunning(); };
        play.icon = [this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour)
        {
            const auto c = r.getCentre();
            if (play.isOn()) { drawIconAt (g, icons::pause, c, col::text); return; }
            juce::Path tri;
            tri.addTriangle (c.x - 8.f, c.y - 11.f, c.x - 8.f, c.y + 11.f, c.x + 11.f, c.y);
            g.setColour (col::text);
            g.fillPath (tri);
        };
        play.setTooltip ("Play the sequence when the DAW is stopped");
        randomize.onClick = [this] { ctx.proc.randomizeAll(); ctx.sync(); };
        samples.onClick = [this] { ctx.proc.randomizeSamples(); ctx.sync(); };
        slices.onClick = [this] { ctx.proc.randomizeSlices(); ctx.sync(); };
        guide.onClick = [this] { if (openGuide) openGuide(); };
        samples.setTooltip ("Replace every loop with another one from your library");
        midiOnly.isOn = [this] { return ctx.param (ids::midiOnly) > 0.5f; };
        midiOnly.onClick = [this] { ctx.setParam (ids::midiOnly, ctx.param (ids::midiOnly) > 0.5f ? 0.f : 1.f); };
        midiOnly.setTooltip ("Only MIDI notes play: the sequence stays silent when the DAW or Play runs. Drag Audio still renders the sequence.");
        slices.setTooltip ("New slices, same rhythm");
        randomize.setTooltip ("A new pattern with new slices");

        pitch.style = out.style = Drag::Style::dial;
        pitch.glyph = &icons::pitch;
        out.glyph = &icons::out;
        pitch.name = "Pitch";
        pitch.def = 0.5f;
        pitch.pixels = 200.f;
        pitch.steps = 24;
        pitch.get = [this] { return (float) (ctx.view.globalPitch + 12) / 24.f; };
        pitch.begin = [this] { ctx.beginGesture(); };
        pitch.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int st = juce::roundToInt (v * 24.f) - 12;
            if (st != ctx.view.globalPitch) ctx.gestureEdit ([st] (cs::Project& p) { p.globalPitch = st; });
        };
        pitch.show = [] (float v) { const int st = juce::roundToInt (v * 24.f) - 12; return (st > 0 ? "+" : "") + juce::String (st) + " st"; };
        pitch.sub = [this]
        {
            const int key = cs::masterKey (ctx.view);
            const auto st = pitch.show (pitch.get());
            if (key < 0) return st;
            const auto name = cs::keyName (((key + ctx.view.globalPitch) % 12 + 12) % 12, cs::masterKeyIsMajor (ctx.view));
            // "F# Maj +3": the key and the shift fit the dial's 60 px; the tooltip says they are semitones
            return ctx.view.globalPitch == 0 ? name : name + " " + st.upToLastOccurrenceOf (" st", false, false);
        };
        pitch.setTooltip ("Pitch of every loop, in semitones; the key it lands in shows below");
        ctx.attach (out, ids::gain);
        out.name = "Out";
        out.sub = [this] { return out.show (out.get()) + " dB"; };
        out.setTooltip ("Output level");

        for (auto* comp : std::initializer_list<juce::Component*> { &drag, &passes, &refresh_, &library, &play, &randomize,
                                                                    &samples, &slices, &guide, &pitch, &out, &midiOnly })
            addAndMakeVisible (comp);
        tick();
        refresh();
    }

    void refresh()
    {
        play.label = ctx.proc.internalPlayOn() ? "Stop" : "Play";
        guide.label = cs::guideName (ctx.view.guide.type);
        repaint();
        play.repaint();
        pitch.repaint();
    }

    // Tempo, transport and output gain come from the host: repaint what moved.
    void tick()
    {
        const int bpm = juce::roundToInt (ctx.proc.currentBpm());
        if (bpm != shownBpm) { shownBpm = bpm; repaint (bpmArea()); }
        const bool on = play.isOn(), stop = ctx.proc.internalPlayOn();
        if (on != shownOn || stop != shownStop)
        {
            shownOn = on;
            shownStop = stop;
            play.label = stop ? "Stop" : "Play";
            play.repaint();
        }
        if (const float gain = ctx.param (ids::gain); gain != shownGain) { shownGain = gain; out.repaint(); }
        if (const bool m = ctx.param (ids::midiOnly) > 0.5f; m != shownMidiOnly) { shownMidiOnly = m; midiOnly.repaint(); }
    }

    juce::Rectangle<int> bpmArea() const { return { 580, 78, 120, 16 }; }

    void paint (juce::Graphics& g) override
    {
        drawLabel (g, "AUDIO + MIDI SLICER", { 16, 58, 220, 14 }, col::dim, 9.f, juce::Justification::centredLeft, Weight::medium, 0.12f);

        // the transport: one panel, the play button standing out of it with a glow
        rbox (g, { 431.f, -6.f, 418.f, 55.f }, col::panel);
        g.setGradientFill ({ col::accent.withAlpha (0.28f), { 640.f, 30.f }, col::accent.withAlpha (0.f), { 640.f, 100.f }, true });
        g.fillRect (560, 0, 160, 100);
        rbox (g, { 591.f, -6.f, 98.f, 75.f }, col::play, col::accent);

        drawLabel (g, juce::String (shownBpm) + " BPM", bpmArea(), col::accent, 10.f, juce::Justification::centred, Weight::medium);
        drawLabel (g, "Guide", { 1056, 16, 46, 28 }, col::dim, 11.f, juce::Justification::centredRight);
    }

    void resized() override
    {
        drag.setBounds (16, 16, 156, 30);
        passes.setBounds (172, 16, 24, 30);
        refresh_.setBounds (202, 16, 30, 30);
        library.setBounds (431, 0, 160, 49);
        play.setBounds (591, 0, 98, 69);
        randomize.setBounds (689, 0, 160, 49);
        samples.setBounds (472, 49, 105, 26);
        slices.setBounds (703, 49, 105, 26);
        midiOnly.setBounds (714, 80, 96, 16);
        guide.setBounds (1112, 16, 152, 28);
        pitch.setBounds (1154, 52, 60, 66);
        out.setBounds (1215, 52, 60, 66);
    }
};
}