#pragma once

// The Keyboard tab: four octaves (C1..B4), each key playing one slice.
#include "Theme.h"
#include "../Core/Patterns.h"

namespace ui
{
struct KeyboardView : juce::Component, juce::DragAndDropTarget
{
    Context& ctx;
    Btn shuffle { "Randomize keys", {} }, reset { "Reset keys", {} };
    int pressed = -1, dropKey = -1;
    uint64_t held = 0;                // one bit per key, as last drawn

    explicit KeyboardView (Context& c) : ctx (c)
    {
        shuffle.onClick = [this] { ctx.edit ([this] (cs::Project& p) { cs::patterns::randomizeKeys (p, ctx.proc.random()); }); };
        reset.onClick = [this] { ctx.edit (cs::patterns::assignDefaultKeys); };
        addAndMakeVisible (shuffle);
        addAndMakeVisible (reset);
    }

    static bool isBlack (int key) { const int n = key % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
    static int whitesBefore (int key)
    {
        static const int w[12] { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };
        return (key / 12) * 7 + w[key % 12];
    }
    void tick()
    {
        uint64_t now = 0;
        for (int k = 0; k < cs::kKeys; ++k)
            if (ctx.proc.keyboard.isNoteOnForChannels (0xffff, cs::kRootNote + k))
                now |= uint64_t (1) << k;
        if (now != held) { held = now; repaint(); }
    }

    juce::Rectangle<float> keys() const { return getLocalBounds().toFloat().reduced (10.f).withTrimmedTop (34.f); }

    juce::Rectangle<float> keyBounds (int key) const
    {
        const auto a = keys();
        const float w = a.getWidth() / 28.f;
        const float x = a.getX() + (float) whitesBefore (key) * w;
        return isBlack (key) ? juce::Rectangle<float> (x - w * 0.32f, a.getY(), w * 0.64f, a.getHeight() * 0.6f)
                             : juce::Rectangle<float> (x, a.getY(), w - 1.f, a.getHeight());
    }

    int keyAt (juce::Point<float> p) const
    {
        for (bool black : { true, false })
            for (int k = 0; k < cs::kKeys; ++k)
                if (isBlack (k) == black && keyBounds (k).contains (p)) return k;
        return -1;
    }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        drawText (g, "C1 - B4.  Drag a slice from a circle onto a key.  Right-click clears a key.",
                  { 260, 8, getWidth() - 270, 26 }, col::dim, 12.f, juce::Justification::centredRight);
        for (bool black : { false, true })
            for (int k = 0; k < cs::kKeys; ++k)
            {
                if (isBlack (k) != black) continue;
                const auto r = keyBounds (k);
                const auto ref = ctx.view.keyMap[(size_t) k];
                const bool used = cs::patterns::refExists (ctx.view, ref);
                const bool down = (held >> k) & 1;
                g.setColour (black ? juce::Colour (0xff0d0c18) : juce::Colour (0xffd9d8ee));
                g.fillRect (r);
                if (used)
                {
                    const auto& l = ctx.view.loops[(size_t) ref.loop];
                    g.setColour (sliceColour (ref.loop, (float) ref.slice / (float) l.starts.size()));
                    g.fillRect (r.withTrimmedTop (r.getHeight() - (black ? 26.f : 38.f)));
                    drawText (g, juce::String (ref.slice + 1), r.toNearestInt().removeFromBottom (black ? 26 : 22), col::space, 10.f);
                }
                if (down || k == dropKey)
                {
                    g.setColour (col::warn.withAlpha (0.7f));
                    g.fillRect (r);
                }
                g.setColour (col::line);
                g.drawRect (r, 1.f);
                if (k % 12 == 0)
                    drawText (g, "C" + juce::String (1 + k / 12), r.toNearestInt().withTrimmedBottom (38).removeFromBottom (16), col::space, 10.f);
            }
    }

    void resized() override
    {
        shuffle.setBounds (10, 8, 130, 26);
        reset.setBounds (146, 8, 100, 26);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int k = keyAt (e.position);
        if (k < 0) return;
        if (e.mods.isPopupMenu())
        {
            ctx.edit ([k] (cs::Project& p) { p.keyMap[(size_t) k] = {}; });
            return;
        }
        pressed = k;
        ctx.proc.keyboard.noteOn (1, cs::kRootNote + k, 1.0f);
        tick();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (pressed >= 0) ctx.proc.keyboard.noteOff (1, cs::kRootNote + pressed, 0.0f);
        pressed = -1;
        tick();
    }

    bool isInterestedInDragSource (const SourceDetails& d) override { return draggedSlice (d.description).valid(); }
    void itemDragMove (const SourceDetails& d) override { dropKey = keyAt (d.localPosition.toFloat()); repaint(); }
    void itemDragExit (const SourceDetails&) override   { dropKey = -1; repaint(); }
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
