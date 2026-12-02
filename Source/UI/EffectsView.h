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
        // as the design: a dark field with a 4 x 3 grid, the curve, pink points
        const auto r = getLocalBounds().toFloat();
        rbox (g, r, col::lane, col::line, 3.f);
        g.setColour (juce::Colour (0xff2b2946));
        for (int i = 1; i < 4; ++i) g.fillRect (r.getX() + r.getWidth() * (float) i / 4.f, r.getY() + 1.f, 1.f, r.getHeight() - 2.f);
        for (int i = 1; i < 3; ++i) g.fillRect (r.getX() + 1.f, r.getY() + r.getHeight() * (float) i / 3.f, r.getWidth() - 2.f, 1.f);
        const auto& pts = points();
        if (pts.empty()) return;
        juce::Path path;
        path.startNewSubPath (toScreen ({ 0.f, pts.front().y }));
        for (auto& p : pts) path.lineTo (toScreen (p));
        path.lineTo (toScreen ({ 1.f, pts.back().y }));
        g.setColour (col::accent);
        g.strokePath (path, juce::PathStrokeType (1.5f));
        g.setColour (col::warn);
        for (auto& p : pts)
            g.fillEllipse (juce::Rectangle<float> (editable() ? 5.f : 4.f, editable() ? 5.f : 4.f).withCentre (toScreen (p)));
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
// The design's on / off switch of an effect: a 28 x 14 pill.
struct FxSwitch : Btn
{
    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const auto r = getLocalBounds().toFloat();
        g.setColour (on ? col::accent : col::line);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? juce::Colours::white : (isMouseOver() ? col::soft : col::dim));
        g.fillEllipse (juce::Rectangle<float> (10.f, 10.f).withCentre ({ on ? r.getRight() - 7.f : r.getX() + 7.f, r.getCentreY() }));
    }
};

//==============================================================================
// One effect slot as a card (docs/ui-layout.md, Effects tab). An empty card offers "+ Add effect",
// which turns it into a picker of the eight effects. Drag the card's top row onto another to reorder.
struct FxSlotView : juce::Component
{
    Context& ctx;
    int& chain;
    const int slot;
    Btn type, mode;
    FxSwitch on;
    std::array<Btn, cs::kFxTypes - 1> picks;      // every effect but None
    std::array<Drag, cs::kFxParams> knobs;
    CurveEditor curve;
    bool picking = false;

    FxSlotView (Context& c, int& chainRef, int index) : ctx (c), chain (chainRef), slot (index), curve (c)
    {
        type.look = Btn::Look::bare;
        type.text (11.f, col::text);
        type.glyph = &icons::chevronDown;
        type.glyphAfter = true;
        type.glyphScale = 10.f / iconSize (icons::chevronDown).x;
        type.padLeft = 12;
        type.padRight = 14;
        type.onClick = [this] { chooseTypeMenu(); };
        mode.text (10.5f, col::soft);
        mode.onClick = [this] { chooseModeMenu(); };
        on.isOn = [this] { return fx().on; };
        on.onClick = [this] { editSlot ([] (cs::FxSlot& s) { s.on = ! s.on; }); };
        on.setTooltip ("Effect on / off");

        for (int t = 1; t < cs::kFxTypes; ++t)
        {
            auto& b = picks[(size_t) t - 1];
            b.label = cs::fxName ((cs::FxType) t);
            b.text (10.5f, col::soft);
            b.onClick = [this, t] { chooseType ((cs::FxType) t); };
            addChildComponent (b);
        }

        for (int i = 0; i < cs::kFxParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.style = Drag::Style::mini;
            k.get = [this, i] { return fx().p[(size_t) i]; };
            k.show = [this, i] (float v) { return cs::fxValueText (fx().type, fx().mode, i, v).replace (" %", "%"); };
            k.begin = [this] { ctx.beginGesture(); };
            k.set = [this, i] (float v, const juce::ModifierKeys&)
            {
                const int c_ = chain, s_ = slot;
                ctx.gestureEdit ([c_, s_, i, v] (cs::Project& p) { p.chains[(size_t) c_].slots[(size_t) s_].p[(size_t) i] = v; });
            };
            addChildComponent (k);
        }
        addChildComponent (type);
        addChildComponent (mode);
        addChildComponent (on);
        addChildComponent (curve);
    }

    const cs::FxSlot& fx() const { return ctx.view.chains[(size_t) chain].slots[(size_t) slot]; }
    bool used() const            { return fx().type != cs::FxType::None; }

    void editSlot (const std::function<void (cs::FxSlot&)>& fn)
    {
        const int c = chain, s = slot;
        ctx.edit ([&] (cs::Project& p) { fn (p.chains[(size_t) c].slots[(size_t) s]); });
    }

    // A new effect with its defaults; None empties the slot.
    void chooseType (cs::FxType t)
    {
        picking = false;
        const bool wet = chain < 2;
        editSlot ([t, wet] (cs::FxSlot& s) { s = cs::defaultSlot (t, 0, wet); });
        refresh();
    }
    void chooseMode (int m)
    {
        const bool wet = chain < 2;
        editSlot ([m, wet] (cs::FxSlot& s)
        {
            // keep the knobs when both modes share them
            const bool sameKnobs = juce::String (cs::fxInfo (s.type, s.mode).params[0].name) == cs::fxInfo (s.type, m).params[0].name;
            if (sameKnobs) s.mode = m;
            else s = cs::defaultSlot (s.type, m, wet);
        });
        refresh();
    }

    void chooseTypeMenu()
    {
        juce::PopupMenu m;
        for (int t = 1; t < cs::kFxTypes; ++t) m.addItem (t + 1, cs::fxName ((cs::FxType) t), true, (int) fx().type == t);
        m.addSeparator();
        m.addItem (1, "Remove effect");
        const juce::Component::SafePointer<FxSlotView> self (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&type), [self] (int r)
        {
            if (self != nullptr && r > 0) self->chooseType ((cs::FxType) (r - 1));
        });
    }
    void chooseModeMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < cs::fxModeCount (fx().type); ++i) m.addItem (i + 1, cs::fxInfo (fx().type, i).name, true, fx().mode == i);
        const juce::Component::SafePointer<FxSlotView> self (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&mode), [self] (int r)
        {
            if (self != nullptr && r > 0) self->chooseMode (r - 1);
        });
    }

    void refresh()
    {
        const auto& f = fx();
        const bool has = used();
        if (has) picking = false;
        type.label = cs::fxName (f.type);
        mode.label = has ? juce::String (cs::fxInfo (f.type, f.mode).name) : juce::String();
        for (auto* b : { &type, &mode }) b->setVisible (has);
        on.setVisible (has);
        for (auto& b : picks) b.setVisible (picking);

        const auto& info = cs::fxInfo (f.type, f.mode);
        const bool shaper = f.type == cs::FxType::Shaper;
        int shown = 0;
        for (int i = 0; i < cs::kFxParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            const auto& pi = info.params[(size_t) i];
            k.setVisible (has && pi.name != nullptr);
            if (! k.isVisible()) continue;
            k.name = pi.name;
            k.def = pi.def;
            // two rows of four, 67 apart; the shaper's five in one row over its curve
            if (shaper) k.setBounds (9 + 52 * shown, 65, 52, 48);
            else        k.setBounds (5 + 67 * (shown % 4), 65 + 54 * (shown / 4), 67, 48);
            ++shown;
            k.repaint();
        }
        curve.chain = chain;
        curve.slot = slot;
        curve.setVisible (shaper);
        curve.repaint();
        on.repaint();
        repaint();
    }

    void resized() override
    {
        type.setBounds (51, 5, 170, 23);
        on.setBounds (237, 10, 28, 14);
        mode.setBounds (9, 36, 260, 22);
        curve.setBounds (13, 120, 252, 43);
        for (int i = 0; i < (int) picks.size(); ++i)
            picks[(size_t) i].setBounds (10 + 132 * (i % 2), 40 + 31 * (i / 2), 126, 25);
    }

    void paint (juce::Graphics& g) override
    {
        rbox (g, getLocalBounds().toFloat(), col::panel, juce::Colour (0xff3a3760), 6.f);
        g.setColour (col::dim);   // the grip: two columns of three dots
        for (int i = 0; i < 6; ++i)
            g.fillEllipse (11.f + 4.f * (float) (i % 2), 10.f + 4.f * (float) (i / 2), 2.f, 2.f);
        drawLabel (g, juce::String (slot + 1).paddedLeft ('0', 2), { 27, 8, 22, 14 }, col::dim, 10.f);
        if (used())
            rbox (g, type.getBounds().toFloat(), juce::Colour (0xff221f3a), juce::Colours::transparentBlack, 4.f);
        else if (picking)
            drawLabel (g, "Add effect", { 96, 9, 120, 16 }, col::text, 10.5f, juce::Justification::centredLeft, Weight::semibold);
        else
        {
            drawLabel (g, "+ Add effect", { 0, 76, getWidth(), 16 }, col::soft, 11.f, juce::Justification::centred);
            drawLabel (g, "Empty slot", { 0, 98, getWidth(), 14 }, col::dim, 9.5f, juce::Justification::centred);
        }
    }
    // the mode's chevron, just after its name
    void paintOverChildren (juce::Graphics& g) override
    {
        if (! used()) return;
        const auto r = mode.getBounds().toFloat();
        const float w = juce::GlyphArrangement::getStringWidth (pt (10.5f), mode.label);
        drawIconAt (g, icons::chevronDown, { r.getCentreX() + w * 0.5f + 9.f, r.getCentreY() + 1.f }, col::soft,
                    8.f / iconSize (icons::chevronDown).x);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (used() || e.getDistanceFromDragStart() > 6) return;
        picking = ! picking;   // an empty card opens the picker; a click beside its buttons closes it
        refresh();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this);
        if (dnd != nullptr && ! dnd->isDragAndDropActive() && e.getDistanceFromDragStart() > 6 && e.getMouseDownY() < 32)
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
            t.text (10.5f, col::soft);
            t.isOn = [this, i] { return chain == i; };
            t.onClick = [this, i] { chain = i; for (auto& s : slots) s->picking = false; refresh(); };
            addAndMakeVisible (t);
        }
        level.style = Drag::Style::mini;
        level.disc = 26.f;
        level.name = "Level";
        level.def = 0.5f;
        level.get = [this] { return ctx.view.chains[(size_t) chain].level * 0.5f; };
        level.show = [] (float v)
        {
            const float gain = v * 2.f;
            return gain <= 0.001f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (gain), 1) + " dB";
        };
        level.begin = [this] { ctx.beginGesture(); };
        level.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int i = chain;
            ctx.gestureEdit ([i, v] (cs::Project& p) { p.chains[(size_t) i].level = v * 2.f; });
        };
        level.setTooltip ("Chain level");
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
        for (int i = 0; i < cs::kChains; ++i) tabs[(size_t) i].setBounds (16, 10 + 29 * i, 96, 25);
        level.setBounds (24, 105, 82, 58);
        for (int i = 0; i < cs::kFxSlots; ++i) slots[(size_t) i]->setBounds (128 + 286 * i, 10, 278, 176);
    }
    void paint (juce::Graphics& g) override
    {
        drawLabel (g, chain < 2 ? "WET CHAIN" : "OUTPUT", { 16, 167, 96, 12 }, col::faint, 8.5f, juce::Justification::centred,
                   Weight::semibold, 0.08f);
    }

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
