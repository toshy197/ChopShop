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
struct CellGrid : juce::Component, juce::DragAndDropTarget
{
    enum class Zone { none, empty, body, leftEdge, rightEdge, fadeIn, fadeOut, curveIn, curveOut, gate };

    Context& ctx;
    Zone zone = Zone::none;
    int active = -1, dropStep = -1, hoverStep = -1;
    juce::Point<float> downAt;
    float downValue = 0.f;

    explicit CellGrid (Context& c) : ctx (c) {}

    const cs::Pattern& pattern() const { return ctx.view.pattern; }
    float stepWidth() const            { return (float) getWidth() / (float) pattern().totalSteps(); }
    int stepAt (float x) const         { return juce::jlimit (0, pattern().totalSteps() - 1, (int) (x / stepWidth())); }
    juce::Rectangle<float> cellBounds (int i) const
    {
        const auto& c = pattern().cells[(size_t) i];
        return { (float) c.start * stepWidth(), 0.f, (float) c.length * stepWidth(), (float) getHeight() };
    }

    // handle positions
    juce::Point<float> fadeInHandle (int i) const
    {
        const auto r = cellBounds (i);
        return { r.getX() + r.getWidth() * pattern().cells[(size_t) i].fadeIn + 4.f, 6.f };
    }
    juce::Point<float> fadeOutHandle (int i) const
    {
        const auto r = cellBounds (i);
        return { r.getRight() - r.getWidth() * pattern().cells[(size_t) i].fadeOut - 4.f, 6.f };
    }
    juce::Point<float> gateHandle (int i) const
    {
        const auto r = cellBounds (i);
        // kept inside the cell: at 100 % its position would otherwise belong to the next cell
        const float x = r.getX() + r.getWidth() * pattern().cells[(size_t) i].gate;
        return { juce::jlimit (r.getX() + 6.f, juce::jmax (r.getX() + 6.f, r.getRight() - 7.f), x), r.getHeight() - 7.f };
    }
    juce::Point<float> curveHandle (int i, bool in) const
    {
        const auto r = cellBounds (i);
        const auto& c = pattern().cells[(size_t) i];
        const float w = r.getWidth() * (in ? c.fadeIn : c.fadeOut);
        const float y = std::pow (0.5f, std::pow (2.f, 2.f * (in ? c.curveIn : c.curveOut)));
        return { in ? r.getX() + w * 0.5f : r.getRight() - w * 0.5f, r.getHeight() * (1.f - y) };
    }

    Zone hit (juce::Point<float> p, int& cell) const
    {
        cell = pat::cellAt (pattern(), stepAt (p.x));
        if (cell < 0) return Zone::empty;
        const auto& c = pattern().cells[(size_t) cell];
        if (c.pid < 0) return Zone::body;
        auto close = [&] (juce::Point<float> h) { return p.getDistanceFrom (h) < 8.f; };
        if (close (fadeInHandle (cell))) return Zone::fadeIn;
        if (close (fadeOutHandle (cell))) return Zone::fadeOut;
        if (close (gateHandle (cell))) return Zone::gate;
        if (c.fadeIn > 0.04f && close (curveHandle (cell, true))) return Zone::curveIn;
        if (c.fadeOut > 0.04f && close (curveHandle (cell, false))) return Zone::curveOut;
        const auto r = cellBounds (cell);
        if (p.x - r.getX() < 5.f) return Zone::leftEdge;
        if (r.getRight() - p.x < 5.f) return Zone::rightEdge;
        return Zone::body;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& p = pattern();
        const float w = stepWidth(), h = (float) getHeight();
        box (g, getLocalBounds(), col::space);
        const int beat = juce::jmax (1, p.division / juce::jmax (1, p.beatUnit));
        for (int s = 1; s < p.totalSteps(); ++s)
        {
            g.setColour (col::line.withAlpha (s % p.stepsPerBar() == 0 ? 1.f : s % beat == 0 ? 0.6f : 0.22f));
            g.fillRect ((float) s * w, 0.f, 1.f, h);
        }

        for (int i = 0; i < (int) p.cells.size(); ++i)
        {
            const auto& c = p.cells[(size_t) i];
            const auto r = cellBounds (i).reduced (0.5f, 0.f);
            const bool selected = i == ctx.selectedCell;
            if (selected)
            {
                g.setColour (col::line.withAlpha (0.5f));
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
                for (int k = 0; k < c.repeats; ++k)
                {
                    g.setColour (colour.withAlpha (k == 0 ? 1.f : 0.65f));
                    drawWave (g, *l.source, from, to, { r.getX() + (float) k * hit, 14.f, hit - 1.f, h - 28.f });
                }

                // what the gate removes
                const float gate = 1.f - ctx.proc.apvts.getRawParameterValue (ids::gate)->load() * (1.f - c.gate);
                g.setColour (juce::Colours::black.withAlpha (0.55f));
                for (int k = 0; k < c.repeats; ++k)
                    g.fillRect (r.getX() + (float) k * hit + hit * gate, 1.f, hit * (1.f - gate), h - 2.f);

                // fade curves
                g.setColour (juce::Colours::white.withAlpha (0.9f));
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
                        const float py = h * (1.f - std::pow (x, exponent));
                        if (k == 0) path.startNewSubPath (px, py);
                        else path.lineTo (px, py);
                    }
                    g.strokePath (path, juce::PathStrokeType (1.2f));
                    if (selected && fade > 0.04f)
                        g.drawEllipse (juce::Rectangle<float> (7, 7).withCentre (curveHandle (i, in)), 1.2f);
                }

                g.setColour (selected ? juce::Colours::white : col::accent);
                g.fillRect (r.getX(), 0.f, 1.5f, h);
                for (auto handle : { fadeInHandle (i), fadeOutHandle (i) })
                    g.fillRect (juce::Rectangle<float> (7, 7).withCentre (handle));
                juce::Path tri;
                const auto gh = gateHandle (i);
                tri.addTriangle (gh.x - 5.f, h - 1.f, gh.x + 5.f, h - 1.f, gh.x, h - 11.f);
                g.fillPath (tri);

                if (c.repeats > 1)
                    drawText (g, "x" + juce::String (c.repeats), r.toNearestInt().removeFromBottom (16), col::text, 11.f);
                juce::String tags;
                if (c.bus1) tags << "B1 ";
                if (c.bus2) tags << "B2 ";
                if (c.pitch != 0) tags << (c.pitch > 0 ? "+" : "") << c.pitch;
                drawText (g, tags, r.toNearestInt().reduced (10, 1).removeFromTop (14), col::text, 10.f, juce::Justification::centredLeft);
            }
            else if (c.pid < 0)
                drawText (g, "empty", r.toNearestInt(), col::dim, 11.f);

            if (c.locked)
            {
                g.setColour (col::warn.withAlpha (0.18f));
                g.fillRect (r);
                drawText (g, "LOCK", r.toNearestInt().withTrimmedTop ((int) h - 30).withHeight (14), col::warn, 10.f, juce::Justification::centred, true);
            }
            if (selected)
            {
                g.setColour (col::accent);
                g.drawRect (r, 1.f);
            }
        }

        if (hoverStep >= 0 && pat::cellAt (p, hoverStep) < 0)
            drawText (g, "+", juce::Rectangle<float> ((float) hoverStep * w, 0.f, w, h).toNearestInt(), col::dim, 24.f);
        if (dropStep >= 0)
        {
            const int i = pat::cellAt (p, dropStep);
            const auto r = i >= 0 ? cellBounds (i) : juce::Rectangle<float> ((float) dropStep * w, 0.f, w, h);
            g.setColour (col::accent);
            g.drawRect (r, 2.f);
        }

        const float head = ctx.proc.engine.player.playheadStep();
        if (head >= 0.f)
        {
            g.setColour (juce::Colours::white);
            g.fillRect (head * w, 0.f, 1.5f, h);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        int cell = -1;
        const auto z = hit (e.position, cell);
        const int step = z == Zone::empty ? stepAt (e.position.x) : -1;
        if (step != hoverStep) { hoverStep = step; repaint(); }
        setMouseCursor (z == Zone::leftEdge || z == Zone::rightEdge || z == Zone::fadeIn || z == Zone::fadeOut || z == Zone::gate
                            ? juce::MouseCursor::LeftRightResizeCursor
                            : z == Zone::curveIn || z == Zone::curveOut ? juce::MouseCursor::UpDownResizeCursor
                                                                        : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { hoverStep = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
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
            const auto ref = pat::refOf (ctx.view, c);
            if (zone == Zone::body && ref.valid()) ctx.proc.engine.player.preview (ref);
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
        const int step = juce::roundToInt (e.position.x / stepWidth());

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
            default: break;
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (zone == Zone::body && dropStep >= 0 && e.getDistanceFromDragStart() >= 3)
        {
            const int target = pat::cellAt (pattern(), dropStep);
            const int from = active;
            if (target >= 0 && target != from)
            {
                ctx.edit ([=] (cs::Project& p) { pat::swapCells (p, from, target); });
                ctx.selectedCell = target;
            }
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
            default:             // cut a cell in two, or add one in a gap
            {
                const int step = stepAt (e.position.x);
                ctx.edit ([&] (cs::Project& p) { ctx.selectedCell = pat::addCell (p, step, ctx.proc.random()); });
            }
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
            if (auto* k = cell()) ctx.proc.engine.player.preview (pat::refOf (ctx.view, *k));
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

        for (auto* comp : std::initializer_list<juce::Component*> { &bus1, &bus2, &pitch, &repeats, &gate, &gain, &lock, &shuffle, &copy, &remove })
            addAndMakeVisible (comp);
    }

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
    }

    void refresh()
    {
        setVisible (cell() != nullptr);
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }
    void paint (juce::Graphics& g) override { box (g, getLocalBounds(), col::panel); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (4, 3);
        for (auto* comp : std::initializer_list<juce::Component*> { &bus1, &bus2, &pitch, &repeats, &gate, &gain, &lock, &shuffle, &copy, &remove })
        {
            comp->setBounds (r.removeFromLeft (62));
            r.removeFromLeft (3);
        }
    }
};

//==============================================================================
struct RndClearPanel : juce::Component
{
    Context& ctx;
    Btn fadeIn { "In", {} }, fadeOut { "Out", {} }, everything { "Rnd all", {} }, clearAll { "Clear all", {} },
        clearSequence { "Clear Sequence", {} };
    std::array<Btn, 5> rnd, clear;
    bool& allowIn;
    bool& allowOut;

    RndClearPanel (Context& c, bool& in, bool& out) : ctx (c), allowIn (in), allowOut (out)
    {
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
            rnd[i].onClick = [this, f = randomise[i]] { ctx.edit (f); };
            clear[i].onClick = [this, f = wipe[i]] { ctx.edit (f); };
            addAndMakeVisible (rnd[i]);
            addAndMakeVisible (clear[i]);
        }
        everything.onClick = [this, randomise] { ctx.edit ([&] (cs::Project& p) { for (int i = 0; i < 4; ++i) randomise[(size_t) i] (p); }); };
        clearAll.onClick = [this] { ctx.edit (pat::clearModifiers); };
        clearSequence.onClick = [this] { ctx.selectedCell = -1; ctx.edit (pat::clearSequence); };
        for (auto* comp : std::initializer_list<juce::Component*> { &fadeIn, &fadeOut, &everything, &clearAll, &clearSequence })
            addAndMakeVisible (comp);
    }

    static int rowY (int row) { return 8 + row * 30 + (row >= 4 ? 8 : 0) + (row >= 5 ? 8 : 0); }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        const char* names[] { "Fades", "Gates", "Repeats", "Slice pitch", "Everything", "Bus FX" };
        for (int i = 0; i < 6; ++i)
            drawText (g, names[i], { 10, rowY (i), 90, 26 }, col::text, 13.f, juce::Justification::centredLeft);
    }
    void resized() override
    {
        auto place = [this] (juce::Component& a, juce::Component& b, int row)
        {
            a.setBounds (getWidth() - 140, rowY (row), 66, 26);
            b.setBounds (getWidth() - 72, rowY (row), 64, 26);
        };
        fadeIn.setBounds (62, rowY (0), 30, 26);
        fadeOut.setBounds (94, rowY (0), 34, 26);
        for (int i = 0; i < 4; ++i) place (rnd[(size_t) i], clear[(size_t) i], i);
        place (everything, clearAll, 4);
        place (rnd[4], clear[4], 5);
        clearSequence.setBounds (8, rowY (6) + 4, getWidth() - 16, 30);
    }
};

//==============================================================================
struct PresetPanel : juce::Component
{
    Context& ctx;
    int hover = -1;
    Btn inOrder { "In order", {} };
    std::function<void()> done;

    explicit PresetPanel (Context& c) : ctx (c)
    {
        inOrder.setTooltip ("Every slice of a loop in its original place, on the current grid");
        inOrder.isEnabledNow = [this] { return ctx.view.loadedCount() > 0; };
        inOrder.onClick = [this] { chooseInOrder(); };
        addAndMakeVisible (inOrder);
    }

    void layOutInOrder (int slot)
    {
        ctx.edit ([slot] (cs::Project& p) { pat::layOutInOrder (p, slot); });
        if (done) done();
    }

    // With one loop it goes straight in; with more, a menu asks which.
    void chooseInOrder()
    {
        juce::PopupMenu menu;
        int only = -1, count = 0;
        for (int i = 0; i < cs::kMaxLoops; ++i)
            if (ctx.view.loops[(size_t) i].loaded())
            {
                menu.addItem (i + 1, ctx.view.loops[(size_t) i].name);
                only = i;
                ++count;
            }
        if (count == 1) return layOutInOrder (only);
        if (count == 0) return;
        const juce::Component::SafePointer<PresetPanel> self (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&inOrder),
                            [self] (int result) { if (self != nullptr && result > 0) self->layOutInOrder (result - 1); });
    }

    void resized() override { inOrder.setBounds (getWidth() - 96, 2, 88, 20); }

    juce::Rectangle<int> item (int preset) const
    {
        const bool rhythm = preset < pat::kRhythmPresets;
        const int row = rhythm ? preset : preset - pat::kRhythmPresets;
        const int w = getWidth() / 2;
        return { rhythm ? 0 : w, 24 + row * 24, w, 24 };
    }
    int presetAt (juce::Point<int> p) const
    {
        for (int i = 0; i < pat::kPresets; ++i)
            if (item (i).contains (p)) return i;
        return -1;
    }
    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        drawText (g, "Rhythms", { 8, 4, 100, 18 }, col::dim, 12.f, juce::Justification::centredLeft);
        drawText (g, "Slice patterns", { getWidth() / 2 + 8, 4, 140, 18 }, col::dim, 12.f, juce::Justification::centredLeft);
        for (int i = 0; i < pat::kPresets; ++i)
        {
            const auto r = item (i);
            if (i == hover || i == ctx.view.pattern.preset)
            {
                g.setColour (i == hover ? col::line : col::raised);
                g.fillRect (r);
            }
            drawText (g, pat::presetName (i), r.withWidth (120).translated (8, 0), col::text, 11.5f, juce::Justification::centredLeft);

            // one picture of the pattern: same colour = same slice
            cs::Pattern shape;
            const auto cells = pat::presetCells (i, shape);
            const float x0 = (float) r.getX() + 134.f, w = (float) r.getWidth() - 142.f;
            const float step = w / (float) shape.totalSteps();
            for (auto& c : cells)
            {
                g.setColour (i < pat::kRhythmPresets ? col::accent : sliceColour (0, (float) (c.pid % 6) / 6.f));
                g.fillRect (x0 + (float) c.start * step, (float) r.getY() + 6.f, juce::jmax (1.f, (float) c.length * step - 1.f), 12.f);
            }
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { hover = presetAt (e.getPosition()); repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = presetAt (e.getPosition());
        if (i < 0) return;
        ctx.edit ([this, i] (cs::Project& p) { pat::applyPreset (p, i, ctx.proc.random()); });
        if (done) done();
    }
};

//==============================================================================
struct SequenceView : juce::Component
{
    Context& ctx;
    Btn choose, previous { "<", {} }, next { ">", {} }, random { "*", {} }, gridLeft { "<", {} }, gridRight { ">", {} }, shiftMode { "Grid", {} },
        half { "/2", {} }, twice { "x2", {} }, lock { "Lock len", {} }, rndClear { "Rnd / Clear", {} };
    Drag swing, division, beats, unit;
    CellGrid grid;
    CellBar bar;
    bool fadeIn = true, fadeOut = true;
    bool shiftBySlice = false;        // the arrows move the sounds along the cells, not the whole sequence
    std::function<void()> openPresets, openRndClear;

    explicit SequenceView (Context& c) : ctx (c), grid (c), bar (c)
    {
        choose.onClick = [this] { if (openPresets) openPresets(); };
        previous.onClick = [this] { applyPreset (-1); };
        next.onClick = [this] { applyPreset (1); };
        random.onClick = [this] { applyPreset (1 + ctx.proc.random().nextInt (pat::kPresets - 1)); };
        random.setTooltip ("Random pattern");
        gridLeft.onClick = [this] { shift (-1); };
        gridRight.onClick = [this] { shift (1); };
        shiftMode.onClick = [this] { shiftBySlice = ! shiftBySlice; showShiftMode(); };
        showShiftMode();
        half.isEnabledNow = [this] { return ctx.view.pattern.bars > 1; };
        twice.isEnabledNow = [this] { return ctx.view.pattern.bars < 8; };
        half.onClick = [this] { ctx.edit ([] (cs::Project& p) { pat::setBars (p, p.pattern.bars / 2); }); };
        twice.onClick = [this] { ctx.edit ([] (cs::Project& p) { pat::setBars (p, p.pattern.bars * 2); }); };
        lock.isOn = [this] { return ctx.view.pattern.lengthLocked; };
        lock.onClick = [this] { ctx.edit ([] (cs::Project& p) { p.pattern.lengthLocked = ! p.pattern.lengthLocked; }); };
        rndClear.onClick = [this] { if (openRndClear) openRndClear(); };

        swing.name = "Swing";
        swing.def = 0.f;
        swing.get = [this] { return ctx.view.pattern.swing; };
        swing.show = [] (float v) { return juce::String (juce::roundToInt (v * 100.f)) + "%"; };
        swing.begin = [this] { ctx.beginGesture(); };
        swing.set = [this] (float v, const juce::ModifierKeys&) { ctx.gestureEdit ([v] (cs::Project& p) { p.pattern.swing = v; }); };

        division.def = 2.f / 3.f;
        division.pixels = 90.f;
        division.get = [this] { const int d = ctx.view.pattern.division; return (d >= 32 ? 3.f : d >= 16 ? 2.f : d >= 8 ? 1.f : 0.f) / 3.f; };
        division.show = [] (float v) { return "1/" + juce::String (4 << juce::roundToInt (v * 3.f)); };
        division.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int d = 4 << juce::roundToInt (v * 3.f);
            if (d != ctx.view.pattern.division) ctx.edit ([d] (cs::Project& p) { pat::changeDivision (p, d); });
        };

        beats.def = 3.f / 15.f;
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
        unit.get = [this] { return (float) std::log2 ((float) juce::jlimit (1, 16, ctx.view.pattern.beatUnit)) / 4.f; };
        unit.show = [] (float v) { return juce::String (1 << juce::roundToInt (v * 4.f)); };
        unit.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int u = 1 << juce::roundToInt (v * 4.f);
            if (u != ctx.view.pattern.beatUnit) ctx.edit ([u] (cs::Project& p) { pat::setTimeSignature (p, p.pattern.beatsPerBar, u); });
        };

        for (auto* comp : std::initializer_list<juce::Component*> { &choose, &previous, &next, &random, &swing, &gridLeft, &shiftMode, &gridRight,
                 &half, &twice, &division, &beats, &unit, &lock, &rndClear, &grid })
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
        const auto tip = juce::String (shiftBySlice ? "Shift by slice" : "Shift by grid step")
                         + juce::String::fromUTF8 (" \xc2\xb7 click to switch");
        for (auto* b : { &gridLeft, &shiftMode, &gridRight }) b->setTooltip (tip);
        shiftMode.repaint();
    }

    void applyPreset (int delta)
    {
        const int current = ctx.view.pattern.preset;
        const int next_ = current < 0 ? (delta > 0 ? delta - 1 : pat::kPresets - 1)
                                      : ((current + delta) % pat::kPresets + pat::kPresets) % pat::kPresets;
        ctx.edit ([this, next_] (cs::Project& p) { pat::applyPreset (p, next_, ctx.proc.random()); });
    }

    void refresh()
    {
        choose.label = ctx.view.pattern.preset < 0 ? juce::String ("Choose...") : pat::presetName (ctx.view.pattern.preset);
        bar.refresh();
        if (const auto* c = bar.cell())
        {
            const auto r = grid.cellBounds (ctx.selectedCell);
            const int w = 10 * 65 + 5;
            bar.setTopLeftPosition (juce::jlimit (8, juce::jmax (8, getWidth() - w - 8), grid.getX() + (int) r.getCentreX() - w / 2), grid.getBottom() + 4);
            juce::ignoreUnused (c);
        }
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        drawText (g, "/", { beats.getRight(), 10, unit.getX() - beats.getRight(), 26 }, col::dim, 14.f);
        drawText (g, juce::String (ctx.view.pattern.bars) + (ctx.view.pattern.bars == 1 ? " bar" : " bars"),
                  { half.getX() - 66, 10, 60, 26 }, col::dim, 12.f, juce::Justification::centredRight);
        if (bar.cell() == nullptr)
            drawText (g, "double-click: cut / add    right-click: lock    drag: move    ctrl-drag: all cells",
                      { 8, getHeight() - 32, getWidth() - 16, 24 }, col::dim, 11.f);
    }

    void resized() override
    {
        choose.setBounds (8, 10, 150, 26);
        previous.setBounds (160, 10, 26, 26);
        next.setBounds (188, 10, 26, 26);
        random.setBounds (220, 10, 30, 26);

        int x = getWidth() - 8;
        auto right = [&] (juce::Component& c, int w, int gap = 6) { x -= w; c.setBounds (x, 10, w, 26); x -= gap; };
        right (rndClear, 110, 14);
        right (lock, 70);
        right (unit, 34, 14);
        right (beats, 34, 12);
        right (division, 56, 12);
        right (twice, 30, 2);
        right (half, 30, 72);
        right (gridRight, 26, 1);
        right (shiftMode, 46, 1);
        right (gridLeft, 26, 12);
        right (swing, 100);

        grid.setBounds (8, 46, getWidth() - 16, getHeight() - 46 - 40);
        bar.setSize (10 * 65 + 5, 30);
    }
};

//==============================================================================
// The five macro knobs and their pitch scale options.
struct ScalePanel : juce::Component
{
    static constexpr int kButtons = pat::kScales - 1;      // Custom is made with the keys, not a button

    Context& ctx;
    std::array<Btn, kButtons> scales;
    Btn upDown, upOnly { "+", {} }, close { "X", {} };
    std::function<void()> done;

    explicit ScalePanel (Context& c) : ctx (c)
    {
        for (int i = 0; i < kButtons; ++i)
        {
            auto& b = scales[(size_t) i];
            b.label = pat::scaleName (i);
            b.textSize = 11.5f;
            b.isOn = [this, i] { return ctx.proc.macros().scale == i; };
            b.onClick = [this, i] { choose (i); };
            addAndMakeVisible (b);
        }
        upDown.label = juce::String::fromUTF8 ("\xc2\xb1");
        upDown.textSize = upOnly.textSize = 17.f;
        upDown.setTooltip ("Pitch up and down");
        upOnly.setTooltip ("Pitch up only");
        upDown.isOn = [this] { return ctx.proc.macros().bipolar; };
        upOnly.isOn = [this] { return ! ctx.proc.macros().bipolar; };
        upDown.onClick = [this] { ctx.setParam (ids::bipolar, 1.f); repaint(); };
        upOnly.onClick = [this] { ctx.setParam (ids::bipolar, 0.f); repaint(); };
        close.onClick = [this] { if (done) done(); };
        for (auto* comp : std::initializer_list<juce::Component*> { &upDown, &upOnly, &close })
            addAndMakeVisible (comp);
    }

    void choose (int scale)
    {
        auto* p = ctx.proc.apvts.getParameter (ids::scale);
        p->setValueNotifyingHost (p->convertTo0to1 ((float) scale));
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }

    // The name of the root: the key everything is playing in, C when unknown.
    int rootNote() const
    {
        const int key = cs::masterKey (ctx.view);
        if (key < 0) return 0;
        const int root = key + (cs::masterKeyIsMajor (ctx.view) ? 3 : 0) + ctx.view.globalPitch;
        return ((root % 12) + 12) % 12;
    }

    // Key `step` semitones above the root.
    juce::Rectangle<int> keyBounds (int step) const
    {
        const int w = (getWidth() - 24) / 12;
        const bool black = isBlack ((rootNote() + step) % 12);
        return { 12 + step * w, getHeight() - 62, w - 3, black ? 36 : 52 };
    }

    static bool isBlack (int note) { return note == 1 || note == 3 || note == 6 || note == 8 || note == 10; }

    // Adds or removes a note, which turns the scale into Custom. The last note stays.
    void toggleNote (int step)
    {
        const auto m = ctx.proc.macros();
        const int mask = pat::scaleMask (m.scale, m.notes) ^ (1 << step);
        if (mask == 0) return;
        auto* notes = ctx.proc.apvts.getParameter (ids::notes);
        notes->setValueNotifyingHost (notes->convertTo0to1 ((float) mask));
        choose (pat::kCustomScale);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int step = 0; step < 12; ++step)
            if (keyBounds (step).contains (e.getPosition()))
                return toggleNote (step);
    }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        const auto m = ctx.proc.macros();
        drawText (g, m.scale == pat::kCustomScale ? "Rnd Pitch - Custom scale" : "Rnd Pitch - Scale",
                  { 12, 8, 180, 28 }, col::text, 13.5f, juce::Justification::centredLeft, true);

        const int mask = pat::scaleMask (m.scale, m.notes);
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int step = 0; step < 12; ++step)
        {
            const int note = (rootNote() + step) % 12;
            const auto r = keyBounds (step);
            const bool in = (mask >> step) & 1;
            const auto lit = isBlack (note) ? col::accent.darker (0.35f) : col::accent;
            box (g, r, in ? lit : col::raised, col::line);
            drawText (g, names[note], r.withTop (r.getBottom() - 18), in ? col::space : col::dim, 11.f);
        }
    }

    void resized() override
    {
        close.setBounds (getWidth() - 36, 8, 28, 28);
        upOnly.setBounds (getWidth() - 74, 8, 28, 28);
        upDown.setBounds (getWidth() - 102, 8, 28, 28);
        const int w = (getWidth() - 24) / 4;
        for (int i = 0; i < kButtons; ++i)
            scales[(size_t) i].setBounds (12 + (i % 4) * w, 46 + (i / 4) * 32, w - 4, 28);
    }
};

struct Macros : juce::Component
{
    Context& ctx;
    std::array<Drag, 5> knobs;
    Btn options { "...", {} };
    std::function<void()> openOptions;

    explicit Macros (Context& c) : ctx (c)
    {
        const char* id[] { ids::gate, ids::nudge, ids::chance, ids::tight, ids::rndPitch };
        const char* name[] { "Gate", "Nudge", "Chance", "Tight", "Rnd Pitch" };
        const char* help[] {
            "Gate: how much each step's gate setting counts.\nAt 0% every slice plays at full length.",
            "Nudge: chance that a step plays a different slice.\nUp to 75% it takes a neighbouring slice, above that any slice.",
            "Chance: how likely each step is to play.\nTurn it down to drop hits at random.",
            "Tight: left of centre ends slices early with a fade out,\nright of centre fades them in. Centre is off.",
            "Rnd Pitch: moves each step's pitch by a random amount.\nPick the scale with the ... button." };
        for (size_t i = 0; i < 5; ++i)
        {
            knobs[i].style = Drag::Style::knob;
            ctx.attach (knobs[i], id[i]);
            knobs[i].name = name[i];
            knobs[i].hoverValue = true;
            knobs[i].setTooltip (help[i]);
            addAndMakeVisible (knobs[i]);
        }
        knobs[3].centred = true;
        knobs[4].show = [this] (float v)
        {
            const bool both = ctx.proc.macros().bipolar;
            return juce::String::fromUTF8 (both ? "\xc2\xb1" : "+") + juce::String (juce::roundToInt (v * 24.f)) + " st";
        };
        options.onClick = [this] { if (openOptions) openOptions(); };
        addAndMakeVisible (options);
    }
    void resized() override
    {
        options.setBounds (getWidth() - 34, 0, 30, 18);
        auto r = getLocalBounds().withTrimmedTop (20);
        for (auto& k : knobs) k.setBounds (r.removeFromLeft (getWidth() / 5));
    }
};
}
