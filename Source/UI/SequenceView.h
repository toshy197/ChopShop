#pragma once

// The Sequence tab: toolbar, cell grid, per-cell bar, Rnd / Clear menu and preset picker.
#include "Theme.h"
#include "../Core/Patterns.h"

namespace ui
{
namespace pat = cs::patterns;

// Applies `fn` to the cell, or with `all` to every unlocked cell.
inline void forCells (cs::Project& p, int cell, bool all, const std::function<void (cs::Cell&)>& fn)
{
    auto& cells = p.pattern.cells;
    if (all)
    {
        for (auto& c : cells)
            if (! c.locked) fn (c);
    }
    else if (cell >= 0 && cell < (int) cells.size())
        fn (cells[(size_t) cell]);
}

//==============================================================================
struct CellGrid : juce::Component, juce::DragAndDropTarget, juce::TooltipClient
{
    enum class Zone { none, empty, body, leftEdge, rightEdge, fadeIn, fadeOut, curveIn, curveOut, gate, slide };

    Context& ctx;
    Zone zone = Zone::none, hoverZone = Zone::none;
    std::vector<float> downSlides;   // every cell's Cell::slide when a slide drag began
    int active = -1, dropStep = -1, hoverStep = -1;
    juce::Point<float> downAt;
    float downValue = 0.f;
    float shownHead = -1.f, shownGate = 1.f;   // playhead and Gate macro, as last drawn
    double viewFirst = 0.0, viewSpan = 0.0;   // steps in view; 0 = the whole pattern
    std::function<void()> viewChanged;

    explicit CellGrid (Context& c) : ctx (c)
    {
        shownGate = gateMacro();
        setWantsKeyboardFocus (true);
    }

    // Double-click inside a cell cuts it on the grid line nearest the pointer. The second part keeps
    // the slice and plays on from the cut, so the cut alone does not change the sound.
    int cutLine (int i, float x) const
    {
        const auto& c = pattern().cells[(size_t) i];
        if (c.locked || c.pid < 0 || c.length < 2) return -1;
        return juce::jlimit (c.start + 1, c.endStep() - 1, juce::roundToInt (stepPos (x)));
    }
    void cut (int i, float x)
    {
        const int step = cutLine (i, x);
        if (step < 0) return;
        const double bpm = ctx.proc.currentBpm();
        ctx.edit ([&] (cs::Project& p) { ctx.selectedCell = pat::cutCell (p, i, step, bpm); });
    }

    // Delete removes the selected cell and selects the one after it, so it can be pressed again.
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.getKeyCode() != juce::KeyPress::deleteKey && k.getKeyCode() != juce::KeyPress::backspaceKey) return false;
        const int i = ctx.selectedCell;
        if (i < 0 || i >= (int) pattern().cells.size()) return true;
        ctx.edit ([i] (cs::Project& p) { pat::deleteCell (p, i); });
        const int n = (int) pattern().cells.size();
        ctx.selectedCell = n == 0 ? -1 : juce::jmin (i, n - 1);
        if (ctx.changed) ctx.changed();
        return true;
    }

    float gateMacro() const { return ctx.proc.apvts.getRawParameterValue (ids::gate)->load(); }

    // The playhead and the Gate macro change without an edit: repaint only what they touch.
    void tick()
    {
        if (const float gate = gateMacro(); gate != shownGate) { shownGate = gate; repaint(); }
        const float head = ctx.proc.engine.player.playheadStep();
        if (head == shownHead) return;
        repaintHead (shownHead);
        repaintHead (head);
        shownHead = head;
    }
    void repaintHead (float head)
    {
        if (head >= 0.f)
            repaint ((int) std::floor (xOfStep (head)) - 6, 0, 13, getHeight());
    }

    static constexpr float kTop = 19.f;   // the bar.beat numbers above the cells

    const cs::Pattern& pattern() const { return ctx.view.pattern; }

    // The part of the pattern in view. Wheel zooms around the pointer, Shift-wheel or sideways
    // scrolls; SequenceView draws a bar under the lane that shows and moves the view.
    double shownSteps() const { const double total = pattern().totalSteps(); return viewSpan > 0.0 ? juce::jmin (viewSpan, total) : total; }
    double firstStep() const  { return juce::jlimit (0.0, juce::jmax (0.0, pattern().totalSteps() - shownSteps()), viewFirst); }
    bool zoomed() const       { return shownSteps() < pattern().totalSteps(); }
    float stepWidth() const   { return (float) (getWidth() / shownSteps()); }
    float xOfStep (double step) const { return (float) ((step - firstStep()) * stepWidth()); }
    double stepPos (float x) const    { return firstStep() + x / stepWidth(); }
    int stepAt (float x) const        { return juce::jlimit (0, pattern().totalSteps() - 1, (int) std::floor (stepPos (x))); }
    juce::Rectangle<float> cellBounds (int i) const
    {
        const auto& c = pattern().cells[(size_t) i];
        return { xOfStep (c.start), 0.f, (float) c.length * stepWidth(), (float) getHeight() };
    }

    void setView (double first, double span)
    {
        const double total = pattern().totalSteps();
        span = juce::jlimit (juce::jmin (total, 4.0), total, span);   // at most four steps fill the lane
        viewSpan = span >= total ? 0.0 : span;
        viewFirst = juce::jlimit (0.0, total - span, first);
        repaint();
        if (viewChanged) viewChanged();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const double span = shownSteps();
        if (w.deltaX != 0.f || e.mods.isShiftDown())
        {
            const float delta = w.deltaX != 0.f ? w.deltaX : w.deltaY;
            setView (firstStep() - (double) delta * span * 0.5, span);
        }
        else if (w.deltaY != 0.f)
        {
            const double at = stepPos (e.position.x);
            const double next = span * (w.deltaY > 0.f ? 0.8 : 1.25);
            setView (at - (at - firstStep()) / span * next, next);
        }
    }

    // handle positions
    juce::Point<float> fadeInHandle (int i) const
    {
        const auto r = cellBounds (i);
        return { r.getX() + r.getWidth() * pattern().cells[(size_t) i].fadeIn + 3.f, kTop + 3.f };
    }
    juce::Point<float> fadeOutHandle (int i) const
    {
        const auto r = cellBounds (i);
        return { r.getRight() - r.getWidth() * pattern().cells[(size_t) i].fadeOut - 3.f, kTop + 3.f };
    }
    juce::Point<float> gateHandle (int i) const
    {
        const auto r = cellBounds (i);
        // kept inside the cell: at 100 % its position would otherwise belong to the next cell
        const float x = r.getX() + r.getWidth() * pattern().cells[(size_t) i].gate;
        return { juce::jlimit (r.getX() + 6.f, juce::jmax (r.getX() + 6.f, r.getRight() - 7.f), x), r.getHeight() - 4.f };
    }
    juce::Point<float> curveHandle (int i, bool in) const
    {
        const auto r = cellBounds (i);
        const auto& c = pattern().cells[(size_t) i];
        const float w = r.getWidth() * (in ? c.fadeIn : c.fadeOut);
        const float y = std::pow (0.5f, std::pow (2.f, 2.f * (in ? c.curveIn : c.curveOut)));
        return { in ? r.getX() + w * 0.5f : r.getRight() - w * 0.5f, kTop + (r.getHeight() - kTop) * (1.f - y) };
    }

    // The <> tab at the top of the selected cell: drag it to slide the cell's audio.
    juce::Rectangle<float> slideTab (int i) const
    {
        const auto r = cellBounds (i);
        if (r.getWidth() < 34.f) return {};
        return juce::Rectangle<float> (28.f, 15.f).withCentre ({ r.getCentreX(), kTop + 7.5f });
    }

    // Fade, curve and gate handles and the <> tab belong to the selected cell; edges and bodies to every cell.
    Zone hit (juce::Point<float> p, int& cell) const
    {
        cell = pat::cellAt (pattern(), stepAt (p.x));
        if (cell < 0) return Zone::empty;
        const auto& c = pattern().cells[(size_t) cell];
        if (c.pid < 0) return Zone::body;
        auto close = [&] (juce::Point<float> h) { return p.getDistanceFrom (h) < 8.f; };
        if (cell == ctx.selectedCell)
        {
            // the handles first: a fade can end under the tab
            if (close (fadeInHandle (cell))) return Zone::fadeIn;
            if (close (fadeOutHandle (cell))) return Zone::fadeOut;
            if (close (gateHandle (cell))) return Zone::gate;
            if (c.fadeIn > 0.04f && close (curveHandle (cell, true))) return Zone::curveIn;
            if (c.fadeOut > 0.04f && close (curveHandle (cell, false))) return Zone::curveOut;
            if (slideTab (cell).expanded (2.f).contains (p)) return Zone::slide;
        }
        const auto r = cellBounds (cell);
        if (p.x - r.getX() < 5.f) return Zone::leftEdge;
        if (r.getRight() - p.x < 5.f) return Zone::rightEdge;
        return Zone::body;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& p = pattern();
        const float w = stepWidth(), h = (float) getHeight();
        const double bpm = ctx.proc.currentBpm();   // counts for loops that are not time-stretched
        box (g, getLocalBounds(), col::lane, col::line);
        const auto clip = g.getClipBounds().toFloat();

        // step lines, stronger on the beats, with bar.beat numbers above the cells
        const int beat = juce::jmax (1, p.division / juce::jmax (1, p.beatUnit));
        const int lastStep = juce::jmin (p.totalSteps() - 1, (int) stepPos (clip.getRight()) + 1);
        const float beatWidth = w * (float) beat;
        for (int s = juce::jmax (0, (int) stepPos (clip.getX()) - beat); s <= lastStep; ++s)
        {
            const float x = xOfStep (s);
            if (s % beat == 0)
            {
                if (s > 0) { g.setColour (col::beat); g.fillRect (x, 0.f, 1.f, h); }
                if (beatWidth >= 22.f)
                    drawLabel (g, juce::String (s / p.stepsPerBar() + 1) + "." + juce::String ((s % p.stepsPerBar()) / beat + 1),
                               { (int) x + 7, 3, juce::jmin (60, (int) beatWidth - 8), 14 }, col::label, 8.f, juce::Justification::centredLeft, Weight::medium);
            }
            else if (w >= 6.f)
            {
                g.setColour (col::step);
                g.fillRect (x, 0.f, 0.6f, h);
            }
        }

        for (int i = 0; i < (int) p.cells.size(); ++i)
        {
            const auto& c = p.cells[(size_t) i];
            const auto r = cellBounds (i).withTop (kTop);
            if (! r.expanded (8.f, 20.f).intersects (clip)) continue;
            const bool selected = i == ctx.selectedCell;
            if (selected)
            {
                g.setColour (col::chosen);
                g.fillRect (r);
            }

            const auto ref = pat::refOf (ctx.view, c);
            if (c.pid >= 0 && pat::refExists (ctx.view, ref))
            {
                const auto& l = ctx.view.loops[(size_t) ref.loop];
                const int n = (int) l.starts.size();
                const int from = l.starts[(size_t) ref.slice];
                const int to = ref.slice + 1 < n ? l.starts[(size_t) ref.slice + 1] : l.end;
                const auto colour = sliceColour (ref.loop, (float) ref.slice / (float) n);
                const float hit = r.getWidth() / (float) c.repeats;
                // what a hit really plays: the slice's audio moved by the cell's slide, from the cell's
                // place in it, for as long as the hit lasts or the audio runs; mirrored round the middle of
                // the cell below the tags and the <> tab, whole, as the keyboard strip draws it. Drum lets
                // it ring past the cell, which the cell cannot show.
                const double span = pat::sourceSamplesOf (l, pat::beatsPlayed (p, l, (double) c.length / c.repeats, c.pitch, bpm));
                const double shift = juce::jlimit ((double) -from, (double) (l.source->length() - to), pat::sourceSamplesOf (l, c.slide));
                const double a = from + shift + pat::sourceSamplesOf (l, c.skip);
                const double heard = juce::jlimit (0.0, span, (double) to + shift - a);
                if (heard >= 2.0)
                {
                    juce::Graphics::ScopedSaveState keep (g);
                    g.reduceClipRegion (r.toNearestInt());
                    for (int k = 0; k < c.repeats; ++k)
                        drawWave (g, *l.source, (int) a, (int) (a + heard),
                                  { r.getX() + (float) k * hit, kTop + 15.f, (hit - 1.f) * (float) (heard / span), h - kTop - 19.f }, 1.f,
                                  colour.withAlpha (k == 0 ? 1.f : 0.65f), col::rim);
                }

                // what the gate removes; lighter on the selected cell, which the design fills whole
                const float gate = 1.f - shownGate * (1.f - c.gate);
                g.setColour (col::shade.withAlpha (selected ? 0.3f : 0.55f));
                for (int k = 0; k < c.repeats; ++k)
                    g.fillRect (r.getX() + (float) k * hit + hit * gate, kTop, hit * (1.f - gate), h - kTop);

                // fade curves
                g.setColour (col::text.withAlpha (selected ? 0.95f : 0.55f));
                for (bool in : { true, false })
                {
                    const float fade = in ? c.fadeIn : c.fadeOut;
                    if (fade <= 0.f) continue;
                    const float exponent = std::pow (2.f, 2.f * (in ? c.curveIn : c.curveOut));
                    juce::Path path;
                    for (int k = 0; k <= 24; ++k)
                    {
                        const float x = (float) k / 24.f;
                        const float px = in ? r.getX() + x * fade * r.getWidth() : r.getRight() - x * fade * r.getWidth();
                        const float py = kTop + (h - kTop) * (1.f - std::pow (x, exponent));
                        if (k == 0) path.startNewSubPath (px, py);
                        else path.lineTo (px, py);
                    }
                    g.strokePath (path, juce::PathStrokeType (1.f));
                    if (selected && fade > 0.04f)
                        g.drawEllipse (juce::Rectangle<float> (7, 7).withCentre (curveHandle (i, in)), 1.2f);
                }

                // the slice's colour down the cell's left edge
                g.setColour (colour);
                g.fillRect (r.getX(), kTop, 1.4f, h - kTop);

                juce::StringArray tags;
                if (c.bus1) tags.add ("B1");
                if (c.bus2) tags.add ("B2");
                if (c.pitch != 0) tags.add ((c.pitch > 0 ? "+" : "") + juce::String (c.pitch));
                if (c.repeats > 1) tags.add (juce::String::fromUTF8 ("\xc3\x97") + juce::String (c.repeats));
                drawLabel (g, tags.joinIntoString ("  "), r.toNearestInt().reduced (6, 0).withY ((int) kTop + 2).withHeight (12),
                           col::tag, 8.f, juce::Justification::centredLeft, Weight::semibold);
            }
            else if (c.pid < 0)
                drawLabel (g, "empty", r.toNearestInt(), col::dim, 9.f, juce::Justification::centred);

            if (c.locked)
            {
                g.setColour (col::warn.withAlpha (0.14f));
                g.fillRect (r);
                drawIconAt (g, icons::lock, { r.getRight() - 12.5f, h - 11.5f }, col::warn);
            }
            if (selected)
            {
                g.setColour (col::accent);
                g.drawRect (r.expanded (1.5f, 0.f).withTop (kTop - 1.5f).withBottom (h + 1.5f), 1.5f);
                // the handles: fades at the top corners, the gate at the bottom, a grip at the top
                g.setColour (col::text);
                if (c.pid >= 0)
                {
                    for (auto handle : { fadeInHandle (i), fadeOutHandle (i) })
                        g.fillRect (juce::Rectangle<float> (5, 5).withCentre (handle));
                    juce::Path tri;
                    const auto gh = gateHandle (i);
                    tri.addTriangle (gh.x - 5.f, h, gh.x + 5.f, h, gh.x, h - 6.f);
                    g.fillPath (tri);
                }
                if (const auto tab = slideTab (i); c.pid >= 0 && ! tab.isEmpty())   // <>: slide the audio
                {
                    const bool on = hoverZone == Zone::slide || zone == Zone::slide;
                    g.setColour (on ? col::accent.withAlpha (0.35f) : col::well);
                    g.fillRoundedRectangle (tab, 3.f);
                    g.setColour (col::accent);
                    g.drawRoundedRectangle (tab, 3.f, 1.f);
                    juce::Path chevrons;
                    const auto m = tab.getCentre();
                    chevrons.startNewSubPath (m.x - 3.f, m.y - 3.5f);
                    chevrons.lineTo (m.x - 6.5f, m.y);
                    chevrons.lineTo (m.x - 3.f, m.y + 3.5f);
                    chevrons.startNewSubPath (m.x + 3.f, m.y - 3.5f);
                    chevrons.lineTo (m.x + 6.5f, m.y);
                    chevrons.lineTo (m.x + 3.f, m.y + 3.5f);
                    g.setColour (col::text);
                    g.strokePath (chevrons, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    if (c.slide != 0.f)   // moved audio: a dot beside the tab
                        g.fillEllipse (juce::Rectangle<float> (4.f, 4.f).withCentre ({ tab.getRight() + 5.f, tab.getCentreY() }));
                }
            }
        }

        if (hoverStep >= 0 && pat::cellAt (p, hoverStep) < 0)
            drawText (g, "+", juce::Rectangle<float> (xOfStep (hoverStep), kTop, w, h - kTop).toNearestInt(), col::dim, 24.f);
        if (dropStep >= 0)
        {
            const int i = pat::cellAt (p, dropStep);
            const auto r = i >= 0 ? cellBounds (i).withTop (kTop) : juce::Rectangle<float> (xOfStep (dropStep), kTop, w, h - kTop);
            g.setColour (col::accent);
            g.drawRect (r, 2.f);
        }

        // the playhead: a glow in the first slice colour (cyan), a line in the text colour and a head on top
        if (shownHead >= 0.f)
        {
            const float x = xOfStep (shownHead);
            g.setColour (col::lit.withAlpha (0.35f));
            g.fillRect (x - 2.f, 0.f, 5.f, h);
            g.setColour (col::text);
            g.fillRect (x, 0.f, 1.5f, h);
            juce::Path head;
            head.addTriangle (x - 3.25f, 0.f, x + 4.75f, 0.f, x + 0.75f, 6.f);
            g.fillPath (head);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        int cell = -1;
        const auto z = hit (e.position, cell);
        const int step = z == Zone::empty ? stepAt (e.position.x) : -1;
        if (step != hoverStep || (z == Zone::slide) != (hoverZone == Zone::slide)) { hoverStep = step; repaint(); }
        hoverZone = z;
        if (z == Zone::slide) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); return; }
        setMouseCursor (z == Zone::leftEdge || z == Zone::rightEdge || z == Zone::fadeIn || z == Zone::fadeOut || z == Zone::gate
                            ? juce::MouseCursor::LeftRightResizeCursor
                            : z == Zone::curveIn || z == Zone::curveOut ? juce::MouseCursor::UpDownResizeCursor
                                                                        : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { hoverStep = -1; hoverZone = Zone::none; repaint(); }

    // what the pointer is over can do; the <> tab's text follows the original's
    juce::String getTooltip() override
    {
        const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
        switch (hoverZone)
        {
            case Zone::slide:    return "Drag: slide the audio" + dot + "Alt: every cell together" + dot + "Ctrl: move the slice" + dot + "double-click: back in place";
            case Zone::body:     return "Click: hear it" + dot + "drag: move it (onto a cell: swap)" + dot + "double-click: cut on the grid" + dot + "right-click: lock";
            case Zone::leftEdge:
            case Zone::rightEdge: return "Drag: start or end of the cell";
            case Zone::fadeIn:   return "Fade in" + dot + "Ctrl: every cell" + dot + "double-click: none";
            case Zone::fadeOut:  return "Fade out" + dot + "Ctrl: every cell" + dot + "double-click: none";
            case Zone::curveIn:
            case Zone::curveOut: return "Drag up or down: fade curve" + dot + "Ctrl: every cell" + dot + "double-click: straight";
            case Zone::gate:     return "Gate: how much of the cell sounds" + dot + "Ctrl: every cell" + dot + "double-click: all";
            case Zone::empty:    return "Double-click: new cell" + dot + "right-click: lock the gap" + dot + "or drop a slice from the circles";
            default:             return {};
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isShowing()) grabKeyboardFocus();   // never off screen in use; the UI test drives it without a window
        zone = hit (e.position, active);
        downAt = e.position;
        ctx.beginGesture();
        ctx.selectedCell = active;

        if (active >= 0)
        {
            const auto& c = pattern().cells[(size_t) active];
            if (e.mods.isPopupMenu())    // right click: lock
            {
                const int step = c.start;
                ctx.edit ([step] (cs::Project& p) { pat::toggleLock (p, step); });
                zone = Zone::none;
                return;
            }
            downValue = zone == Zone::curveIn ? c.curveIn : zone == Zone::curveOut ? c.curveOut : 0.f;
            downSlides.clear();
            for (auto& k : pattern().cells) downSlides.push_back (k.slide);
            const auto ref = pat::refOf (ctx.view, c);
            // heard the way the sequence plays it: at the cell's pitch and gain, through its buses,
            // from its place in the slice
            if (zone == Zone::body && ref.valid()) ctx.proc.engine.player.preview (ref, (float) c.pitch, c.gainDb, c.bus1, c.bus2, c.skip, c.slide);
        }
        else if (e.mods.isPopupMenu())   // right click on a gap: lock it
        {
            const int step = stepAt (e.position.x);
            ctx.edit ([step] (cs::Project& p) { pat::toggleLock (p, step); });
            zone = Zone::none;
            return;
        }
        if (ctx.changed) ctx.changed();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (active < 0 || active >= (int) pattern().cells.size() || e.getDistanceFromDragStart() < 3) return;
        const auto& c = pattern().cells[(size_t) active];
        const auto r = cellBounds (active);
        const float x = juce::jlimit (0.f, 1.f, (e.position.x - r.getX()) / juce::jmax (1.f, r.getWidth()));
        const bool all = e.mods.isCommandDown();
        const int i = active;
        const int step = juce::roundToInt (stepPos (e.position.x));

        switch (zone)
        {
            case Zone::fadeIn:
            {
                const float v = juce::jmin (x, 1.f - c.fadeOut);
                ctx.gestureEdit ([=] (cs::Project& p) { forCells (p, i, all, [v] (cs::Cell& k) { k.fadeIn = v; }); });
                break;
            }
            case Zone::fadeOut:
            {
                const float v = juce::jmin (1.f - x, 1.f - c.fadeIn);
                ctx.gestureEdit ([=] (cs::Project& p) { forCells (p, i, all, [v] (cs::Cell& k) { k.fadeOut = v; }); });
                break;
            }
            case Zone::curveIn:
            case Zone::curveOut:
            {
                const bool in = zone == Zone::curveIn;
                const float v = juce::jlimit (-1.f, 1.f, downValue + (e.position.y - downAt.y) / 50.f);
                ctx.gestureEdit ([=] (cs::Project& p) { forCells (p, i, all, [=] (cs::Cell& k) { (in ? k.curveIn : k.curveOut) = v; }); });
                break;
            }
            case Zone::gate:
            {
                const float v = juce::jmax (0.05f, x);
                ctx.gestureEdit ([=] (cs::Project& p) { forCells (p, i, all, [v] (cs::Cell& k) { k.gate = v; }); });
                break;
            }
            case Zone::rightEdge:
                if (step - c.start != c.length)
                    ctx.gestureEdit ([=] (cs::Project& p) { pat::resizeCell (p, i, p.pattern.cells[(size_t) i].start, step - p.pattern.cells[(size_t) i].start); });
                break;
            case Zone::leftEdge:
                if (step != c.start && step < c.endStep())
                    ctx.gestureEdit ([=] (cs::Project& p)
                    {
                        const int end = p.pattern.cells[(size_t) i].endStep();
                        const int lo = i > 0 ? p.pattern.cells[(size_t) i - 1].endStep() : 0;
                        const int start = juce::jlimit (lo, end - 1, step);
                        pat::resizeCell (p, i, start, end - start);
                    });
                break;
            case Zone::body:
                dropStep = stepAt (e.position.x);   // moving the cell: show the target
                repaint();
                break;
            case Zone::slide:
                if (e.mods.isCommandDown())          // Ctrl: move the slice, shown like a moved cell
                {
                    dropStep = stepAt (e.position.x);
                    repaint();
                }
                else
                {
                    if (dropStep >= 0) { dropStep = -1; repaint(); }
                    slide (e.position.x - downAt.x, e.mods.isAltDown());
                }
                break;
            default: break;
        }
    }

    // Moves the audio under the cell (or with `every`, under every cell) by the pointer's travel:
    // right brings earlier audio in, as if the waveform were pulled along. Each cell keeps its
    // slice's audio inside the loop.
    void slide (float pixels, bool every)
    {
        const double steps = pixels / juce::jmax (1.f, stepWidth());
        const double bpm = ctx.proc.currentBpm();
        const int one = active;
        const auto before = downSlides;
        ctx.gestureEdit ([=] (cs::Project& p)
        {
            for (int k = 0; k < (int) p.pattern.cells.size() && k < (int) before.size(); ++k)
            {
                auto& c = p.pattern.cells[(size_t) k];
                if (k != one && (! every || c.locked)) continue;   // as Ctrl on the handles: locked cells stay
                const auto ref = pat::refOf (p, c);
                if (! pat::refExists (p, ref)) continue;
                const auto& l = p.loops[(size_t) ref.loop];
                float lo = 0.f, hi = 0.f;
                pat::slideRange (p, c, lo, hi);
                const float moved = (float) pat::beatsPlayed (p.pattern, l, steps, c.pitch, bpm);
                c.slide = juce::jlimit (lo, hi, before[(size_t) k] - moved);
            }
        });
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool moving = zone == Zone::body || (zone == Zone::slide && e.mods.isCommandDown());
        if (moving && dropStep >= 0 && e.getDistanceFromDragStart() >= 3)
        {
            const int from = active, to = dropStep;
            if (pat::cellAt (pattern(), to) != from)
                ctx.edit ([&] (cs::Project& p) { ctx.selectedCell = pat::moveCell (p, from, to); });
        }
        else if (zone == Zone::slide && e.getDistanceFromDragStart() >= 3 && active >= 0 && active < (int) pattern().cells.size())
        {
            const auto& c = pattern().cells[(size_t) active];   // hear where it landed
            const auto ref = pat::refOf (ctx.view, c);
            if (ref.valid()) ctx.proc.engine.player.preview (ref, (float) c.pitch, c.gainDb, c.bus1, c.bus2, c.skip, c.slide);
        }
        zone = Zone::none;
        dropStep = -1;
        if (ctx.changed) ctx.changed();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        int cell = -1;
        const auto z = hit (e.position, cell);
        const bool all = e.mods.isCommandDown();
        auto reset = [&] (const std::function<void (cs::Cell&)>& fn)
        {
            ctx.edit ([&] (cs::Project& p) { forCells (p, cell, all, fn); });
        };
        switch (z)
        {
            case Zone::fadeIn:   reset ([] (cs::Cell& c) { c.fadeIn = 0.f; }); break;
            case Zone::fadeOut:  reset ([] (cs::Cell& c) { c.fadeOut = 0.f; }); break;
            case Zone::curveIn:  reset ([] (cs::Cell& c) { c.curveIn = 0.f; }); break;
            case Zone::curveOut: reset ([] (cs::Cell& c) { c.curveOut = 0.f; }); break;
            case Zone::gate:     reset ([] (cs::Cell& c) { c.gate = 1.f; }); break;
            case Zone::slide:
                ctx.edit ([&] (cs::Project& p) { forCells (p, cell, e.mods.isAltDown(), [] (cs::Cell& c) { c.slide = 0.f; }); });
                break;
            case Zone::empty:    // add a cell in a gap
            {
                const int step = stepAt (e.position.x);
                ctx.edit ([&] (cs::Project& p) { ctx.selectedCell = pat::addCell (p, step, ctx.proc.random()); });
                break;
            }
            default:             // cut a cell in two
                if (cell >= 0) cut (cell, e.position.x);
        }
        zone = Zone::none;
    }

    // slices dragged from the circles
    bool isInterestedInDragSource (const SourceDetails& d) override { return draggedSlice (d.description).valid(); }
    void itemDragMove (const SourceDetails& d) override { dropStep = stepAt ((float) d.localPosition.x); repaint(); }
    void itemDragExit (const SourceDetails&) override   { dropStep = -1; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        const auto ref = draggedSlice (d.description);
        const int step = stepAt ((float) d.localPosition.x);
        dropStep = -1;
        ctx.edit ([&] (cs::Project& p)
        {
            int cell = pat::cellAt (p.pattern, step);
            if (cell < 0) cell = pat::addCell (p, step, ctx.proc.random());
            pat::setCellSlice (p, cell, ref);
            ctx.selectedCell = cell;
        });
    }
};

//==============================================================================
// Controls for the selected cell. Ctrl-drag changes every unlocked cell.
struct CellBar : juce::Component
{
    Context& ctx;
    Btn bus1 { "BUS 1", {} }, bus2 { "BUS 2", {} }, lock { "Lock", {} }, shuffle { "Shuffle", {} }, copy { "Copy", {} }, remove { "Delete", {} };
    Drag pitch, repeats, gate, gain;

    explicit CellBar (Context& c) : ctx (c)
    {
        bus1.isOn = [this] { auto* k = cell(); return k != nullptr && k->bus1; };
        bus2.isOn = [this] { auto* k = cell(); return k != nullptr && k->bus2; };
        lock.isOn = [this] { auto* k = cell(); return k != nullptr && k->locked; };
        bus1.onClick = [this] { toggle ([] (cs::Cell& k, bool v) { k.bus1 = v; }, bus1.isOn()); };
        bus2.onClick = [this] { toggle ([] (cs::Cell& k, bool v) { k.bus2 = v; }, bus2.isOn()); };
        lock.onClick = [this]
        {
            if (auto* k = cell()) { const int step = k->start; ctx.edit ([step] (cs::Project& p) { pat::toggleLock (p, step); }); }
        };
        shuffle.onClick = [this]
        {
            const int i = ctx.selectedCell;
            ctx.edit ([this, i] (cs::Project& p) { pat::shuffleCell (p, i, ctx.proc.random()); });
            if (auto* k = cell()) ctx.proc.engine.player.preview (pat::refOf (ctx.view, *k), (float) k->pitch, k->gainDb, k->bus1, k->bus2, k->skip, k->slide);
        };
        copy.onClick = [this] { const int i = ctx.selectedCell; ctx.edit ([i] (cs::Project& p) { pat::copyToNext (p, i); }); };
        remove.onClick = [this]
        {
            const int i = ctx.selectedCell;
            ctx.selectedCell = -1;
            ctx.edit ([i] (cs::Project& p) { pat::deleteCell (p, i); });
        };

        value (pitch, "st", -24, 24, 0, [] (const cs::Cell& k) { return (float) k.pitch; }, [] (cs::Cell& k, float v) { k.pitch = juce::roundToInt (v); });
        value (repeats, "re", 1, 8, 1, [] (const cs::Cell& k) { return (float) k.repeats; }, [] (cs::Cell& k, float v) { k.repeats = juce::roundToInt (v); });
        value (gate, "gt", 5, 100, 100, [] (const cs::Cell& k) { return k.gate * 100.f; }, [] (cs::Cell& k, float v) { k.gate = v / 100.f; });
        value (gain, "dB", -24, 12, 0, [] (const cs::Cell& k) { return k.gainDb; }, [] (cs::Cell& k, float v) { k.gainDb = v; });
        // signed and multiplied as in the design: +0 st, x1 re, +0 dB
        pitch.show = [] (float v) { const int x = juce::roundToInt (-24.f + v * 48.f); return (x >= 0 ? "+" : "") + juce::String (x) + " st"; };
        repeats.show = [] (float v) { return juce::String::fromUTF8 ("\xc3\x97") + juce::String (juce::roundToInt (1.f + v * 7.f)) + " re"; };
        gain.show = [] (float v) { const int x = juce::roundToInt (-24.f + v * 36.f); return (x >= 0 ? "+" : "") + juce::String (x) + " dB"; };

        bus1.text (10.f, col::soft);
        bus2.text (10.f, col::soft);
        bus1.look = bus2.look = Btn::Look::chip;
        const icons::Icon* glyphs[] { &icons::lock, &icons::shuffle, &icons::copy, &icons::trash };
        const char* tips[] { "Lock: Randomize and Slices leave this cell alone (right-click a cell does the same)", "Shuffle: another slice in this cell",
                             "Copy this cell onto the next one", "Delete the cell (or the Delete key)" };
        Btn* icons_[] { &lock, &shuffle, &copy, &remove };
        for (int i = 0; i < 4; ++i)
        {
            icons_[i]->label = {};
            icons_[i]->glyph = glyphs[i];
            icons_[i]->glyphScale = 15.f / iconSize (*glyphs[i]).x;   // 15 px in the design
            icons_[i]->look = Btn::Look::flat;
            icons_[i]->setTooltip (tips[i]);
        }

        bus1.setTooltip ("Send this cell to bus 1 and its effects");
        bus2.setTooltip ("Send this cell to bus 2 and its effects");
        pitch.setTooltip ("Pitch of this cell, in semitones (it also plays faster or slower). Ctrl-drag: every cell");
        repeats.setTooltip ("Repeats: the cell plays its slice this many times, evenly. Ctrl-drag: every cell");
        gate.setTooltip ("Gate: how much of the cell sounds. Ctrl-drag: every cell");
        gain.setTooltip ("Level of this cell. Ctrl-drag: every cell");

        for (auto* comp : std::initializer_list<juce::Component*> { &bus1, &bus2, &pitch, &repeats, &gate, &gain, &lock, &shuffle, &copy, &remove })
            addAndMakeVisible (comp);
    }

    static constexpr int kBarWidth = 576;

    const cs::Cell* cell() const
    {
        const int i = ctx.selectedCell;
        return i >= 0 && i < (int) ctx.view.pattern.cells.size() ? &ctx.view.pattern.cells[(size_t) i] : nullptr;
    }

    void toggle (const std::function<void (cs::Cell&, bool)>& set, bool wasOn)
    {
        const int i = ctx.selectedCell;
        const bool all = juce::ModifierKeys::currentModifiers.isCommandDown();
        ctx.edit ([&] (cs::Project& p) { forCells (p, i, all, [&] (cs::Cell& k) { set (k, ! wasOn); }); });
    }

    void value (Drag& d, const char* unit, float lo, float hi, float def,
                std::function<float (const cs::Cell&)> get, std::function<void (cs::Cell&, float)> set)
    {
        d.def = (def - lo) / (hi - lo);
        d.pixels = 140.f;
        d.steps = juce::roundToInt (hi - lo);
        d.get = [this, lo, hi, get, def] { auto* k = cell(); return ((k != nullptr ? get (*k) : def) - lo) / (hi - lo); };
        d.show = [lo, hi, unit] (float v) { return juce::String (juce::roundToInt (lo + v * (hi - lo))) + " " + unit; };
        d.begin = [this] { ctx.beginGesture(); };
        d.set = [this, lo, hi, set] (float v, const juce::ModifierKeys& mods)
        {
            if (cell() == nullptr) return;
            const float x = std::round (lo + v * (hi - lo));
            const int i = ctx.selectedCell;
            const bool all = mods.isCommandDown();
            ctx.gestureEdit ([&] (cs::Project& p) { forCells (p, i, all, [&] (cs::Cell& k) { set (k, x); }); });
        };
        d.frame = false;
        d.points = 10.f;
    }

    void refresh()
    {
        setVisible (cell() != nullptr);
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }
    void paint (juce::Graphics& g) override { rbox (g, getLocalBounds().toFloat(), col::bar, col::barEdge); }
    // As the design: six fields, then the icons 45 apart; 576 x 31.
    void resized() override
    {
        const int widths[] { 51, 51, 61, 59, 59, 65 };
        int x = 7;
        Btn* bus[] { &bus1, &bus2 };
        Drag* values[] { &pitch, &repeats, &gate, &gain };
        for (int i = 0; i < 6; ++i)
        {
            juce::Component* c = i < 2 ? static_cast<juce::Component*> (bus[i]) : static_cast<juce::Component*> (values[i - 2]);
            c->setBounds (x, 4, widths[i], 23);
            x += widths[i] + 5;
        }
        int i = 0;
        for (auto* b : { &lock, &shuffle, &copy, &remove })
            b->setBounds (398 + 45 * i++ - 6, 4, 40, 23);
    }
};

//==============================================================================
// Randomize / Clear: 334 x 350 above the Rnd / Clear button, as the design.
struct RndClearPanel : Popover
{
    Context& ctx;
    Btn fadeIn, fadeOut, everything { "Rnd all", {} }, clearAll { "Clear all", {} },
        clearSequence { "Clear Sequence", {} };
    std::array<Btn, 5> rnd, clear;
    bool& allowIn;
    bool& allowOut;

    RndClearPanel (Context& c, bool& in, bool& out) : Popover ("Randomize / Clear", false), ctx (c), allowIn (in), allowOut (out)
    {
        fadeIn.glyph = &icons::fadeIn;
        fadeOut.glyph = &icons::fadeOut;
        fadeIn.setTooltip ("Rnd makes fades in");
        fadeOut.setTooltip ("Rnd makes fades out");
        fadeIn.isOn = [this] { return allowIn; };
        fadeOut.isOn = [this] { return allowOut; };
        fadeIn.onClick = [this] { allowIn = ! allowIn; repaint(); };
        fadeOut.onClick = [this] { allowOut = ! allowOut; repaint(); };

        using Fn = std::function<void (cs::Project&)>;
        auto& random = ctx.proc.random();
        const std::array<Fn, 5> randomise {
            [this, &random] (cs::Project& p) { pat::randomizeFades (p, random, allowIn, allowOut); },
            [&random] (cs::Project& p) { pat::randomizeGates (p, random); },
            [&random] (cs::Project& p) { pat::randomizeRepeats (p, random); },
            [this, &random] (cs::Project& p)
            {
                const auto m = ctx.proc.macros();
                const int range = m.rndPitch > 0.f ? juce::roundToInt (m.rndPitch * 24.f) : 12;
                pat::randomizePitch (p, random, m.scale, range, m.bipolar, m.notes);
            },
            [&random] (cs::Project& p) { pat::randomizeBusFx (p, random); } };
        const std::array<Fn, 5> wipe { pat::clearFades, pat::clearGates, pat::clearRepeats, pat::clearPitch, pat::clearBusFx };

        for (size_t i = 0; i < 5; ++i)
        {
            rnd[i].label = "Rnd";
            clear[i].label = "Clear";
            sparkle (rnd[i], 21, 22);
            clear[i].text (10.f, col::soft);
            rnd[i].onClick = [this, f = randomise[i]] { ctx.edit (f); };
            clear[i].onClick = [this, f = wipe[i]] { ctx.edit (f); };
            addAndMakeVisible (rnd[i]);
            addAndMakeVisible (clear[i]);
        }
        everything.onClick = [this, randomise] { ctx.edit ([&] (cs::Project& p) { for (int i = 0; i < 4; ++i) randomise[(size_t) i] (p); }); };
        clearAll.onClick = [this] { ctx.edit (pat::clearModifiers); };
        clearSequence.onClick = [this] { ctx.selectedCell = -1; ctx.edit (pat::clearSequence); };
        sparkle (everything, 8, 10);
        clearAll.text (10.f, col::soft);
        clearSequence.text (10.f, col::soft);
        for (auto* comp : std::initializer_list<juce::Component*> { &fadeIn, &fadeOut, &everything, &clearAll, &clearSequence })
            addAndMakeVisible (comp);
    }

    // "Rnd ✧": the label, then the small sparkle
    static void sparkle (Btn& b, int left, int right)
    {
        b.text (10.f, col::soft);
        b.glyph = &icons::rndPitch;
        b.glyphAfter = true;
        b.glyphScale = 12.f / 16.f;   // the design's text sparkle: about 9 px across, open in the middle
        b.padLeft = left;
        b.padRight = right;
    }

    // rows: four modifiers 42 apart, Everything and Bus FX below dividers
    static int rowY (int row) { constexpr int y[] { 57, 99, 141, 183, 235, 277 }; return y[row]; }

    void paint (juce::Graphics& g) override
    {
        Popover::paint (g);
        const char* names[] { "Fades", "Gates", "Repeats", "Slice pitch", "Everything", "Bus FX" };
        for (int i = 0; i < 6; ++i)
            drawLabel (g, names[i], { 16, rowY (i), 90, 29 }, col::text, 10.f);
        g.setColour (col::divider);
        g.fillRect (16, 223, getWidth() - 32, 1);
        g.fillRect (16, 274, getWidth() - 32, 1);
    }
    void resized() override
    {
        placeClose (15.f, 16, 18);
        auto place = [] (juce::Component& a, juce::Component& b, int row)
        {
            a.setBounds (166, rowY (row), 78, 29);
            b.setBounds (244, rowY (row), 74, 29);
        };
        fadeIn.setBounds (61, rowY (0) + 3, 24, 23);
        fadeOut.setBounds (89, rowY (0) + 3, 24, 23);
        for (int i = 0; i < 4; ++i) place (rnd[(size_t) i], clear[(size_t) i], i);
        place (everything, clearAll, 4);
        place (rnd[4], clear[4], 5);
        clearSequence.setBounds (16, 316, getWidth() - 32, 25);
    }
};

//==============================================================================
// The design's Patterns panel: Rhythms (by feel) and Slice Patterns (by group) in one scrolling
// list with section headers. The feel and group buttons jump to their section. Randomize makes a
// rhythm of about as many hits as the Slices slider says, or picks a pattern of the group in view.
struct PresetPanel : Popover
{
    Context& ctx;
    Btn randomize { "Randomize", {} }, rhythmsTab { "Rhythms", {} }, slicesTab { "Slice Patterns", {} },
        sortBox { "Complexity", {} };
    std::array<Btn, pat::kFeels> feels;
    std::array<Btn, pat::kSliceGroups> groups;
    Drag density;

    // kept while the plugin runs, so the panel opens as it was left
    static inline bool slicesShown = false;
    static inline float densityValue = 0.5f;      // 8 hits a bar
    static inline int sortMode = 0;               // complexity, hits, slices

    static constexpr int kRowH = 28, kHeaderH = 24, kFreeH = 33, kListBottom = 404;
    struct Entry { enum Kind { header, preset, free } kind; int value, y, h; };
    std::vector<Entry> entries;
    int contentH = 0, hover = -1, section = 0;
    float scroll = 0.f;
    bool draggingBar = false;

    explicit PresetPanel (Context& c) : Popover ("Patterns", false), ctx (c)
    {
        RndClearPanel::sparkle (randomize, 24, 24);
        randomize.text (11.f, col::soft);
        randomize.onClick = [this] { randomizeNow(); };
        randomize.setTooltip ("A new rhythm of the feel in view, or a pattern of the group in view");
        closeButton.look = Btn::Look::box;
        closeButton.glyphScale = 8.f / iconSize (icons::close).x;

        rhythmsTab.isOn = [] { return ! slicesShown; };
        slicesTab.isOn = [] { return slicesShown; };
        rhythmsTab.onClick = [this] { showTab (false); };
        slicesTab.onClick = [this] { showTab (true); };
        for (auto* b : { &rhythmsTab, &slicesTab }) b->text (11.f, col::soft);

        for (int f = 0; f < pat::kFeels; ++f)
        {
            auto& b = feels[(size_t) f];
            b.label = pat::feelName ((pat::Feel) f);
            b.text (11.f, col::soft);
            b.isOn = [this, f] { return section == f; };
            b.onClick = [this, f] { jumpTo (f); };
        }
        for (int g = 0; g < pat::kSliceGroups; ++g)
        {
            auto& b = groups[(size_t) g];
            b.label = pat::groupName (g);
            b.text (10.5f, col::soft);
            b.isOn = [this, g] { return section == g; };
            b.onClick = [this, g] { jumpTo (g); };
        }

        density.style = Drag::Style::slider;
        density.name = "Slices";
        density.def = 0.5f;
        density.steps = 14;
        density.get = [] { return densityValue; };
        density.set = [] (float v, const juce::ModifierKeys&) { densityValue = v; };
        density.show = [] (float v) { return "Approx. " + juce::String (hitsFor (v)) + (hitsFor (v) == 1 ? " hit" : " hits"); };
        density.setTooltip ("How many hits a bar Randomize makes");

        sortBox.text (11.f, col::text);
        sortBox.onClick = [this] { chooseSort(); };

        for (auto* comp : std::initializer_list<juce::Component*> { &randomize, &rhythmsTab, &slicesTab, &density, &sortBox })
            addAndMakeVisible (comp);
        for (auto& b : feels) addAndMakeVisible (b);
        for (auto& b : groups) addAndMakeVisible (b);

        // open where the current pattern is
        const int current = ctx.view.pattern.preset;
        if (current >= 0) slicesShown = ! pat::isRhythm (current);
        build();
        if (current >= 0) reveal (current);
    }

    static int hitsFor (float v) { return 1 + juce::roundToInt (v * 14.f); }

    int listTop() const { return slicesShown ? 201 : 178; }
    int viewH() const   { return kListBottom - listTop(); }
    float maxScroll() const { return (float) juce::jmax (0, contentH - viewH()); }

    // The order of one group's patterns under the chosen sort; ties keep the complexity order.
    static std::vector<int> sortedGroup (int g)
    {
        auto list = pat::slicePatternsOf (g);
        if (sortMode == 1)
            std::stable_sort (list.begin(), list.end(), [] (int a, int b) { return pat::presetHitCount (a) < pat::presetHitCount (b); });
        else if (sortMode == 2)
            std::stable_sort (list.begin(), list.end(), [] (int a, int b) { return pat::presetSliceCount (a) < pat::presetSliceCount (b); });
        return list;
    }

    void build()
    {
        entries.clear();
        int y = 0;
        auto add = [&] (Entry::Kind k, int value, int h) { entries.push_back ({ k, value, y, h }); y += h; };
        if (! slicesShown)
            for (int f = 0; f < pat::kFeels; ++f)
            {
                add (Entry::header, f, kHeaderH + (f > 0 ? 8 : 0));
                for (int i : pat::rhythmsOf ((pat::Feel) f)) add (Entry::preset, i, kRowH);
            }
        else
        {
            add (Entry::free, 0, kFreeH);
            for (int g = 0; g < pat::kSliceGroups; ++g)
            {
                add (Entry::header, g, kHeaderH + (g > 0 ? 8 : 0));
                for (int i : sortedGroup (g)) add (Entry::preset, i, kRowH);
            }
        }
        contentH = y + 4;
        scroll = juce::jlimit (0.f, maxScroll(), scroll);
        hover = -1;
        sortBox.label = juce::StringArray { "Complexity", "Hits", "Slices" }[sortMode];
        resized();
        followScroll();
    }

    void showTab (bool slices)
    {
        if (slices == slicesShown) return;
        slicesShown = slices;
        scroll = 0.f;
        build();
        repaint();
    }

    void jumpTo (int which)
    {
        for (auto& e : entries)
            if (e.kind == Entry::header && e.value == which)
                scroll = juce::jlimit (0.f, maxScroll(), (float) e.y);
        section = which;
        hover = -1;
        repaint();
    }

    // The section whose rows fill the top of the list.
    void followScroll()
    {
        for (auto& e : entries)
            if (e.kind == Entry::header && (float) e.y <= scroll + 1.f)
                section = e.value;
    }

    juce::Rectangle<int> entryBounds (const Entry& e) const
    {
        return { 8, listTop() + e.y - juce::roundToInt (scroll), 392, e.h };
    }

    // Shows the preset's tab and row, and returns the row.
    juce::Rectangle<int> item (int preset)
    {
        const bool slices = ! pat::isRhythm (preset);
        if (slices != slicesShown) { slicesShown = slices; scroll = 0.f; build(); }
        for (auto& e : entries)
            if (e.kind == Entry::preset && e.value == preset)
            {
                if ((float) e.y < scroll || (float) (e.y + e.h) > scroll + (float) viewH())
                {
                    scroll = juce::jlimit (0.f, maxScroll(), (float) (e.y + e.h - viewH() / 2));
                    followScroll();
                    repaint();
                }
                return entryBounds (e).withHeight (kRowH - 1);
            }
        return {};
    }
    void reveal (int preset) { item (preset); }

    int entryAt (juce::Point<int> p) const
    {
        if (p.y < listTop() || p.y >= kListBottom || p.x < 8 || p.x >= 400) return -1;
        for (size_t i = 0; i < entries.size(); ++i)
            if (entries[i].kind != Entry::header && entryBounds (entries[i]).contains (p)) return (int) i;
        return -1;
    }

    void paint (juce::Graphics& g) override
    {
        Popover::paint (g);
        if (slicesShown)
            drawLabel (g, "Sort", { 16, 169, 50, 16 }, col::soft, 10.f);

        {
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (0, listTop(), getWidth(), viewH());
            const int current = ctx.view.pattern.preset;
            for (size_t i = 0; i < entries.size(); ++i)
            {
                const auto& e = entries[i];
                const auto r = entryBounds (e);
                if (r.getBottom() < listTop() || r.getY() > kListBottom) continue;
                if (e.kind == Entry::header)
                {
                    const auto name = slicesShown ? pat::groupName (e.value) : pat::feelName ((pat::Feel) e.value);
                    drawLabel (g, name.toUpperCase(), { 16, r.getBottom() - 18, 200, 11 }, col::dim, 9.f,
                               juce::Justification::centredLeft, Weight::semibold, 0.08f);
                }
                else if (e.kind == Entry::free)
                {
                    const auto box = r.withHeight (29).toFloat();
                    rbox (g, box, (int) i == hover ? col::on : col::chosen, juce::Colours::transparentBlack);
                    drawLabel (g, "Free", { 16, r.getY() + 8, 100, 14 }, col::text, 10.5f, juce::Justification::centredLeft, Weight::semibold);
                    drawLabel (g, "Any slice, anywhere", { 200, r.getY() + 8, 171, 14 }, col::dim, 9.5f, juce::Justification::centredRight);
                }
                else
                    paintRow (g, e.value, r.withHeight (kRowH - 1), e.value == current, (int) i == hover);
            }
        }

        // scroll bar
        const juce::Rectangle<float> track (405.f, 205.f, 2.f, 191.f);
        g.setColour (col::lane);
        g.fillRoundedRectangle (track, 1.f);
        if (maxScroll() > 0.f)
        {
            const float h = juce::jmax (20.f, track.getHeight() * (float) viewH() / (float) contentH);
            const float y = track.getY() + (track.getHeight() - h) * scroll / maxScroll();
            g.setColour (col::thumb);
            g.fillRoundedRectangle (track.withY (y).withHeight (h), 1.f);
        }
    }

    void paintRow (juce::Graphics& g, int preset, juce::Rectangle<int> r, bool selected, bool over)
    {
        if (selected || over)
            rbox (g, r.toFloat(), selected ? col::chosen : col::panel.brighter (0.06f), juce::Colours::transparentBlack);
        drawLabel (g, pat::presetName (preset), { 16, r.getY() + 7, 220, 13 }, selected ? col::text : col::soft, 10.f);

        // the hits on the preset's own length; slice patterns colour each slice
        const auto& palette = activeTheme.marks;
        cs::Pattern shape;
        shape.division = pat::presetDivision (preset);
        shape.bars = pat::presetBars (preset);
        const auto cells = pat::presetCells (preset, shape);
        const float x0 = 254.f, w = 132.f, step = w / (float) shape.totalSteps();
        const bool rhythm = pat::isRhythm (preset);
        for (auto& c : cells)
        {
            g.setColour (rhythm ? col::accent : palette[c.pid % 5]);
            g.fillRoundedRectangle (x0 + (float) c.start * step, (float) r.getY() + 13.f,
                                    juce::jmax (1.5f, (float) c.length * step - 2.f), 5.f, 2.5f);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (slicesShown)
            drawIconAt (g, icons::chevronDown, { 309.f, 176.f }, col::soft, 10.f / iconSize (icons::chevronDown).x);
    }

    void resized() override
    {
        randomize.setBounds (240, 10, 132, 28);
        closeButton.setBounds (380, 10, 25, 28);
        rhythmsTab.setBounds (16, 52, 189, 30);
        slicesTab.setBounds (211, 52, 189, 30);
        for (int f = 0; f < pat::kFeels; ++f)
        {
            feels[(size_t) f].setBounds (16 + 130 * f, 94, 124, 27);
            feels[(size_t) f].setVisible (! slicesShown);
        }
        for (int g = 0; g < pat::kSliceGroups; ++g)
        {
            groups[(size_t) g].setBounds (16 + 97 * (g % 4), 94 + 31 * (g / 4), 91, 25);
            groups[(size_t) g].setVisible (slicesShown);
        }
        density.setBounds (16, 137, 384, 32);
        density.setVisible (! slicesShown);
        sortBox.setBounds (80, 162, 320, 28);
        sortBox.setVisible (slicesShown);
    }

    void chooseSort()
    {
        juce::PopupMenu m;
        const char* names[] { "Complexity", "Hits", "Slices" };
        for (int i = 0; i < 3; ++i) m.addItem (i + 1, names[i], true, i == sortMode);
        const juce::Component::SafePointer<PresetPanel> self (this);
        m.setLookAndFeel (&getLookAndFeel());   // the theme's colours, not JUCE's default
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sortBox), [self] (int r)
        {
            if (self == nullptr || r <= 0) return;
            sortMode = r - 1;
            self->build();
            self->repaint();
        });
    }

    void randomizeNow()
    {
        auto& rng = ctx.proc.random();
        if (! slicesShown)
        {
            const auto feel = (pat::Feel) section;
            const int hits = hitsFor (densityValue);
            ctx.edit ([feel, hits, &rng] (cs::Project& p) { pat::randomRhythm (p, feel, hits, rng); });
        }
        else
        {
            auto list = pat::slicePatternsOf (section);
            list.erase (std::remove (list.begin(), list.end(), ctx.view.pattern.preset), list.end());
            const int preset = list[(size_t) rng.nextInt ((int) list.size())];
            ctx.edit ([preset, &rng] (cs::Project& p) { pat::applyPreset (p, preset, rng); });
            reveal (preset);
        }
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = entryAt (e.getPosition());
        if (i != hover) { hover = i; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        draggingBar = e.x >= 398 && e.y >= 200 && e.y < kListBottom && maxScroll() > 0.f;
        if (draggingBar) mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! draggingBar) return;
        scroll = juce::jlimit (0.f, maxScroll(), ((float) e.y - 205.f) / 191.f * (float) contentH - (float) viewH() * 0.5f);
        followScroll();
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (draggingBar) { draggingBar = false; return; }
        const int i = entryAt (e.getPosition());
        if (i < 0) return;
        auto& rng = ctx.proc.random();
        const auto& entry = entries[(size_t) i];
        if (entry.kind == Entry::free)
            ctx.edit ([&rng] (cs::Project& p) { pat::freeSlices (p, rng); });
        else
        {
            const int preset = entry.value;
            ctx.edit ([preset, &rng] (cs::Project& p) { pat::applyPreset (p, preset, rng); });
        }
        repaint();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.y < listTop() - 4) return;
        scroll = juce::jlimit (0.f, maxScroll(), scroll - w.deltaY * 240.f);
        followScroll();
        hover = entryAt (e.getPosition());
        repaint();
    }
};

//==============================================================================
struct SequenceView : juce::Component
{
    Context& ctx;
    Btn choose, previous, next, random, gridLeft, gridRight, shiftMode { "Grid", {} },
        half, twice, lock, gridSettings, rndClear { "Rnd / Clear", {} };
    Drag swing, division, beats, unit, bars;
    CellGrid grid;
    CellBar bar;
    bool fadeIn = true, fadeOut = true;
    bool shiftBySlice = false;        // the arrows move the sounds along the cells, not the whole sequence
    bool showGrid = true;             // the grid settings (Swing to the length lock) are shown
    bool shownRunning = false;
    std::function<void()> openPresets, openRndClear;

    explicit SequenceView (Context& c) : ctx (c), grid (c), bar (c)
    {
        const auto left = juce::String::fromUTF8 ("\xe2\x80\xb9"), right = juce::String::fromUTF8 ("\xe2\x80\xba");
        previous.label = gridLeft.label = left;
        next.label = gridRight.label = right;
        half.label = juce::String::fromUTF8 ("\xc3\xb7") + "2";
        twice.label = juce::String::fromUTF8 ("\xc3\x97") + "2";
        for (auto* b : { &choose, &previous, &next, &gridLeft, &gridRight, &shiftMode, &half, &twice, &rndClear })
            b->text (11.f, col::soft);
        choose.glyph = rndClear.glyph = &icons::chevronDown;
        choose.glyphAfter = rndClear.glyphAfter = true;
        choose.padLeft = 12;
        choose.padRight = 7;      // chevron box as in the design file
        rndClear.padLeft = 14;
        rndClear.padRight = 9;
        random.glyph = &icons::rndPitch;   // the design's 16 px sparkle
        lock.glyph = &icons::lock;
        gridSettings.glyph = &icons::sliders;

        grid.viewChanged = [this] { refresh(); };
        choose.onClick = [this] { if (openPresets) openPresets(); };
        previous.onClick = [this] { applyPreset (-1); };
        next.onClick = [this] { applyPreset (1); };
        random.onClick = [this]
        {
            auto& rng = ctx.proc.random();
            ctx.edit ([&rng] (cs::Project& p) { pat::applyPreset (p, pat::randomPreset (p, rng), rng); });
        };
        random.setTooltip ("Randomize: another pattern of the kind shown (a rhythm or a slice pattern), with new slices");
        previous.setTooltip ("The previous pattern in the Patterns list");
        next.setTooltip ("The next pattern in the Patterns list");
        choose.setTooltip ("Patterns: rhythms and slice patterns to pick from");
        rndClear.setTooltip ("Randomize or clear the cells' fades, gates, repeats, pitch and buses");
        swing.setTooltip ("Swing: every second grid step comes late");
        gridLeft.onClick = [this] { shift (-1); };
        gridRight.onClick = [this] { shift (1); };
        shiftMode.onClick = [this] { shiftBySlice = ! shiftBySlice; showShiftMode(); };
        showShiftMode();
        // as the original: double speed and half speed of the whole sequence
        half.isEnabledNow = [this] { return pat::speedBlock (ctx.view.pattern, true) == pat::SpeedBlock::none; };
        twice.isEnabledNow = [this] { return pat::speedBlock (ctx.view.pattern, false) == pat::SpeedBlock::none; };
        half.onClick = [this] { ctx.edit ([] (cs::Project& p) { pat::changeSpeed (p, true); }); };
        twice.onClick = [this] { ctx.edit ([] (cs::Project& p) { pat::changeSpeed (p, false); }); };
        // the number of bars: more bars repeat the pattern, fewer cut it off
        bars.def = 0.f;
        bars.steps = 7;
        bars.pixels = 90.f;
        bars.get = [this] { return (float) (ctx.view.pattern.bars - 1) / 7.f; };
        bars.show = [] (float v) { const int b = 1 + juce::roundToInt (v * 7.f); return juce::String (b) + (b == 1 ? " bar" : " bars"); };
        bars.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int b = 1 + juce::roundToInt (v * 7.f);
            if (b != ctx.view.pattern.bars) ctx.edit ([b] (cs::Project& p) { pat::setBars (p, b); });
        };
        bars.setTooltip ("Length in bars: more bars repeat the pattern, fewer cut it off. Drag or use the wheel");
        showBarTips();
        lock.isOn = [this] { return ctx.view.pattern.lengthLocked; };
        lock.onClick = [this] { ctx.edit ([] (cs::Project& p) { p.pattern.lengthLocked = ! p.pattern.lengthLocked; }); };
        lock.setTooltip ("Lock the length: Randomize keeps the number of bars");
        gridSettings.isOn = [this] { return showGrid; };
        gridSettings.onClick = [this] { showGrid = ! showGrid; resized(); repaint(); };
        gridSettings.setTooltip ("Show or hide the grid settings");
        rndClear.onClick = [this] { if (openRndClear) openRndClear(); };

        swing.def = 0.f;
        swing.get = [this] { return ctx.view.pattern.swing; };
        swing.show = [] (float v) { return juce::String (juce::roundToInt (v * 100.f)) + "%"; };
        swing.begin = [this] { ctx.beginGesture(); };
        swing.set = [this] (float v, const juce::ModifierKeys&) { ctx.gestureEdit ([v] (cs::Project& p) { p.pattern.swing = v; }); };

        // 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
        static constexpr int grids[] { 4, 8, 12, 16, 24, 32 };
        static constexpr const char* gridNames[] { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
        division.def = 3.f / 5.f;
        division.pixels = 120.f;
        division.steps = 5;
        division.get = [this]
        {
            const auto* at = std::find (std::begin (grids), std::end (grids), ctx.view.pattern.division);
            return (float) (at == std::end (grids) ? 3 : at - std::begin (grids)) / 5.f;
        };
        division.show = [] (float v) { return juce::String (gridNames[juce::roundToInt (v * 5.f)]); };
        division.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int d = grids[juce::roundToInt (v * 5.f)];
            if (d != ctx.view.pattern.division) ctx.edit ([d] (cs::Project& p) { pat::changeDivision (p, d); });
        };
        division.setTooltip ("Grid: the note value of one step (T: triplet). Drag or use the wheel");

        beats.def = 3.f / 15.f;
        beats.steps = 15;
        beats.get = [this] { return (float) (ctx.view.pattern.beatsPerBar - 1) / 15.f; };
        beats.show = [] (float v) { return juce::String (1 + juce::roundToInt (v * 15.f)); };
        beats.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int b = 1 + juce::roundToInt (v * 15.f);
            if (b != ctx.view.pattern.beatsPerBar) ctx.edit ([b] (cs::Project& p) { pat::setTimeSignature (p, b, p.pattern.beatUnit); });
        };
        // 1, 2, 4, 8, 16
        unit.def = 0.5f;
        unit.pixels = 80.f;
        unit.steps = 4;
        unit.get = [this] { return (float) std::log2 ((float) juce::jlimit (1, 16, ctx.view.pattern.beatUnit)) / 4.f; };
        unit.show = [] (float v) { return juce::String (1 << juce::roundToInt (v * 4.f)); };
        unit.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int u = 1 << juce::roundToInt (v * 4.f);
            if (u != ctx.view.pattern.beatUnit) ctx.edit ([u] (cs::Project& p) { pat::setTimeSignature (p, p.pattern.beatsPerBar, u); });
        };
        beats.setTooltip ("Time signature: beats in a bar");
        unit.setTooltip ("Time signature: the note value of a beat");

        for (auto* comp : std::initializer_list<juce::Component*> { &choose, &previous, &next, &random, &swing, &gridLeft, &shiftMode, &gridRight,
                 &half, &twice, &bars, &division, &beats, &unit, &lock, &gridSettings, &rndClear, &grid })
            addAndMakeVisible (comp);
        addChildComponent (bar);
    }

    void shift (int by)
    {
        const bool slices = shiftBySlice;
        ctx.edit ([slices, by] (cs::Project& p) { if (slices) pat::shiftSlices (p, by); else pat::shiftGrid (p, by); });
    }

    void showShiftMode()
    {
        shiftMode.label = shiftBySlice ? "Slice" : "Grid";
        const auto tip = juce::String (shiftBySlice ? "Slice: the rhythm stays, the slices move one cell along"
                                                    : "Grid: the whole sequence moves one grid step")
                         + juce::String::fromUTF8 (" \xc2\xb7 click the middle to switch");
        for (auto* b : { &gridLeft, &shiftMode, &gridRight }) b->setTooltip (tip);
        shiftMode.repaint();
    }

    // the bar buttons say why they cannot be used
    void showBarTips()
    {
        const auto& p = ctx.view.pattern;
        half.setTooltip (pat::speedBlock (p, true) == pat::SpeedBlock::none
                             ? (p.bars > 1 ? "Double speed: everything twice as fast, in half the bars"
                                           : "Double speed: everything twice as fast, played twice in the bar")
                             : "Double speed: a cell would be shorter than a 1/32 step");
        twice.setTooltip (pat::speedBlock (p, false) == pat::SpeedBlock::none ? "Half speed: twice as long"
                                                                              : "Half speed: the pattern would be longer than 8 bars");
    }

    void applyPreset (int delta)
    {
        // in the Patterns panel's order
        const int next_ = pat::neighbourPreset (ctx.view.pattern.preset, delta);
        ctx.edit ([this, next_] (cs::Project& p) { pat::applyPreset (p, next_, ctx.proc.random()); });
    }

    void refresh()
    {
        choose.label = ctx.view.pattern.preset < 0 ? juce::String::fromUTF8 ("Choose\xe2\x80\xa6") : pat::presetName (ctx.view.pattern.preset);
        bar.refresh();
        showBarTips();
        if (bar.cell() != nullptr)
        {
            // under the selected cell, clear of the text on either side
            const auto r = grid.cellBounds (ctx.selectedCell);
            const int w = CellBar::kBarWidth;
            bar.setTopLeftPosition (juce::jlimit (228, juce::jmax (228, 1128 - w), grid.getX() + (int) r.getCentreX() - w / 2), grid.getBottom() + 15);
        }
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }

    // The transport only shows in the status line.
    void tick()
    {
        grid.tick();
        if (const bool running = ctx.proc.isRunning(); running != shownRunning) { shownRunning = running; repaint (statusArea()); }
    }
    juce::Rectangle<int> statusArea() const { return { 1130, 159, 134, 18 }; }

    juce::Rectangle<float> viewBar() const { return { (float) grid.getX(), (float) grid.getBottom() + 4.f, (float) grid.getWidth(), 3.f }; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::lower);
        g.setColour (col::line);
        g.fillRect (0, 0, getWidth(), 1);

        // the view bar under the lane
        const auto b = viewBar();
        const double total = ctx.view.pattern.totalSteps();
        g.setColour (col::track);
        g.fillRoundedRectangle (b, 1.5f);
        g.setColour (col::thumb);
        g.fillRoundedRectangle ({ b.getX() + b.getWidth() * (float) (grid.firstStep() / total), b.getY(),
                                  juce::jmax (4.f, b.getWidth() * (float) (grid.shownSteps() / total)), b.getHeight() }, 1.5f);

        if (showGrid)
        {
            drawLabel (g, "Swing", { 486, 12, 44, 28 }, col::dim, 10.f, juce::Justification::centredRight);

            drawLabel (g, "/", { 930, 12, 16, 28 }, col::dim, 11.f, juce::Justification::centred);
        }

        // what the selected cell is, or how to use the lane
        const auto* c = bar.cell();
        const auto ref = c != nullptr ? pat::refOf (ctx.view, *c) : cs::SliceRef {};
        const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
        juce::String title ("SEQUENCE"), hint ("Double-click: cut on the grid or add" + dot + "right-click: lock" + dot
                                               + "ctrl-drag: every cell" + dot + "wheel: zoom" + dot + "shift-wheel: scroll");
        if (c != nullptr)
        {
            title = pat::refExists (ctx.view, ref) ? "SLICE " + juce::String (ref.slice + 1) + (ctx.view.loadedCount() > 1 ? dot + "LOOP " + juce::String (ref.loop + 1) : juce::String())
                                                   : juce::String (c->locked ? "LOCKED GAP" : "EMPTY");
            hint = "Drag: move" + dot + "right-click: lock";   // 210 px left of the cell bar
        }
        drawLabel (g, title, { 16, 157, 400, 14 }, col::accent, 9.f, juce::Justification::centredLeft, Weight::semibold, 0.1f);
        drawLabel (g, hint, { 16, 174, c != nullptr ? 210 : 1100, 14 }, col::dim, 9.f);

        const auto status = statusArea();
        g.setColour (shownRunning ? col::accent : col::faint);
        g.fillEllipse (juce::Rectangle<float> (5.f, 5.f).withCentre ({ (float) status.getX() + 17.f, (float) status.getCentreY() }));
        drawLabel (g, shownRunning ? "PLAYING" : "STOPPED", status.withTrimmedLeft (25), shownRunning ? col::accent : col::faint,
                   9.f, juce::Justification::centredLeft, Weight::semibold, 0.1f);
    }

    // dragging the bar under the lane moves the view
    void showAround (float x)
    {
        const auto b = viewBar();
        const double total = ctx.view.pattern.totalSteps(), span = grid.shownSteps();
        grid.setView ((double) ((x - b.getX()) / b.getWidth()) * total - span * 0.5, span);
    }
    void mouseDown (const juce::MouseEvent& e) override { draggingView = grid.zoomed() && viewBar().expanded (0.f, 5.f).contains (e.position); if (draggingView) showAround (e.position.x); }
    void mouseDrag (const juce::MouseEvent& e) override { if (draggingView) showAround (e.position.x); }
    bool draggingView = false;

    // As the design, relative to the panel's top at y 520.
    void resized() override
    {
        const int y = 12, h = 28;
        choose.setBounds (16, y, 132, h);
        previous.setBounds (148, y, 25, h);
        next.setBounds (173, y, 25, h);
        random.setBounds (204, y, 30, h);

        swing.setBounds (542, y, 44, h);
        gridLeft.setBounds (599, y, 28, h);
        shiftMode.setBounds (626, y, 48, h);
        gridRight.setBounds (673, y, 28, h);
        half.setBounds (714, y, 31, h);
        twice.setBounds (745, y, 31, h);
        bars.setBounds (782, y, 50, h);   // where the design writes the bar count
        division.setBounds (837, y, 50, h);
        beats.setBounds (900, y, 30, h);
        unit.setBounds (946, y, 30, h);
        lock.setBounds (986, y, 30, h);
        gridSettings.setBounds (1020, y, 30, h);
        rndClear.setBounds (1061, y, 203, h);
        for (auto* comp : std::initializer_list<juce::Component*> { &swing, &gridLeft, &shiftMode, &gridRight, &half, &twice, &bars, &division, &beats, &unit, &lock })
            comp->setVisible (showGrid);

        grid.setBounds (16, 52, getWidth() - 32, 86);
        bar.setSize (CellBar::kBarWidth, 31);
        refresh();
    }
};
}