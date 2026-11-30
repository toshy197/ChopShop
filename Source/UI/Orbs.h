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
    Btn choose { "Choose a loop", {} }, add { "+ Add a sample", {} };
    std::array<Btn, kTools> tools;
    cs::SliceRef hoverRef;
    cs::SliceRef lit;                 // the sounding slice, as last drawn
    int hoverSlot = -1;
    std::function<void()> openLibrary;
    std::function<void (int)> selectLoop, replaceLoop;

    explicit Orbs (Context& c) : ctx (c)
    {
        choose.textSize = 15.f;
        choose.onClick = add.onClick = [this] { if (openLibrary) openLibrary(); };
        addChildComponent (choose);
        addChildComponent (add);
        setUpTools();
    }

    juce::Array<int> loadedSlots() const
    {
        juce::Array<int> s;
        for (int i = 0; i < cs::kMaxLoops; ++i)
            if (ctx.view.loops[(size_t) i].loaded()) s.add (i);
        return s;
    }

    juce::Rectangle<float> orbBounds (int slot) const
    {
        const auto used = loadedSlots();
        const int index = used.indexOf (slot), n = juce::jmax (1, used.size());
        if (index < 0) return {};
        const float d = juce::jmin ((float) getHeight() - 54.f, ((float) getWidth() - 16.f) / (float) n - 14.f);
        const float total = (float) n * d + (float) (n - 1) * 14.f;
        const float x = ((float) getWidth() - total) * 0.5f + (float) index * (d + 14.f);
        return { x, ((float) getHeight() - 46.f - d) * 0.5f, d, d };   // room for the name and the add button
    }

    // sunflower layout: stable, evenly spread, order = slice order
    juce::Point<float> dotPosition (cs::SliceRef ref) const
    {
        const auto b = orbBounds (ref.loop);
        const int n = juce::jmax (1, (int) ctx.view.loops[(size_t) ref.loop].starts.size());
        const float radius = b.getWidth() * 0.43f * std::sqrt (((float) ref.slice + 0.5f) / (float) n);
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
        return juce::Rectangle<int> (kTools * 28 + 18, 26)
                   .withCentre ({ juce::roundToInt (b.getCentreX()), juce::roundToInt (b.getBottom()) - 7 });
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
        hoverRef = ref;
        hoverSlot = slot;
        showTools();
        repaint();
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

    void repaintDot (cs::SliceRef ref)
    {
        if (cs::patterns::refExists (ctx.view, ref))
            repaint (juce::Rectangle<float> (28.f, 28.f).withCentre (dotPosition (ref)).getSmallestIntegerContainer());
    }

    void refresh()
    {
        const int n = ctx.view.loadedCount();
        choose.setVisible (n == 0);
        add.setVisible (n > 0 && n < cs::kMaxLoops && ctx.selectedLoop < 0);
        if (hoverSlot >= 0 && ! ctx.view.loops[(size_t) hoverSlot].loaded()) hoverSlot = -1;
        if (hoverRef.valid() && ! cs::patterns::refExists (ctx.view, hoverRef)) hoverRef = {};
        showTools();
        repaint();
        for (auto& t : tools) t.repaint();
    }

    void resized() override
    {
        choose.setBounds (getLocalBounds().withSizeKeepingCentre (170, 42).translated (0, 60));
        add.setBounds (getWidth() / 2 - 75, getHeight() - 26, 150, 22);
        showTools();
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
            drawText (g, "OR DROP YOUR OWN", getLocalBounds().withSizeKeepingCentre (260, 18).translated (0, 96), col::dim, 12.f);
            return;
        }

        const auto clip = g.getClipBounds().toFloat();
        for (int slot : used)
        {
            const auto b = orbBounds (slot);
            if (! b.expanded (4.f, 24.f).intersects (clip)) continue;
            const auto& loop = ctx.view.loops[(size_t) slot];
            g.setGradientFill ({ juce::Colour (0xff2a1a55).withAlpha (0.75f), b.getCentre(),
                                 juce::Colour (0xff12082a).withAlpha (0.75f), b.getBottomRight(), true });
            g.fillEllipse (b);
            const bool marked = ctx.selectedLoop == slot || hoverSlot == slot;
            g.setColour (marked ? col::accent : col::line);
            g.drawEllipse (b, ctx.selectedLoop == slot ? 2.f : 1.f);

            g.setColour (col::dim.withAlpha (loop.mute ? 0.3f : 0.8f));
            for (int i = 0; i < (int) loop.starts.size(); ++i)
            {
                const auto p = dotPosition ({ slot, i });
                g.drawEllipse (juce::Rectangle<float> (7, 7).withCentre (p), 1.f);
                g.fillEllipse (juce::Rectangle<float> (2, 2).withCentre (p));
            }
            if (slot != hoverSlot)
                drawText (g, loop.name, b.toNearestInt().withY ((int) b.getBottom() + 2).withHeight (16), col::dim, 12.f);
        }

        // the sequence as a path through its slices
        juce::Path path;
        bool started = false;
        for (const auto& cell : ctx.view.pattern.cells)
        {
            const auto ref = cs::patterns::refOf (ctx.view, cell);
            if (! cs::patterns::refExists (ctx.view, ref)) continue;
            const auto p = dotPosition (ref);
            if (started) path.lineTo (p);
            else path.startNewSubPath (p);
            started = true;
        }
        g.setColour (col::accent.withAlpha (0.45f));
        g.strokePath (path, juce::PathStrokeType (1.2f));

        for (const auto& cell : ctx.view.pattern.cells)
        {
            const auto ref = cs::patterns::refOf (ctx.view, cell);
            if (! cs::patterns::refExists (ctx.view, ref)) continue;
            const auto p = dotPosition (ref);
            const bool now = ref == lit;
            g.setColour (colourOf (ref).withAlpha (0.35f));
            g.fillEllipse (juce::Rectangle<float> (now ? 24.f : 14.f, now ? 24.f : 14.f).withCentre (p));
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (p));
        }

        if (hoverSlot >= 0)
        {
            box (g, toolArea (hoverSlot), col::panel, col::accent.withAlpha (0.6f));
            paintName (g, hoverSlot);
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
        const int w = juce::jmin (getWidth(), juce::GlyphArrangement::getStringWidthInt (font (12.f), text) + 20);
        const int x = juce::jlimit (0, getWidth() - w, juce::roundToInt (p.x) - w / 2);
        const int y = p.y > 40.f ? juce::roundToInt (p.y) - 36 : juce::roundToInt (p.y) + 14;
        box (g, { x, y, w, 24 }, col::panel, colour);
        drawText (g, text, { x + 4, y, w - 8, 24 }, col::text, 12.f);
    }

    void paintName (juce::Graphics& g, int slot) const
    {
        const auto& l = ctx.view.loops[(size_t) slot];
        const auto info = juce::String (juce::roundToInt (l.tempo)) + " BPM" + juce::String::fromUTF8 (" \xc2\xb7 ")
                          + cs::keyName (l.key, l.keyMajor);
        const int nameWidth = juce::GlyphArrangement::getStringWidthInt (font (12.f), l.name) + 8;
        const int infoWidth = juce::GlyphArrangement::getStringWidthInt (font (11.f), info) + 8;
        const int w = juce::jmin (getWidth(), nameWidth + infoWidth + 14);
        const auto tools_ = toolArea (slot);
        const juce::Rectangle<int> r (juce::jlimit (0, getWidth() - w, tools_.getCentreX() - w / 2), tools_.getBottom() + 1, w, 18);
        box (g, r, col::panel);
        auto inner = r.reduced (5, 0);
        drawText (g, info, inner.removeFromRight (infoWidth), col::dim, 11.f);
        drawText (g, l.name, inner, col::text, 12.f);
    }

    void showTools()
    {
        const bool shown = hoverSlot >= 0 && ctx.view.loops[(size_t) hoverSlot].loaded();
        auto r = shown ? toolArea (hoverSlot).reduced (3, 2) : juce::Rectangle<int>();
        for (int i = 0; i < kTools; ++i)
        {
            auto& t = tools[(size_t) i];
            t.setVisible (shown);
            if (! shown) continue;
            if (i == toolSettings) r.removeFromLeft (6);
            t.setBounds (r.removeFromLeft (26));
            r.removeFromLeft (2);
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

        tools[toolReplace].icon = [] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)   // two arrows
        {
            g.setColour (c);
            const float x0 = r.getX(), x1 = r.getRight(), top = r.getY() + 4.f, bottom = r.getBottom() - 4.f;
            g.drawArrow ({ x0, top, x1, top }, 1.5f, 6.f, 5.f);
            g.drawArrow ({ x1, bottom, x0, bottom }, 1.5f, 6.f, 5.f);
        };
        tools[toolDelete].icon = [] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)    // bin
        {
            g.setColour (c);
            g.fillRect (r.getX() + 1.f, r.getY() + 2.f, 12.f, 2.f);
            g.fillRect (r.getX() + 5.f, r.getY(), 4.f, 2.f);
            g.fillRect (r.getX() + 3.f, r.getY() + 5.f, 8.f, 9.f);
        };
        tools[toolSettings].icon = [] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)  // sliders
        {
            g.setColour (c);
            const float knob[] { 9.f, 3.f, 7.f };
            for (int i = 0; i < 3; ++i)
            {
                const float y = r.getY() + 2.f + 5.f * (float) i;
                g.fillRect (r.getX(), y, r.getWidth(), 1.5f);
                g.fillRect (r.getX() + knob[i], y - 1.5f, 3.f, 4.5f);
            }
        };

        const char* tips[] { "Replace sample", "Solo", "Mute", "Delete loop", "Loop and slice settings" };
        for (int i = 0; i < kTools; ++i)
        {
            tools[(size_t) i].setTooltip (tips[i]);
            addChildComponent (tools[(size_t) i]);
        }
    }
};
}
