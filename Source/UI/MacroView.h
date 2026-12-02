#pragma once

// The five macro knobs under the circles, and their Rnd Pitch scale options.
#include "Theme.h"
#include "../Core/Patterns.h"

namespace ui
{
namespace pat = cs::patterns;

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
