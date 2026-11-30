#pragma once

// Colours, drawing helpers and the small widgets every view uses.
#include "../PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
constexpr int kWidth = 1280, kHeight = 760;
constexpr int kPanelTop = 462, kBarTop = 722;   // lower panel and bottom bar

namespace col
{
inline const juce::Colour space   { 0xff0a0210 };
inline const juce::Colour panel   { 0xff17162a };
inline const juce::Colour raised  { 0xff23213a };
inline const juce::Colour line    { 0xff3f3c66 };
inline const juce::Colour accent  { 0xffa6a9ff };
inline const juce::Colour text    { 0xffe9e9f7 };
inline const juce::Colour dim     { 0xff8582a8 };
inline const juce::Colour warn    { 0xffff6fb5 };
}

// cyan -> blue -> magenta along a loop; each loop slot starts at a different point
inline juce::Colour sliceColour (int loop, float position)
{
    const float x = std::fmod (juce::jlimit (0.f, 1.f, position) * 0.999f + 0.27f * (float) juce::jmax (0, loop), 1.f);
    const juce::Colour a (0xff5fe0ff), b (0xff5a68ff), c (0xffff56e8);
    return x < 0.5f ? a.interpolatedWith (b, x * 2.f) : b.interpolatedWith (c, x * 2.f - 1.f);
}

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline void drawText (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, juce::Colour c,
                      float size = 13.f, juce::Justification j = juce::Justification::centred, bool bold = false)
{
    g.setColour (c);
    g.setFont (font (size, bold));
    g.drawText (s, r, j, true);
}

inline void box (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fill, juce::Colour edge = col::line)
{
    g.setColour (fill);
    g.fillRect (r);
    g.setColour (edge);
    g.drawRect (r, 1);
}

// Min / max outline of part of a sample inside `r`. Only the columns inside the clip are
// worked out, so redrawing a thin strip (the playhead) stays cheap.
inline void drawWave (juce::Graphics& g, const cs::Sample& s, int from, int to, juce::Rectangle<float> r, float gain = 1.f)
{
    from = juce::jlimit (0, s.length(), from);
    to = juce::jlimit (from, s.length(), to);
    const int columns = juce::jmax (1, (int) r.getWidth());
    if (to - from < 2 || r.getWidth() < 1.f) return;
    const auto clip = g.getClipBounds().toFloat();
    const int first = juce::jlimit (0, columns, (int) std::floor (clip.getX() - r.getX()));
    const int last = juce::jlimit (first, columns, (int) std::ceil (clip.getRight() - r.getX()));
    if (first >= last) return;

    const float* d = s.audio.getReadPointer (0);
    const float mid = r.getCentreY(), half = r.getHeight() * 0.5f;
    for (int x = first; x < last; ++x)
    {
        const int a = from + (int) ((juce::int64) (to - from) * x / columns);
        const int b = juce::jmax (a + 1, from + (int) ((juce::int64) (to - from) * (x + 1) / columns));
        const int step = juce::jmax (1, (b - a) / 64);
        float peak = 0.f;
        for (int i = a; i < b && i < to; i += step)
            peak = juce::jmax (peak, std::abs (d[i]));
        const float h = juce::jmax (0.5f, juce::jmin (1.f, peak * gain) * half);
        g.fillRect (r.getX() + (float) x, mid - h, 1.f, 2.f * h);
    }
}

//==============================================================================
struct LookAndFeel : juce::LookAndFeel_V4
{
    LookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, col::raised);
        setColour (juce::ComboBox::outlineColourId, col::line);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::arrowColourId, col::accent);
        setColour (juce::PopupMenu::backgroundColourId, col::panel);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::line);
        setColour (juce::TextEditor::backgroundColourId, col::raised);
        setColour (juce::TextEditor::outlineColourId, col::line);
        setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::CaretComponent::caretColourId, col::accent);
        setColour (juce::ScrollBar::thumbColourId, col::line);
        setColour (juce::TooltipWindow::backgroundColourId, col::panel);
        setColour (juce::TooltipWindow::textColourId, col::text);
        setColour (juce::TooltipWindow::outlineColourId, col::accent);
    }
};

//==============================================================================
// Flat rectangular button; `isOn` makes it show as selected.
struct Btn : juce::Component, juce::SettableTooltipClient
{
    juce::String label;
    std::function<void()> onClick;
    std::function<bool()> isOn, isEnabledNow;
    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> icon;   // instead of the label
    float textSize = 13.f;

    Btn() = default;
    Btn (juce::String l, std::function<void()> click) : label (std::move (l)), onClick (std::move (click)) {}

    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const bool usable = ! isEnabledNow || isEnabledNow();
        box (g, getLocalBounds(), on ? col::line : (isMouseOver() && usable ? col::raised.brighter (0.08f) : col::raised),
             on ? col::accent : col::line);
        const auto ink = usable ? (on ? juce::Colours::white : col::text) : col::dim;
        if (icon) icon (g, getLocalBounds().toFloat().withSizeKeepingCentre (14.f, 14.f), ink);
        else drawText (g, label, getLocalBounds().reduced (3, 0), ink, textSize);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onClick && getLocalBounds().contains (e.getPosition()) && (! isEnabledNow || isEnabledNow()))
        {
            const juce::Component::SafePointer<Btn> self (this);
            auto click = onClick;     // the click may delete the overlay holding this button
            click();
            if (self != nullptr) self->repaint();
        }
    }
};

// A value edited by dragging up / down (or left / right as a bar). Double-click resets.
// The value is normalised 0..1; the owner maps it.
struct Drag : juce::Component, juce::SettableTooltipClient
{
    enum class Style { knob, box, bar };

    Style style = Style::box;
    juce::String name;
    std::function<float()> get;
    std::function<void (float, const juce::ModifierKeys&)> set;
    std::function<juce::String (float)> show;
    std::function<void()> begin, end;
    float def = 0.5f;
    float pixels = 160.f;             // drag distance for the full range
    int steps = 0;                    // > 0: the value has steps + 1 positions; the wheel moves one per notch
    bool hoverValue = false;          // knob: the value replaces the name while hovered or dragged
    bool centred = false;             // knob: the arc grows from the middle
    bool over = false, held = false;

    void paint (juce::Graphics& g) override
    {
        const float v = get ? juce::jlimit (0.f, 1.f, get()) : 0.f;
        const auto value = show ? show (v) : juce::String (juce::roundToInt (v * 100.f));
        auto r = getLocalBounds();

        if (style == Style::knob)
        {
            const auto label = r.removeFromBottom (14);
            const auto readout = hoverValue ? juce::Rectangle<int>() : r.removeFromBottom (12);
            const float d = (float) juce::jmin (r.getWidth(), r.getHeight()) - 4.f;
            const auto c = r.toFloat().getCentre();
            constexpr float a0 = -2.4f, a1 = 2.4f;
            juce::Path track, arc;
            track.addCentredArc (c.x, c.y, d * 0.5f, d * 0.5f, 0.f, a0, a1, true);
            const float origin = centred ? (a0 + a1) * 0.5f : a0, tip = a0 + (a1 - a0) * v;
            arc.addCentredArc (c.x, c.y, d * 0.5f, d * 0.5f, 0.f, juce::jmin (origin, tip), juce::jmax (origin, tip), true);
            g.setColour (col::line);
            g.strokePath (track, juce::PathStrokeType (2.5f));
            g.setColour (col::accent);
            g.strokePath (arc, juce::PathStrokeType (2.5f));
            const float angle = a0 + (a1 - a0) * v;
            g.drawLine (c.x, c.y, c.x + std::sin (angle) * d * 0.38f, c.y - std::cos (angle) * d * 0.38f, 2.f);
            if (! hoverValue) drawText (g, value, readout, col::dim, 10.5f);
            drawText (g, hoverValue && (over || held) ? value : name, label, col::text, 11.5f);
            return;
        }

        box (g, r, col::raised);
        if (style == Style::bar)
        {
            g.setColour (col::accent.withAlpha (0.85f));
            g.fillRect (r.reduced (1).withWidth (juce::roundToInt ((float) (r.getWidth() - 2) * v)));
        }
        drawText (g, name.isEmpty() ? value : name + "  " + value, r.reduced (3, 0),
                  style == Style::bar && v > 0.55f ? col::space : col::text, 12.f);
    }

    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        held = true;
        startValue = get ? get() : 0.f;
        if (begin) begin();
        if (style == Style::bar && set) apply ((float) e.x / (float) juce::jmax (1, getWidth()), e.mods);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (style == Style::bar)
            apply ((float) e.x / (float) juce::jmax (1, getWidth()), e.mods);
        else
            apply (startValue + (float) (-e.getDistanceFromDragStartY() + e.getDistanceFromDragStartX())
                                    / (e.mods.isShiftDown() ? pixels * 4.f : pixels), e.mods);
    }
    void mouseUp (const juce::MouseEvent&) override { held = false; if (end) end(); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (begin) begin();
        apply (def, e.mods);
        if (end) end();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float delta = w.deltaY != 0.f ? w.deltaY : w.deltaX;
        if (delta == 0.f) return;
        const float step = steps > 0 ? 1.f / (float) steps : 1.f / juce::jmin (pixels, 100.f);
        if (begin) begin();
        apply ((get ? get() : 0.f) + (delta > 0.f ? step : -step), e.mods);
        if (end) end();
    }

private:
    void apply (float v, const juce::ModifierKeys& mods)
    {
        if (set) set (juce::jlimit (0.f, 1.f, v), mods);
        repaint();
    }
    float startValue = 0.f;
};

//==============================================================================
// Everything the views share. `view` is a private copy of the project, refreshed after edits.
struct Context
{
    explicit Context (ChopShopProcessor& p) : proc (p) { view = proc.shared.snapshot(); }

    ChopShopProcessor& proc;
    cs::Project view;
    int seenVersion = -1;
    int selectedLoop = -1;            // loop panel open when >= 0
    int selectedCell = -1;
    std::function<void()> changed;    // views re-read `view`

    void sync()
    {
        seenVersion = proc.shared.version.load();
        view = proc.shared.snapshot();
        if (selectedLoop >= 0 && ! view.loops[(size_t) selectedLoop].loaded()) selectedLoop = -1;
        if (selectedCell >= (int) view.pattern.cells.size()) selectedCell = -1;
        if (changed) changed();
    }
    void edit (const std::function<void (cs::Project&)>& fn, bool undoable = true)
    {
        proc.shared.edit (fn, undoable);
        sync();
    }

    // Drags make many edits but one undo step.
    void beginGesture() { gestureRecorded = false; }
    void gestureEdit (const std::function<void (cs::Project&)>& fn)
    {
        if (! gestureRecorded) proc.shared.pushUndo();
        gestureRecorded = true;
        edit (fn, false);
    }

    float param (const char* id) const { return proc.apvts.getParameter (id)->getValue(); }
    void setParam (const char* id, float normalised)
    {
        proc.apvts.getParameter (id)->setValueNotifyingHost (normalised);
    }
    // Wires a Drag to a host parameter, with automation gestures.
    void attach (Drag& d, const char* id)
    {
        auto* p = proc.apvts.getParameter (id);
        d.get = [p] { return p->getValue(); };
        d.set = [p] (float v, const juce::ModifierKeys&) { p->setValueNotifyingHost (v); };
        d.show = [p] (float v) { return p->getText (v, 16); };
        d.begin = [p] { p->beginChangeGesture(); };
        d.end = [p] { p->endChangeGesture(); };
        d.def = p->getDefaultValue();
        const int n = p->getNumSteps();
        d.steps = n > 1 && n <= 200 ? n - 1 : 0;   // choices and switches step; fine ranges glide
    }

private:
    bool gestureRecorded = false;
};

// Drag-and-drop payload for a slice.
inline juce::var sliceDrag (cs::SliceRef r) { return "slice:" + juce::String (r.loop) + ":" + juce::String (r.slice); }
inline cs::SliceRef draggedSlice (const juce::var& v)
{
    const auto t = juce::StringArray::fromTokens (v.toString(), ":", "");
    if (t.size() != 3 || t[0] != "slice") return {};
    return { t[1].getIntValue(), t[2].getIntValue() };
}

//==============================================================================
// A floating panel above everything; clicking outside it closes it.
struct Overlay : juce::Component
{
    std::unique_ptr<juce::Component> content;
    std::function<void()> close;
    bool shade = false;

    Overlay (std::unique_ptr<juce::Component> c, juce::Rectangle<int> where, bool dim) : content (std::move (c)), shade (dim)
    {
        addAndMakeVisible (*content);
        content->setBounds (where);
    }
    void paint (juce::Graphics& g) override
    {
        if (shade) g.fillAll (juce::Colours::black.withAlpha (0.65f));
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        if (close) close();
    }
};
}
