#pragma once

// The Effects tab: pick a chain, four slots each. Drag a slot's title onto another to reorder.
#include "Theme.h"
#include "../Core/Fx.h"

namespace ui
{
// Drawn volume curve of the shaper. Click adds a point, drag moves it, double-click removes it.
struct CurveEditor : juce::Component
{
    Context& ctx;
    int chain = 0, slot = 0, dragging = -1;

    explicit CurveEditor (Context& c) : ctx (c) {}

    const cs::FxSlot& fx() const { return ctx.view.chains[(size_t) chain].slots[(size_t) slot]; }
    bool editable() const        { return fx().mode == cs::fxModeCount (cs::FxType::Shaper) - 1; }
    const std::vector<cs::ShapePoint>& points() const { return editable() ? fx().points : cs::shaperPreset (fx().mode); }

    juce::Point<float> toScreen (cs::ShapePoint p) const
    {
        return { 3.f + p.x * (float) (getWidth() - 6), 3.f + (1.f - p.y) * (float) (getHeight() - 6) };
    }
    cs::ShapePoint fromScreen (juce::Point<float> p) const
    {
        return { juce::jlimit (0.f, 1.f, (p.x - 3.f) / (float) (getWidth() - 6)),
                 juce::jlimit (0.f, 1.f, 1.f - (p.y - 3.f) / (float) (getHeight() - 6)) };
    }
    int pointAt (juce::Point<float> p) const
    {
        for (int i = 0; i < (int) points().size(); ++i)
            if (toScreen (points()[(size_t) i]).getDistanceFrom (p) < 7.f) return i;
        return -1;
    }
    void write (const std::function<void (std::vector<cs::ShapePoint>&)>& fn, bool gesture)
    {
        auto change = [this, &fn] (cs::Project& p)
        {
            auto& pts = p.chains[(size_t) chain].slots[(size_t) slot].points;
            fn (pts);
            std::stable_sort (pts.begin(), pts.end(), [] (const cs::ShapePoint& a, const cs::ShapePoint& b) { return a.x < b.x; });
        };
        if (gesture) ctx.gestureEdit (change);
        else ctx.edit (change);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::space);
        const auto& pts = points();
        if (pts.empty()) return;
        juce::Path path;
        path.startNewSubPath (toScreen ({ 0.f, pts.front().y }));
        for (auto& p : pts) path.lineTo (toScreen (p));
        path.lineTo (toScreen ({ 1.f, pts.back().y }));
        g.setColour (col::accent);
        g.strokePath (path, juce::PathStrokeType (1.5f));
        if (editable())
            for (auto& p : pts)
                g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (toScreen (p)));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = -1;
        if (! editable()) return;
        ctx.beginGesture();
        dragging = pointAt (e.position);
        if (dragging < 0 && e.getNumberOfClicks() == 1 && (int) points().size() < cs::kMaxShapePoints)
        {
            const auto p = fromScreen (e.position);
            write ([p] (std::vector<cs::ShapePoint>& pts) { pts.push_back (p); }, true);
            dragging = pointAt (e.position);
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0 || dragging >= (int) points().size()) return;
        auto p = fromScreen (e.position);
        const int i = dragging;
        const float lo = i > 0 ? points()[(size_t) i - 1].x : 0.f;
        const float hi = i + 1 < (int) points().size() ? points()[(size_t) i + 1].x : 1.f;
        p.x = juce::jlimit (lo, hi, p.x);
        write ([i, p] (std::vector<cs::ShapePoint>& pts) { pts[(size_t) i] = p; }, true);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = pointAt (e.position);
        if (editable() && i >= 0 && points().size() > 2)
            write ([i] (std::vector<cs::ShapePoint>& pts) { pts.erase (pts.begin() + i); }, false);
    }
};

//==============================================================================
struct FxSlotView : juce::Component
{
    Context& ctx;
    int& chain;
    const int slot;
    juce::ComboBox type, mode;
    Btn on { "On", {} };
    std::array<Drag, cs::kFxParams> knobs;
    CurveEditor curve;
    bool refreshing = false;

    FxSlotView (Context& c, int& chainRef, int index) : ctx (c), chain (chainRef), slot (index), curve (c)
    {
        for (int t = 0; t < cs::kFxTypes; ++t)
            type.addItem (cs::fxName ((cs::FxType) t), t + 1);
        type.onChange = [this]
        {
            if (refreshing) return;
            const auto t = (cs::FxType) (type.getSelectedId() - 1);
            editSlot ([&] (cs::FxSlot& s) { s = cs::defaultSlot (t, 0, chain < 2); });
        };
        mode.onChange = [this]
        {
            if (refreshing) return;
            const int m = mode.getSelectedId() - 1;
            editSlot ([&] (cs::FxSlot& s)
            {
                // keep the knobs when both modes share them
                const bool sameKnobs = juce::String (cs::fxInfo (s.type, s.mode).params[0].name) == cs::fxInfo (s.type, m).params[0].name;
                if (sameKnobs) s.mode = m;
                else s = cs::defaultSlot (s.type, m, chain < 2);
            });
        };
        on.isOn = [this] { return fx().on; };
        on.onClick = [this] { editSlot ([] (cs::FxSlot& s) { s.on = ! s.on; }); };

        for (int i = 0; i < cs::kFxParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.style = Drag::Style::knob;
            k.get = [this, i] { return fx().p[(size_t) i]; };
            k.show = [this, i] (float v) { return cs::fxValueText (fx().type, fx().mode, i, v); };
            k.begin = [this] { ctx.beginGesture(); };
            k.set = [this, i] (float v, const juce::ModifierKeys&)
            {
                const int c_ = chain, s_ = slot;
                ctx.gestureEdit ([c_, s_, i, v] (cs::Project& p) { p.chains[(size_t) c_].slots[(size_t) s_].p[(size_t) i] = v; });
            };
            addChildComponent (k);
        }
        addAndMakeVisible (type);
        addAndMakeVisible (mode);
        addAndMakeVisible (on);
        addChildComponent (curve);
    }

    const cs::FxSlot& fx() const { return ctx.view.chains[(size_t) chain].slots[(size_t) slot]; }

    void editSlot (const std::function<void (cs::FxSlot&)>& fn)
    {
        const int c = chain, s = slot;
        ctx.edit ([&] (cs::Project& p) { fn (p.chains[(size_t) c].slots[(size_t) s]); });
    }

    void refresh()
    {
        refreshing = true;
        const auto& f = fx();
        const bool used = f.type != cs::FxType::None;
        type.setSelectedId ((int) f.type + 1, juce::dontSendNotification);
        mode.clear (juce::dontSendNotification);
        for (int m = 0; used && m < cs::fxModeCount (f.type); ++m)
            mode.addItem (cs::fxInfo (f.type, m).name, m + 1);
        mode.setSelectedId (f.mode + 1, juce::dontSendNotification);
        mode.setVisible (used);
        on.setVisible (used);

        const auto& info = cs::fxInfo (f.type, f.mode);
        const bool shaper = f.type == cs::FxType::Shaper;
        int shown = 0;
        for (int i = 0; i < cs::kFxParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            const auto& pi = info.params[(size_t) i];
            k.setVisible (used && pi.name != nullptr);
            if (! k.isVisible()) continue;
            k.name = pi.name;
            k.def = pi.def;
            const int w = getWidth() / 4;
            const int h = shaper ? 54 : 70;
            k.setBounds ((shown % 4) * w, 62 + (shown / 4) * h, w, h);
            ++shown;
            k.repaint();
        }
        curve.chain = chain;
        curve.slot = slot;
        curve.setVisible (shaper);
        curve.setBounds (8, 62 + 2 * 54 + 4, getWidth() - 16, juce::jmax (20, getHeight() - (62 + 2 * 54 + 4) - 8));
        curve.repaint();
        refreshing = false;
        on.repaint();
        repaint();
    }

    void resized() override
    {
        type.setBounds (26, 6, getWidth() - 82, 24);
        on.setBounds (getWidth() - 48, 6, 40, 24);
        mode.setBounds (26, 34, getWidth() - 34, 24);
    }
    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        drawText (g, "::" , { 4, 6, 20, 24 }, col::accent, 14.f);
        drawText (g, juce::String (slot + 1), { 4, 34, 20, 24 }, col::dim, 12.f);
        if (fx().type == cs::FxType::None)
            drawText (g, "empty slot", getLocalBounds(), col::dim, 12.f);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this);
        if (dnd != nullptr && ! dnd->isDragAndDropActive() && e.getDistanceFromDragStart() > 6 && e.getMouseDownY() < 62)
            dnd->startDragging ("fx:" + juce::String (slot), this);
    }
};

//==============================================================================
struct EffectsView : juce::Component, juce::DragAndDropTarget
{
    Context& ctx;
    int chain = 2;
    std::array<Btn, cs::kChains> tabs;
    Drag level;
    std::array<std::unique_ptr<FxSlotView>, cs::kFxSlots> slots;

    explicit EffectsView (Context& c) : ctx (c)
    {
        const char* names[] { "Bus 1", "Bus 2", "Master" };
        for (int i = 0; i < cs::kChains; ++i)
        {
            auto& t = tabs[(size_t) i];
            t.label = names[i];
            t.isOn = [this, i] { return chain == i; };
            t.onClick = [this, i] { chain = i; refresh(); };
            addAndMakeVisible (t);
        }
        level.style = Drag::Style::knob;
        level.name = "Level";
        level.def = 0.5f;
        level.get = [this] { return ctx.view.chains[(size_t) chain].level * 0.5f; };
        level.show = [] (float v) { return juce::String (juce::roundToInt (v * 200.f)) + " %"; };
        level.begin = [this] { ctx.beginGesture(); };
        level.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int i = chain;
            ctx.gestureEdit ([i, v] (cs::Project& p) { p.chains[(size_t) i].level = v * 2.f; });
        };
        addAndMakeVisible (level);
        for (int i = 0; i < cs::kFxSlots; ++i)
        {
            slots[(size_t) i] = std::make_unique<FxSlotView> (ctx, chain, i);
            addAndMakeVisible (*slots[(size_t) i]);
        }
    }

    void refresh()
    {
        for (auto& s : slots) s->refresh();
        for (auto& t : tabs) t.repaint();
        level.repaint();
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto side = r.removeFromLeft (104).reduced (8);
        for (auto& t : tabs) t.setBounds (side.removeFromTop (28).reduced (0, 2));
        side.removeFromTop (12);
        level.setBounds (side.removeFromTop (76));
        const int w = r.getWidth() / cs::kFxSlots;
        for (auto& s : slots) s->setBounds (r.removeFromLeft (w).reduced (3, 4));
    }
    void paint (juce::Graphics& g) override { box (g, getLocalBounds(), col::space); }

    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("fx:"); }
    void itemDropped (const SourceDetails& d) override
    {
        const int from = d.description.toString().substring (3).getIntValue();
        for (int to = 0; to < cs::kFxSlots; ++to)
            if (to != from && slots[(size_t) to]->getBounds().contains (d.localPosition))
            {
                move (from, to);
                return;
            }
    }
    void move (int from, int to)
    {
        const int c = chain;
        ctx.edit ([c, from, to] (cs::Project& p)
        {
            auto& s = p.chains[(size_t) c].slots;
            const auto moved = s[(size_t) from];
            const int step = to > from ? 1 : -1;
            for (int i = from; i != to; i += step)
                s[(size_t) i] = s[(size_t) (i + step)];
            s[(size_t) to] = moved;
        });
    }
};
}
