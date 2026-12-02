#pragma once

// The five macro knobs under the circles, and their Rnd Pitch scale options.
#include "Theme.h"
#include "../Core/Patterns.h"

namespace ui
{
namespace pat = cs::patterns;

// Rnd Pitch – Scale: 376 x 311 above the macro knobs, as the design. A one-octave keyboard from
// the root shows the scale's notes; clicking a note makes a Custom scale.
struct ScalePanel : Popover
{
    static constexpr int kButtons = pat::kScales - 1;      // Custom is made with the keys, not a button

    Context& ctx;
    std::array<Btn, kButtons> scales;
    Btn upDown, upOnly { "+", {} };

    explicit ScalePanel (Context& c) : Popover (juce::String::fromUTF8 ("Rnd Pitch \xe2\x80\x93 Scale"), false), ctx (c)
    {
        for (int i = 0; i < kButtons; ++i)
        {
            auto& b = scales[(size_t) i];
            b.label = pat::scaleName (i);
            b.text (10.f, col::soft);
            b.isOn = [this, i] { return ctx.proc.macros().scale == i; };
            b.onClick = [this, i] { choose (i); };
            addAndMakeVisible (b);
        }
        upDown.label = juce::String::fromUTF8 ("\xc2\xb1");
        upDown.text (11.f, col::soft);
        upOnly.text (11.f, col::soft);
        upDown.setTooltip ("Pitch up and down");
        upOnly.setTooltip ("Pitch up only");
        upDown.isOn = [this] { return ctx.proc.macros().bipolar; };
        upOnly.isOn = [this] { return ! ctx.proc.macros().bipolar; };
        upDown.onClick = [this] { ctx.setParam (ids::bipolar, 1.f); repaint(); };
        upOnly.onClick = [this] { ctx.setParam (ids::bipolar, 0.f); repaint(); };
        addAndMakeVisible (upDown);
        addAndMakeVisible (upOnly);
    }

    void choose (int scale)
    {
        auto* p = ctx.proc.apvts.getParameter (ids::scale);
        p->setValueNotifyingHost (p->convertTo0to1 ((float) scale));
        repaint();
        for (auto* child : getChildren()) child->repaint();
    }

    // The root: the key everything is playing in, C when unknown.
    int rootNote() const
    {
        const int key = cs::masterKey (ctx.view);
        if (key < 0) return 0;
        const int root = key + (cs::masterKeyIsMajor (ctx.view) ? 3 : 0) + ctx.view.globalPitch;
        return ((root % 12) + 12) % 12;
    }

    static bool isBlack (int note) { return note == 1 || note == 3 || note == 6 || note == 8 || note == 10; }

    // Key `step` semitones above the root. Seven white keys 47 x 65, 49 apart, from the root (or the
    // white key below it when the root is black); black keys 29 x 39 over the gaps.
    juce::Rectangle<int> keyBounds (int step) const
    {
        const int root = rootNote();
        const int first = isBlack (root) ? (root + 11) % 12 : root;   // the first white key
        const int note = (root + step) % 12;
        const int offset = (note - first + 12) % 12;                  // semitones above the first white key
        int whites = 0;
        for (int k = 0; k < offset; ++k)
            if (! isBlack ((first + k) % 12)) ++whites;
        if (! isBlack (note)) return { 16 + 49 * whites, 213, 47, 65 };
        return juce::Rectangle<int> (29, 39).withCentre ({ 16 + 49 * whites - 3, 213 + 19 }).withY (213);
    }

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
        for (bool black : { true, false })   // black keys lie over the white ones
            for (int step = 0; step < 12; ++step)
                if (isBlack ((rootNote() + step) % 12) == black && keyBounds (step).contains (e.getPosition()))
                    return toggleNote (step);
    }

    void paint (juce::Graphics& g) override
    {
        const auto m = ctx.proc.macros();
        title = juce::String::fromUTF8 (m.scale == pat::kCustomScale ? "Rnd Pitch \xe2\x80\x93 Custom" : "Rnd Pitch \xe2\x80\x93 Scale");
        Popover::paint (g);

        static const char* names[] { "C", "C\xe2\x99\xaf", "D", "D\xe2\x99\xaf", "E", "F", "F\xe2\x99\xaf", "G", "G\xe2\x99\xaf", "A", "A\xe2\x99\xaf", "B" };
        const int root = rootNote();
        drawLabel (g, "ROOT  " + juce::String::fromUTF8 (names[root]), { 16, 189, 80, 12 }, col::dim, 9.f,
                   juce::Justification::centredLeft, Weight::semibold, 0.08f);
        drawLabel (g, pat::scaleName (m.scale) + juce::String::fromUTF8 (" \xc2\xb7 click notes to customize"), { 101, 189, 260, 12 }, col::dim, 9.f);

        const int mask = pat::scaleMask (m.scale, m.notes);
        for (bool black : { false, true })
            for (int step = 0; step < 12; ++step)
            {
                const int note = (root + step) % 12;
                if (isBlack (note) != black) continue;
                const auto r = keyBounds (step).toFloat();
                const bool in = (mask >> step) & 1;
                g.setColour (black ? (in ? juce::Colour (0xff7370de) : juce::Colour (0xff1b182e))
                                   : (in ? col::accent : juce::Colour (0xff403b5b)));
                g.fillRoundedRectangle (r, 2.f);
                if (black) { g.setColour (col::panel); g.drawRoundedRectangle (r, 2.f, 1.f); }
                drawLabel (g, juce::String::fromUTF8 (names[note]), r.toNearestInt().withTop ((int) r.getBottom() - (black ? 17 : 21)).withHeight (13),
                           in ? juce::Colour (0xff2a2850) : col::dim, black ? 8.f : 10.f, juce::Justification::centred);
            }
        drawLabel (g, "Custom note mask follows the loop key", { 16, 290, 300, 12 }, col::dim, 9.f);
    }

    void resized() override
    {
        placeClose (16.f, 18, 17);
        upDown.setBounds (258, 11, 30, 28);
        upOnly.setBounds (292, 11, 30, 28);
        for (int i = 0; i < kButtons; ++i)
            scales[(size_t) i].setBounds (16 + (i % 4) * 87, 55 + (i / 4) * 31, 81, 26);
    }
};
struct Macros : juce::Component
{
    Context& ctx;
    std::array<Drag, 5> knobs;
    Btn options { "...", {} };
    std::function<void()> openOptions;
    std::array<float, 6> shown {};   // the five values and Up and down, as last drawn

    // Host automation moves the knobs without an edit.
    void tick()
    {
        const std::array<float, 6> now { ctx.param (ids::gate), ctx.param (ids::nudge), ctx.param (ids::chance),
                                         ctx.param (ids::tight), ctx.param (ids::rndPitch), ctx.param (ids::bipolar) };
        for (size_t i = 0; i < knobs.size(); ++i)
            if (now[i] != shown[i] || (i == 4 && now[5] != shown[5]))
                knobs[i].repaint();
        shown = now;
    }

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
        const icons::Icon* glyph[] { &icons::gate, &icons::nudge, &icons::chance, &icons::tight, &icons::rndPitch };
        for (size_t i = 0; i < 5; ++i)
        {
            knobs[i].style = Drag::Style::macro;
            ctx.attach (knobs[i], id[i]);
            knobs[i].name = name[i];
            knobs[i].glyph = glyph[i];
            knobs[i].setTooltip (help[i]);
            // the design writes "75%", no space
            knobs[i].show = [show = knobs[i].show] (float v) { return show (v).replace (" %", "%"); };
            addAndMakeVisible (knobs[i]);
        }
        knobs[3].centred = true;
        knobs[4].show = [this] (float v)
        {
            const int st = juce::roundToInt (v * 24.f);
            if (st == 0) return juce::String ("0 st");
            const bool both = ctx.proc.macros().bipolar;
            return juce::String::fromUTF8 (both ? "\xc2\xb1" : "+") + juce::String (st) + " st";
        };
        options.label = {};
        options.glyph = &icons::dots;
        options.setTooltip ("Rnd Pitch: scale and direction");
        options.onClick = [this] { if (openOptions) openOptions(); };
        addAndMakeVisible (options);
    }
    void paint (juce::Graphics& g) override
    {
        drawLabel (g, "PERFORMANCE", { 10, 7, 160, 14 }, col::dim, 9.f, juce::Justification::centredLeft, Weight::medium, 0.12f);
    }
    // Laid out as the design: 290 x 124, knobs 56 apart.
    void resized() override
    {
        options.setBounds (254, 0, 29, 24);
        for (int i = 0; i < 5; ++i)
            knobs[(size_t) i].setBounds (i * 56, 35, 56, 86);
    }
};
}
