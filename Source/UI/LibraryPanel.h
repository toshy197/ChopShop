#pragma once

// Browser for the user's own loop folder.
#include "Theme.h"
#include "../Core/AudioFiles.h"
#include "../Core/Slicer.h"

namespace ui
{
struct LibraryPanel : juce::Component, juce::ListBoxModel
{
    Context& ctx;
    juce::TextEditor search;
    juce::ListBox list;
    Btn folder { "Choose folder", {} }, upload { "Open file", {} }, close { "X", {} },
        stretch { "Stretch previews to project BPM", {} };
    juce::String category;
    std::vector<cs::LibraryEntry> rows;
    juce::StringArray categories;
    juce::Array<int> counts;
    int target;                       // loop slot to fill, -1 = first free
    int seen = -1;
    juce::uint32 lastReload = 0;
    bool stretchPreviews = true;
    std::function<void()> done;
    std::unique_ptr<juce::FileChooser> chooser;

    LibraryPanel (Context& c, int slot) : ctx (c), target (slot)
    {
        search.setTextToShowWhenEmpty ("Search sounds", col::dim);
        search.onTextChange = [this] { reload(); };
        list.setModel (this);
        list.setRowHeight (46);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);

        folder.onClick = [this] { chooseFolder(); };
        upload.onClick = [this] { chooseFile(); };
        close.onClick = [this] { finish(); };
        stretch.isOn = [this] { return stretchPreviews; };
        stretch.onClick = [this] { stretchPreviews = ! stretchPreviews; };

        for (auto* comp : std::initializer_list<juce::Component*> { &search, &list, &folder, &upload, &close, &stretch })
            addAndMakeVisible (comp);
        reload();
    }

    ~LibraryPanel() override { ctx.proc.stopFilePreview(); }

    void reload()
    {
        auto& lib = ctx.proc.library;
        seen = lib.version.load();
        lastReload = juce::Time::getMillisecondCounter();
        categories = lib.categories();
        counts = lib.countsOf (categories);
        if (category.isNotEmpty() && ! categories.contains (category)) category.clear();
        rows = lib.entries (category, search.getText());
        list.updateContent();
        repaint();
        list.repaint();
    }
    // While a big folder is analysed the version moves on every file: catch up a few times a second.
    void poll()
    {
        if (seen != ctx.proc.library.version.load() && juce::Time::getMillisecondCounter() - lastReload >= 250)
            reload();
    }

    void finish()
    {
        ctx.proc.stopFilePreview();
        if (done) done();             // deletes this panel
    }

    bool load (const juce::File& f)
    {
        if (ctx.proc.loadLoop (f, target) < 0) return false;
        ctx.sync();
        finish();
        return true;
    }

    void chooseFolder()
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose your loop folder", ctx.proc.library.folder());
        const juce::Component::SafePointer<LibraryPanel> self (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [self] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (self != nullptr && f.isDirectory())
            {
                self->ctx.proc.setLibraryFolder (f);
                self->reload();
            }
        });
    }
    void chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> ("Open a loop", juce::File(), cs::audioFileWildcard());
        const juce::Component::SafePointer<LibraryPanel> self (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [self] (const juce::FileChooser& fc)
        {
            if (self != nullptr && fc.getResult().existsAsFile()) self->load (fc.getResult());
        });
    }

    juce::Rectangle<int> categoryRow (int i) const { return { 10, 58 + i * 28, 170, 26 }; }

    void paint (juce::Graphics& g) override
    {
        box (g, getLocalBounds(), col::panel);
        drawText (g, "Sample Library", { 16, 10, 170, 28 }, col::text, 15.f, juce::Justification::centredLeft, true);
        for (int i = 0; i <= categories.size() && categoryRow (i).getBottom() < getHeight() - 40; ++i)
        {
            const auto name = i == 0 ? juce::String() : categories[i - 1];
            const auto r = categoryRow (i);
            if (name == category) box (g, r, col::raised);
            drawText (g, i == 0 ? juce::String ("All") : name, r.reduced (10, 0), col::text, 13.f, juce::Justification::centredLeft);
            drawText (g, juce::String (i == 0 ? ctx.proc.library.size() : counts[i - 1]), r.reduced (10, 0), col::dim, 12.f, juce::Justification::centredRight);
        }
        if (ctx.proc.library.size() == 0)
            drawText (g, ctx.proc.library.folder() == juce::File() ? "No folder yet. Pick one with your own loops: sub-folders become categories."
                                                                    : "No audio files in that folder.",
                      list.getBounds(), col::dim, 13.f);
        drawText (g, ctx.proc.library.folder().getFullPathName(), { 16, getHeight() - 32, 360, 24 }, col::dim, 11.f, juce::Justification::centredLeft);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int i = 0; i <= categories.size(); ++i)
            if (categoryRow (i).contains (e.getPosition()))
            {
                category = i == 0 ? juce::String() : categories[i - 1];
                reload();
            }
    }

    void resized() override
    {
        search.setBounds (196, 10, getWidth() - 196 - 280, 28);
        upload.setBounds (getWidth() - 272, 10, 90, 28);
        folder.setBounds (getWidth() - 176, 10, 124, 28);
        close.setBounds (getWidth() - 40, 10, 28, 28);
        list.setBounds (196, 50, getWidth() - 206, getHeight() - 90);
        stretch.setBounds (getWidth() - 240, getHeight() - 34, 228, 26);
    }

    int getNumRows() override { return (int) rows.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) rows.size()) return;
        const auto& e = rows[(size_t) row];
        if (selected) { g.setColour (col::raised); g.fillRect (0, 0, w, h); }
        box (g, { 4, 8, 30, 30 }, col::raised);
        drawText (g, ">", { 4, 8, 30, 30 }, col::text, 14.f);
        drawText (g, e.name, { 44, 6, 260, 18 }, col::text, 13.f, juce::Justification::centredLeft);
        drawText (g, e.category, { 44, 24, 260, 16 }, col::dim, 11.f, juce::Justification::centredLeft);
        drawText (g, e.analysed ? juce::String (juce::roundToInt (e.bpm)) + " BPM" : juce::String ("..."), { 310, 0, 70, h }, col::text, 12.f);
        drawText (g, e.analysed ? cs::keyName (e.key, e.keyMajor) : juce::String(), { 382, 0, 60, h }, col::text, 12.f);
        g.setColour (col::accent.withAlpha (0.55f));
        const float x0 = 452.f, width = (float) w - x0 - 76.f;
        for (int i = 0; i < (int) e.peaks.size(); ++i)
        {
            const float ph = juce::jmax (1.f, e.peaks[(size_t) i] * 34.f);
            g.fillRect (x0 + width * (float) i / (float) e.peaks.size(), (float) h * 0.5f - ph * 0.5f,
                        juce::jmax (1.f, width / (float) e.peaks.size()), ph);
        }
        box (g, { w - 66, 9, 56, 28 }, col::raised);
        drawText (g, "Add", { w - 66, 9, 56, 28 }, col::text, 12.f);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (row < 0 || row >= (int) rows.size()) return;
        const auto file = rows[(size_t) row].file;
        const auto local = e.getEventRelativeTo (&list).getPosition();
        const int width = list.getVisibleRowWidth();
        if (local.x < 40) ctx.proc.previewFile (file, stretchPreviews);
        else if (local.x > width - 70) load (file);
    }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < (int) rows.size()) load (rows[(size_t) row].file);
    }
};
}
