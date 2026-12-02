#pragma once

// One circle per loaded loop: every dot is a slice, lines trace the sequence through them.
// Pointing at a dot highlights it and names it; pointing at a circle shows that loop's tools.
#include "Theme.h"
#include "../Core/Patterns.h"
#include "../Core/Slicer.h"

namespace ui
{
struct Orbs : juce::Component, juce::DragAndDropTarget
{
    enum Tool { toolReplace = 0, toolSolo, toolMute, toolDelete, toolSettings, kTools };

    Context& ctx;
    Btn choose { "Choose a loop", {} };
    std::array<Btn, kTools> tools;
    cs::SliceRef hoverRef;
    cs::SliceRef lit;                 // the sounding slice, as last drawn
    int hoverSlot = -1;
    std::function<void()> openLibrary, hoverChanged;
    std::function<void (int)> selectLoop, replaceLoop;

    explicit Orbs (Context& c) : ctx (c)
    {
        choose.text (13.f);
        choose.onClick = [this] { if (openLibrary) openLibrary(); };
        addChildComponent (choose);
        setUpTools();
    }

    juce::Array<int> loadedSlots() const
    {
        juce::Array<int> s;
        // loop settings open: only that loop
        if (ctx.selectedLoop >= 0 && ctx.view.loops[(size_t) ctx.selectedLoop].loaded()) { s.add (ctx.selectedLoop); return s; }
        for (int i = 0; i < cs::kMaxLoops; ++i)
            if (ctx.view.loops[(size_t) i].loaded()) s.add (i);
        return s;
    }

    float layoutHeight = 0.f;     // > 0: lay the circles out as if this tall (loop settings: room below for the hint)

    juce::Rectangle<float> orbBounds (int slot) const
    {
        const auto used = loadedSlots();
        const int index = used.indexOf (slot), n = juce::jmax (1, used.size());
        if (index < 0) return {};
        const float h = layoutHeight > 0.f ? layoutHeight : (float) getHeight();
        const float d = juce::jmin (h - 50.f, ((float) getWidth() - 16.f) / (float) n - 14.f);
        const float total = (float) n * d + (float) (n - 1) * 14.f;
        const float x = ((float) getWidth() - total) * 0.5f + (float) index * (d + 14.f);
        return { x, (h - 20.f - d) * 0.5f, d, d };   // room below for the loop's line
    }

    // sunflower layout: stable, evenly spread, order = slice order
    juce::Point<float> dotPosition (cs::SliceRef ref) const
    {
        const auto b = orbBounds (ref.loop);
        const int n = juce::jmax (1, (int) ctx.view.loops[(size_t) ref.loop].starts.size());
        const float radius = b.getWidth() * 0.45f * std::sqrt (((float) ref.slice + 0.5f) / (float) n);
        const float angle = (float) ref.slice * 2.39996323f + (float) ref.loop;
        return b.getCentre() + juce::Point<float> (std::cos (angle), std::sin (angle)) * radius;
    }

    cs::SliceRef sliceAt (juce::Point<float> p) const
    {
        cs::SliceRef best;
        float bestDistance = 11.f;
        for (int slot : loadedSlots())
            for (int i = 0; i < (int) ctx.view.loops[(size_t) slot].starts.size(); ++i)
            {
                const float d = dotPosition ({ slot, i }).getDistanceFrom (p);
                if (d < bestDistance) { bestDistance = d; best = { slot, i }; }
            }
        return best;
    }

    int orbAt (juce::Point<float> p) const
    {
        for (int slot : loadedSlots())
            if (orbBounds (slot).getCentre().getDistanceFrom (p) <= orbBounds (slot).getWidth() * 0.5f)
                return slot;
        return -1;
    }

    // The strip of buttons across the bottom edge of a circle.
    juce::Rectangle<int> toolArea (int slot) const
    {
        const auto b = orbBounds (slot);
        return juce::Rectangle<int> (218, 32).withCentre ({ juce::roundToInt (b.getCentreX()), juce::roundToInt (b.getBottom()) - 14 });
    }

    // "name · Slice 3 · 0.20 s"
    juce::String sliceInfo (cs::SliceRef ref) const
    {
        const auto& l = ctx.view.loops[(size_t) ref.loop];
        const int from = l.starts[(size_t) ref.slice];
        const int to = ref.slice + 1 < (int) l.starts.size() ? l.starts[(size_t) ref.slice + 1] : l.end;
        const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
        return l.name + dot + "Slice " + juce::String (ref.slice + 1) + dot
               + juce::String ((to - from) / l.source->sampleRate, 2) + " s";
    }

    void setHover (cs::SliceRef ref, int slot)
    {
        if (ref == hoverRef && slot == hoverSlot) return;
        const bool loopChanged = slot != hoverSlot;
        hoverRef = ref;
        hoverSlot = slot;
        showTools();
        repaint();
        if (loopChanged && hoverChanged) hoverChanged();
    }

    void hoverAt (juce::Point<float> p)
    {
        const auto ref = sliceAt (p);
        int slot = ref.valid() ? ref.loop : orbAt (p);
        // the buttons and the label below them stick out of the circle
        if (slot < 0 && hoverSlot >= 0 && toolArea (hoverSlot).expanded (8, 0).withTrimmedBottom (-22).contains (p.toInt()))
            slot = hoverSlot;
        setHover (ref, slot);
    }

    // The sounding slice comes from the audio thread; only its dot is drawn again.
    void tick()
    {
        auto& player = ctx.proc.engine.player;
        const cs::SliceRef now = player.activeVoices() > 0 ? cs::SliceRef { player.playingLoop(), player.playingSlice() }
                                                           : cs::SliceRef {};
        if (now == lit) return;
        repaintDot (lit);
        repaintDot (now);
        lit = now;
    }

    // a slice of a circle on screen (loop settings show one loop alone)
    bool shows (cs::SliceRef ref) const { return cs::patterns::refExists (ctx.view, ref) && loadedSlots().contains (ref.loop); }

    void repaintDot (cs::SliceRef ref)
    {
        if (shows (ref))
            repaint (juce::Rectangle<float> (28.f, 28.f).withCentre (dotPosition (ref)).getSmallestIntegerContainer());
    }

    void refresh()
    {
        const int n = ctx.view.loadedCount();
        choose.setVisible (n == 0);
        if (hoverSlot >= 0 && ! ctx.view.loops[(size_t) hoverSlot].loaded()) hoverSlot = -1;
        if (hoverRef.valid() && ! cs::patterns::refExists (ctx.view, hoverRef)) hoverRef = {};
        showTools();
        repaint();
        for (auto& t : tools) t.repaint();
    }

    void resized() override
    {
        choose.setBounds (getLocalBounds().withSizeKeepingCentre (170, 42).translated (0, 60));
        showTools();
    }

    // The thin corner marks around the circles.
    void paintFrame (juce::Graphics& g, juce::Rectangle<float> r) const
    {
        constexpr float arm = 13.f, t = 1.2f;
        g.setColour (col::accent);
        for (bool right : { false, true })
            for (bool bottom : { false, true })
            {
                const float x = right ? r.getRight() - t : r.getX(), y = bottom ? r.getBottom() - t : r.getY();
                g.fillRect (right ? r.getRight() - arm : r.getX(), y, arm, t);
                g.fillRect (x, bottom ? r.getBottom() - arm : r.getY(), t, arm);
            }
    }

    // The loop's line under its circle: "name · 130 BPM · E Min".
    juce::String loopLine (int slot) const
    {
        const auto& l = ctx.view.loops[(size_t) slot];
        const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
        return l.name + dot + juce::String (juce::roundToInt (l.tempo)) + " BPM" + dot + cs::keyName (l.key, l.keyMajor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto used = loadedSlots();
        if (used.isEmpty())
        {
            const auto c = getLocalBounds().toFloat().getCentre().translated (0.f, -40.f);
            g.setColour (col::line);
            g.drawEllipse (juce::Rectangle<float> (220, 220).withCentre (c), 1.f);
            g.drawEllipse (juce::Rectangle<float> (96, 96).withCentre (c), 2.f);
            drawLabel (g, "OR DROP YOUR OWN", getLocalBounds().withSizeKeepingCentre (260, 18).translated (0, 96), col::dim, 9.f,
                       juce::Justification::centred, Weight::medium, 0.12f);
            return;
        }

        const auto clip = g.getClipBounds().toFloat();
        juce::Rectangle<float> all;
        for (int slot : used) all = all.isEmpty() ? orbBounds (slot) : all.getUnion (orbBounds (slot));
        paintFrame (g, all.expanded (11.f));

        for (int slot : used)
        {
            const auto b = orbBounds (slot);
            if (! b.expanded (4.f, 40.f).intersects (clip)) continue;
            const auto& loop = ctx.view.loops[(size_t) slot];
            const float scale = b.getWidth() / 370.f;

            // the design's radial fill: lighter near the upper left, darkest at 70 %, a little lighter at the rim
            juce::ColourGradient fill (juce::Colour (0xff2a2447), b.getCentre().translated (-10.f * scale, -5.f * scale),
                                       juce::Colour (0xff32204f), b.getCentre().translated (182.f * scale, -5.f * scale), true);
            fill.addColour (0.45, juce::Colour (0xff211a3d));
            fill.addColour (0.7, juce::Colour (0xff1b1236));
            g.setGradientFill (fill);
            g.fillEllipse (b);
            const bool marked = ctx.selectedLoop == slot || hoverSlot == slot;
            g.setColour (marked ? col::accent : juce::Colour (0xff7770b0));
            g.drawEllipse (b.expanded (0.6f), ctx.selectedLoop == slot ? 2.f : 1.2f);

            g.setColour (col::dot.withAlpha (loop.mute ? 0.25f : 0.62f));
            for (int i = 0; i < (int) loop.starts.size(); ++i)
                g.drawEllipse (juce::Rectangle<float> (4.f, 4.f).withCentre (dotPosition ({ slot, i })), 0.8f);

            if (ctx.selectedLoop == slot)   // loop settings: name and length, and what to do next
            {
                const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
                drawLabel (g, loop.name + dot + juce::String (loop.source->length() / loop.source->sampleRate, 2) + " s",
                           b.toNearestInt().withY ((int) b.getBottom() + 24).withHeight (16).expanded (60, 0), col::dim, 10.f,
                           juce::Justification::centred);
                drawLabel (g, "Select a slice below to edit its start point", b.toNearestInt().withY ((int) b.getBottom() + 52).withHeight (14).expanded (60, 0),
                           col::faint, 9.5f, juce::Justification::centred);
            }
            else
                drawLabel (g, loopLine (slot), b.toNearestInt().withY ((int) b.getBottom() + 14).withHeight (16).expanded (used.size() == 1 ? 60 : 6, 0),
                           col::dim, 10.f, juce::Justification::centred);
        }

        // the sequence as a path through its slices
        juce::Path path;
        bool started = false;
        for (const auto& cell : ctx.view.pattern.cells)
        {
            const auto ref = cs::patterns::refOf (ctx.view, cell);
            if (! shows (ref)) continue;
            const auto p = dotPosition (ref);
            if (started) path.lineTo (p);
            else path.startNewSubPath (p);
            started = true;
        }
        g.setColour (col::accent.withAlpha (0.55f));
        g.strokePath (path, juce::PathStrokeType (1.f));

        // the slices the sequence uses: white with a soft glow; the sounding one in cyan with a ring
        for (const auto& cell : ctx.view.pattern.cells)
        {
            const auto ref = cs::patterns::refOf (ctx.view, cell);
            if (! shows (ref) || ref == lit) continue;
            const auto p = dotPosition (ref);
            g.setGradientFill ({ juce::Colours::white.withAlpha (0.2f), p, juce::Colours::white.withAlpha (0.f), p.translated (8.f, 0.f), true });
            g.fillEllipse (juce::Rectangle<float> (16.f, 16.f).withCentre (p));
            g.setColour (col::text);
            g.fillEllipse (juce::Rectangle<float> (7.f, 7.f).withCentre (p));
        }
        if (shows (lit))
        {
            const auto p = dotPosition (lit);
            const juce::Colour cyan (0xff5fe0ff);
            g.setGradientFill ({ cyan.withAlpha (0.3f), p, cyan.withAlpha (0.f), p.translated (14.f, 0.f), true });
            g.fillEllipse (juce::Rectangle<float> (28.f, 28.f).withCentre (p));
            g.setColour (cyan);
            g.drawEllipse (juce::Rectangle<float> (23.f, 23.f).withCentre (p), 1.f);
            g.fillEllipse (juce::Rectangle<float> (10.f, 10.f).withCentre (p));
        }

        if (hoverSlot >= 0 && ctx.selectedLoop < 0)
        {
            const auto t = toolArea (hoverSlot).toFloat();
            rbox (g, t, col::panel);
            g.setColour (col::line);
            g.fillRect (t.getX() + 153.f, t.getY() + 8.f, 1.f, t.getHeight() - 16.f);
        }
        if (hoverRef.valid())
            paintSlice (g, hoverRef);
    }

    void mouseMove (const juce::MouseEvent& e) override { hoverAt (e.position); }
    void mouseEnter (const juce::MouseEvent& e) override { hoverAt (e.position); }
    void mouseExit (const juce::MouseEvent& e) override
    {
        // moving onto one of the buttons also "leaves" this component
        if (! getLocalBounds().contains (e.getPosition())) setHover ({}, -1);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto ref = sliceAt (e.position);
        if (ref.valid())
            ctx.proc.engine.player.preview (ref);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto ref = sliceAt (e.mouseDownPosition);
        auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this);
        if (! ref.valid() || dnd == nullptr || dnd->isDragAndDropActive() || e.getDistanceFromDragStart() < 5) return;

        juce::Image dot (juce::Image::ARGB, 18, 18, true);
        juce::Graphics g (dot);
        g.setColour (colourOf (ref));
        g.fillEllipse (2.f, 2.f, 14.f, 14.f);
        setHover ({}, -1);
        dnd->startDragging (sliceDrag (ref), this, juce::ScaledImage (dot));
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() >= 5 || sliceAt (e.position).valid()) return;
        if (hoverSlot >= 0 && toolArea (hoverSlot).contains (e.getPosition())) return;   // between two buttons
        const int slot = orbAt (e.position);
        if (selectLoop) selectLoop (slot);
    }

    bool isInterestedInDragSource (const SourceDetails&) override { return false; }
    void itemDropped (const SourceDetails&) override {}

private:
    juce::Colour colourOf (cs::SliceRef ref) const
    {
        const int n = juce::jmax (1, (int) ctx.view.loops[(size_t) ref.loop].starts.size());
        return sliceColour (ref.loop, (float) ref.slice / (float) n);
    }


    void paintSlice (juce::Graphics& g, cs::SliceRef ref) const
    {
        const auto p = dotPosition (ref);
        const auto colour = colourOf (ref);
        g.setColour (colour.withAlpha (0.35f));
        g.fillEllipse (juce::Rectangle<float> (22, 22).withCentre (p));
        g.setColour (juce::Colours::white);
        g.drawEllipse (juce::Rectangle<float> (13, 13).withCentre (p), 1.5f);
        g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (p));

        const auto text = sliceInfo (ref);
        const int w = juce::jmin (getWidth(), juce::GlyphArrangement::getStringWidthInt (pt (10.f), text) + 24);
        const int x = juce::jlimit (0, getWidth() - w, juce::roundToInt (p.x) - w / 2);
        const int y = p.y > 40.f ? juce::roundToInt (p.y) - 38 : juce::roundToInt (p.y) + 14;
        rbox (g, juce::Rectangle<int> (x, y, w, 24).toFloat(), col::panel, colour);
        drawLabel (g, text, { x + 4, y, w - 8, 24 }, col::text, 10.f, juce::Justification::centred);
    }

    // The bar of tools across the bottom of a circle: replace, solo, mute, delete | settings.
    void showTools()
    {
        const bool shown = hoverSlot >= 0 && ctx.view.loops[(size_t) hoverSlot].loaded() && ctx.selectedLoop < 0;
        const auto area = shown ? toolArea (hoverSlot) : juce::Rectangle<int>();
        for (int i = 0; i < kTools; ++i)
        {
            auto& t = tools[(size_t) i];
            t.setVisible (shown);
            if (shown)
                t.setBounds (area.getX() + (i == toolSettings ? 169 : 2 + i * 38), area.getY() + 3, 36, area.getHeight() - 6);
        }
    }

    void setUpTools()
    {
        auto slotLoop = [this]() -> const cs::Loop*
        {
            return hoverSlot >= 0 ? &ctx.view.loops[(size_t) hoverSlot] : nullptr;
        };
        auto toggle = [this] (bool cs::Loop::* flag)
        {
            const int slot = hoverSlot;
            if (slot >= 0)
                ctx.edit ([slot, flag] (cs::Project& p) { auto& l = p.loops[(size_t) slot]; l.*flag = ! (l.*flag); });
        };

        tools[toolSolo].label = "S";
        tools[toolSolo].isOn = [slotLoop] { auto* l = slotLoop(); return l != nullptr && l->solo; };
        tools[toolSolo].onClick = [toggle] { toggle (&cs::Loop::solo); };
        tools[toolMute].label = "M";
        tools[toolMute].isOn = [slotLoop] { auto* l = slotLoop(); return l != nullptr && l->mute; };
        tools[toolMute].onClick = [toggle] { toggle (&cs::Loop::mute); };

        tools[toolReplace].onClick = [this] { if (hoverSlot >= 0 && replaceLoop) replaceLoop (hoverSlot); };
        tools[toolDelete].onClick = [this]
        {
            const int slot = hoverSlot;
            if (slot < 0) return;
            setHover ({}, -1);
            ctx.proc.shared.removeLoop (slot);
            ctx.sync();
        };
        tools[toolSettings].onClick = [this] { if (hoverSlot >= 0 && selectLoop) selectLoop (hoverSlot); };

        tools[toolReplace].glyph = &icons::swap;
        tools[toolDelete].glyph = &icons::trash;
        tools[toolSettings].glyph = &icons::sliders;

        const char* tips[] { "Replace sample", "Solo", "Mute", "Delete loop", "Loop and slice settings" };
        for (int i = 0; i < kTools; ++i)
        {
            auto& t = tools[(size_t) i];
            t.look = Btn::Look::flat;
            t.text (12.f).align = juce::Justification::centred;
            t.setTooltip (tips[i]);
            addChildComponent (t);
        }
    }
};
}