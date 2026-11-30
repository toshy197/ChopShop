#include "PluginEditor.h"

using namespace juce;

namespace
{
const Colour bg { 0xff15171b }, panel { 0xff1e2127 }, accent { 0xffe8b04a }, accent2 { 0xff5cc8d7 },
    ink { 0xffe6e8ec }, dim { 0xff8a909c };

bool isAudioFile (const String& path)
{
    return File (path).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;m4a");
}
}

// ============================================================ WaveformView

void WaveformView::refresh (const cs::Model& m, int playingSlice)
{
    const bool structural = m.sampleId != snap.sampleId || m.slices.size() != snap.slices.size();
    snap = m;
    if (structural || cachedId != m.sampleId) { cacheWidth = -1; }
    playing = playingSlice;
    repaint();
}

void WaveformView::rebuildPeaks()
{
    cacheWidth = getWidth();
    cachedId = snap.sampleId;
    peaks.assign ((size_t) jmax (1, cacheWidth), { 0.f, 0.f });
    if (snap.sample == nullptr || cacheWidth <= 0) return;

    const int n = snap.sample->length();
    const float* l = snap.sample->audio.getReadPointer (0);
    const float* r = snap.sample->audio.getReadPointer (1);
    for (int x = 0; x < cacheWidth; ++x)
    {
        const int a = (int) ((int64) n * x / cacheWidth), b = jmax (a + 1, (int) ((int64) n * (x + 1) / cacheWidth));
        float lo = 0.f, hi = 0.f;
        for (int i = a; i < b && i < n; ++i)
        {
            const float v = 0.5f * (l[i] + r[i]);
            lo = jmin (lo, v);
            hi = jmax (hi, v);
        }
        peaks[(size_t) x] = { lo, hi };
    }
}

int WaveformView::sampleToX (int s) const
{
    return snap.sample ? (int) ((int64) s * getWidth() / jmax (1, snap.sample->length())) : 0;
}

int WaveformView::xToSample (int x) const
{
    return snap.sample ? (int) ((int64) jlimit (0, getWidth(), x) * snap.sample->length() / jmax (1, getWidth())) : 0;
}

void WaveformView::paint (Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);

    if (snap.sample == nullptr)
    {
        g.setColour (dim);
        g.setFont (16.f);
        g.drawFittedText ("Drop a loop or sample here", getLocalBounds(), Justification::centred, 1);
        return;
    }
    if (cacheWidth != getWidth()) rebuildPeaks();

    const int n = (int) snap.slices.size();
    for (int i = 0; i < n; ++i)
    {
        const int x0 = sampleToX (snap.slices[(size_t) i].start), x1 = sampleToX (snap.sliceEnd (i));
        if (i == selected || i == playing)
        {
            g.setColour ((i == playing ? accent : accent2).withAlpha (i == playing ? 0.28f : 0.18f));
            g.fillRect (x0, 0, jmax (1, x1 - x0), getHeight());
        }
    }

    const float mid = getHeight() * 0.5f, amp = getHeight() * 0.46f;
    g.setColour (ink.withAlpha (0.85f));
    for (int x = 0; x < (int) peaks.size(); ++x)
        g.drawVerticalLine (x, mid - peaks[(size_t) x].second * amp, mid - peaks[(size_t) x].first * amp + 1.f);

    g.setFont (11.f);
    for (int i = 0; i < n; ++i)
    {
        const int x = sampleToX (snap.slices[(size_t) i].start);
        g.setColour (i == selected ? accent2 : dim);
        g.drawVerticalLine (x, 0.f, (float) getHeight());
        g.setColour (i == selected ? accent2 : dim);
        g.drawText (String (i + 1), x + 3, 2, 24, 14, Justification::left);
        if (snap.slices[(size_t) i].bus > 0)
            g.drawText (snap.slices[(size_t) i].bus == 1 ? "A" : "B", x + 3, getHeight() - 16, 24, 14, Justification::left);
    }
}

void WaveformView::mouseDown (const MouseEvent& e)
{
    if (snap.sample == nullptr) return;
    dragging = -1;
    for (int i = 1; i < (int) snap.slices.size(); ++i)
        if (std::abs (sampleToX (snap.slices[(size_t) i].start) - e.x) <= 4) { dragging = i; return; }

    const int s = xToSample (e.x);
    for (int i = (int) snap.slices.size() - 1; i >= 0; --i)
        if (s >= snap.slices[(size_t) i].start)
        {
            selected = i;
            if (onSelect) onSelect (i);
            auditionNote = cs::kRootNote + i;
            proc.keyState.noteOn (1, auditionNote, 0.9f);
            break;
        }
}

void WaveformView::mouseDrag (const MouseEvent& e)
{
    if (dragging > 0) proc.model.moveSliceStart (dragging, xToSample (e.x));
}

void WaveformView::mouseUp (const MouseEvent&)
{
    dragging = -1;
    if (auditionNote >= 0) { proc.keyState.noteOff (1, auditionNote, 0.f); auditionNote = -1; }
}

bool WaveformView::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files) if (isAudioFile (f)) return true;
    return false;
}

void WaveformView::filesDropped (const StringArray& files, int, int)
{
    for (auto& f : files)
        if (isAudioFile (f)) { proc.loadFile (File (f)); break; }
}

// ============================================================ StepStrip

void StepStrip::refresh (const cs::Model& m, int steps, int playing)
{
    snap = m;
    numSteps = steps;
    playingStep = playing;
    repaint();
}

Rectangle<float> StepStrip::cell (int i) const
{
    const int perRow = jmin (numSteps, 16);
    const int rows = (numSteps + perRow - 1) / perRow;
    const float w = (float) getWidth() / perRow, h = (float) getHeight() / rows;
    return Rectangle<float> ((i % perRow) * w, (i / perRow) * h, w, h).reduced (2.f);
}

int StepStrip::cellAt (Point<float> p) const
{
    for (int i = 0; i < numSteps; ++i)
        if (cell (i).contains (p)) return i;
    return -1;
}

void StepStrip::paint (Graphics& g)
{
    for (int i = 0; i < numSteps; ++i)
    {
        const auto r = cell (i);
        const auto& st = snap.steps[(size_t) i];
        g.setColour (i == playingStep ? accent.withAlpha (0.35f) : panel);
        g.fillRoundedRectangle (r, 4.f);
        g.setColour (st.locked ? accent : (i % 4 == 0 ? dim : dim.withAlpha (0.4f)));
        g.drawRoundedRectangle (r, 4.f, st.locked ? 2.f : 1.f);
        g.setColour (st.slice < 0 ? dim.withAlpha (0.5f) : ink);
        g.setFont (jmin (16.f, r.getHeight() * 0.45f));
        g.drawText (st.slice < 0 ? "-" : String (st.slice + 1), r, Justification::centred);
    }
}

void StepStrip::mouseDown (const MouseEvent& e)
{
    const int i = cellAt (e.position);
    if (i < 0 || snap.slices.empty()) return;

    if (e.mods.isRightButtonDown() || e.mods.isShiftDown())
    {
        proc.model.toggleLock (i);
        return;
    }

    PopupMenu menu;
    menu.addItem (1000, "Rest", true, snap.steps[(size_t) i].slice < 0);
    menu.addSeparator();
    for (int s = 0; s < (int) snap.slices.size(); ++s)
        menu.addItem (s + 1, "Slice " + String (s + 1), true, snap.steps[(size_t) i].slice == s);
    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (i).toNearestInt())),
                        [this, i] (int r)
                        {
                            if (r == 0) return;
                            proc.model.setStep (i, r == 1000 ? -1 : r - 1);
                        });
}

// ============================================================ DragHandle

void DragHandle::paint (Graphics& g)
{
    g.setColour (accent.withAlpha (0.9f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);
    g.setColour (Colours::black);
    g.setFont (Font (FontOptions (14.f, Font::bold)));
    g.drawText ("Drag to DAW", getLocalBounds(), Justification::centred);
}

void DragHandle::mouseDown (const MouseEvent&)
{
    ready = proc.bounceToTempFile (bars);
}

void DragHandle::mouseDrag (const MouseEvent& e)
{
    if (e.getDistanceFromDragStart() > 6 && ready.existsAsFile())
    {
        DragAndDropContainer::performExternalDragDropOfFiles ({ ready.getFullPathName() }, false, this);
        ready = File();
    }
}

// ============================================================ Editor

ChopShopEditor::ChopShopEditor (ChopShopProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    auto& laf = getLookAndFeel();
    laf.setColour (ResizableWindow::backgroundColourId, bg);
    laf.setColour (Slider::rotarySliderFillColourId, accent);
    laf.setColour (Slider::thumbColourId, accent);
    laf.setColour (Slider::trackColourId, accent);
    laf.setColour (Label::textColourId, ink);
    laf.setColour (Slider::textBoxTextColourId, ink);
    laf.setColour (TextButton::buttonColourId, panel);
    laf.setColour (ComboBox::backgroundColourId, panel);
    laf.setColour (ToggleButton::tickColourId, accent);
    laf.setColour (ToggleButton::textColourId, ink);

    addAndMakeVisible (wave);
    addAndMakeVisible (strip);
    addAndMakeVisible (handle);
    wave.onSelect = [this] (int i) { selectSlice (i); };

    auto label = [this] (Label& l, const String& t)
    {
        l.setText (t, dontSendNotification);
        l.setColour (Label::textColourId, dim);
        l.setFont (12.f);
        addAndMakeVisible (l);
    };

    for (auto* b : { &loadButton, &rerollButton, &originalButton, &splitButton })
        addAndMakeVisible (b);
    for (auto* b : { &playButton, &matchButton, &gateButton, &fadeButton })
        addAndMakeVisible (b);

    loadButton.onClick = [this] { chooseFile(); };
    rerollButton.onClick = [this] { proc.model.reroll (rerollSeed++ * 7919 + (int) Time::currentTimeMillis()); };
    originalButton.onClick = [this] { proc.model.originalOrder(); };
    splitButton.onClick = [this] { proc.model.splitSlice (selectedSlice); };

    modeBox.addItemList ({ "Transient", "RMS", "Grid", "Count" }, 1);
    stepsBox.addItemList ({ "8 steps", "16 steps", "32 steps", "64 steps" }, 1);
    aTypeBox.addItemList ({ "Low-pass", "Band-pass", "High-pass" }, 1);
    barsBox.addItemList ({ "1 bar", "2 bars", "4 bars", "8 bars" }, 1);
    barsBox.setSelectedId (2, dontSendNotification);
    barsBox.onChange = [this] { handle.bars = 1 << (barsBox.getSelectedId() - 1); };
    sendBox.addItemList ({ "Dry", "Bus A", "Bus B" }, 1);
    sendBox.setSelectedId (1, dontSendNotification);
    for (auto* c : { &modeBox, &stepsBox, &aTypeBox, &barsBox, &sendBox }) addAndMakeVisible (c);

    for (auto* s : { &amountSlider, &sensSlider, &bpmSlider, &srcSlider, &pitchSlider, &ratchetSlider })
        addAndMakeVisible (s);

    label (bpmLabel, "Internal BPM");
    label (srcLabel, "Source BPM");
    label (amountLabel, "Slices");
    label (sensLabel, "Sensitivity");
    label (pitchLabel, "Pitch");
    label (ratchetLabel, "Ratchet");
    label (sendLabel, "Send");

    sampleLabel.setColour (Label::textColourId, ink);
    sampleLabel.setFont (Font (FontOptions (15.f, Font::bold)));
    sliceLabel.setColour (Label::textColourId, accent2);
    sliceLabel.setFont (Font (FontOptions (13.f, Font::bold)));
    addAndMakeVisible (sampleLabel);
    addAndMakeVisible (sliceLabel);

    pitchSlider.setRange (-24, 24, 1);
    ratchetSlider.setRange (1, 4, 1);
    pitchSlider.onValueChange = [this]
    {
        if (! syncing) proc.model.editSlice (selectedSlice, [this] (cs::SliceInfo& s) { s.pitch = (float) pitchSlider.getValue(); });
    };
    ratchetSlider.onValueChange = [this]
    {
        if (! syncing) proc.model.editSlice (selectedSlice, [this] (cs::SliceInfo& s) { s.ratchet = (int) ratchetSlider.getValue(); });
    };
    fadeButton.onClick = [this]
    {
        if (! syncing) proc.model.editSlice (selectedSlice, [this] (cs::SliceInfo& s) { s.fade = fadeButton.getToggleState(); });
    };
    sendBox.onChange = [this]
    {
        if (! syncing) proc.model.editSlice (selectedSlice, [this] (cs::SliceInfo& s) { s.bus = sendBox.getSelectedId() - 1; });
    };

    auto& a = proc.apvts;
    comboAttachments.push_back (std::make_unique<CA> (a, ids::sliceMode, modeBox));
    comboAttachments.push_back (std::make_unique<CA> (a, ids::steps, stepsBox));
    comboAttachments.push_back (std::make_unique<CA> (a, ids::aType, aTypeBox));
    sliderAttachments.push_back (std::make_unique<SA> (a, ids::sliceAmt, amountSlider));
    sliderAttachments.push_back (std::make_unique<SA> (a, ids::sliceSens, sensSlider));
    sliderAttachments.push_back (std::make_unique<SA> (a, ids::intBpm, bpmSlider));
    sliderAttachments.push_back (std::make_unique<SA> (a, ids::srcBpm, srcSlider));
    buttonAttachments.push_back (std::make_unique<BA> (a, ids::play, playButton));
    buttonAttachments.push_back (std::make_unique<BA> (a, ids::repitch, matchButton));
    buttonAttachments.push_back (std::make_unique<BA> (a, ids::gate, gateButton));

    addKnob (chance, ids::chance, "Chance");
    addKnob (nudge, ids::nudge, "Nudge");
    addKnob (rpitch, ids::rpitch, "R. Pitch");
    addKnob (tighten, ids::tighten, "Tighten");
    addKnob (gain, ids::gain, "Output");
    addKnob (aCut, ids::aCut, "Cutoff");
    addKnob (aRes, ids::aRes, "Res");
    addKnob (aDrive, ids::aDrive, "Drive");
    addKnob (aLevel, ids::aLevel, "Level");
    addKnob (bTime, ids::bTime, "Time");
    addKnob (bFb, ids::bFb, "Feedback");
    addKnob (bDelay, ids::bDelay, "Delay");
    addKnob (bRev, ids::bRev, "Reverb");
    addKnob (bRoom, ids::bRoom, "Room");
    addKnob (bLevel, ids::bLevel, "Level");

    setSize (980, 660);
    startTimerHz (30);
    timerCallback();
}

ChopShopEditor::~ChopShopEditor() { stopTimer(); }

void ChopShopEditor::addKnob (Knob& k, const String& id, const String& text)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 62, 15);
    k.label.setText (text, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setColour (Label::textColourId, dim);
    k.label.setFont (12.f);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.attach = std::make_unique<SA> (proc.apvts, id, k.slider);
}

void ChopShopEditor::chooseFile()
{
    chooser = std::make_unique<FileChooser> ("Choose a loop or sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f.existsAsFile()) proc.loadFile (f);
                          });
}

void ChopShopEditor::selectSlice (int i)
{
    selectedSlice = i;
    syncSlicePanel();
}

void ChopShopEditor::syncSlicePanel()
{
    const auto m = proc.model.snapshot();
    if (m.slices.empty()) { sliceLabel.setText ({}, dontSendNotification); return; }
    selectedSlice = jlimit (0, (int) m.slices.size() - 1, selectedSlice);
    wave.selected = selectedSlice;
    const auto& s = m.slices[(size_t) selectedSlice];

    syncing = true;
    sliceLabel.setText ("SLICE " + String (selectedSlice + 1) + " / " + String ((int) m.slices.size()), dontSendNotification);
    pitchSlider.setValue (s.pitch, dontSendNotification);
    ratchetSlider.setValue (s.ratchet, dontSendNotification);
    fadeButton.setToggleState (s.fade, dontSendNotification);
    sendBox.setSelectedId (s.bus + 1, dontSendNotification);
    syncing = false;
}

void ChopShopEditor::timerCallback()
{
    const int v = proc.model.version.load();
    const int numSteps = 8 << roundToInt (proc.apvts.getRawParameterValue (ids::steps)->load());
    const auto m = proc.model.snapshot();

    const int step = proc.uiStep.load();
    int playingSlice = -1;
    if (step >= 0 && step < cs::kMaxSteps) playingSlice = m.steps[(size_t) step].slice;

    wave.refresh (m, playingSlice);
    strip.refresh (m, numSteps, step);

    if (v != lastVersion)
    {
        lastVersion = v;
        sampleLabel.setText (m.sample ? m.sample->name + "   " + String (m.sample->bpm, 1) + " bpm (est.)"
                                      : String ("No sample loaded"), dontSendNotification);
        syncSlicePanel();
    }
    if (numSteps != lastNumSteps) { lastNumSteps = numSteps; resized(); }

    const auto mode = (cs::SliceMode) roundToInt (proc.apvts.getRawParameterValue (ids::sliceMode)->load());
    const bool usesAmount = mode == cs::SliceMode::Grid || mode == cs::SliceMode::Count;
    amountSlider.setEnabled (usesAmount);
    sensSlider.setEnabled (! usesAmount);
}

void ChopShopEditor::paint (Graphics& g)
{
    g.fillAll (bg);
    g.setColour (accent);
    g.setFont (Font (FontOptions (22.f, Font::bold)));
    g.drawText ("CHOPSHOP", 16, 8, 160, 30, Justification::left);

    auto group = [&] (Rectangle<int> r, const String& title)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r.toFloat(), 6.f);
        g.setColour (dim);
        g.setFont (Font (FontOptions (11.f, Font::bold)));
        g.drawText (title, r.getX() + 10, r.getY() + 4, 150, 14, Justification::left);
    };
    group ({ 12, 452, 250, 196 }, "SLICE");
    group ({ 270, 452, 300, 196 }, "FEEL");
    group ({ 578, 452, 190, 196 }, "BUS A - FILTER");
    group ({ 776, 452, 192, 196 }, "BUS B - DELAY / REVERB");
}

void ChopShopEditor::resized()
{
    auto r = getLocalBounds().reduced (12);

    auto top = r.removeFromTop (30);
    top.removeFromLeft (150);
    loadButton.setBounds (top.removeFromLeft (60).reduced (0, 2));
    top.removeFromLeft (8);
    playButton.setBounds (top.removeFromLeft (64));
    bpmLabel.setBounds (top.removeFromLeft (80));
    bpmSlider.setBounds (top.removeFromLeft (170));
    top.removeFromLeft (8);
    matchButton.setBounds (top.removeFromLeft (110));
    srcLabel.setBounds (top.removeFromLeft (76));
    srcSlider.setBounds (top.removeFromLeft (150));
    sampleLabel.setBounds (top.removeFromRight (230));

    r.removeFromTop (6);
    wave.setBounds (r.removeFromTop (190));
    r.removeFromTop (6);

    auto ctl = r.removeFromTop (28);
    modeBox.setBounds (ctl.removeFromLeft (110));
    ctl.removeFromLeft (8);
    amountLabel.setBounds (ctl.removeFromLeft (44));
    amountSlider.setBounds (ctl.removeFromLeft (150));
    ctl.removeFromLeft (8);
    sensLabel.setBounds (ctl.removeFromLeft (70));
    sensSlider.setBounds (ctl.removeFromLeft (170));
    ctl.removeFromLeft (14);
    stepsBox.setBounds (ctl.removeFromLeft (100));
    ctl.removeFromLeft (8);
    originalButton.setBounds (ctl.removeFromLeft (80));
    ctl.removeFromLeft (4);
    rerollButton.setBounds (ctl.removeFromLeft (80));

    r.removeFromTop (6);
    strip.setBounds (r.removeFromTop (lastNumSteps > 16 ? 96 : 52));

    // bottom groups (y fixed to match paint())
    auto knob = [] (Knob& k, Rectangle<int> b)
    {
        k.label.setBounds (b.removeFromTop (14));
        k.slider.setBounds (b);
    };

    {   // slice
        Rectangle<int> g (12, 452, 250, 196);
        g.reduce (10, 0);
        g.removeFromTop (22);
        sliceLabel.setBounds (g.removeFromTop (18));
        auto row = [&] (Label& l, Component& c)
        {
            auto line = g.removeFromTop (26);
            l.setBounds (line.removeFromLeft (52));
            c.setBounds (line);
        };
        row (pitchLabel, pitchSlider);
        row (ratchetLabel, ratchetSlider);
        row (sendLabel, sendBox);
        auto line = g.removeFromTop (30);
        fadeButton.setBounds (line.removeFromLeft (70));
        splitButton.setBounds (line.removeFromLeft (70).reduced (0, 2));
        g.removeFromTop (6);
        auto dl = g.removeFromTop (32);
        barsBox.setBounds (dl.removeFromLeft (80).reduced (0, 3));
        dl.removeFromLeft (6);
        handle.setBounds (dl.reduced (0, 2));
    }
    {   // feel
        Rectangle<int> g (270, 474, 300, 170);
        auto top2 = g.removeFromTop (110);
        const int w = top2.getWidth() / 4;
        for (auto* k : { &chance, &nudge, &rpitch, &tighten })
            knob (*k, top2.removeFromLeft (w).reduced (2, 0));
        auto bot = g.removeFromBottom (g.getHeight());
        gateButton.setBounds (bot.removeFromLeft (110).withHeight (24));
        knob (gain, bot.removeFromRight (80).withTrimmedTop (-10).withHeight (66));
    }
    {   // bus A
        Rectangle<int> g (578, 474, 190, 170);
        aTypeBox.setBounds (g.removeFromTop (24).reduced (6, 0));
        g.removeFromTop (6);
        auto row1 = g.removeFromTop (70);
        knob (aCut, row1.removeFromLeft (row1.getWidth() / 2).reduced (2, 0));
        knob (aRes, row1.reduced (2, 0));
        auto row2 = g.removeFromTop (70);
        knob (aDrive, row2.removeFromLeft (row2.getWidth() / 2).reduced (2, 0));
        knob (aLevel, row2.reduced (2, 0));
    }
    {   // bus B
        Rectangle<int> g (776, 474, 192, 170);
        auto row1 = g.removeFromTop (84);
        const int w = row1.getWidth() / 3;
        for (auto* k : { &bTime, &bFb, &bDelay })
            knob (*k, row1.removeFromLeft (w).reduced (1, 0));
        auto row2 = g.removeFromTop (84);
        for (auto* k : { &bRev, &bRoom, &bLevel })
            knob (*k, row2.removeFromLeft (w).reduced (1, 0));
    }
}
