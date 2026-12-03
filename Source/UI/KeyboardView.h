#pragma once

// The Keyboard tab: every MIDI note, C0..G10 (named as FL Studio does: C5 is middle C), four
// octaves at a time. The row of cells above the keys is all 128 notes with the open window: click
// it, use the arrows, or turn the wheel over the keys to move. The line at the top shows the slice of the
// key under the mouse, or of the last key played. Layout as the design file (docs/ui-layout.md).
#include "Theme.h"
#include "../Core/Patterns.h"
#include <bitset>

namespace ui
{
struct KeyboardView : juce::Component, juce::DragAndDropTarget
{
    static constexpr int kShown = 48;          // four octaves
    static constexpr int kMaxFirst = 84;       // the last window, C7 up, runs past G10: those keys stay blank
    static constexpr float kKeysX = 16.f, kKeysY = 66.f, kWhiteStep = 1248.f / 28.f, kWhiteW = 43.6f, kWhiteH = 122.f;
    static constexpr float kBlackW = 27.f, kBlackH = 73.f;
    static constexpr float kCellsX = 51.f, kCellsY = 46.f, kCellStep = 9.1875f, kCellW = 7.6f, kCellH = 10.f;

    inline static const juce::Colour whiteKey { 0xff23213a }, whiteEdge { 0xff343155 }, blackEdge { 0xff343256 },
                                      emptyCell { 0xff1e1c30 }, track { 0xff423f6b };

    Context& ctx;
    Btn shuffle { "Randomize keys", {} }, reset { "Reset keys", {} }, lower, higher;
    int firstKey = cs::kRootNote;              // MIDI note of the window's first key, always a C
    int pressed = -1, dropKey = -1, hoverKey = -1, lastKey = -1;
    bool draggingBar = false;
    std::bitset<cs::kKeys> held;               // keys down, as last drawn

    explicit KeyboardView (Context& c) : ctx (c)
    {
        shuffle.onClick = [this] { ctx.edit ([this] (cs::Project& p) { cs::patterns::randomizeKeys (p, ctx.proc.random()); }); };
        reset.onClick = [this] { ctx.edit (cs::patterns::assignDefaultKeys); };
        shuffle.setTooltip ("Put the slices on the keys in a random order");
        reset.setTooltip ("Back to the slices in order, from the lowest key");
        shuffle.glyph = &icons::dice;
        reset.glyph = &icons::refresh;
        for (auto* b : { &shuffle, &reset })
        {
            b->text (11.f, col::text);
            b->glyphScale = 14.f / iconSize (*b->glyph).x;
            b->padLeft = 10;
        }
        lower.label = juce::String::fromUTF8 ("\xe2\x80\xb9");
        higher.label = juce::String::fromUTF8 ("\xe2\x80\xba");
        lower.text (10.f, col::soft);
        higher.text (10.f, col::soft);
        lower.onClick = [this] { setFirstKey (firstKey - 12); };
        higher.onClick = [this] { setFirstKey (firstKey + 12); };
        lower.setTooltip ("An octave down");
        higher.setTooltip ("An octave up");
        for (auto* b : { &shuffle, &reset, &lower, &higher })
            addAndMakeVisible (*b);
    }

    void setFirstKey (int key)
    {
        key = juce::jlimit (0, kMaxFirst, key);
        key -= key % 12;
        if (key == firstKey) return;
        firstKey = key;
        repaint();
    }

    static bool isBlack (int note) { const int n = note % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
    static int whitesBefore (int note)
    {
        static const int w[12] { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };
        return (note / 12) * 7 + w[note % 12];
    }
    static juce::String noteName (int note)
    {
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (names[note % 12]) + juce::String (note / 12);
    }

    // Keys held by the mouse or by MIDI; a newly pressed one becomes the key shown at the top.
    void tick()
    {
        std::bitset<cs::kKeys> now;
        for (int k = 0; k < cs::kKeys; ++k)
            if (ctx.proc.keyboard.isNoteOnForChannels (0xffff, k))
                now.set ((size_t) k);
        if (now == held) return;
        const auto fresh = now & ~held;
        for (int k = 0; k < cs::kKeys; ++k)
            if (fresh.test ((size_t) k)) { lastKey = k; break; }
        held = now;
        repaint();
    }

    int focusKey() const { return hoverKey >= 0 ? hoverKey : lastKey; }

    // the row of all 128 notes, and the keys
    juce::Rectangle<float> bar() const  { return { kCellsX, kCellsY, kCellStep * (cs::kKeys - 1) + kCellW, kCellH }; }
    juce::Rectangle<float> keys() const { return { kKeysX, kKeysY, kWhiteStep * 28.f, kWhiteH }; }
    juce::Rectangle<float> cell (int note) const { return { kCellsX + kCellStep * (float) note, kCellsY, kCellW, kCellH }; }

    // A key of the open window; empty for one outside it.
    juce::Rectangle<float> keyBounds (int note) const
    {
        const int k = note - firstKey;
        if (k < 0 || k >= kShown) return {};
        const float x = kKeysX + (float) whitesBefore (k) * kWhiteStep;
        return isBlack (note) ? juce::Rectangle<float> (x - kBlackW * 0.5f, kKeysY, kBlackW, kBlackH)
                              : juce::Rectangle<float> (x, kKeysY, kWhiteW, kWhiteH);
    }

    int keyAt (juce::Point<float> p) const
    {
        for (bool black : { true, false })
            for (int k = firstKey; k < juce::jmin (cs::kKeys, firstKey + kShown); ++k)
                if (isBlack (k) == black && keyBounds (k).contains (p)) return k;
        return -1;
    }

    // Clicking the row opens the window around that octave.
    void jumpTo (float x)
    {
        const int note = juce::jlimit (0, cs::kKeys - 1, (int) ((x - kCellsX) / kCellStep));
        setFirstKey (note - note % 12 - 12);
    }

    cs::SliceRef refOf (int key) const
    {
        if (key < 0 || key >= cs::kKeys) return {};
        const auto ref = ctx.view.keyMap[(size_t) key];
        return cs::patterns::refExists (ctx.view, ref) ? ref : cs::SliceRef {};
    }
    juce::Colour colourOf (cs::SliceRef ref) const
    {
        return sliceColour (ref.loop, (float) ref.slice / (float) ctx.view.loops[(size_t) ref.loop].starts.size());
    }
    // The slice's audio, from its start to the next one.
    void drawSlice (juce::Graphics& g, cs::SliceRef ref, juce::Rectangle<float> r, juce::Colour fill, juce::Colour outline = {}) const
    {
        const auto& l = ctx.view.loops[(size_t) ref.loop];
        const int n = (int) l.starts.size();
        const int from = l.starts[(size_t) ref.slice];
        const int to = ref.slice + 1 < n ? l.starts[(size_t) ref.slice + 1] : l.end;
        g.setColour (fill);
        drawWave (g, *l.source, from, to, r, 1.f, fill, outline);
    }

    // The focused key's slice: name, length, its sound, and where it sits in its loop.
    void paintFocus (juce::Graphics& g) const
    {
        const int key = focusKey();
        const auto ref = refOf (key);
        if (! ref.valid())
        {
            drawLabel (g, key >= 0 ? noteName (key) + juce::String::fromUTF8 (" \xc2\xb7 no slice on this key")
                                   : juce::String ("Point at a key to see its slice. Drag a slice from a circle onto a key; right-click clears it."),
                       { 298, 9, 760, 30 }, col::dim, 10.f);
            return;
        }
        const auto& l = ctx.view.loops[(size_t) ref.loop];
        const int n = (int) l.starts.size();
        const int from = l.starts[(size_t) ref.slice];
        const int to = ref.slice + 1 < n ? l.starts[(size_t) ref.slice + 1] : l.end;
        const auto colour = colourOf (ref);
        const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");

        drawLabel (g, noteName (key) + dot + "Slice " + juce::String (ref.slice + 1), { 298, 7, 150, 18 }, col::text, 11.5f,
                   juce::Justification::centredLeft, Weight::semibold);
        drawLabel (g, juce::String ((to - from) / l.source->sampleRate, 2) + " s" + dot + l.name, { 298, 25, 150, 14 }, col::dim, 10.f);
        drawSlice (g, ref, { 454.f, 12.f, 268.f, 27.f }, colour);

        const juce::Rectangle<float> line (742.f, 21.f, 145.f, 2.f);
        g.setColour (track);
        g.fillRect (line);
        const float length = (float) juce::jmax (1, l.source->length());
        g.setColour (colour);
        g.fillRoundedRectangle (juce::Rectangle<float> (9.f, 6.f).withCentre ({ line.getX() + line.getWidth() * (float) from / length + 4.5f,
                                                                                line.getCentreY() }), 1.5f);
    }

    void paintCells (juce::Graphics& g) const
    {
        for (int k = 0; k < cs::kKeys; ++k)
        {
            const auto ref = refOf (k);
            g.setColour (held.test ((size_t) k) ? col::warn : ref.valid() ? colourOf (ref) : emptyCell);
            g.fillRoundedRectangle (cell (k), 1.5f);
        }
        const auto first = cell (firstKey), last = cell (juce::jmin (cs::kKeys - 1, firstKey + kShown - 1));
        const juce::Rectangle<float> window (first.getX() - 2.f, kCellsY - 3.f, last.getRight() - first.getX() + 4.f, 16.f);
        g.setColour (col::accent);
        g.drawRoundedRectangle (window.reduced (0.5f), 2.f, 1.f);
    }

    void paintKey (juce::Graphics& g, int k) const
    {
        const bool black = isBlack (k);
        const auto r = keyBounds (k);
        if (k >= cs::kKeys)                                  // past G10: no such MIDI note
        {
            rbox (g, r, col::lower, black ? blackEdge : whiteEdge, 2.f);
            return;
        }
        const auto ref = refOf (k);
        const bool lit = held.test ((size_t) k) || k == dropKey;
        rbox (g, r, black ? col::lane : whiteKey, lit ? col::warn : k == focusKey() ? col::accent : black ? blackEdge : whiteEdge, 2.f);
        if (lit)
        {
            g.setColour (col::warn.withAlpha (0.25f));
            g.fillRoundedRectangle (r.reduced (1.f), 2.f);
        }
        const auto labelColour = lit ? col::text : col::soft;
        if (ref.valid())
        {
            const auto colour = lit ? col::warn : colourOf (ref);
            const float waveW = black ? 17.f : 29.6f, waveY = black ? 31.f : 68.f, waveH = black ? 16.f : 26.f;
            drawSlice (g, ref, juce::Rectangle<float> (waveW, waveH).withCentre ({ r.getCentreX(), r.getY() + waveY }), colour,
                       juce::Colour (0xff08070f));
            g.setColour (colour);
            g.fillRect (black ? juce::Rectangle<float> (r.getX(), r.getY() + 67.f, r.getWidth(), 6.f)
                              : juce::Rectangle<float> (r.getX(), r.getY() + 115.f, r.getWidth(), 7.f));
        }
        if (black)
        {
            if (ref.valid())
                drawLabel (g, juce::String (ref.slice + 1), juce::Rectangle<float> (r.getX(), r.getY() + 49.f, r.getWidth(), 13.f).toNearestInt(),
                           labelColour, 9.5f, juce::Justification::centred);
            return;
        }
        const bool c = k % 12 == 0;
        if (c || ref.valid())
            drawLabel (g, c ? noteName (k) : juce::String (ref.slice + 1),
                       juce::Rectangle<float> (r.getX(), r.getY() + 92.f, r.getWidth(), 15.f).toNearestInt(),
                       c ? col::text : labelColour, 10.5f, juce::Justification::centred, c ? Weight::semibold : Weight::regular);
    }

    void paint (juce::Graphics& g) override
    {
        paintFocus (g);
        int assigned = 0;
        for (int k = firstKey; k < juce::jmin (cs::kKeys, firstKey + kShown); ++k)
            if (refOf (k).valid()) ++assigned;
        drawLabel (g, juce::String (assigned) + " / " + juce::String (kShown) + " keys assigned", { 1000, 14, 213, 14 }, col::dim, 10.f,
                   juce::Justification::centredRight);
        paintCells (g);
        for (bool black : { false, true })
            for (int k = firstKey; k < firstKey + kShown; ++k)
                if (isBlack (k) == black) paintKey (g, k);
    }

    void resized() override
    {
        shuffle.setBounds (16, 9, 139, 26);
        reset.setBounds (163, 9, 108, 26);
        lower.setBounds (16, 44, 27, 16);
        higher.setBounds (1237, 44, 27, 16);
    }

    void setHover (int key)
    {
        if (key == hoverKey) return;
        hoverKey = key;
        repaint();
    }
    void mouseMove (const juce::MouseEvent& e) override { setHover (keyAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override   { setHover (-1); }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float delta = w.deltaY != 0.f ? w.deltaY : w.deltaX;
        if (delta != 0.f) setFirstKey (firstKey + (delta > 0.f ? 12 : -12));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        draggingBar = bar().expanded (0.f, 4.f).contains (e.position);
        if (draggingBar) { jumpTo (e.position.x); return; }
        const int k = keyAt (e.position);
        if (k < 0) return;
        if (e.mods.isPopupMenu())
        {
            ctx.edit ([k] (cs::Project& p) { p.keyMap[(size_t) k] = {}; });
            return;
        }
        pressed = k;
        ctx.proc.keyboard.noteOn (1, k, 1.0f);
        tick();
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (draggingBar) jumpTo (e.position.x); }
    void mouseUp (const juce::MouseEvent&) override
    {
        draggingBar = false;
        if (pressed >= 0) ctx.proc.keyboard.noteOff (1, pressed, 0.0f);
        pressed = -1;
        tick();
    }

    bool isInterestedInDragSource (const SourceDetails& d) override { return draggedSlice (d.description).valid(); }
    void itemDragMove (const SourceDetails& d) override
    {
        dropKey = keyAt (d.localPosition.toFloat());
        hoverKey = dropKey;
        repaint();
    }
    void itemDragExit (const SourceDetails&) override { dropKey = hoverKey = -1; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        const auto ref = draggedSlice (d.description);
        const int k = keyAt (d.localPosition.toFloat());
        dropKey = -1;
        if (k >= 0) ctx.edit ([k, ref] (cs::Project& p) { p.keyMap[(size_t) k] = ref; });
        repaint();
    }
};
}
