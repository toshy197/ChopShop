#pragma once

#include "Theme.h"
#include "../Core/Guide.h"
#include "../Core/Slicer.h"

namespace ui
{
// Drag this onto a DAW track: renders the sequence to a WAV first.
struct DragAudioButton : juce::Component
{
    Context& ctx;
    int laps = 1;
    bool dragging = false;

    explicit DragAudioButton (Context& c) : ctx (c) {}

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::raised);
        drawText (g, "Drag Audio to DAW  (" + juce::String (laps) + "x)", getLocalBounds(), ctx.view.loadedCount() > 0 ? col::text : col::dim);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (! e.mods.isPopupMenu()) return;
        juce::PopupMenu m;
        for (int n : { 1, 2, 4, 8 })
            m.addItem (n, juce::String (n) + (n == 1 ? " pass" : " passes"), true, n == laps);
        const juce::Component::SafePointer<DragAudioButton> self (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [self] (int r)
        {
            if (self != nullptr && r > 0) { self->laps = r; self->repaint(); }
        });
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6) return;
        dragging = true;
        const auto file = ctx.proc.bounceToTempFile (laps);
        if (file.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
};

//==============================================================================
struct GuidePanel : juce::Component
{
    Context& ctx;
    std::array<Btn, cs::kGuideTypes> types;
    Drag volume, duck;

    explicit GuidePanel (Context& c) : ctx (c)
    {
        for (int i = 0; i < cs::kGuideTypes; ++i)
        {
            auto& b = types[(size_t) i];
            const auto type = cs::guideAt (i);
            b.label = cs::guideName (type);
            b.isOn = [this, type] { return ctx.view.guide.type == type; };
            b.onClick = [this, type] { ctx.edit ([type] (cs::Project& p) { p.guide.type = type; }, false); repaint(); };
            addAndMakeVisible (b);
        }
        volume.style = duck.style = Drag::Style::bar;
        volume.name = "Volume";
        volume.def = 30.f / 36.f;
        volume.get = [this] { return (ctx.view.guide.volumeDb + 30.f) / 36.f; };
        volume.set = [this] (float v, const juce::ModifierKeys&) { ctx.edit ([v] (cs::Project& p) { p.guide.volumeDb = v * 36.f - 30.f; }, false); };
        volume.show = [] (float v) { return juce::String (v * 36.f - 30.f, 1) + " dB"; };
        duck.name = "Duck";
        duck.def = 0.f;
        duck.show = [] (float v) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
        duck.get = [this] { return ctx.view.guide.duck; };
        duck.set = [this] (float v, const juce::ModifierKeys&) { ctx.edit ([v] (cs::Project& p) { p.guide.duck = v; }, false); };
        addAndMakeVisible (volume);
        addAndMakeVisible (duck);
    }
    void paint (juce::Graphics& g) override { box (g, getLocalBounds(), col::panel); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (6);
        for (auto& b : types) b.setBounds (r.removeFromTop (24).reduced (0, 1));
        r.removeFromTop (6);
        volume.setBounds (r.removeFromTop (24));
        r.removeFromTop (4);
        duck.setBounds (r.removeFromTop (24));
    }
};

//==============================================================================
struct TopBar : juce::Component
{
    Context& ctx;
    DragAudioButton drag;
    Btn library { "Sound Lib", {} }, play, randomize { "Randomize", {} }, samples { "Samples", {} },
        slices { "Slices", {} }, guide, midiOnly { "MIDI only", {} };
    Drag pitch, out;
    std::function<void()> openLibrary, openGuide;
    int shownBpm = -1;
    bool shownOn = false, shownStop = false;
    float shownGain = -1.f;
    bool shownMidiOnly = false;

    explicit TopBar (Context& c) : ctx (c), drag (c)
    {
        library.onClick = [this] { if (openLibrary) openLibrary(); };
        play.onClick = [this] { ctx.setParam (ids::play, ctx.param (ids::play) > 0.5f ? 0.f : 1.f); };
        play.isOn = [this] { return ctx.param (ids::play) > 0.5f || ctx.proc.isRunning(); };
        randomize.onClick = [this] { ctx.proc.randomizeAll(); ctx.sync(); };
        samples.onClick = [this] { ctx.proc.randomizeSamples(); ctx.sync(); };
        slices.onClick = [this] { ctx.proc.randomizeSlices(); ctx.sync(); };
        guide.onClick = [this] { if (openGuide) openGuide(); };
        samples.setTooltip ("Replace every loop with another one from your library");
        midiOnly.isOn = [this] { return ctx.param (ids::midiOnly) > 0.5f; };
        midiOnly.onClick = [this] { ctx.setParam (ids::midiOnly, ctx.param (ids::midiOnly) > 0.5f ? 0.f : 1.f); };
        midiOnly.setTooltip ("Only MIDI notes play: the sequence stays silent when the DAW or Play runs. Drag Audio still renders the sequence.");
        midiOnly.textSize = 11.5f;
        slices.setTooltip ("New slices, same rhythm");

        pitch.style = out.style = Drag::Style::knob;
        pitch.def = 0.5f;
        pitch.pixels = 200.f;
        pitch.steps = 24;
        pitch.get = [this] { return (float) (ctx.view.globalPitch + 12) / 24.f; };
        pitch.begin = [this] { ctx.beginGesture(); };
        pitch.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int st = juce::roundToInt (v * 24.f) - 12;
            if (st != ctx.view.globalPitch) ctx.gestureEdit ([st] (cs::Project& p) { p.globalPitch = st; });
        };
        pitch.show = [] (float v) { const int st = juce::roundToInt (v * 24.f) - 12; return (st > 0 ? "+" : "") + juce::String (st) + " st"; };
        ctx.attach (out, ids::gain);
        out.name = "Out";

        for (auto* comp : std::initializer_list<juce::Component*> { &drag, &library, &play, &randomize, &samples, &slices, &guide, &pitch, &out, &midiOnly })
            addAndMakeVisible (comp);
        play.textSize = 15.f;
        tick();
        refresh();
    }

    void refresh()
    {
        play.label = ctx.param (ids::play) > 0.5f ? "Stop" : "Play";
        guide.label = "Guide: " + juce::String (cs::guideName (ctx.view.guide.type));
        const int key = cs::masterKey (ctx.view);
        pitch.name = key < 0 ? juce::String ("Pitch")
                             : "Pitch " + cs::keyName (((key + ctx.view.globalPitch) % 12 + 12) % 12,
                                                             cs::masterKeyIsMajor (ctx.view));
        repaint();
        play.repaint();
    }

    // Tempo, transport and output gain come from the host: repaint what moved.
    void tick()
    {
        const int bpm = juce::roundToInt (ctx.proc.currentBpm());
        if (bpm != shownBpm) { shownBpm = bpm; repaint (bpmArea()); }
        const bool on = play.isOn(), stop = ctx.param (ids::play) > 0.5f;
        if (on != shownOn || stop != shownStop)
        {
            shownOn = on;
            shownStop = stop;
            play.label = stop ? "Stop" : "Play";
            play.repaint();
        }
        if (const float gain = ctx.param (ids::gain); gain != shownGain) { shownGain = gain; out.repaint(); }
        if (const bool m = ctx.param (ids::midiOnly) > 0.5f; m != shownMidiOnly) { shownMidiOnly = m; midiOnly.repaint(); }
    }

    juce::Rectangle<int> bpmArea() const { return { getWidth() / 2 - 60, 74, 120, 16 }; }

    void paint (juce::Graphics& g) override
    {
        const int mid = getWidth() / 2;
        box (g, { mid - 232, 0, 464, 46 }, col::panel);
        drawText (g, juce::String (shownBpm) + " BPM", bpmArea(), col::dim, 11.f);
    }

    void resized() override
    {
        const int mid = getWidth() / 2;
        drag.setBounds (16, 12, 210, 30);
        library.setBounds (mid - 224, 8, 148, 30);
        play.setBounds (mid - 62, 6, 124, 66);
        randomize.setBounds (mid + 76, 8, 148, 30);
        samples.setBounds (mid - 176, 48, 108, 24);
        slices.setBounds (mid + 68, 48, 108, 24);
        midiOnly.setBounds (mid + 68, 77, 108, 20);
        guide.setBounds (getWidth() - 186, 12, 170, 30);
        pitch.setBounds (getWidth() - 160, 48, 76, 66);
        out.setBounds (getWidth() - 84, 48, 76, 66);
    }
};
}
