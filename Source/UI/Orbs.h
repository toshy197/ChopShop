#pragma once

// One circle per loaded loop: every dot is a slice, lines trace the sequence through them.
#include "Theme.h"
#include "../Core/Patterns.h"

namespace ui
{
struct Orbs : juce::Component, juce::DragAndDropTarget
{
    Context& ctx;
    Btn choose { "Choose a loop", {} }, add { "+ Add a sample", {} };
    std::function<void()> openLibrary;
    std::function<void (int)> selectLoop;

    explicit Orbs (Context& c) : ctx (c)
    {
        choose.textSize = 15.f;
        choose.onClick = add.onClick = [this] { if (openLibrary) openLibrary(); };
        addChildComponent (choose);
        addChildComponent (add);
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

    void refresh()
    {
        const int n = ctx.view.loadedCount();
        choose.setVisible (n == 0);
        add.setVisible (n > 0 && n < cs::kMaxLoops && ctx.selectedLoop < 0);
        repaint();
    }

    void resized() override
    {
        choose.setBounds (getLocalBounds().withSizeKeepingCentre (170, 42).translated (0, 60));
        add.setBounds (getWidth() / 2 - 75, getHeight() - 26, 150, 22);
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

        const cs::SliceRef playing { ctx.proc.engine.player.playingLoop(), ctx.proc.engine.player.playingSlice() };
        for (int slot : used)
        {
            const auto b = orbBounds (slot);
            const auto& loop = ctx.view.loops[(size_t) slot];
            g.setGradientFill ({ juce::Colour (0xff2a1a55).withAlpha (0.75f), b.getCentre(),
                                 juce::Colour (0xff12082a).withAlpha (0.75f), b.getBottomRight(), true });
            g.fillEllipse (b);
            g.setColour (ctx.selectedLoop == slot ? col::accent : col::line);
            g.drawEllipse (b, ctx.selectedLoop == slot ? 2.f : 1.f);

            const int n = (int) loop.starts.size();
            g.setColour (col::dim.withAlpha (loop.mute ? 0.3f : 0.8f));
            for (int i = 0; i < n; ++i)
                g.fillEllipse (juce::Rectangle<float> (4, 4).withCentre (dotPosition ({ slot, i })));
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
            const bool now = ref == playing && ctx.proc.engine.player.activeVoices() > 0;
            g.setColour (sliceColour (ref.loop, (float) ref.slice / (float) ctx.view.loops[(size_t) ref.loop].starts.size())
                             .withAlpha (0.35f));
            g.fillEllipse (juce::Rectangle<float> (now ? 24.f : 14.f, now ? 24.f : 14.f).withCentre (p));
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (p));
        }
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
        g.setColour (sliceColour (ref.loop, (float) ref.slice / (float) ctx.view.loops[(size_t) ref.loop].starts.size()));
        g.fillEllipse (2.f, 2.f, 14.f, 14.f);
        dnd->startDragging (sliceDrag (ref), this, juce::ScaledImage (dot));
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() >= 5 || sliceAt (e.position).valid()) return;
        const int slot = orbAt (e.position);
        if (selectLoop) selectLoop (slot);
    }

    bool isInterestedInDragSource (const SourceDetails&) override { return false; }
    void itemDropped (const SourceDetails&) override {}
};
}
