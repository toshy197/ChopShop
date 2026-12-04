#pragma once

// Loop settings and slicing (the panel beside the loop's circle), plus the slice strip below.
#include "Theme.h"
#include "../Core/Slicer.h"

namespace ui
{
constexpr const char* kModeNames[] { "Transient", "RMS", "Fixed", "Grid", "One Shot" };

// A slicing mode as the design's tile: its icon over its name; lit when chosen.
struct ModeTile : Btn
{
    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const auto r = getLocalBounds().toFloat();
        if (on) rbox (g, r, col::on, col::accent, 6.f);
        else if (isMouseOver()) rbox (g, r, col::panel.brighter (0.08f), juce::Colours::transparentBlack, 6.f);
        if (glyph != nullptr) drawIconAt (g, *glyph, { r.getCentreX(), 17.f }, col::accent, glyphScale);
        drawLabel (g, label, { 0, 32, getWidth(), 14 }, on ? col::text : col::soft, 9.5f, juce::Justification::centred);
    }
};

// The loop's waveform in the loop settings' header, with its slices as gaps. A click folds the slice
// settings away or opens them, as in the original.
struct LoopWave : juce::Component, juce::SettableTooltipClient
{
    Context& ctx;
    std::function<void()> onClick;

    explicit LoopWave (Context& c) : ctx (c) {}

    void paint (juce::Graphics& g) override
    {
        if (ctx.selectedLoop < 0) return;
        const auto& l = ctx.view.loops[(size_t) ctx.selectedLoop];
        if (! l.loaded()) return;
        const auto r = getLocalBounds().toFloat();
        const int len = l.source->length();
        g.setColour (col::tag);
        drawWave (g, *l.source, 0, len, r);
        if (len <= 0) return;
        g.setColour (col::panel);
        for (int s : l.starts)
            if (s > 0)
                g.fillRect (r.getX() + (float) s / (float) len * r.getWidth() - 0.75f, r.getY(), 1.5f, r.getHeight());
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }
};

// Loop settings: the panel beside the loop's circle (docs/ui-layout.md, Loop settings). The slicing
// controls edit `pending` until Apply Slicing; the slice settings part folds away.
struct LoopPanel : juce::Component
{
    Context& ctx;
    cs::SliceSettings pending;       // not applied until "Apply Slicing"
    int pendingCount = 0, pendingFor = -1;
    uint64_t pendingId = 0;
    std::vector<int> appliedStarts;
    bool collapsed = false;
    int detectedKey = -1;            // what key detection says about the shown loop
    bool detectedMajor = false;
    uint64_t detectedFor = 0;

    Btn replace, solo { "S", {} }, mute { "M", {} }, remove, close, play, half, twice,
        clearRange { "Clear", {} }, apply { "Apply Slicing", {} }, autoKey { "Auto", {} }, keyRoot, keyScale, minGap, fold;
    Toggle stretch, drum;
    LoopWave wave { ctx };
    std::array<ModeTile, 5> modes;
    Drag pitch, gain, tempo, sensitivity, count, gridBpm, gridDiv, from, to, declick;
    std::function<void (int)> chooseReplacement;
    std::function<void()> closed, layoutChanged;

    explicit LoopPanel (Context& c) : ctx (c)
    {
        auto iconButton = [] (Btn& b, const icons::Icon& icon, float size, const char* tip)
        {
            b.glyph = &icon;
            b.look = Btn::Look::bare;
            b.glyphScale = size / iconSize (icon).x;
            b.setTooltip (tip);
        };
        iconButton (replace, icons::swap, 16.f, "Replace this loop, keeping the sequence and the effects");
        iconButton (remove, icons::trash, 15.f, "Remove this loop");
        iconButton (close, icons::close, 13.f, "Close");
        iconButton (fold, icons::chevronUp, 11.f, "Fold the slice settings away");
        play.glyph = &icons::play;
        play.glyphScale = 11.f / iconSize (icons::play).x;
        play.setTooltip ("Play the loop; click again to stop");
        for (auto* b : { &solo, &mute, &half, &twice, &clearRange, &autoKey, &keyRoot, &keyScale, &minGap })
            b->text (10.5f, col::text);
        apply.text (11.f, col::text);
        half.label = juce::String::fromUTF8 ("\xc3\xb7") + "2";
        twice.label = juce::String::fromUTF8 ("\xc3\x97") + "2";

        replace.onClick = [this] { if (chooseReplacement) chooseReplacement (ctx.selectedLoop); };
        solo.isOn = [this] { return loop().solo; };
        solo.onClick = [this] { editLoop ([] (cs::Loop& l) { l.solo = ! l.solo; }); };
        mute.isOn = [this] { return loop().mute; };
        mute.onClick = [this] { editLoop ([] (cs::Loop& l) { l.mute = ! l.mute; }); };
        remove.onClick = [this] { ctx.proc.shared.removeLoop (ctx.selectedLoop); ctx.sync(); if (closed) closed(); };
        close.onClick = [this] { if (closed) closed(); };
        // a second click stops the loop instead of starting it again
        play.onClick = [this]
        {
            auto& player = ctx.proc.engine.player;
            if (player.previewingLoop() == ctx.selectedLoop && ctx.selectedLoop >= 0) player.stopPreview();
            else player.preview ({ ctx.selectedLoop, -1 });
        };
        half.onClick = [this] { editLoop ([] (cs::Loop& l) { l.tempo = juce::jmax (20.0, l.tempo * 0.5); }); };
        twice.onClick = [this] { editLoop ([] (cs::Loop& l) { l.tempo = juce::jmin (400.0, l.tempo * 2.0); }); };
        half.setTooltip ("Halve the tempo: the loop counts as twice as long in beats");
        twice.setTooltip ("Double the tempo: the loop counts as half as long in beats");
        stretch.isOn = [this] { return loop().stretch; };
        stretch.onClick = [this] { editLoop ([] (cs::Loop& l) { l.stretch = ! l.stretch; }); };
        stretch.setTooltip ("Timestretch: the loop follows the project tempo without changing pitch");
        drum.isOn = [this] { return loop().drum; };
        drum.onClick = [this] { editLoop ([] (cs::Loop& l) { l.drum = ! l.drum; }); };
        drum.setTooltip ("Drum: each hit rings on to the end of its slice, keeping its whole tail, instead of stopping "
                         "with its cell; the next hit still cuts it. Works with every slicing mode, no Apply needed.");
        clearRange.onClick = [this] { pending.rangeStart = pending.rangeEnd = 0.0; recount(); };
        apply.isOn = [] { return true; };
        apply.onClick = [this] { ctx.proc.shared.reslice (ctx.selectedLoop, pending); ctx.sync(); };
        fold.onClick = [this] { setCollapsed (! collapsed); };
        wave.onClick = [this] { setCollapsed (! collapsed); };
        wave.setTooltip ("Hide the slice settings");

        keyRoot.onClick = [this] { chooseRootMenu(); };
        keyScale.onClick = [this] { chooseScaleMenu(); };
        keyRoot.setTooltip ("Key of this loop. The other loops are pitched to match the first one.");
        autoKey.isOn = [this] { return loop().key == detectedKey && (detectedKey < 0 || loop().keyMajor == detectedMajor); };
        autoKey.onClick = [this]
        {
            if (! loop().loaded()) return;
            const int key = detectedKey;
            const bool major = detectedMajor;
            editLoop ([key, major] (cs::Loop& l) { l.key = key; l.keyMajor = major; });
            showKey();
        };
        autoKey.setTooltip ("Use the detected key");

        static const icons::Icon* modeIcons[] { &icons::modeTransient, &icons::modeRms, &icons::modeFixed, &icons::modeGrid, &icons::modeOneShot };
        for (int i = 0; i < 5; ++i)
        {
            auto& m = modes[(size_t) i];
            m.label = kModeNames[i];
            m.glyph = modeIcons[i];
            m.glyphScale = 19.f / juce::jmax (iconSize (*m.glyph).x, iconSize (*m.glyph).y);
            m.isOn = [this, i] { return (int) pending.mode == i; };
            m.onClick = [this, i] { pending.mode = (cs::SliceMode) i; recount(); resized(); };
        }

        loopValue (pitch, -24, 24, 1.0, [] (const cs::Loop& l) { return (double) l.pitch; },
                   [] (cs::Loop& l, double v) { l.pitch = juce::roundToInt (v); }, 0.0);
        pitch.show = [] (float v) { const int s = juce::roundToInt (-24.f + v * 48.f); return (s >= 0 ? "+" : "") + juce::String (s) + " st"; };
        loopValue (gain, -24, 12, 0.5, [] (const cs::Loop& l) { return (double) l.gainDb; },
                   [] (cs::Loop& l, double v) { l.gainDb = (float) v; }, 0.0);
        gain.show = [] (float v) { const double d = std::round ((-24.0 + v * 36.0) * 2.0) / 2.0; return (d >= 0 ? "+" : "") + number (d) + " dB"; };
        loopValue (tempo, 40, 240, 0.1, [] (const cs::Loop& l) { return l.tempo; },
                   [] (cs::Loop& l, double v) { l.tempo = v; }, 120.0);
        tempo.show = [] (float v) { return number (std::round ((40.0 + v * 200.0) * 10.0) / 10.0) + " bpm"; };
        tempo.pixels = 600.f;

        sensitivity.style = count.style = Drag::Style::bar;
        sensitivity.boxFill = count.boxFill = &col::lane;
        sensitivity.get = [this] { return pending.sensitivity; };
        sensitivity.set = [this] (float v, const juce::ModifierKeys&) { pending.sensitivity = v; recount(); };
        pendingValue (count, 1, cs::kMaxSlices, 1.0, [this] { return (double) pending.fixedCount; },
                      [this] (double v) { pending.fixedCount = juce::roundToInt (v); }, "", 16.0);
        for (auto* bar : { &sensitivity, &count }) bar->show = [] (float) { return juce::String(); };
        pendingValue (gridBpm, 40, 240, 0.1, [this] { return pending.gridBpm > 0 ? pending.gridBpm : loop().tempo; },
                      [this] (double v) { pending.gridBpm = v; }, " bpm", 120.0);
        gridBpm.pixels = 600.f;

        gridDiv.get = [this] { return (float) divIndex() / 3.f; };
        gridDiv.set = [this] (float v, const juce::ModifierKeys&) { pending.gridDiv = 4 << juce::roundToInt (v * 3.f); recount(); };
        gridDiv.show = [] (float v) { return "1/" + juce::String (4 << juce::roundToInt (v * 3.f)); };
        gridDiv.def = 1.f / 3.f;
        gridDiv.pixels = 90.f;
        gridDiv.steps = 3;
        minGap.onClick = [this] { chooseMinGapMenu(); };
        minGap.setTooltip ("Shortest slice Transient makes");

        auto seconds = [this] (Drag& d, bool isStart)
        {
            d.pixels = 400.f;
            d.def = isStart ? 0.f : 1.f;
            d.get = [this, isStart]
            {
                const double len = length();
                return (float) ((isStart ? pending.rangeStart : (pending.rangeEnd > 0 ? pending.rangeEnd : len)) / len);
            };
            d.set = [this, isStart] (float v, const juce::ModifierKeys&)
            {
                const double len = length(), t = v * len;
                const double end = pending.rangeEnd > 0 ? pending.rangeEnd : len;
                if (isStart) pending.rangeStart = juce::jlimit (0.0, juce::jmax (0.0, end - 0.05), t);
                else pending.rangeEnd = juce::jlimit (juce::jmin (len, pending.rangeStart + 0.05), len, t);
                recount();
            };
            d.show = [this] (float v) { return juce::String (v * length(), 2).paddedLeft ('0', 5) + " s"; };
        };
        seconds (from, true);
        seconds (to, false);
        from.setTooltip ("Where slicing starts; drag, or move the handle under the waveform");
        to.setTooltip ("Where slicing ends");
        pendingValue (declick, 0, 30, 0.5, [this] { return (double) pending.declickMs; },
                      [this] (double v) { pending.declickMs = (float) v; }, " ms", 3.0);
        declick.show = [] (float v) { return number (std::round (v * 60.0) / 2.0) + " ms"; };
        for (auto* d : { &pitch, &gain, &tempo, &gridBpm, &gridDiv, &from, &to, &declick })
        {
            d->points = 10.5f;
            d->boxFill = &col::lane;
        }

        for (auto* comp : std::initializer_list<juce::Component*> { &wave, &replace, &solo, &mute, &remove, &close, &play, &half, &twice,
                 &stretch, &drum, &clearRange, &apply, &pitch, &gain, &tempo, &sensitivity, &minGap, &count, &gridBpm, &gridDiv,
                 &from, &to, &declick, &keyRoot, &keyScale, &autoKey, &fold })
            addAndMakeVisible (comp);
        for (auto& m : modes) addAndMakeVisible (m);
    }

    // 3, 3.5, 130, 129.5: no ".0"
    static juce::String number (double v) { return std::abs (v - std::round (v)) < 1.0e-6 ? juce::String (juce::roundToInt (v)) : juce::String (v, 1); }

    const cs::Loop& loop() const
    {
        static const cs::Loop none;
        return ctx.selectedLoop >= 0 ? ctx.view.loops[(size_t) ctx.selectedLoop] : none;
    }
    double length() const
    {
        return loop().source != nullptr ? loop().source->length() / loop().source->sampleRate : 1.0;
    }
    int divIndex() const { return pending.gridDiv >= 32 ? 3 : pending.gridDiv >= 16 ? 2 : pending.gridDiv >= 8 ? 1 : 0; }
    int preferredHeight() const { return collapsed ? 226 : 448; }

    void setCollapsed (bool c)
    {
        collapsed = c;
        fold.glyph = c ? &icons::chevronDown : &icons::chevronUp;
        fold.setTooltip (c ? "Show the slice settings" : "Fold the slice settings away");
        wave.setTooltip (c ? "Show the slice settings" : "Hide the slice settings");
        if (layoutChanged) layoutChanged();
        resized();
        repaint();
    }

    // Keys are named by their root; `key` is stored as the minor tonic, so C Maj and A Min match.
    void setKey (int root, bool major)
    {
        const int key = root < 0 ? -1 : major ? (root + 9) % 12 : root;
        if (loop().loaded() && (key != loop().key || major != loop().keyMajor))
            editLoop ([key, major] (cs::Loop& l) { l.key = key; l.keyMajor = major; });
        showKey();
    }
    int shownRoot() const { const auto& l = loop(); return l.key < 0 ? -1 : (l.key + (l.keyMajor ? 3 : 0)) % 12; }
    static juce::String rootName (int root)
    {
        static const char* notes[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return root < 0 ? juce::String ("-") : juce::String (notes[root]);
    }
    void showKey()
    {
        keyRoot.label = rootName (shownRoot());
        keyScale.label = loop().keyMajor ? "Major" : "Minor";
        keyRoot.repaint();
        keyScale.repaint();
        autoKey.repaint();
        repaint();
    }

    template <typename Fn>
    void menu (Btn& target, juce::PopupMenu m, Fn chosen)
    {
        const juce::Component::SafePointer<LoopPanel> self (this);
        m.setLookAndFeel (&getLookAndFeel());   // the theme's colours, not JUCE's default
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target), [self, chosen] (int r)
        {
            if (self != nullptr && r > 0) chosen (*self, r);
        });
    }
    void chooseRootMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, "Unknown", true, shownRoot() < 0);
        for (int i = 0; i < 12; ++i) m.addItem (i + 2, rootName (i), true, shownRoot() == i);
        menu (keyRoot, m, [] (LoopPanel& p, int r) { p.setKey (r - 2, p.loop().keyMajor); });
    }
    void chooseScaleMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, "Minor", true, ! loop().keyMajor);
        m.addItem (2, "Major", true, loop().keyMajor);
        menu (keyScale, m, [] (LoopPanel& p, int r) { p.setKey (juce::jmax (0, p.shownRoot()), r == 2); });
    }
    static juce::String gapName (int g) { static const char* names[] { "Off", "1/32", "1/16", "1/8", "1/4" }; return names[juce::jlimit (0, 4, g)]; }
    void chooseMinGapMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < 5; ++i) m.addItem (i + 1, gapName (i), true, pending.minGap == i);
        menu (minGap, m, [] (LoopPanel& p, int r) { p.pending.minGap = r - 1; p.recount(); });
    }

    void editLoop (const std::function<void (cs::Loop&)>& fn)
    {
        const int slot = ctx.selectedLoop;
        if (slot >= 0) ctx.edit ([&] (cs::Project& p) { fn (p.loops[(size_t) slot]); });
        repaint();
    }

    template <typename Get, typename Set>
    void loopValue (Drag& d, double lo, double hi, double step, Get get, Set set, double def)
    {
        d.def = (float) ((def - lo) / (hi - lo));
        d.steps = juce::roundToInt ((hi - lo) / step);
        d.get = [this, lo, hi, get] { return (float) ((get (loop()) - lo) / (hi - lo)); };
        d.begin = [this] { ctx.beginGesture(); };
        d.set = [this, lo, hi, step, set, get] (float v, const juce::ModifierKeys&)
        {
            const double value = std::round ((lo + v * (hi - lo)) / step) * step;
            const int slot = ctx.selectedLoop;
            if (slot >= 0 && std::abs (value - get (loop())) > step * 0.5)
                ctx.gestureEdit ([&] (cs::Project& p) { set (p.loops[(size_t) slot], value); });
        };
    }

    template <typename Get, typename Set>
    void pendingValue (Drag& d, double lo, double hi, double step, Get get, Set set, const char* unit, double def)
    {
        d.def = (float) ((def - lo) / (hi - lo));
        d.steps = juce::roundToInt ((hi - lo) / step);
        d.get = [lo, hi, get] { return (float) ((get() - lo) / (hi - lo)); };
        d.set = [this, lo, hi, step, set] (float v, const juce::ModifierKeys&)
        {
            set (std::round ((lo + v * (hi - lo)) / step) * step);
            recount();
        };
        d.show = [lo, hi, step, unit] (float v) { return number (std::round ((lo + v * (hi - lo)) / step) * step) + unit; };
    }

    void recount()
    {
        const auto& l = loop();
        if (l.loaded())
            pendingCount = (int) cs::detectSlices (l.source->audio, l.source->sampleRate, pending, l.tempo).starts.size();
        minGap.label = gapName (pending.minGap);
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }

    // Play shows pause while the loop is heard, and stops it when clicked
    bool shownPlaying = false;
    void tick()
    {
        const bool on = ctx.selectedLoop >= 0 && ctx.proc.engine.player.previewingLoop() == ctx.selectedLoop;
        if (on == shownPlaying) return;
        shownPlaying = on;
        play.glyph = on ? &icons::pause : &icons::play;
        play.glyphScale = (on ? 10.f : 11.f) / iconSize (*play.glyph).x;
        play.repaint();
    }
    // Reload the pending settings when a different loop (or a newly sliced one) is shown.
    void refresh()
    {
        const auto& l = loop();
        if (! l.loaded()) return;
        if (detectedFor != l.id)
        {
            detectedFor = l.id;
            detectedKey = cs::detectKey (l.source->audio, l.source->sampleRate, &detectedMajor);
        }
        if (pendingFor != ctx.selectedLoop || pendingId != l.id || appliedStarts != l.starts)
        {
            pendingFor = ctx.selectedLoop;
            pendingId = l.id;
            appliedStarts = l.starts;
            pending = l.slicing;
            pendingCount = (int) l.starts.size();
            minGap.label = gapName (pending.minGap);
            resized();
        }
        showKey();
        for (auto* child : getChildren()) child->repaint();
    }

    void resized() override
    {
        replace.setBounds (333, 13, 24, 24);
        solo.setBounds (365, 12, 24, 26);
        mute.setBounds (392, 12, 24, 26);
        remove.setBounds (426, 13, 24, 24);
        close.setBounds (472, 13, 24, 24);
        play.setBounds (16, 48, 32, 32);
        wave.setBounds (59, 52, 435, 25);

        pitch.setBounds (16, 109, 78, 26);
        gain.setBounds (104, 109, 78, 26);
        tempo.setBounds (192, 109, 99, 26);
        half.setBounds (298, 109, 29, 26);
        twice.setBounds (331, 109, 29, 26);
        stretch.setBounds (429, 114, 30, 16);
        keyRoot.setBounds (62, 148, 68, 26);
        keyScale.setBounds (138, 148, 94, 26);
        autoKey.setBounds (240, 148, 58, 26);
        fold.setBounds (6, 186, 20, 20);

        for (int i = 0; i < 5; ++i) modes[(size_t) i].setBounds (16 + 79 * i, 225, 73, 52);
        drum.setBounds (444, 235, 30, 16);

        const auto mode = pending.mode;
        const bool open = ! collapsed;
        for (auto& m : modes) m.setVisible (open);
        drum.setVisible (open);
        sensitivity.setVisible (open && (mode == cs::SliceMode::Transient || mode == cs::SliceMode::Rms));
        minGap.setVisible (open && mode == cs::SliceMode::Transient);
        count.setVisible (open && mode == cs::SliceMode::Fixed);
        gridBpm.setVisible (open && mode == cs::SliceMode::Grid);
        gridDiv.setVisible (open && mode == cs::SliceMode::Grid);
        for (auto* c : std::initializer_list<juce::Component*> { &from, &to, &clearRange, &declick, &apply })
            c->setVisible (open);

        sensitivity.setBounds (130, 294, 260, 20);
        count.setBounds (130, 294, 260, 20);
        gridBpm.setBounds (130, 291, 104, 26);
        gridDiv.setBounds (242, 291, 78, 26);
        minGap.setBounds (130, 323, 104, 26);
        from.setBounds (130, 355, 104, 26);
        to.setBounds (273, 355, 104, 26);
        clearRange.setBounds (402, 355, 92, 26);
        declick.setBounds (130, 387, 104, 26);
        apply.setBounds (16, 420, 478, 26);
    }

    void paint (juce::Graphics& g) override
    {
        rbox (g, getLocalBounds().toFloat(), col::panel, col::edge, 8.f);
        const auto& l = loop();
        if (! l.loaded()) return;
        const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");

        // header: name, then tempo and key (and how far it is pitched to match)
        const auto nameFont = pt (13.f, Weight::semibold);
        const int nameW = juce::jmin (220, (int) std::ceil (juce::GlyphArrangement::getStringWidth (nameFont, l.name)));
        drawLabel (g, l.name, { 16, 15, nameW + 2, 20 }, col::text, 13.f, juce::Justification::centredLeft, Weight::semibold);
        juce::String info = juce::String (juce::roundToInt (l.tempo)) + " BPM" + dot + cs::keyName (l.key, l.keyMajor);
        const float semis = cs::totalSemitones (ctx.view, ctx.selectedLoop);
        if (semis != 0.f) info << dot << (semis > 0 ? "+" : "") << juce::roundToInt (semis) << " st";
        drawLabel (g, info, { 16 + nameW + 12, 17, 300 - nameW, 16 }, col::dim, 10.f);

        const std::pair<const char*, int> labels[] { { "Pitch", 16 }, { "Gain", 104 }, { "Tempo", 192 } };
        for (auto& [text, x] : labels)
            drawLabel (g, text, { x, 92, 80, 14 }, col::dim, 9.5f);
        drawLabel (g, "Timestretch", { 390, 92, 108, 14 }, col::dim, 9.5f, juce::Justification::centred);
        drawLabel (g, "Key", { 16, 148, 40, 26 }, col::dim, 10.5f);
        const bool detected = autoKey.isOn();
        drawLabel (g, detected ? juce::String ("Detected key") : "Detected: " + cs::keyName (detectedKey, detectedMajor),
                   { 314, 148, 180, 26 }, col::dim, 10.f);

        g.setColour (col::line);
        g.fillRect (0, 184, getWidth(), 1);
        drawLabel (g, "Slice Settings", { 35, 188, 200, 20 }, col::text, 12.f, juce::Justification::centredLeft, Weight::semibold);
        drawLabel (g, juce::String (kModeNames[(int) pending.mode]) + dot + juce::String (pendingCount) + " Slices",
                   { 250, 190, 180, 16 }, col::dim, 10.f, juce::Justification::centredRight);
        if (collapsed) return;

        g.setColour (col::line);
        g.fillRect (417, 228, 1, 46);
        drawLabel (g, "Drum", { 429, 258, 60, 14 }, col::dim, 9.5f, juce::Justification::centred);

        const auto mode = pending.mode;
        auto row = [&] (const juce::String& text, int y) { drawLabel (g, text, { 16, y, 110, 26 }, col::text, 10.5f); };
        auto field = [&] (juce::Rectangle<int> r, const juce::String& text, juce::Colour c)
        {
            rbox (g, r.toFloat(), col::lane, col::line, 4.f);
            drawLabel (g, text, r, c, 10.5f, juce::Justification::centred);
        };
        auto note = [&] (const juce::String& text, int y) { drawLabel (g, text, { 16, y, 470, 26 }, col::dim, 10.f); };
        switch (mode)
        {
            case cs::SliceMode::Transient:
                row ("Sensitivity", 291);
                field ({ 402, 291, 92, 26 }, juce::String (pendingCount) + " Slices", col::text);
                row ("Min Gap", 323);
                break;
            case cs::SliceMode::Rms:
                row ("Sensitivity", 291);
                field ({ 402, 291, 92, 26 }, juce::String (pendingCount) + " Slices", col::text);
                note ("Level-based slice detection", 323);
                break;
            case cs::SliceMode::Fixed:
                row ("Slices", 291);
                field ({ 402, 291, 92, 26 }, juce::String (pending.fixedCount), col::text);
                note ("Equal-length slices", 323);
                break;
            case cs::SliceMode::Grid:
                row ("Grid", 291);
                drawLabel (g, juce::String (pendingCount) + " Slices", { 402, 291, 92, 26 }, col::dim, 10.5f, juce::Justification::centred);
                note ("Tempo-synced slice boundaries", 323);
                break;
            case cs::SliceMode::OneShot:
                note ("One continuous slice across the selected range.", 291);
                break;
        }
        row ("Range", 355);
        row ("De-click", 387);
        // the arrow between the range's ends
        g.setColour (col::dim);
        g.drawArrow ({ 245.f, 368.f, 262.f, 368.f }, 1.f, 6.f, 6.f);
    }

    // the chevrons of the menus
    void paintOverChildren (juce::Graphics& g) override
    {
        for (auto* b : { &keyRoot, &keyScale, &minGap })
            if (b->isVisible())
                drawIconAt (g, icons::chevronDown, { (float) b->getRight() - 14.f, (float) b->getBounds().getCentreY() + 0.5f }, col::soft,
                            9.f / iconSize (icons::chevronDown).x);
    }
};

//==============================================================================
// The loop's waveform with its slices, under the loop settings. Click plays and selects a slice,
// whose start can then be typed in or its marker removed with Delete; drag a marker to move it.
// Double-click adds or removes a marker. The end handles set the range (applied with Apply Slicing).
struct WaveStrip : juce::Component
{
    Context& ctx;
    LoopPanel& panel;
    int dragging = 0;                // 1 = range start, 2 = range end, 3 = the view bar, 4 = a marker
    int selected = -1;               // selected slice
    int movingMarker = -1, movingTo = 0;
    uint64_t shownId = 0;            // the audio the selection belongs to
    juce::TextEditor startBox;
    double viewStart = 0.0, viewEnd = 1.0;   // the part of the loop shown, as fractions of its length

    // the start box's colours from the theme; again when the theme changes
    void colourStartBox()
    {
        startBox.setColour (juce::TextEditor::backgroundColourId, col::lane);
        startBox.setColour (juce::TextEditor::outlineColourId, col::line);
        startBox.setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
        startBox.setColour (juce::TextEditor::textColourId, col::text);
        startBox.applyColourToAllText (col::text);
    }
    void lookAndFeelChanged() override { colourStartBox(); }
    WaveStrip (Context& c, LoopPanel& p) : ctx (c), panel (p)
    {
        setWantsKeyboardFocus (true);
        startBox.setJustification (juce::Justification::centred);
        startBox.setFont (pt (10.5f));
        colourStartBox();
        startBox.setTooltip ("Where the selected slice starts, in seconds (or type ms). Enter applies.");
        startBox.onReturnKey = [this] { applyStart(); };
        startBox.onEscapeKey = [this] { showStart(); };
        startBox.onFocusLost = [this] { showStart(); };
        addChildComponent (startBox);
    }

    void refresh()
    {
        const auto& l = panel.loop();
        if (l.id != shownId) { shownId = l.id; selected = -1; viewStart = 0.0; viewEnd = 1.0; }   // another loop, or new audio
        showStart();
        repaint();
    }

    void select (int slice)
    {
        selected = slice;
        showStart();
        repaint();
    }

    void showStart()
    {
        const auto& l = panel.loop();
        if (! l.loaded() || selected >= (int) l.starts.size()) selected = -1;
        startBox.setVisible (selected >= 0);
        if (selected >= 0)
            startBox.setText (juce::String (l.starts[(size_t) selected] / l.source->sampleRate, 3), juce::dontSendNotification);
    }

    void applyStart()
    {
        const auto& l = panel.loop();
        if (selected < 0 || ! l.loaded()) return;
        const auto text = startBox.getText().trim().toLowerCase().replaceCharacter (',', '.');
        const double seconds = text.retainCharacters ("0123456789.").getDoubleValue() * (text.endsWith ("ms") ? 0.001 : 1.0);
        ctx.proc.shared.moveMarker (ctx.selectedLoop, selected, juce::roundToInt (seconds * l.source->sampleRate));
        ctx.sync();
        showStart();
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.getKeyCode() != juce::KeyPress::deleteKey && k.getKeyCode() != juce::KeyPress::backspaceKey) return false;
        if (selected >= 1)          // the first slice starts the range: it has no marker to remove
        {
            const int index = selected;
            ctx.proc.shared.removeMarker (ctx.selectedLoop, index);
            ctx.sync();
            select (index - 1);
        }
        return true;
    }

    void resized() override { startBox.setBounds (1023, 7, 78, 26); }

    juce::Rectangle<float> area() const        { return { 16.f, 41.f, (float) getWidth() - 32.f, 63.f }; }
    juce::Rectangle<float> overviewBar() const { return { 16.f, 110.f, (float) getWidth() - 32.f, 3.f }; }
    double lengthInSamples() const { return (double) juce::jmax (1, panel.loop().source->length()); }

    float xOf (int sample) const
    {
        const auto a = area();
        return a.getX() + a.getWidth() * (float) ((sample / lengthInSamples() - viewStart) / (viewEnd - viewStart));
    }
    int sampleAt (float x) const
    {
        const auto a = area();
        const double f = viewStart + (viewEnd - viewStart) * juce::jlimit (0.0, 1.0, (double) ((x - a.getX()) / a.getWidth()));
        return juce::roundToInt (f * lengthInSamples());
    }

    // Wheel: zoom around the pointer. Shift-wheel or sideways: scroll. The bar underneath shows the
    // part in view and can be dragged.
    void setView (double start, double span)
    {
        span = juce::jlimit (juce::jmin (1.0, 2048.0 / lengthInSamples()), 1.0, span);
        viewStart = juce::jlimit (0.0, 1.0 - span, start);
        viewEnd = viewStart + span;
        repaint();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! panel.loop().loaded()) return;
        const double span = viewEnd - viewStart;
        if (w.deltaX != 0.f || e.mods.isShiftDown())
        {
            const float delta = w.deltaX != 0.f ? w.deltaX : w.deltaY;
            setView (viewStart - (double) delta * span * 0.5, span);
        }
        else if (w.deltaY != 0.f)
        {
            const auto a = area();
            const double at = viewStart + span * juce::jlimit (0.0, 1.0, (double) ((e.position.x - a.getX()) / a.getWidth()));
            const double next = span * (w.deltaY > 0.f ? 0.8 : 1.25);
            setView (at - (at - viewStart) / span * next, next);
        }
    }
    void showAround (float x)
    {
        const auto b = overviewBar();
        const double span = viewEnd - viewStart;
        setView ((double) ((x - b.getX()) / b.getWidth()) - span * 0.5, span);
    }
    int sliceAt (float x) const
    {
        const auto& l = panel.loop();
        const int s = sampleAt (x);
        if (s >= l.end) return -1;
        for (int i = (int) l.starts.size() - 1; i >= 0; --i)
            if (s >= l.starts[(size_t) i]) return i;
        return -1;
    }
    // A marker within 3 px of x; the first slice has none.
    int markerAt (float x) const
    {
        const auto& l = panel.loop();
        for (int i = 1; i < (int) l.starts.size(); ++i)
            if (std::abs (xOf (l.starts[(size_t) i]) - x) <= 3.f) return i;
        return -1;
    }
    float rangeX (bool start) const
    {
        const auto& l = panel.loop();
        const double sr = l.source->sampleRate;
        return xOf (start ? juce::roundToInt (panel.pending.rangeStart * sr)
                          : panel.pending.rangeEnd > 0 ? juce::roundToInt (panel.pending.rangeEnd * sr) : l.source->length());
    }
    // The range handles: 23 x 22 boxes inside each end.
    juce::Rectangle<float> handle (bool start) const
    {
        const float x = rangeX (start);
        return { start ? x : x - 23.f, area().getCentreY() - 11.f, 23.f, 22.f };
    }

    int startOf (int i) const
    {
        const auto& l = panel.loop();
        return i == movingMarker ? movingTo : l.starts[(size_t) i];
    }

    void paint (juce::Graphics& g) override
    {
        const auto& l = panel.loop();
        if (! l.loaded()) return;
        const auto a = area();
        const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
        const int n = (int) l.starts.size();
        drawLabel (g, l.name + dot + juce::String (n) + " Slices" + dot + juce::String (panel.length(), 2) + " s", { 16, 10, 600, 20 },
                   col::text, 11.5f, juce::Justification::centredLeft, Weight::semibold);
        if (selected >= 0)
        {
            drawLabel (g, "Slice " + juce::String (selected + 1) + " starts at", { 815, 10, 200, 20 }, col::dim, 10.5f,
                       juce::Justification::centredRight);
            drawLabel (g, "s", { 1110, 10, 20, 20 }, col::dim, 10.5f);
        }

        // the view bar and the hints under it
        const auto b = overviewBar();
        g.setColour (col::track);
        g.fillRoundedRectangle (b, 1.5f);
        g.setColour (viewEnd - viewStart < 1.0 ? col::accent : col::thumb);
        g.fillRoundedRectangle (b.getX() + b.getWidth() * (float) viewStart, b.getY(), juce::jmax (4.f, b.getWidth() * (float) (viewEnd - viewStart)),
                                b.getHeight(), 1.5f);
        drawLabel (g, juce::String::fromUTF8 ("Wheel: zoom \xc2\xb7 Shift + wheel: scroll \xc2\xb7 drag markers to adjust slices \xc2\xb7 double-click adds or removes one"),
                   { 16, 117, 760, 14 }, col::faint, 9.f);
        const double seconds = panel.length();
        drawLabel (g, viewEnd - viewStart >= 1.0 ? juce::String ("Full loop")
                                                 : juce::String (viewStart * seconds, 2) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + juce::String (viewEnd * seconds, 2) + " s",
                   { 900, 117, 200, 14 }, col::faint, 9.f, juce::Justification::centredRight);

        rbox (g, a, col::lane, col::line, 3.f);
        juce::Graphics::ScopedSaveState clipped (g);
        g.reduceClipRegion (a.toNearestInt());
        for (int i = 0; i < n; ++i)
        {
            const int from = startOf (i), to = i + 1 < n ? startOf (i + 1) : l.end;
            if (xOf (to) < a.getX() || xOf (from) > a.getRight()) continue;
            g.setColour (sliceColour (ctx.selectedLoop, (float) i / (float) n));
            drawWave (g, *l.source, from, to, { xOf (from), a.getY() + 5.f, xOf (to) - xOf (from), a.getHeight() - 10.f });
        }
        for (int i = 1; i < n; ++i)
        {
            const float x = xOf (startOf (i));
            if (x < a.getX() || x > a.getRight()) continue;
            g.setColour (i == movingMarker ? col::accent : col::grid);
            g.fillRect (x, a.getY() + 1.f, i == movingMarker ? 1.5f : 1.f, a.getHeight() - 2.f);
        }
        if (selected >= 0 && selected < n)
        {
            const int from = startOf (selected), to = selected + 1 < n ? startOf (selected + 1) : l.end;
            const juce::Rectangle<float> r (xOf (from), a.getY(), juce::jmax (2.f, xOf (to) - xOf (from)), a.getHeight());
            g.setColour (col::accent.withAlpha (0.14f));
            g.fillRect (r);
            g.setColour (col::accent);
            g.drawRect (r, 1.f);
        }
        for (bool start : { true, false })
        {
            g.setColour (col::warn);
            g.fillRect (rangeX (start) - 0.5f, a.getY(), 1.f, a.getHeight());
            const auto h = handle (start);
            rbox (g, h, col::grip, col::warn, 4.f);
            drawLabel (g, juce::String::fromUTF8 ("\xe2\x80\xb9\xe2\x80\xba"), h.toNearestInt(), col::warn, 9.f, juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = 0;
        if (! panel.loop().loaded()) return;
        if (overviewBar().expanded (0.f, 4.f).contains (e.position))
        {
            dragging = 3;
            showAround (e.position.x);
            return;
        }
        if (handle (true).expanded (2.f).contains (e.position)) dragging = 1;
        else if (handle (false).expanded (2.f).contains (e.position)) dragging = 2;
        else if (const int m = markerAt (e.position.x); m >= 0 && area().contains (e.position) && e.getNumberOfClicks() == 1)
        {
            dragging = 4;
            movingMarker = m;
            movingTo = panel.loop().starts[(size_t) m];
        }
        else if (const int s = sliceAt (e.position.x); s >= 0 && e.getNumberOfClicks() == 1)
        {
            if (isShowing()) grabKeyboardFocus();
            select (s);
            ctx.proc.engine.player.preview ({ ctx.selectedLoop, s });
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging == 0) return;
        if (dragging == 3) { showAround (e.position.x); return; }
        if (dragging == 4)
        {
            // shown where it would go; moved for real on release, so the drag is one undo step
            const auto& l = panel.loop();
            const int i = movingMarker;
            const int lo = l.starts[(size_t) i - 1] + cs::kMinSliceSamples;
            const int hi = (i + 1 < (int) l.starts.size() ? l.starts[(size_t) i + 1] : l.end) - cs::kMinSliceSamples;
            movingTo = juce::jlimit (lo, juce::jmax (lo, hi), sampleAt (e.position.x));
            repaint();
            return;
        }
        const float v = (float) sampleAt (e.position.x) / (float) panel.loop().source->length();
        (dragging == 1 ? panel.from : panel.to).set (v, e.mods);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging == 4 && movingMarker >= 0)
        {
            const int i = movingMarker, to = movingTo;
            movingMarker = -1;
            if (to != panel.loop().starts[(size_t) i])
            {
                ctx.proc.shared.moveMarker (ctx.selectedLoop, i, to);
                ctx.sync();
            }
            select (i);
        }
        dragging = 0;
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const bool onMarker = panel.loop().loaded() && area().contains (e.position) && markerAt (e.position.x) >= 0;
        const bool onHandle = panel.loop().loaded() && (handle (true).contains (e.position) || handle (false).contains (e.position));
        setMouseCursor (onMarker || onHandle ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        // only on the waveform itself, not on the title, the view bar or a range handle
        const auto& l = panel.loop();
        if (! l.loaded() || ! area().contains (e.position)
            || handle (true).expanded (2.f).contains (e.position) || handle (false).expanded (2.f).contains (e.position))
            return;
        const int near = juce::roundToInt (5.0 / area().getWidth() * (viewEnd - viewStart) * lengthInSamples());   // 5 px
        const int at = sampleAt (e.position.x);
        int marker = -1;
        for (int i = 1; i < (int) l.starts.size(); ++i)
            if (std::abs (l.starts[(size_t) i] - at) <= near) marker = i;
        if (marker >= 0) ctx.proc.shared.removeMarker (ctx.selectedLoop, marker);
        else ctx.proc.shared.addMarker (ctx.selectedLoop, at);
        ctx.sync();
    }
};
}
