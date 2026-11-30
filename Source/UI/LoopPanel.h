#pragma once

// Loop settings and slicing (right panel), plus the slice editor strip below.
#include "Theme.h"
#include "../Core/Slicer.h"

namespace ui
{
constexpr const char* kModeNames[] { "Transient", "RMS", "Fixed", "Grid", "One Shot" };

struct LoopPanel : juce::Component
{
    Context& ctx;
    cs::SliceSettings pending;       // not applied until "Apply Slicing"
    int pendingCount = 0, pendingFor = -1;
    uint64_t pendingId = 0;
    std::vector<int> appliedStarts;

    Btn replace { "Replace", {} }, solo { "S", {} }, mute { "M", {} }, remove { "Delete", {} }, close { "X", {} },
        play { ">", {} }, half { "/2", {} }, twice { "x2", {} }, stretch { "Timestretch", {} },
        clearRange { "Clear", {} }, apply { "Apply Slicing", {} }, autoKey { "Auto", {} };
    juce::ComboBox keyRoot, keyScale;
    std::array<Btn, 5> modes;
    Drag pitch, gain, tempo, sensitivity, minGap, count, gridBpm, gridDiv, from, to, declick;
    std::function<void (int)> chooseReplacement;
    std::function<void()> closed;

    explicit LoopPanel (Context& c) : ctx (c)
    {
        replace.onClick = [this] { if (chooseReplacement) chooseReplacement (ctx.selectedLoop); };
        solo.isOn = [this] { return loop().solo; };
        solo.onClick = [this] { editLoop ([] (cs::Loop& l) { l.solo = ! l.solo; }); };
        mute.isOn = [this] { return loop().mute; };
        mute.onClick = [this] { editLoop ([] (cs::Loop& l) { l.mute = ! l.mute; }); };
        remove.onClick = [this] { ctx.proc.shared.removeLoop (ctx.selectedLoop); ctx.sync(); if (closed) closed(); };
        close.onClick = [this] { if (closed) closed(); };
        play.onClick = [this] { ctx.proc.engine.player.preview ({ ctx.selectedLoop, -1 }); };
        half.onClick = [this] { editLoop ([] (cs::Loop& l) { l.tempo = juce::jmax (20.0, l.tempo * 0.5); }); };
        twice.onClick = [this] { editLoop ([] (cs::Loop& l) { l.tempo = juce::jmin (400.0, l.tempo * 2.0); }); };
        stretch.isOn = [this] { return loop().stretch; };
        stretch.onClick = [this] { editLoop ([] (cs::Loop& l) { l.stretch = ! l.stretch; }); };
        clearRange.onClick = [this] { pending.rangeStart = pending.rangeEnd = 0.0; recount(); };
        apply.onClick = [this] { ctx.proc.shared.reslice (ctx.selectedLoop, pending); ctx.sync(); };

        keyRoot.addItem ("-", 1);
        const char* notes[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int i = 0; i < 12; ++i) keyRoot.addItem (notes[i], i + 2);
        keyScale.addItem ("Min", 1);
        keyScale.addItem ("Maj", 2);
        keyRoot.onChange = keyScale.onChange = [this] { chooseKey(); };
        keyRoot.setTooltip ("Key of this loop. The other loops are pitched to match the first one.");
        autoKey.onClick = [this]
        {
            if (! loop().loaded()) return;
            bool major = false;
            const int key = cs::detectKey (loop().source->audio, loop().source->sampleRate, &major);
            editLoop ([key, major] (cs::Loop& l) { l.key = key; l.keyMajor = major; });
        };
        autoKey.setTooltip ("Detect the key again");
        for (auto* comp : std::initializer_list<juce::Component*> { &keyRoot, &keyScale, &autoKey })
            addAndMakeVisible (comp);

        for (int i = 0; i < 5; ++i)
        {
            modes[(size_t) i].label = kModeNames[i];
            modes[(size_t) i].isOn = [this, i] { return (int) pending.mode == i; };
            modes[(size_t) i].onClick = [this, i] { pending.mode = (cs::SliceMode) i; recount(); resized(); };
            addAndMakeVisible (modes[(size_t) i]);
        }

        loopValue (pitch, "Pitch", -24, 24, 1.0,
                   [] (const cs::Loop& l) { return (double) l.pitch; },
                   [] (cs::Loop& l, double v) { l.pitch = juce::roundToInt (v); }, " st", 0.0);
        loopValue (gain, "Gain", -24, 12, 0.5,
                   [] (const cs::Loop& l) { return (double) l.gainDb; },
                   [] (cs::Loop& l, double v) { l.gainDb = (float) v; }, " dB", 0.0);
        loopValue (tempo, "Tempo", 40, 240, 0.1,
                   [] (const cs::Loop& l) { return l.tempo; },
                   [] (cs::Loop& l, double v) { l.tempo = v; }, " bpm", 120.0);
        tempo.pixels = 600.f;

        sensitivity.style = count.style = Drag::Style::bar;
        sensitivity.name = "Sensitivity";
        sensitivity.get = [this] { return pending.sensitivity; };
        sensitivity.set = [this] (float v, const juce::ModifierKeys&) { pending.sensitivity = v; recount(); };
        pendingValue (count, "Slices", 1, cs::kMaxSlices, 1.0, [this] { return (double) pending.fixedCount; },
                      [this] (double v) { pending.fixedCount = juce::roundToInt (v); }, "", 16.0);
        pendingValue (gridBpm, "Grid", 40, 240, 0.1, [this] { return pending.gridBpm > 0 ? pending.gridBpm : loop().tempo; },
                      [this] (double v) { pending.gridBpm = v; }, " bpm", 120.0);
        gridBpm.pixels = 600.f;

        gridDiv.name = "Note";
        gridDiv.get = [this] { return (float) divIndex() / 3.f; };
        gridDiv.set = [this] (float v, const juce::ModifierKeys&) { pending.gridDiv = 4 << juce::roundToInt (v * 3.f); recount(); };
        gridDiv.show = [] (float v) { return "1/" + juce::String (4 << juce::roundToInt (v * 3.f)); };
        gridDiv.def = 1.f / 3.f;
        gridDiv.pixels = 90.f;
        gridDiv.steps = 3;
        minGap.name = "Min Gap";
        minGap.get = [this] { return (float) pending.minGap / 4.f; };
        minGap.set = [this] (float v, const juce::ModifierKeys&) { pending.minGap = juce::roundToInt (v * 4.f); recount(); };
        minGap.show = [] (float v)
        {
            static const char* names[] { "Off", "1/32", "1/16", "1/8", "1/4" };
            return juce::String (names[juce::roundToInt (v * 4.f)]);
        };
        minGap.def = 0.f;
        minGap.pixels = 100.f;
        minGap.steps = 4;

        auto seconds = [this] (Drag& d, const char* name, bool isStart)
        {
            d.name = name;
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
            d.show = [this] (float v) { return juce::String (v * length(), 2) + " s"; };
        };
        seconds (from, "From", true);
        seconds (to, "To", false);
        pendingValue (declick, "De-click", 0, 30, 0.5, [this] { return (double) pending.declickMs; },
                      [this] (double v) { pending.declickMs = (float) v; }, " ms", 3.0);

        for (auto* comp : std::initializer_list<juce::Component*> { &replace, &solo, &mute, &remove, &close, &play, &half, &twice,
                 &stretch, &clearRange, &apply, &pitch, &gain, &tempo, &sensitivity, &minGap, &count, &gridBpm, &gridDiv,
                 &from, &to, &declick })
            addAndMakeVisible (comp);
    }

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

    // The combo boxes name a root; `key` is stored as the minor tonic, so C Maj and A Min match.
    void chooseKey()
    {
        const int root = keyRoot.getSelectedId() - 2;
        const bool major = keyScale.getSelectedId() == 2;
        const int key = root < 0 ? -1 : major ? (root + 9) % 12 : root;
        if (loop().loaded() && (key != loop().key || major != loop().keyMajor))
            editLoop ([key, major] (cs::Loop& l) { l.key = key; l.keyMajor = major; });
    }

    void showKey()
    {
        const auto& l = loop();
        keyRoot.setSelectedId (l.key < 0 ? 1 : (l.key + (l.keyMajor ? 3 : 0)) % 12 + 2, juce::dontSendNotification);
        keyScale.setSelectedId (l.keyMajor ? 2 : 1, juce::dontSendNotification);
    }

    void editLoop (const std::function<void (cs::Loop&)>& fn)
    {
        const int slot = ctx.selectedLoop;
        if (slot >= 0) ctx.edit ([&] (cs::Project& p) { fn (p.loops[(size_t) slot]); });
        repaint();
    }

    template <typename Get, typename Set>
    void loopValue (Drag& d, const char* name, double lo, double hi, double step, Get get, Set set, const char* unit, double def)
    {
        d.name = name;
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
        d.show = [lo, hi, step, unit] (float v)
        {
            return juce::String (std::round ((lo + v * (hi - lo)) / step) * step, step < 1.0 ? 1 : 0) + unit;
        };
    }

    template <typename Get, typename Set>
    void pendingValue (Drag& d, const char* name, double lo, double hi, double step, Get get, Set set, const char* unit, double def)
    {
        d.name = name;
        d.def = (float) ((def - lo) / (hi - lo));
        d.steps = juce::roundToInt ((hi - lo) / step);
        d.get = [lo, hi, get] { return (float) ((get() - lo) / (hi - lo)); };
        d.set = [this, lo, hi, step, set] (float v, const juce::ModifierKeys&)
        {
            set (std::round ((lo + v * (hi - lo)) / step) * step);
            recount();
        };
        d.show = [lo, hi, step, unit] (float v)
        {
            return juce::String (std::round ((lo + v * (hi - lo)) / step) * step, step < 1.0 ? 1 : 0) + unit;
        };
    }

    void recount()
    {
        const auto& l = loop();
        if (l.loaded())
            pendingCount = (int) cs::detectSlices (l.source->audio, l.source->sampleRate, pending, l.tempo).starts.size();
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }

    // Reload the pending settings when a different loop (or a newly sliced one) is shown.
    void refresh()
    {
        const auto& l = loop();
        if (! l.loaded()) return;
        if (pendingFor != ctx.selectedLoop || pendingId != l.id || appliedStarts != l.starts)
        {
            pendingFor = ctx.selectedLoop;
            pendingId = l.id;
            appliedStarts = l.starts;
            pending = l.slicing;
            pendingCount = (int) l.starts.size();
            resized();
        }
        showKey();
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8);
        auto header = r.removeFromTop (28);
        close.setBounds (header.removeFromRight (28));
        header.removeFromRight (4);
        remove.setBounds (header.removeFromRight (56));
        header.removeFromRight (4);
        mute.setBounds (header.removeFromRight (28));
        header.removeFromRight (4);
        solo.setBounds (header.removeFromRight (28));
        header.removeFromRight (4);
        replace.setBounds (header.removeFromRight (64));

        r.removeFromTop (6);
        play.setBounds (r.removeFromTop (40).removeFromLeft (34).reduced (0, 4));
        r.removeFromTop (8);
        auto knobs = r.removeFromTop (26);
        pitch.setBounds (knobs.removeFromLeft (72));
        knobs.removeFromLeft (4);
        gain.setBounds (knobs.removeFromLeft (82));
        knobs.removeFromLeft (4);
        tempo.setBounds (knobs.removeFromLeft (112));
        knobs.removeFromLeft (4);
        half.setBounds (knobs.removeFromLeft (28));
        twice.setBounds (knobs.removeFromLeft (28));
        stretch.setBounds (knobs.removeFromRight (86));

        r.removeFromTop (4);
        auto keys = r.removeFromTop (22);
        keys.removeFromLeft (34);                 // "Key" label
        keyRoot.setBounds (keys.removeFromLeft (64));
        keys.removeFromLeft (4);
        keyScale.setBounds (keys.removeFromLeft (70));
        keys.removeFromLeft (4);
        autoKey.setBounds (keys.removeFromLeft (48));

        r.removeFromTop (26);                     // "Slice Settings" heading
        auto row = r.removeFromTop (30);
        const int w = row.getWidth() / 5;
        for (auto& m : modes) m.setBounds (row.removeFromLeft (w).reduced (2, 0));

        r.removeFromTop (8);
        const auto first = r.removeFromTop (26);
        r.removeFromTop (6);
        const auto second = r.removeFromTop (26);
        r.removeFromTop (6);
        const auto third = r.removeFromTop (26);

        const auto mode = pending.mode;
        sensitivity.setVisible (mode == cs::SliceMode::Transient || mode == cs::SliceMode::Rms);
        minGap.setVisible (mode == cs::SliceMode::Transient);
        count.setVisible (mode == cs::SliceMode::Fixed);
        gridBpm.setVisible (mode == cs::SliceMode::Grid);
        gridDiv.setVisible (mode == cs::SliceMode::Grid);

        sensitivity.setBounds (first.withTrimmedRight (90));
        count.setBounds (first.withTrimmedRight (90));
        gridBpm.setBounds (first.withWidth (150));
        gridDiv.setBounds (first.withTrimmedLeft (156).withWidth (90));
        minGap.setBounds (second.withWidth (140));

        from.setBounds (third.withWidth (130));
        to.setBounds (third.withTrimmedLeft (136).withWidth (130));
        clearRange.setBounds (third.withTrimmedLeft (272).withWidth (60));
        declick.setBounds (second.withTrimmedLeft (272).withWidth (138));
        apply.setBounds (r.removeFromBottom (30));
    }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        const auto& l = loop();
        if (! l.loaded()) return;

        juce::String info = juce::String (l.tempo, 1) + " BPM   " + cs::keyName (l.key, l.keyMajor);
        const float semis = cs::totalSemitones (ctx.view, ctx.selectedLoop);
        if (semis != 0.f) info << "   (" << (semis > 0 ? "+" : "") << juce::roundToInt (semis) << " st)";
        drawText (g, l.name, { 12, 5, getWidth() - 270, 18 }, col::text, 13.f, juce::Justification::centredLeft, true);
        drawText (g, info, { 12, 23, getWidth() - 270, 15 }, col::dim, 11.f, juce::Justification::centredLeft);

        g.setColour (col::text.withAlpha (0.85f));
        drawWave (g, *l.source, 0, l.source->length(), { 54.f, 44.f, (float) getWidth() - 66.f, 36.f });

        drawText (g, "Key", { 12, 120, 34, 22 }, col::text, 12.f, juce::Justification::centredLeft);
        drawText (g, "Slice Settings", { 12, 146, 160, 20 }, col::text, 14.f, juce::Justification::centredLeft, true);
        drawText (g, juce::String (kModeNames[(int) pending.mode]) + "  -  " + juce::String (pendingCount) + " slices",
                  { getWidth() - 212, 146, 200, 20 }, col::dim, 12.f, juce::Justification::centredRight);
    }
};

//==============================================================================
// The loop's waveform with its slices. Click plays and selects a slice, whose start can then be
// typed in or its marker removed with Delete. Double-click adds or removes a marker. The end
// handles set the range (applied with "Apply Slicing").
struct WaveStrip : juce::Component
{
    Context& ctx;
    LoopPanel& panel;
    int dragging = 0;                // 1 = range start, 2 = range end, 3 = the zoom bar
    int selected = -1;               // selected slice
    uint64_t shownId = 0;            // the audio the selection belongs to
    juce::TextEditor startBox;
    double viewStart = 0.0, viewEnd = 1.0;   // the part of the loop shown, as fractions of its length

    WaveStrip (Context& c, LoopPanel& p) : ctx (c), panel (p)
    {
        setWantsKeyboardFocus (true);
        startBox.setJustification (juce::Justification::centred);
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

    void resized() override { startBox.setBounds (534, 4, 80, 22); }

    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (16.f, 8.f).withTrimmedTop (22.f).withTrimmedBottom (10.f); }
    juce::Rectangle<float> overviewBar() const { return getLocalBounds().toFloat().reduced (16.f, 8.f).removeFromBottom (6.f); }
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
    float rangeX (bool start) const
    {
        const auto& l = panel.loop();
        const double sr = l.source->sampleRate;
        return xOf (start ? juce::roundToInt (panel.pending.rangeStart * sr)
                          : panel.pending.rangeEnd > 0 ? juce::roundToInt (panel.pending.rangeEnd * sr) : l.source->length());
    }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        const auto& l = panel.loop();
        if (! l.loaded()) return;
        const auto a = area();
        drawText (g, l.name + "   " + juce::String ((int) l.starts.size()) + " slices   " + juce::String (panel.length(), 2) + " s",
                  { 16, 6, 400, 18 }, col::text, 12.f, juce::Justification::centredLeft);
        drawText (g, "click: select    double-click: add / remove marker    Delete: remove it    wheel: zoom    shift-wheel: scroll",
                  { getWidth() - 576, 6, 560, 18 }, col::dim, 11.f, juce::Justification::centredRight);
        if (selected >= 0)
        {
            drawText (g, "Slice " + juce::String (selected + 1) + " starts at", { 410, 6, 120, 18 }, col::text, 12.f,
                      juce::Justification::centredRight);
            drawText (g, "s", { 618, 6, 12, 18 }, col::dim, 12.f, juce::Justification::centredLeft);
        }

        if (viewEnd - viewStart < 1.0)
        {
            const auto b = overviewBar();
            g.setColour (col::line);
            g.fillRect (b);
            g.setColour (col::accent);
            g.fillRect (b.getX() + b.getWidth() * (float) viewStart, b.getY(), juce::jmax (4.f, b.getWidth() * (float) (viewEnd - viewStart)), b.getHeight());
        }

        box (g, a.toNearestInt(), col::space);
        juce::Graphics::ScopedSaveState clipped (g);
        g.reduceClipRegion (a.toNearestInt());
        const int n = (int) l.starts.size();
        for (int i = 0; i < n; ++i)
        {
            const int from = l.starts[(size_t) i], to = i + 1 < n ? l.starts[(size_t) i + 1] : l.end;
            if (xOf (to) < a.getX() || xOf (from) > a.getRight()) continue;
            g.setColour (sliceColour (ctx.selectedLoop, (float) i / (float) n));
            drawWave (g, *l.source, from, to, { xOf (from), a.getY() + 4.f, xOf (to) - xOf (from), a.getHeight() - 8.f });
            g.setColour (col::accent);
            g.fillRect (xOf (from), a.getY(), 1.f, a.getHeight());
            juce::Path flag;
            flag.addTriangle (xOf (from), a.getY(), xOf (from) + 7.f, a.getY(), xOf (from), a.getY() + 7.f);
            g.fillPath (flag);
        }
        if (selected >= 0 && selected < n)
        {
            const int from = l.starts[(size_t) selected], to = selected + 1 < n ? l.starts[(size_t) selected + 1] : l.end;
            const juce::Rectangle<float> r (xOf (from), a.getY(), juce::jmax (2.f, xOf (to) - xOf (from)), a.getHeight());
            g.setColour (col::accent.withAlpha (0.14f));
            g.fillRect (r);
            g.setColour (col::accent);
            g.drawRect (r, 1.5f);
        }
        for (bool start : { true, false })
        {
            const float x = rangeX (start);
            g.setColour (col::warn);
            g.fillRect (x - 1.f, a.getY(), 2.f, a.getHeight());
            g.fillRect (start ? x : x - 12.f, a.getCentreY() - 12.f, 12.f, 24.f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = 0;
        if (! panel.loop().loaded()) return;
        if (viewEnd - viewStart < 1.0 && overviewBar().expanded (0.f, 4.f).contains (e.position))
        {
            dragging = 3;
            showAround (e.position.x);
            return;
        }
        if (std::abs (e.position.x - rangeX (true) - 6.f) < 9.f && std::abs (e.position.y - area().getCentreY()) < 16.f) dragging = 1;
        else if (std::abs (e.position.x - rangeX (false) + 6.f) < 9.f && std::abs (e.position.y - area().getCentreY()) < 16.f) dragging = 2;
        else if (const int s = sliceAt (e.position.x); s >= 0 && e.getNumberOfClicks() == 1)
        {
            grabKeyboardFocus();
            select (s);
            ctx.proc.engine.player.preview ({ ctx.selectedLoop, s });
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging == 0) return;
        if (dragging == 3) { showAround (e.position.x); return; }
        const float v = (float) sampleAt (e.position.x) / (float) panel.loop().source->length();
        (dragging == 1 ? panel.from : panel.to).set (v, e.mods);
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto& l = panel.loop();
        if (! l.loaded()) return;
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
