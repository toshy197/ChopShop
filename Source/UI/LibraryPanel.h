#pragma once

// The sample library: the user's own loop folder, its sub-folders as categories. Layout as the
// design file (docs/ui-layout.md, Sample library), without its tags.
#include "Theme.h"
#include "../Core/AudioFiles.h"
#include "../Core/Slicer.h"

namespace ui
{
struct LibraryPanel : juce::Component, juce::ListBoxModel
{
    static constexpr int kRowH = 54;

    Context& ctx;
    juce::TextEditor search;
    juce::ListBox list;
    Btn folder { "Choose folder", {} }, upload { "Open file", {} }, close;
    Toggle stretch;
    juce::String category;
    std::vector<cs::LibraryEntry> rows;
    juce::StringArray categories;
    juce::Array<int> counts;
    juce::File previewing;            // the file whose preview plays
    int target;                       // loop slot to fill, -1 = first free
    int seen = -1;
    juce::uint32 lastReload = 0, noticeUntil = 0;
    inline static bool stretchPreviews = true;
    std::function<void()> done;
    std::unique_ptr<juce::FileChooser> chooser;

    LibraryPanel (Context& c, int slot) : ctx (c), target (slot)
    {
        search.setTextToShowWhenEmpty ("Search sounds", col::dim);
        search.setFont (pt (11.f));
        search.setIndents (38, 11);
        search.setColour (juce::TextEditor::backgroundColourId, col::inset);
        search.setColour (juce::TextEditor::outlineColourId, col::frame);
        search.setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
        search.setColour (juce::TextEditor::textColourId, col::text);
        search.onTextChange = [this] { reload(); };
        list.setModel (this);
        list.setRowHeight (kRowH);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, col::thumb);
        list.getViewport()->setScrollBarThickness (7);

        for (auto* b : { &folder, &upload }) b->text (11.f, col::text);
        folder.setTooltip (ctx.proc.library.folder() == juce::File() ? juce::String ("Pick the folder with your loops")
                                                                      : ctx.proc.library.folder().getFullPathName());
        close.glyph = &icons::close;
        close.look = Btn::Look::bare;
        close.glyphScale = 18.f / iconSize (icons::close).x;
        close.setTooltip ("Close");
        folder.onClick = [this] { chooseFolder(); };
        upload.onClick = [this] { chooseFile(); };
        close.onClick = [this] { finish(); };
        stretch.isOn = [] { return stretchPreviews; };
        stretch.onClick = [] { stretchPreviews = ! stretchPreviews; };
        stretch.setTooltip ("Previews play at the project tempo");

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
        if (notice.isNotEmpty() && juce::Time::getMillisecondCounter() >= noticeUntil)
        {
            notice.clear();
            repaint();
        }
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
        if (ctx.proc.loadLoop (f, target) < 0)
        {
            notice = "Could not load \"" + f.getFileName() + "\": not audio, too short, or longer than "
                     + juce::String (juce::roundToInt (cs::kMaxLoopSeconds)) + " s";
            noticeUntil = juce::Time::getMillisecondCounter() + 4000;
            repaint();
            return false;
        }
        ctx.sync();
        finish();
        return true;
    }

    juce::String notice;              // why the last load failed, shown in the footer for a few seconds

    // That very file is loaded already (another file of the same name is not).
    bool isAdded (const cs::LibraryEntry& e) const
    {
        for (auto& l : ctx.view.loops)
            if (l.loaded() && juce::File::isAbsolutePath (l.file) && juce::File (l.file) == e.file) return true;
        return false;
    }

    void togglePreview (const juce::File& f)
    {
        if (f == previewing)
        {
            ctx.proc.stopFilePreview();
            previewing = juce::File();
        }
        else
        {
            ctx.proc.previewFile (f, stretchPreviews);
            previewing = f;
        }
        list.repaint();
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
                self->folder.setTooltip (f.getFullPathName());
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

    // Category rows in the sidebar, 43 apart; row 0 is every sound.
    juce::Rectangle<int> categoryRow (int i) const { return { 12, 85 + i * 43, 160, 34 }; }

    void paint (juce::Graphics& g) override
    {
        rbox (g, getLocalBounds().toFloat(), col::panel, col::edge, 8.f);
        drawLabel (g, "Sample Library", { 22, 24, 180, 24 }, col::text, 15.f, juce::Justification::centredLeft, Weight::semibold);
        g.setColour (col::line);
        g.fillRect (1, 72, getWidth() - 2, 1);
        g.fillRect (184, 73, 1, 429);
        g.fillRect (1, 502, getWidth() - 2, 1);

        // sidebar
        for (int i = 0; i <= categories.size() && categoryRow (i).getBottom() < 500; ++i)
        {
            const auto name = i == 0 ? juce::String() : categories[i - 1];
            const auto r = categoryRow (i);
            const bool on = name == category;
            if (on) rbox (g, r.toFloat(), col::on, col::accent, 5.f);
            drawIconAt (g, i == 0 ? icons::allSounds : icons::folder, { (float) r.getX() + 20.f, (float) r.getCentreY() }, on ? col::accent : col::dim,
                        14.f / iconSize (icons::folder).x);
            drawLabel (g, i == 0 ? juce::String ("All sounds") : name, { r.getX() + 37, r.getY(), 90, r.getHeight() }, on ? col::text : col::soft, 10.5f);
            drawLabel (g, juce::String (i == 0 ? ctx.proc.library.size() : counts[i - 1]), { r.getRight() - 50, r.getY(), 38, r.getHeight() },
                       col::dim, 9.5f, juce::Justification::centredRight);
        }

        // column heads
        for (auto [text, x] : { std::pair<const char*, int> { "Name", 248 }, std::pair<const char*, int> { "Tempo", 437 },
                                std::pair<const char*, int> { "Key", 511 }, std::pair<const char*, int> { "Preview", 594 } })
            drawLabel (g, text, { x, 86, 100, 14 }, col::dim, 9.f);

        if (ctx.proc.library.size() == 0)
            drawLabel (g, ctx.proc.library.folder() == juce::File() ? "No folder yet. Pick one with your own loops: sub-folders become categories."
                                                                     : "No audio files in that folder.",
                       list.getBounds(), col::dim, 11.f, juce::Justification::centred);

        // footer
        const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
        const int n = ctx.proc.library.size(), folders = categories.size();
        if (notice.isNotEmpty())
            drawLabel (g, notice, { 22, 516, 560, 16 }, col::warn, 9.5f);
        else
            drawLabel (g, juce::String (n) + (n == 1 ? " sound" : " sounds") + dot + juce::String (folders) + (folders == 1 ? " folder" : " folders"),
                       { 22, 516, 300, 16 }, col::dim, 9.5f);
        drawLabel (g, "Stretch previews to project BPM", { 600, 516, 270, 16 }, col::soft, 10.f, juce::Justification::centredRight);
    }

    // the search field's magnifier, over the field
    void paintOverChildren (juce::Graphics& g) override
    {
        drawIconAt (g, icons::search, { 234.f, 36.f }, col::dim, 16.f / iconSize (icons::search).x);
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
        search.setBounds (214, 18, 376, 36);
        upload.setBounds (608, 18, 100, 36);
        folder.setBounds (718, 18, 132, 36);
        close.setBounds (966, 23, 26, 26);
        list.setBounds (196, 108, 816, 392);
        stretch.setBounds (958, 515, 38, 19);
    }

    // inside a row, from the list's left edge
    static juce::Rectangle<int> playBox()  { return { 8, 12, 30, 30 }; }
    static juce::Rectangle<int> addBox()   { return { 713, 12, 78, 30 }; }

    int getNumRows() override { return (int) rows.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) rows.size()) return;
        const auto& e = rows[(size_t) row];
        const bool playing = e.file == previewing;
        const bool added = isAdded (e);
        if (selected || playing) rbox (g, juce::Rectangle<float> (0.f, 1.5f, (float) w - 4.f, (float) h - 3.f), col::picked,
                                       juce::Colours::transparentBlack, 4.f);

        const auto pb = playBox().toFloat();
        rbox (g, pb, playing ? col::on : col::panel, playing ? col::accent : col::line, 4.f);
        drawIconAt (g, playing ? icons::pause : icons::play, pb.getCentre(), playing ? col::text : col::soft,
                    (playing ? 11.f : 10.f) / iconSize (playing ? icons::pause : icons::play).y);

        drawLabel (g, e.name, { 52, 8, 180, 18 }, col::text, 11.f);
        drawLabel (g, e.category, { 52, 27, 180, 14 }, col::dim, 9.5f);
        drawLabel (g, e.analysed ? juce::String (juce::roundToInt (e.bpm)) + " BPM" : juce::String ("..."), { 241, 0, 70, h }, col::soft, 10.5f);
        drawLabel (g, e.analysed ? (e.key < 0 ? juce::String::fromUTF8 ("\xe2\x80\x94") : cs::keyName (e.key, e.keyMajor)) : juce::String(),
                   { 315, 0, 70, h }, col::soft, 10.5f);

        // the thumbnail, mirrored like a waveform
        g.setColour (playing ? col::accent : col::accent.withAlpha (0.5f));
        const float x0 = 398.f, width = 285.f, mid = (float) h * 0.5f;
        for (int i = 0; i < (int) e.peaks.size(); ++i)
        {
            const float ph = juce::jmax (1.f, e.peaks[(size_t) i] * 27.f);
            g.fillRect (x0 + width * (float) i / (float) e.peaks.size(), mid - ph * 0.5f, juce::jmax (1.f, width / (float) e.peaks.size()), ph);
        }

        const auto ab = addBox().toFloat();
        rbox (g, ab, added ? col::panel : col::lane, col::line, 4.f);
        drawLabel (g, added ? "Added" : "Add", addBox(), added ? col::dim : col::text, 10.5f, juce::Justification::centred);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (row < 0 || row >= (int) rows.size()) return;
        const auto& entry = rows[(size_t) row];
        const auto local = e.getEventRelativeTo (&list).getPosition();
        const int y = local.y - list.getRowPosition (row, true).getY();
        if (playBox().expanded (4).contains (local.x, y)) togglePreview (entry.file);
        else if (addBox().contains (local.x, y) && ! isAdded (entry)) load (entry.file);
    }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < (int) rows.size() && ! isAdded (rows[(size_t) row])) load (rows[(size_t) row].file);
    }
};
}
