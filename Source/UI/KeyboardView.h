#pragma once

// The Keyboard tab: every MIDI note, C0..G10 (named as FL Studio does: C5 is middle C), four
// octaves at a time. The thin bar above the keys shows all 128 notes and the open window: click
// it, use < >, or turn the wheel over the keys to move. The strip at the top shows the slice of
// the key under the mouse, or of the last key played.
#include "Theme.h"
#include "../Core/Patterns.h"
#include <bitset>

namespace ui
{
struct KeyboardView : juce::Component, juce::DragAndDropTarget
{
    static constexpr int kShown = 48;          // four octaves
    static constexpr int kMaxFirst = 84;       // the last window, C7 up, runs past G10: those keys stay blank

    Context& ctx;
    Btn shuffle { "Randomize keys", {} }, reset { "Reset keys", {} }, lower { "<", {} }, higher { ">", {} };
    int firstKey = cs::kRootNote;              // MIDI note of the window's first key, always a C
    int pressed = -1, dropKey = -1, hoverKey = -1, lastKey = -1;
    bool draggingBar = false;
    std::bitset<cs::kKeys> held;               // keys down, as last drawn

    explicit KeyboardView (Context& c) : ctx (c)
    {
        shuffle.onClick = [this] { ctx.edit ([this] (cs::Project& p) { cs::patterns::randomizeKeys (p, ctx.proc.random()); }); };
        reset.onClick = [this] { ctx.edit (cs::patterns::assignDefaultKeys); };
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

    // Keys held by the mouse or by MIDI; a newly pressed one becomes the key shown in the strip.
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

    juce::Rectangle<int> strip() const      { return { 256, 8, getWidth() - 266, 40 }; }
    juce::Rectangle<float> bar() const      { return { 44.f, 54.f, (float) getWidth() - 88.f, 14.f }; }
    juce::Rectangle<float> keys() const     { return getLocalBounds().toFloat().reduced (10.f).withTrimmedTop (64.f); }

    // A key of the open window; empty for one outside it.
    juce::Rectangle<float> keyBounds (int note) const
    {
        const int k = note - firstKey;
        if (k < 0 || k >= kShown) return {};
        const auto a = keys();
        const float w = a.getWidth() / 28.f;
        const float x = a.getX() + (float) whitesBefore (k) * w;
        return isBlack (note) ? juce::Rectangle<float> (x - w * 0.32f, a.getY(), w * 0.64f, a.getHeight() * 0.6f)
                              : juce::Rectangle<float> (x, a.getY(), w - 1.f, a.getHeight());
    }

    int keyAt (juce::Point<float> p) const
    {
        for (bool black : { true, false })
            for (int k = firstKey; k < juce::jmin (cs::kKeys, firstKey + kShown); ++k)
                if (isBlack (k) == black && keyBounds (k).contains (p)) return k;
        return -1;
    }

    // A note in the bar of all 128: 75 white keys across.
    juce::Rectangle<float> barKey (int note) const
    {
        const auto b = bar();
        const float w = b.getWidth() / 75.f;
        const float x = b.getX() + (float) whitesBefore (note) * w;
        return isBlack (note) ? juce::Rectangle<float> (x - w * 0.3f, b.getY(), w * 0.6f, b.getHeight() * 0.6f)
                              : juce::Rectangle<float> (x, b.getY(), w - 0.5f, b.getHeight());
    }

    // Clicking the bar opens the window around that octave.
    void jumpTo (float x)
    {
        const auto b = bar();
        const int white = juce::jlimit (0, 74, (int) ((x - b.getX()) / (b.getWidth() / 75.f)));
        static const int notes[7] { 0, 2, 4, 5, 7, 9, 11 };
        const int note = (white / 7) * 12 + notes[white % 7];
        setFirstKey (note - note % 12 - 12);
    }

    // The focused key's slice, zoomed in, with where it sits in its loop underneath.
    void paintStrip (juce::Graphics& g) const
    {
        const auto area = strip();
        box (g, area, col::space);
        const int key = focusKey();
        const auto ref = key >= 0 ? ctx.view.keyMap[(size_t) key] : cs::SliceRef {};
        if (! cs::patterns::refExists (ctx.view, ref))
        {
            drawText (g, key >= 0 ? noteName (key) + juce::String::fromUTF8 ("  \xc2\xb7  no slice on this key")
                                  : juce::String ("Point at a key to see its slice. Drag a slice from a circle onto a key; right-click clears it."),
                      area, col::dim, 12.f);
            return;
        }

        const auto& l = ctx.view.loops[(size_t) ref.loop];
        const int n = (int) l.starts.size();
        const int from = l.starts[(size_t) ref.slice];
        const int to = ref.slice + 1 < n ? l.starts[(size_t) ref.slice + 1] : l.end;
        const auto colour = sliceColour (ref.loop, (float) ref.slice / (float) n);

        auto r = area.reduced (8, 4);
        auto label = r.removeFromLeft (200);
        drawText (g, noteName (key) + juce::String::fromUTF8 ("  \xc2\xb7  Slice ") + juce::String (ref.slice + 1),
                  label.removeFromTop (16), col::text, 12.f, juce::Justification::centredLeft, true);
        drawText (g, juce::String ((to - from) / l.source->sampleRate, 2) + juce::String::fromUTF8 (" s  \xc2\xb7  ") + l.name,
                  label, col::dim, 11.f, juce::Justification::centredLeft);

        auto wave = r.toFloat();
        const auto where = wave.removeFromBottom (3.f);
        g.setColour (colour);
        drawWave (g, *l.source, from, to, wave.withTrimmedBottom (2.f));

        const float length = (float) juce::jmax (1, l.source->length());
        g.setColour (col::line);
        g.fillRect (where);
        g.setColour (colour);
        g.fillRect (where.getX() + where.getWidth() * (float) from / length, where.getY(),
                    juce::jmax (2.f, where.getWidth() * (float) (to - from) / length), where.getHeight());
    }

    void paintBar (juce::Graphics& g) const
    {
        const auto b = bar();
        g.setColour (col::space);
        g.fillRect (b.expanded (1.f));
        for (bool black : { false, true })
            for (int k = 0; k < cs::kKeys; ++k)
            {
                if (isBlack (k) != black) continue;
                const auto ref = ctx.view.keyMap[(size_t) k];
                auto colour = black ? juce::Colour (0xff0d0c18) : juce::Colour (0xff9c9bb4);
                if (cs::patterns::refExists (ctx.view, ref))
                    colour = sliceColour (ref.loop, (float) ref.slice / (float) ctx.view.loops[(size_t) ref.loop].starts.size());
                if (held.test ((size_t) k)) colour = col::warn;
                g.setColour (colour);
                g.fillRect (barKey (k));
            }
        const auto first = barKey (firstKey), last = barKey (juce::jmin (cs::kKeys - 1, firstKey + kShown - 1));
        g.setColour (col::accent);
        g.drawRect (juce::Rectangle<float> (first.getX() - 1.f, b.getY() - 2.f, last.getRight() - first.getX() + 2.f, b.getHeight() + 4.f), 1.5f);
    }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        paintStrip (g);
        paintBar (g);
        for (bool black : { false, true })
            for (int k = firstKey; k < firstKey + kShown; ++k)
            {
                if (isBlack (k) != black) continue;
                const auto r = keyBounds (k);
                if (k >= cs::kKeys)                                  // past G10: no such MIDI note
                {
                    g.setColour (col::raised);
                    g.fillRect (r);
                    continue;
                }
                const auto ref = ctx.view.keyMap[(size_t) k];
                const bool used = cs::patterns::refExists (ctx.view, ref);
                g.setColour (black ? juce::Colour (0xff0d0c18) : juce::Colour (0xffd9d8ee));
                g.fillRect (r);
                if (used)
                {
                    const auto& l = ctx.view.loops[(size_t) ref.loop];
                    g.setColour (sliceColour (ref.loop, (float) ref.slice / (float) l.starts.size()));
                    g.fillRect (r.withTrimmedTop (r.getHeight() - (black ? 26.f : 38.f)));
                    drawText (g, juce::String (ref.slice + 1), r.toNearestInt().removeFromBottom (black ? 26 : 22), col::space, 10.f);
                }
                if (held.test ((size_t) k) || k == dropKey)
                {
                    g.setColour (col::warn.withAlpha (0.7f));
                    g.fillRect (r);
                }
                g.setColour (k == focusKey() ? col::accent : col::line);
                g.drawRect (r, k == focusKey() ? 2.f : 1.f);
                if (k % 12 == 0)
                    drawText (g, noteName (k), r.toNearestInt().withTrimmedBottom (38).removeFromBottom (16), col::space, 10.f);
            }
    }

    void resized() override
    {
        shuffle.setBounds (10, 15, 130, 26);
        reset.setBounds (146, 15, 100, 26);
        lower.setBounds (10, 52, 28, 18);
        higher.setBounds (getWidth() - 38, 52, 28, 18);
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
