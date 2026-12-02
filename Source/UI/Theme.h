#pragma once

// Colours, fonts, icons and the small widgets every view uses. Colours and sizes follow the
// design file, design/screens/main-screen.pdf.
#include "../PluginProcessor.h"
#include "Icons.h"
#include <ChopShopFonts.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

namespace ui
{
constexpr int kWidth = 1280, kHeight = 760;
constexpr int kStageTop = 100;                 // the circles start below the top bar
constexpr int kPanelTop = 520;                 // the lower panel on every tab
constexpr int kTallPanelTop = 580;             // ... in loop settings: the slice strip
constexpr int kBarTop = 716;                   // the footer

namespace col
{
inline const juce::Colour space   { 0xff0a0612 };   // background
inline const juce::Colour panel   { 0xff17162a };   // buttons, boxes, popovers
inline const juce::Colour raised  { 0xff23213a };
inline const juce::Colour line    { 0xff3f3c66 };   // borders
inline const juce::Colour accent  { 0xffa6a9ff };
inline const juce::Colour text    { 0xffe9e9f7 };
inline const juce::Colour soft    { 0xffb4b1ce };   // text on buttons and values
inline const juce::Colour dim     { 0xff8582a8 };   // labels
inline const juce::Colour faint   { 0xff605d80 };
inline const juce::Colour warn    { 0xffff6fb5 };
inline const juce::Colour lower   { 0xff111021 };   // lower panel
inline const juce::Colour footer  { 0xff0d0c1c };
inline const juce::Colour lane    { 0xff0d0b1a };   // sequence lane
inline const juce::Colour step    { 0xff252238 };   // lane step lines
inline const juce::Colour beat    { 0xff403c62 };   // lane beat lines
inline const juce::Colour label   { 0xff676383 };   // lane bar.beat numbers
inline const juce::Colour tag     { 0xffd4d0ef };
inline const juce::Colour chosen  { 0xff282344 };   // selected cell
inline const juce::Colour on      { 0xff34305a };   // a button that is on
inline const juce::Colour bar     { 0xff1e1b33 };   // the selected cell's bar
inline const juce::Colour barEdge { 0xff4d476f };
inline const juce::Colour ring    { 0xff7773a5 };   // Pitch and Out dials
inline const juce::Colour dot     { 0xff8c85b5 };   // every slice in a circle
inline const juce::Colour play    { 0xff2a2753 };   // the transport button
inline const juce::Colour track   { 0xff242039 };   // view bars
inline const juce::Colour thumb   { 0xff67628e };
}

//==============================================================================
// Inter, built into the binary (SIL Open Font License, Resources/fonts/OFL.txt).
enum class Weight { regular = 0, medium, semibold, bold };

inline juce::Typeface::Ptr typeface (Weight w)
{
    static const juce::Typeface::Ptr faces[] {
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::InterRegular_ttf, ChopShopFonts::InterRegular_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::InterMedium_ttf, ChopShopFonts::InterMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::InterSemiBold_ttf, ChopShopFonts::InterSemiBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::InterBold_ttf, ChopShopFonts::InterBold_ttfSize) };
    return faces[(int) w];
}

// Design sizes are point sizes; `tracking` spreads capitals as in the design's small labels.
inline juce::Font pt (float size, Weight w = Weight::regular, float tracking = 0.f)
{
    return juce::Font (juce::FontOptions (typeface (w)).withPointHeight (size).withKerningFactor (tracking));
}

inline void drawLabel (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, juce::Colour c, float size,
                       juce::Justification j = juce::Justification::centredLeft, Weight w = Weight::regular, float tracking = 0.f)
{
    g.setColour (c);
    g.setFont (pt (size, w, tracking));
    g.drawText (s, r, j, true);
}

// An icon's box as drawn in the design.
inline juce::Point<float> iconSize (const icons::Icon& icon)
{
    const auto& l = icons::load (icon);
    return { l.w, l.h };
}

// An icon from Icons.h, its box fitted into `r`, in `c`. Strokes keep their width in pixels
// when the icon is drawn larger, as the design's icons do at their different sizes; drawn
// smaller they thin with it, down to 1 px, so a small icon (the sparkle in "Rnd ✧") stays an outline.
inline void drawIcon (juce::Graphics& g, const icons::Icon& icon, juce::Rectangle<float> r, juce::Colour c)
{
    const auto& l = icons::load (icon);
    const float scale = juce::jmin (r.getWidth() / l.w, r.getHeight() / l.h);
    const auto at = r.getCentre() - juce::Point<float> (l.w, l.h) * (scale * 0.5f);
    const auto t = juce::AffineTransform::scale (scale).translated (at);
    g.setColour (c);
    for (const auto& s : l.shapes)
    {
        if (s.fill) g.fillPath (s.path, t);
        if (s.stroke > 0.f)
        {
            const float w = scale >= 0.85f ? s.stroke : juce::jmax (1.f, s.stroke * scale);
            g.strokePath (s.path, juce::PathStrokeType (w, s.joint, s.cap), t);
        }
    }
}
// Same, at the icon's own size (as drawn in the design) centred on `centre`.
inline void drawIconAt (juce::Graphics& g, const icons::Icon& icon, juce::Point<float> centre, juce::Colour c, float scale = 1.f)
{
    const auto size = iconSize (icon) * scale;
    drawIcon (g, icon, juce::Rectangle<float> (size.x, size.y).withCentre (centre), c);
}

// A rounded box with a 1 px border, as the design's buttons and fields.
inline void rbox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge = col::line, float radius = 4.f)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);
    if (! edge.isTransparent())
    {
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.f);
    }
}

// cyan -> blue -> magenta along a loop; each loop slot starts at a different point
inline juce::Colour sliceColour (int loop, float position)
{
    const float x = std::fmod (juce::jlimit (0.f, 1.f, position) * 0.999f + 0.27f * (float) juce::jmax (0, loop), 1.f);
    const juce::Colour a (0xff5fe0ff), b (0xff5a68ff), c (0xffff56e8);
    return x < 0.5f ? a.interpolatedWith (b, x * 2.f) : b.interpolatedWith (c, x * 2.f - 1.f);
}

// `size` is the line height, as the views written before the 1.0 design use it.
inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (typeface (bold ? Weight::semibold : Weight::regular)).withHeight (size));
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
// With `outline` (not transparent): drawn in `fill` with a 1 px rim in `outline` round it, as the
// design's sequence cells.
inline void drawWave (juce::Graphics& g, const cs::Sample& s, int from, int to, juce::Rectangle<float> r, float gain = 1.f,
                      juce::Colour fill = {}, juce::Colour outline = {})
{
    from = juce::jlimit (0, s.length(), from);
    to = juce::jlimit (from, s.length(), to);
    const int columns = juce::jmax (1, (int) r.getWidth());
    if (to - from < 2 || r.getWidth() < 1.f) return;
    const auto clip = g.getClipBounds().toFloat();
    const int first = juce::jlimit (0, columns, (int) std::floor (clip.getX() - r.getX()) - 1);
    const int last = juce::jlimit (first, columns, (int) std::ceil (clip.getRight() - r.getX()) + 1);
    if (first >= last) return;

    const float* d = s.audio.getReadPointer (0);
    const float mid = r.getCentreY(), half = r.getHeight() * 0.5f;
    auto height = [&] (int x)
    {
        const int a = from + (int) ((juce::int64) (to - from) * x / columns);
        const int b = juce::jmax (a + 1, from + (int) ((juce::int64) (to - from) * (x + 1) / columns));
        const int step = juce::jmax (1, (b - a) / 64);
        float peak = 0.f;
        for (int i = a; i < b && i < to; i += step)
            peak = juce::jmax (peak, std::abs (d[i]));
        return juce::jmax (0.5f, juce::jmin (1.f, peak * gain) * half);
    };
    if (outline.isTransparent())
    {
        for (int x = first; x < last; ++x)
        {
            const float h = height (x);
            g.fillRect (r.getX() + (float) x, mid - h, 1.f, 2.f * h);
        }
        return;
    }
    // the rim first, one pixel wider each way, then the fill over it
    std::vector<float> hs ((size_t) (last - first));
    for (int x = first; x < last; ++x) hs[(size_t) (x - first)] = height (x);
    g.setColour (outline);
    for (int x = first; x < last; ++x)
    {
        const float h = hs[(size_t) (x - first)];
        g.fillRect (r.getX() + (float) x - 1.f, mid - h - 1.f, 3.f, 2.f * h + 2.f);
    }
    g.setColour (fill);
    for (int x = first; x < last; ++x)
    {
        const float h = hs[(size_t) (x - first)];
        g.fillRect (r.getX() + (float) x, mid - h, 1.f, 2.f * h);
    }
}

//==============================================================================
struct LookAndFeel : juce::LookAndFeel_V4
{
    LookAndFeel()
    {
        setDefaultSansSerifTypeface (typeface (Weight::regular));
        setColour (juce::ComboBox::backgroundColourId, col::raised);
        setColour (juce::ComboBox::outlineColourId, col::line);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::arrowColourId, col::accent);
        setColour (juce::PopupMenu::backgroundColourId, col::panel);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::chosen);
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
// Rounded button as in the design: dark fill, thin border, an optional icon in the accent colour
// before or after the label. `isOn` makes it show as selected.
struct Btn : juce::Component, juce::SettableTooltipClient
{
    // bare: icon or text only, no box even when on. chip: a dark chip without a border; on, lit with an accent border.
    // row: a menu row, text at the left; on, filled with a check mark at the right.
    enum class Look { box, flat, bare, chip, row };

    juce::String label;
    std::function<void()> onClick;
    std::function<bool()> isOn, isEnabledNow;
    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> icon;   // instead of the label
    const icons::Icon* glyph = nullptr;   // design icon: alone, or beside the label
    bool glyphAfter = false;              // the icon after the label, at the right edge
    float glyphScale = 1.f;
    float textSize = 13.f;                // line height, for views older than the 1.0 design
    float points = 0.f;                   // > 0: design text size in points, set with `text`
    int padLeft = 10, padRight = 10, gap = 8;   // with an icon beside the label
    juce::Colour ink = col::text;
    Look look = Look::box;
    juce::Justification align = juce::Justification::centred;

    Btn() = default;
    Btn (juce::String l, std::function<void()> click) : label (std::move (l)), onClick (std::move (click)) {}

    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const bool usable = ! isEnabledNow || isEnabledNow();
        const bool over = isMouseOver() && usable;
        auto r = getLocalBounds().toFloat();
        if (look == Look::box)
            rbox (g, r, on ? col::on : (over ? col::panel.brighter (0.12f) : col::panel), on ? col::accent : (over ? col::line.brighter (0.3f) : col::line));
        else if (look == Look::flat && (on || over))
            rbox (g, r, on ? col::on : col::panel.brighter (0.08f), juce::Colours::transparentBlack);
        else if (look == Look::chip)
            rbox (g, r, on ? col::on : (over ? col::panel.brighter (0.08f) : col::panel), on ? col::accent : juce::Colours::transparentBlack);
        else if (look == Look::row)
        {
            if (on || over) rbox (g, r, on ? col::chosen : col::panel.brighter (0.06f), juce::Colours::transparentBlack);
            drawLabel (g, label, getLocalBounds().withTrimmedLeft (9), on ? col::text : col::soft, 10.f);
            if (on)   // a check mark, 8 x 6, 22 px from the right
            {
                juce::Path tick;
                const float x = r.getRight() - 26.f, y = r.getCentreY();
                tick.startNewSubPath (x, y);
                tick.lineTo (x + 3.f, y + 3.f);
                tick.lineTo (x + 8.f, y - 3.f);
                g.setColour (col::accent);
                g.strokePath (tick, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            return;
        }

        const auto textColour = usable ? (on && look != Look::bare ? juce::Colours::white : ink) : col::faint;
        const auto iconColour = usable ? (on && look == Look::bare ? col::text : col::accent) : col::faint;
        if (icon) { icon (g, r.withSizeKeepingCentre (14.f, 14.f), textColour); return; }

        auto inner = getLocalBounds().withTrimmedLeft (padLeft).withTrimmedRight (padRight);
        if (glyph != nullptr && label.isEmpty())
        {
            drawIconAt (g, *glyph, r.getCentre(), iconColour, glyphScale);
            return;
        }
        if (glyph != nullptr)
        {
            const float w = iconSize (*glyph).x * glyphScale;
            const auto slot = glyphAfter ? inner.removeFromRight ((int) std::ceil (w)) : inner.removeFromLeft ((int) std::ceil (w));
            drawIconAt (g, *glyph, slot.toFloat().getCentre(), iconColour, glyphScale);
            if (! glyphAfter) inner.removeFromLeft (gap);
        }
        if (points > 0.f) drawLabel (g, label, glyph != nullptr || align != juce::Justification::centred ? inner : getLocalBounds().reduced (3, 0),
                                     textColour, points, glyph != nullptr ? juce::Justification::centredLeft : align);
        else drawText (g, label, getLocalBounds().reduced (3, 0), textColour, textSize);
    }
    // Design text: size in points and colour.
    Btn& text (float size, juce::Colour c = col::text) { points = size; ink = c; return *this; }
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

// The design's on / off switch: a pill with a knob. Disabled, it is drawn faded.
struct Toggle : Btn
{
    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const bool usable = ! isEnabledNow || isEnabledNow();
        const auto r = getLocalBounds().toFloat();
        const float d = r.getHeight() - 4.f;
        g.setOpacity (usable ? 1.f : 0.45f);
        g.setColour (on ? col::accent : col::line);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? juce::Colours::white : (isMouseOver() && usable ? col::soft : col::dim));
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ on ? r.getRight() - r.getHeight() * 0.5f : r.getX() + r.getHeight() * 0.5f,
                                                                   r.getCentreY() }));
    }
};

// A value edited by dragging up / down (or left / right as a bar). Double-click resets.
// The value is normalised 0..1; the owner maps it.
struct Drag : juce::Component, juce::SettableTooltipClient
{
    // knob: the older small knob. macro: the design's disc with an arc, an icon, name and value.
    // dial: the design's small ring with an icon (Pitch, Out), name and a line under it.
    // slider: the design's popover slider: name and value on a line, a 5 px track under them.
    // mini: the design's small effect knob, a disc of `disc` px with a tick, name and value under it.
    enum class Style { knob, box, bar, macro, dial, slider, mini };

    Style style = Style::box;
    juce::String name;
    std::function<float()> get;
    std::function<void (float, const juce::ModifierKeys&)> set;
    std::function<juce::String (float)> show;
    std::function<juce::String()> sub;   // dial: the line under the name; the value shows while held
    std::function<void()> begin, end;
    const icons::Icon* glyph = nullptr;  // macro and dial
    float def = 0.5f;
    float pixels = 160.f;             // drag distance for the full range
    int steps = 0;                    // > 0: the value has steps + 1 positions; the wheel moves one per notch
    bool hoverValue = false;          // knob: the value replaces the name while hovered or dragged
    bool centred = false;             // knob, macro: the arc grows from the middle
    bool frame = true;                // box: the border
    float points = 11.f;              // box: text size
    float disc = 19.f;                // mini: the knob's size
    juce::Colour boxFill = col::panel;   // box: the fill
    bool over = false, held = false;

    void paint (juce::Graphics& g) override
    {
        const float v = get ? juce::jlimit (0.f, 1.f, get()) : 0.f;
        const auto value = show ? show (v) : juce::String (juce::roundToInt (v * 100.f));
        auto r = getLocalBounds();

        if (style == Style::macro)
        {
            const auto c = juce::Point<float> ((float) getWidth() * 0.5f, 20.f);
            constexpr float a0 = -2.36f, a1 = 2.36f;
            g.setColour (col::panel);
            g.fillEllipse (juce::Rectangle<float> (36.f, 36.f).withCentre (c));
            g.setColour (over || held ? col::line.brighter (0.3f) : col::line);
            g.drawEllipse (juce::Rectangle<float> (38.f, 38.f).withCentre (c), 2.f);
            const float origin = centred ? 0.f : a0, tip = a0 + (a1 - a0) * v;
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, 19.f, 19.f, 0.f, juce::jmin (origin, tip), juce::jmax (origin, tip), true);
            g.setColour (col::accent);
            g.strokePath (arc, juce::PathStrokeType (2.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (glyph != nullptr) drawIconAt (g, *glyph, c, col::accent);
            drawLabel (g, name, { 0, 47, getWidth(), 14 }, col::soft, 9.f, juce::Justification::centred, Weight::medium);
            drawLabel (g, value, { 0, 70, getWidth(), 14 }, col::dim, 9.f, juce::Justification::centred);
            return;
        }
        if (style == Style::slider)
        {
            drawLabel (g, name, { 0, 0, getWidth() / 2, 16 }, col::text, 10.f);
            drawLabel (g, value, { getWidth() / 2, 0, getWidth() - getWidth() / 2 - 8, 16 }, col::text, 10.f, juce::Justification::centredRight);
            const juce::Rectangle<float> track (0.f, 23.f, (float) getWidth(), 5.f);
            g.setColour (col::lane);
            g.fillRoundedRectangle (track, 2.5f);
            g.setColour (col::accent);
            g.fillRoundedRectangle (track.withWidth (juce::jmax (0.f, track.getWidth() * v)), 2.5f);
            const float x = juce::jlimit (3.f, track.getRight() - 3.f, track.getWidth() * v);
            g.setColour (over || held ? juce::Colours::white : col::text);
            g.fillRoundedRectangle (juce::Rectangle<float> (6.f, 13.f).withCentre ({ x, track.getCentreY() }), 2.f);
            return;
        }
        if (style == Style::mini)
        {
            const juce::Point<float> c ((float) getWidth() * 0.5f, disc * 0.5f);
            g.setColour (juce::Colour (0xff1b1930));
            g.fillEllipse (juce::Rectangle<float> (disc, disc).withCentre (c));
            g.setColour (over || held ? col::accent : juce::Colour (0xff57537f));
            g.drawEllipse (juce::Rectangle<float> (disc - 1.f, disc - 1.f).withCentre (c), 1.f);
            const float angle = -2.36f + 4.72f * v, s = std::sin (angle), k = -std::cos (angle);
            g.setColour (col::text);
            g.drawLine (c.x + s * disc * 0.12f, c.y + k * disc * 0.12f, c.x + s * (disc * 0.5f - 3.f), c.y + k * (disc * 0.5f - 3.f), 1.5f);
            drawLabel (g, name, { 0, (int) disc + 3, getWidth(), 13 }, col::text, 10.f, juce::Justification::centred);
            drawLabel (g, value, { 0, (int) disc + 15, getWidth(), 13 }, col::soft, 10.f, juce::Justification::centred);
            return;
        }
        if (style == Style::dial)
        {
            const auto c = juce::Point<float> ((float) getWidth() * 0.5f, 17.f);
            g.setColour (col::panel);
            g.fillEllipse (juce::Rectangle<float> (30.f, 30.f).withCentre (c));
            g.setColour (over || held ? col::accent : col::ring);
            g.drawEllipse (juce::Rectangle<float> (32.f, 32.f).withCentre (c), 2.f);
            if (glyph != nullptr) drawIconAt (g, *glyph, c, col::accent);
            drawLabel (g, name, { 0, 36, getWidth(), 14 }, col::text, 10.f, juce::Justification::centred);
            drawLabel (g, held || ! sub ? value : sub(), { 0, 49, getWidth(), 14 }, col::dim, 9.f, juce::Justification::centred);
            return;
        }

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

        rbox (g, r.toFloat(), over || held ? boxFill.brighter (frame ? 0.f : 0.12f) : boxFill,
              ! frame ? juce::Colours::transparentBlack : over || held ? col::line.brighter (0.3f) : col::line, frame ? 4.f : 3.f);
        if (style == Style::bar)
        {
            g.setColour (col::accent.withAlpha (0.85f));
            g.fillRoundedRectangle (r.reduced (1).withWidth (juce::roundToInt ((float) (r.getWidth() - 2) * v)).toFloat(), 3.f);
        }
        if (style == Style::box)
            drawLabel (g, name.isEmpty() ? value : name + "  " + value, r.reduced (3, 0), col::soft, points, juce::Justification::centred);
        else
            drawText (g, name.isEmpty() ? value : name + "  " + value, r.reduced (3, 0),
                      v > 0.55f ? col::space : col::text, 12.f);
    }

    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        held = true;
        startValue = get ? get() : 0.f;
        if (begin) begin();
        if ((style == Style::bar || style == Style::slider) && set) apply ((float) e.x / (float) juce::jmax (1, getWidth()), e.mods);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (style == Style::bar || style == Style::slider)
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

// The design's popover: a rounded panel, a title at the top left and a close icon at the top right.
// Derived panels place `closeButton` (see placeClose) and call Popover::paint first.
struct Popover : juce::Component
{
    juce::String title;
    bool caps = false;      // small letter-spaced capitals ("GUIDE DRUM"); otherwise a 13 pt heading
    Btn closeButton;

    Popover (juce::String t, bool smallCaps) : title (std::move (t)), caps (smallCaps)
    {
        closeButton.glyph = &icons::close;
        closeButton.look = Btn::Look::bare;
        closeButton.setTooltip ("Close");
        closeButton.onClick = [this] { if (auto* o = findParentComponentOfClass<Overlay>()) if (o->close) o->close(); };
        addAndMakeVisible (closeButton);
    }
    // the close icon, `size` px, its right edge `right` px in from the panel's right, its top at `top`
    void placeClose (float size, int right, int top)
    {
        closeButton.glyphScale = size / iconSize (icons::close).x;
        const int s = (int) std::ceil (size) + 8;
        closeButton.setBounds (getWidth() - right - s + 4, top - 4, s, s);
    }
    void paint (juce::Graphics& g) override
    {
        rbox (g, getLocalBounds().toFloat(), col::panel, juce::Colour (0xff4a466d), 8.f);
        if (caps) drawLabel (g, title, { 16, 16, getWidth() - 60, 12 }, col::dim, 9.f, juce::Justification::centredLeft, Weight::semibold, 0.08f);
        else      drawLabel (g, title, { 16, 16, getWidth() - 140, 18 }, col::text, 13.f, juce::Justification::centredLeft, Weight::semibold);
    }
};
}
