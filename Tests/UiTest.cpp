// Drives the editor without a window: synthetic mouse events, drops, and PNG snapshots.
//   ChopShopUiTest [snapshot-folder]
#include "TestUtil.h"
#include "Core/AudioFiles.h"
#include "UI/Editor.h"

constexpr int KeyboardViewMaxFirst = ui::KeyboardView::kMaxFirst;

using namespace cs;
using juce::File;
using juce::ModifierKeys;

constexpr double kSr = 48000.0;
static File shots;

static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> down,
                               ModifierKeys mods = ModifierKeys::leftButtonModifier, int clicks = 1)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
             &c, &c, now, down, now, clicks, at.getDistanceFrom (down) > 2.f };
}
static void click (juce::Component& c, juce::Point<float> at, ModifierKeys mods = ModifierKeys::leftButtonModifier)
{
    c.mouseDown (mouse (c, at, at, mods));
    c.mouseUp (mouse (c, at, at, mods));
}
static void click (juce::Component& c) { click (c, c.getLocalBounds().toFloat().getCentre()); }
static void doubleClick (juce::Component& c, juce::Point<float> at)
{
    c.mouseDoubleClick (mouse (c, at, at, ModifierKeys::leftButtonModifier, 2));
}
static void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> to,
                  ModifierKeys mods = ModifierKeys::leftButtonModifier)
{
    c.mouseDown (mouse (c, from, from, mods));
    c.mouseDrag (mouse (c, to, from, mods));
    c.mouseUp (mouse (c, to, from, mods));
}
static void drop (juce::DragAndDropTarget& target, const juce::var& what, juce::Point<int> at)
{
    target.itemDropped ({ what, nullptr, at });
}

static void snapshot (ChopShopEditor& editor, const char* name)
{
    if (shots == File()) return;
    const auto image = editor.createComponentSnapshot (editor.getLocalBounds());
    const auto file = shots.getChildFile (juce::String (name) + ".png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (image, out);
}

static void writeImage (const juce::Image& image, const juce::String& name)
{
    if (shots == File()) return;
    const auto file = shots.getChildFile (name + ".png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (image, out);
}

// WCAG contrast ratio of two colours, 1 to 21
static double contrast (juce::Colour a, juce::Colour b)
{
    auto luminance = [] (juce::Colour c)
    {
        auto lin = [] (double v) { return v <= 0.03928 ? v / 12.92 : std::pow ((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin (c.getFloatRed()) + 0.7152 * lin (c.getFloatGreen()) + 0.0722 * lin (c.getFloatBlue());
    };
    const double x = luminance (a), y = luminance (b);
    return (std::max (x, y) + 0.05) / (std::min (x, y) + 0.05);
}

// the backdrop alone, at `scale` times its logical size
static juce::Image paintBackdrop (ui::Backdrop& back, float scale = 1.f)
{
    juce::Image image (juce::Image::RGB, juce::roundToInt ((float) back.getWidth() * scale),
                       juce::roundToInt ((float) back.getHeight() * scale), true, juce::SoftwareImageType());
    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (scale));
    back.paintEntireComponent (g, false);
    return image;
}

// the share of pixels in `area` more than 8 levels away from `c` in some channel
static double offShare (const juce::Image& image, juce::Rectangle<int> area, juce::Colour c)
{
    int off = 0;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
        {
            const auto p = image.getPixelAt (x, y);
            off += (std::abs (p.getRed() - c.getRed()) > 8 || std::abs (p.getGreen() - c.getGreen()) > 8
                    || std::abs (p.getBlue() - c.getBlue()) > 8) ? 1 : 0;
        }
    return (double) off / (double) juce::jmax (1, area.getWidth() * area.getHeight());
}

static void makeLibrary (const File& root)
{
    auto write = [&] (const char* path, std::shared_ptr<Sample> s)
    {
        const auto f = root.getChildFile (path);
        f.getParentDirectory().createDirectory();
        writeWav (f, s->audio, kSr);
    };
    write ("Perc/Clicks 120.wav", makeHits (8, 2.0, kSr));
    write ("Perc/Rolls.wav", makeHits (16, 2.0, kSr));
    write ("Bass/Low Stabs.wav", makeHits (6, 240.0 / 150.0, kSr));
    write ("Melody/Chords.wav", makeChord ({ 50, 53, 57 }, 240.0 / 128.0, kSr));
    write ("Melody/Clicks 120.wav", makeHits (4, 2.0, kSr));   // the same name as a file in Perc
}

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1)
    {
        shots = File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        shots.createDirectory();
    }
    {
        // every icon file loads, and a contact sheet: each icon at its own size and at 3x
        bool loaded = true;
        for (const auto* icon : ui::icons::all)
        {
            const auto& l = ui::icons::load (*icon);
            const bool ok = ! l.shapes.empty() && l.w > 0.f && l.h > 0.f;
            if (! ok) std::printf ("  icon %s did not load\n", icon->file);
            loaded = loaded && ok;
        }
        CHECK (loaded, "every icon file loads");
        if (shots != File())
        {
            constexpr int cols = 8, cw = 150, ch = 90;
            const int count = (int) std::size (ui::icons::all);
            juce::Image sheet (juce::Image::ARGB, cols * cw, (count + cols - 1) / cols * ch, true);
            {   // the drawing reaches the image when the context ends
            juce::Graphics g (sheet);
            g.fillAll (ui::col::space);
            for (int i = 0; i < count; ++i)
            {
                const auto& icon = *ui::icons::all[i];
                const auto cell = juce::Rectangle<float> ((float) (i % cols * cw), (float) (i / cols * ch), (float) cw, (float) ch);
                const auto size = ui::iconSize (icon);
                ui::drawIconAt (g, icon, cell.getTopLeft().translated (20.f, 26.f), ui::col::accent);
                const auto big = juce::Rectangle<float> (size.x * 3.f, size.y * 3.f).withCentre (cell.getTopLeft().translated (95.f, 34.f));
                g.setColour (ui::col::panel);
                g.fillRect (big);
                ui::drawIcon (g, icon, big, ui::col::text);
                ui::drawLabel (g, juce::String (icon.file).upToFirstOccurrenceOf (".", false, false), cell.withTrimmedTop (68.f).toNearestInt(),
                               ui::col::dim, 9.f, juce::Justification::centred);
            }
            }
            const auto file = shots.getChildFile ("00_icons.png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            juce::PNGImageFormat().writeImageToStream (sheet, out);
        }
    }

    {
        // 1.7.1: titles (17 pt and up) in Pixelify Sans, every other text in Departure Mono, tooltips in Inter
        auto face = [] (const juce::Font& f) { return f.getTypefacePtr() != nullptr ? f.getTypefacePtr()->getName() : juce::String(); };
        CHECK (face (ui::pt (19.f, ui::Weight::semibold)).startsWith ("Pixelify Sans") && face (ui::pt (17.f)).startsWith ("Pixelify Sans")
                   && face (ui::pt (16.f)).startsWith ("Departure Mono") && face (ui::pt (9.5f, ui::Weight::bold)).startsWith ("Departure Mono")
                   && face (ui::font (13.f)).startsWith ("Departure Mono"),
               "titles in Pixelify Sans, other text in Departure Mono");
        ui::LookAndFeel look;
        CHECK (face (juce::Font (juce::FontOptions (look.getTypefaceForFont (juce::Font (juce::FontOptions (12.f)))))).startsWith ("Departure Mono"),
               "JUCE's own widgets (menus, text boxes) in Departure Mono");
        CHECK (face (ui::LookAndFeel::tooltipFont()) == "Inter", "tooltips stay in Inter");

        // the wordmark in square pixels: its C stays open where the O is closed
        CHECK (ui::pixelTextCells ("CHOPCORN") == 54 && ui::pixelTextCells ({}) == 0, "the wordmark is 5 cells a letter, 2 between");
        juce::Image mark (juce::Image::RGB, 200, 40, true);
        {
            juce::Graphics g (mark);
            g.fillAll (juce::Colours::black);
            ui::drawPixelText (g, "CO", { 10.f, 20.f }, 3.f, juce::Colours::white);
        }
        // C from x 10 to 25, O from 31 to 46; rows 2 to 4 of 7 are y 16.5 to 25.5
        const bool cOpen = mark.getPixelAt (23, 20).getBrightness() < 0.1f && mark.getPixelAt (11, 20).getBrightness() > 0.9f;
        const bool oClosed = mark.getPixelAt (44, 20).getBrightness() > 0.9f && mark.getPixelAt (32, 20).getBrightness() > 0.9f;
        CHECK (cOpen && oClosed, "the wordmark's C is open on the right, the O closed");
        writeImage (mark, "00_wordmark_check");
    }

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("chopshop_ui_" + juce::Uuid().toString());
    const auto libDir = temp.getChildFile ("lib");
    makeLibrary (libDir);

    ChopShopEditor::rememberSettings = false;   // the size and theme the user picked stay out of the tests
    ui::recordOverflow = true;                  // every label drawn from here on is checked for fitting its box
    {
        ChopShopProcessor proc (temp.getChildFile ("settings"));
        proc.setPlayConfigDetails (0, 2, kSr, 256);
        proc.prepareToPlay (kSr, 256);
        std::unique_ptr<ChopShopEditor> editor (dynamic_cast<ChopShopEditor*> (proc.createEditor()));
        CHECK (editor != nullptr, "editor created");
        if (editor == nullptr) return testResult();
        auto& root = *editor->root;
        auto& view = root.ctx.view;
        auto& cells = view.pattern.cells;
        auto& grid = root.sequence.grid;

        CHECK (root.orbs.choose.isVisible(), "empty state offers a loop");
        {
            // 1.7.1: Drag Audio's text stops short of its icon, for one pass and for eight
            auto& drag = root.top.drag;
            const bool clear = drag.labelArea().getRight() + 4 <= drag.iconArea().getX();
            drag.laps = 8;
            drag.createComponentSnapshot (drag.getLocalBounds());   // the fit check sees the "x8" text
            drag.laps = 1;
            CHECK (clear && ! ui::overflowed.joinIntoString ("|").contains ("Drag"), "Drag Audio's text clears its icon");
        }
        snapshot (*editor, "01_empty");

        {
            // Space plays and stops while the DAW is stopped
            const float was = root.ctx.param (ids::play);
            CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)) && root.ctx.param (ids::play) != was, "Space starts the sequence");
            CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)) && root.ctx.param (ids::play) == was, "Space again stops it");
            CHECK (! editor->keyPressed (juce::KeyPress ('a')), "other keys are left to the host");

            // the settings button: interface size in fixed steps
            click (root.top.refresh_);
            auto* settings = root.overlay != nullptr ? dynamic_cast<ui::SettingsPanel*> (root.overlay->content.get()) : nullptr;
            CHECK (settings != nullptr && settings->sizes[2].isOn(), "the settings button opens Settings, at 100 %");
            CHECK (juce::String (CHOPSHOP_VERSION).matchesWildcard ("*.*.*", true)
                       && ui::versionText() == "Chopcorn " + juce::String (CHOPSHOP_VERSION),
                   "Settings names the version");
            CHECK (ChopShopEditor::settingsFile().getDefaultFile().getFileName() == "Chopcorn.settings"
                       && ChopShopEditor::settingsFile().getDefaultFile().getParentDirectory().getFileName() == "Chopcorn",
                   "the window's settings live in the Chopcorn folder");
            if (settings != nullptr)
            {
                snapshot (*editor, "01a_settings");
                click (settings->sizes[0]);
                CHECK (editor->getWidth() == 640 && editor->getHeight() == 380 && settings->sizes[0].isOn(), "interface at 50 %");
                click (settings->sizes[8]);
                CHECK (editor->getWidth() == 3840 && editor->getHeight() == 2280, "interface at 300 %");
                click (settings->sizes[2]);
                CHECK (editor->getWidth() == 1280, "and back to 100 %");

                // themes: every one listed, a click repaints everything in it, the default comes back
                CHECK (settings->themeChips.size() == (int) ui::themes().size() && settings->themeChips[0]->isOn(),
                       "Settings lists the themes, the active one chosen");
                CHECK (settings->getHeight() == ui::SettingsPanel::preferredHeight() && settings->getBottom() < ui::kHeight,
                       "the theme list fits in the panel and the window");
                {
                    // old themes keep their place; the 1.6 ones follow
                    const char* names[] { "Original", "Akane", "Koke", "Ruri", "Kyoto dusk", "Moss light", "Aurora field", "Low tide",
                                          "Fuji morning", "Plum ember", "Shrine gate", "Riso halftone", "Halftone cyan", "Night halftone", "Leaf blur" };
                    bool same = ui::themes().size() == std::size (names);
                    for (size_t i = 0; same && i < std::size (names); ++i) same = ui::themes()[i].name == names[i];
                    CHECK (same, "fifteen themes, the four 1.6 ones after Shrine gate");
                    int dotted = 0;
                    for (const auto& t : ui::themes()) dotted += (! t.dots.empty() && t.dotAlpha > 0.f) ? 1 : 0;
                    CHECK (dotted == 3 && ui::themes()[11].dots.size() >= 2 && ui::themes()[14].dots.empty(),
                           "the three halftone themes draw dots; the others stars");
                }
                const auto defaultSpace = ui::col::space;
                click (*settings->themeChips[1]);
                const auto shot = editor->createComponentSnapshot (editor->getLocalBounds());
                const bool backdrop = shot.getPixelAt (1276, 250) == ui::col::space || shot.getPixelAt (1250, 262) == ui::col::space;
                CHECK (ui::activeTheme.name == "Akane" && ui::col::space != defaultSpace && settings->themeChips[1]->isOn()
                           && ! settings->themeChips[0]->isOn() && backdrop,
                       "a theme chip switches the colours on screen");
                CHECK (root.strip.startBox.findColour (juce::TextEditor::backgroundColourId) == ui::col::lane,
                       "the strip's start box takes the theme too");
                click (*settings->themeChips[0]);
                CHECK (ui::activeTheme.name == "Original" && ui::col::space == defaultSpace, "and back to the original");
                // 1.7: Fuji morning is the default: for a first start, an unknown name and the old name "Default"
                CHECK (! ui::setTheme ({}) && ui::activeTheme.name == "Fuji morning", "no saved theme gives Fuji morning");
                CHECK (! ui::setTheme ("No such theme") && ui::activeTheme.name == "Fuji morning", "an unknown theme name gives Fuji morning");
                CHECK (! ui::setTheme ("Default") && ui::activeTheme.name == "Fuji morning", "the 1.4 to 1.6 name Default gives Fuji morning");
                editor->setTheme ("Original");   // the screens below are checked in the design's colours
            }
            root.closeOverlay();
        }
        click (root.orbs.choose);
        CHECK (root.overlay != nullptr, "library opens");
        snapshot (*editor, "02_library_no_folder");
        root.closeOverlay();

        proc.setLibraryFolder (libDir);
        CHECK (proc.library.waitUntilAnalysed (30000), "library analysed");
        click (root.top.library);
        auto* lib = root.overlay != nullptr ? dynamic_cast<ui::LibraryPanel*> (root.overlay->content.get()) : nullptr;
        CHECK (lib != nullptr && lib->rows.size() == 5, "library lists the folder");
        snapshot (*editor, "03_library");
        if (lib != nullptr)
        {
            click (*lib, lib->categoryRow (1).getCentre().toFloat());
            CHECK (lib->rows.size() == 1 && lib->rows[0].category == "Bass", "category filter");
        }
        root.closeOverlay();

        proc.loadLoop (libDir.getChildFile ("Perc/Clicks 120.wav"));
        root.ctx.sync();
        CHECK (view.loadedCount() == 1 && ! cells.empty() && ! root.orbs.choose.isVisible(), "loop shown with a sequence");
        CHECK (root.addSample.isVisible() && root.info.slot() == 0
                   && root.addSample.getRight() + 43 == juce::roundToInt (root.orbs.orbBounds (0).getX()) + root.orbs.getX(),
               "the loop column shows the loop; Add a sample sits left of the circle");
        {
            const auto label = ui::AddSample::labelArea();
            CHECK (label.getY() >= ui::AddSample::kCircle
                       && juce::GlyphArrangement::getStringWidth (ui::pt (ui::AddSample::kLabelPoints), "Add a sample") <= (float) label.getWidth()
                       && root.addSample.getHeight() >= label.getBottom(),
                   "Add a sample: the label sits under the circle and fits");
            CHECK (root.addSample.getY() + ui::AddSample::kCircle / 2
                       == juce::roundToInt (root.orbs.orbBounds (0).getCentreY() + (float) root.orbs.getY()) + 6,
                   "the circle keeps its place");
            click (root.addSample, label.getCentre().toFloat());
            CHECK (dynamic_cast<ui::LibraryPanel*> (root.overlay != nullptr ? root.overlay->content.get() : nullptr) != nullptr,
                   "a click on the label opens the library too");
            root.closeOverlay();
        }
        click (root.addSample);
        CHECK (dynamic_cast<ui::LibraryPanel*> (root.overlay != nullptr ? root.overlay->content.get() : nullptr) != nullptr,
               "+ Add loop opens the library");
        if (auto* again = dynamic_cast<ui::LibraryPanel*> (root.overlay != nullptr ? root.overlay->content.get() : nullptr))
        {
            CHECK (std::count_if (again->rows.begin(), again->rows.end(), [&] (const LibraryEntry& e) { return again->isAdded (e); }) == 1,
                   "the loaded loop shows as Added, not another file of the same name");
            const auto broken = temp.getChildFile ("broken.wav");
            broken.replaceWithText ("not audio");
            CHECK (! again->load (broken) && again->notice.isNotEmpty() && root.overlay != nullptr,
                   "a file that cannot be loaded says so, and the library stays open");
        }
        root.closeOverlay();
        while (view.pattern.bars > 1) click (root.sequence.half);   // the first random pattern may be two bars

        // sequence editing
        click (root.sequence.choose);
        auto* presets = root.overlay != nullptr ? dynamic_cast<ui::PresetPanel*> (root.overlay->content.get()) : nullptr;
        CHECK (presets != nullptr, "preset picker opens");
        snapshot (*editor, "04_presets");
        if (presets != nullptr)
        {
            click (presets->slicesTab);
            CHECK (presets->groups[0].isVisible() && ! presets->density.isVisible(), "slice patterns tab");
            snapshot (*editor, "04a_presets_slices");
            click (presets->groups[6]);
            CHECK (presets->section == 6, "a group button jumps to its section");
            click (presets->rhythmsTab);
            click (*presets, presets->item (0).getCentre().toFloat());   // four on the floor
        }
        root.closeOverlay();
        CHECK (cells.size() == 4 && view.pattern.preset == 0, "preset applied");

        click (root.sequence.choose);
        auto* presetPanel = dynamic_cast<ui::PresetPanel*> (root.overlay->content.get());
        if (presetPanel != nullptr)
            click (*presetPanel, presetPanel->item (2).getCentre().toFloat());   // sixteenths
        root.closeOverlay();
        CHECK (cells.size() == 16, "sixteenths for the zoom checks");
        {
            juce::MouseWheelDetails notch {};
            notch.deltaY = 0.1f;
            const auto at = grid.cellBounds (5).getCentre();
            const double stepUnder = grid.stepPos (at.x);
            for (int i = 0; i < 3; ++i) grid.mouseWheelMove (mouse (grid, at, at, {}), notch);
            CHECK (grid.zoomed() && std::abs (grid.stepPos (at.x) - stepUnder) < 0.01, "wheel zooms the sequence around the pointer");
            const double before = grid.firstStep();
            grid.mouseWheelMove (mouse (grid, at, at, ModifierKeys::shiftModifier), notch);
            CHECK (grid.firstStep() < before, "shift-wheel scrolls the sequence");
            const auto r = grid.cellBounds (6);
            click (grid, r.getCentre());
            CHECK (root.ctx.selectedCell == 6, "clicks find the right cell while zoomed");
            snapshot (*editor, "04c_sequence_zoom");
            grid.setView (0.0, 1.0e9);
            CHECK (! grid.zoomed(), "and back to the whole pattern");
        }
        click (root.undo);
        CHECK (cells.size() == 4 && view.pattern.preset == 0, "and undo brings the preset back");
        {
            // a cell's waveform is whole and mirrored round one line, as the keyboard strip: below the
            // tags and the <> tab, clear of the lane's bottom edge
            const auto shot = grid.createComponentSnapshot (grid.getLocalBounds());
            const auto ref = patterns::refOf (view, cells[2]);
            const auto colour = ui::sliceColour (ref.loop, (float) ref.slice / (float) view.loops[(size_t) ref.loop].starts.size());
            const auto r = grid.cellBounds (2).toNearestInt();
            int top = shot.getHeight(), bottom = -1, columns = 0;
            float lowCentre = 1.0e9f, highCentre = -1.0e9f;
            for (int x = r.getX() + 4; x < r.getRight() - 4; ++x)
            {
                int t = -1, b = -1;
                for (int y = 0; y < shot.getHeight(); ++y)
                {
                    const auto p = shot.getPixelAt (x, y);
                    if (std::abs (p.getRed() - colour.getRed()) <= 24 && std::abs (p.getGreen() - colour.getGreen()) <= 24
                        && std::abs (p.getBlue() - colour.getBlue()) <= 24)
                    {
                        if (t < 0) t = y;
                        b = y;
                    }
                }
                if (t < 0) continue;
                ++columns;
                top = juce::jmin (top, t);
                bottom = juce::jmax (bottom, b);
                lowCentre = juce::jmin (lowCentre, (float) (t + b) * 0.5f);
                highCentre = juce::jmax (highCentre, (float) (t + b) * 0.5f);
            }
            CHECK (columns > 10 && top >= (int) ui::CellGrid::kTop + 15 && bottom <= shot.getHeight() - 4
                       && highCentre - lowCentre <= 1.5f,
                   "a cell's waveform is whole and balanced round its middle");
            if (columns <= 10 || bottom > shot.getHeight() - 4 || highCentre - lowCentre > 1.5f)
                std::printf ("  wave columns %d, top %d, bottom %d of %d, centres %.1f..%.1f\n",
                             columns, top, bottom, shot.getHeight(), lowCentre, highCentre);
        }

        const float h = (float) grid.getHeight();
        auto mid = [&] (int cell, float x = 0.5f) { const auto r = grid.cellBounds (cell); return juce::Point<float> (r.getX() + r.getWidth() * x, h * 0.55f); };

        click (grid, mid (1));
        CHECK (root.ctx.selectedCell == 1 && root.sequence.bar.isVisible(), "click selects a cell");

        const auto slicesBefore = view.loops[0].starts.size();
        const auto firstSlice = patterns::refOf (view, cells[0]);
        doubleClick (grid, mid (0, 0.3f));                   // 1.2 steps in: the nearest line is step 1
        CHECK (cells.size() == 5 && cells[0].length == 1 && cells[1].start == 1 && cells[1].length == 3,
               "double-click cuts a cell on the nearest grid line");
        CHECK (patterns::refOf (view, cells[1]) == firstSlice && cells[1].skip > 0.f && view.loops[0].starts.size() == slicesBefore
                   && root.ctx.selectedCell == 1,
               "the second part plays on from the cut, the loop keeps its slices, the part is selected");
        snapshot (*editor, "04b_cut");
        click (root.undo);
        CHECK (cells.size() == 4, "undo");
        click (root.redo);
        CHECK (cells.size() == 5, "redo");
        click (root.undo);

        // the handles belong to the selected cell
        auto handle = grid.fadeInHandle (0);
        {
            click (grid, mid (1));
            int under = -1;
            CHECK (grid.hit (handle, under) != ui::CellGrid::Zone::fadeIn && grid.hit (grid.gateHandle (0), under) != ui::CellGrid::Zone::gate,
                   "an unselected cell has no handles");
        }
        click (grid, mid (0));
        drag (grid, handle, { grid.cellBounds (0).getCentreX(), handle.y });
        CHECK (std::abs (cells[0].fadeIn - 0.5f) < 0.05f && cells[1].fadeIn == 0.f, "drag fade-in handle");
        click (grid, mid (1));
        handle = grid.fadeOutHandle (1);
        drag (grid, handle, { grid.cellBounds (1).getX() + grid.cellBounds (1).getWidth() * 0.4f, handle.y },
              ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier));
        CHECK (cells[0].fadeOut > 0.4f && cells[3].fadeOut > 0.5f, "ctrl-drag applies to every cell");
        click (grid, mid (0));
        doubleClick (grid, grid.fadeInHandle (0));
        CHECK (cells[0].fadeIn == 0.f, "double-click resets a handle");

        click (grid, mid (2));
        handle = grid.gateHandle (2);
        drag (grid, handle, { grid.cellBounds (2).getX() + grid.cellBounds (2).getWidth() * 0.5f, handle.y });
        CHECK (std::abs (cells[2].gate - 0.5f) < 0.05f, "drag gate handle");

        const auto edge = juce::Point<float> (grid.cellBounds (3).getRight() - 2.f, h * 0.5f);
        drag (grid, edge, { grid.cellBounds (3).getCentreX(), h * 0.5f });
        CHECK (cells[3].length == 2, "drag right edge resizes");

        const auto first = patterns::refOf (view, cells[0]), second = patterns::refOf (view, cells[1]);
        drag (grid, mid (0), mid (1));
        CHECK (patterns::refOf (view, view.pattern.cells[0]) == second && patterns::refOf (view, view.pattern.cells[1]) == first,
               "drag moves a cell onto another");
        {
            // the <> tab on the selected cell: drag slides the audio, Alt every cell, Ctrl moves the slice
            click (grid, mid (1));
            const auto tab = grid.slideTab (1).getCentre();
            int under = -1;
            CHECK (grid.hit (tab, under) == ui::CellGrid::Zone::slide && under == 1, "the selected cell has a <> tab");
            grid.mouseMove (mouse (grid, tab, tab, {}));
            CHECK (grid.getTooltip().contains ("slide the audio"), "the tab says what it does");
            float lo = 0.f, hi = 0.f;
            patterns::slideRange (view, view.pattern.cells[1], lo, hi);
            const float way = hi > 0.f ? -1.f : 1.f;          // left brings later audio in
            drag (grid, tab, tab.translated (way * grid.stepWidth(), 0.f));
            CHECK (view.pattern.cells[1].slide != 0.f && view.pattern.cells[0].slide == 0.f, "drag the tab: the cell's audio slides");
            snapshot (*editor, "04d_slide");
            click (root.undo);
            CHECK (view.pattern.cells[1].slide == 0.f, "and undo puts it back");

            click (grid, mid (1));
            drag (grid, tab, tab.translated (-0.5f * grid.stepWidth(), 0.f), ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::altModifier));
            int slid = 0;
            for (auto& c : view.pattern.cells) slid += c.slide != 0.f ? 1 : 0;
            CHECK (slid >= 2, "alt-drag: every cell slides together");
            click (grid, mid (1));
            grid.mouseDoubleClick (mouse (grid, tab, tab, ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::altModifier), 2));
            slid = 0;
            for (auto& c : view.pattern.cells) slid += c.slide != 0.f ? 1 : 0;
            CHECK (slid == 0, "alt-double-click: every cell back in place");

            click (grid, mid (1));
            const auto a = patterns::refOf (view, view.pattern.cells[1]), b = patterns::refOf (view, view.pattern.cells[3]);
            drag (grid, tab, mid (3), ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier));
            CHECK (patterns::refOf (view, view.pattern.cells[3]) == a && patterns::refOf (view, view.pattern.cells[1]) == b
                       && root.ctx.selectedCell == 3,
                   "ctrl-drag the tab: the slice moves to the other cell");
            click (root.undo);
        }

        click (grid, mid (0), ModifierKeys::rightButtonModifier);
        CHECK (view.pattern.cells[0].locked, "right-click locks");
        click (root.top.randomize);
        CHECK (! cells.empty() && cells[0].locked && cells[0].start == 0, "randomize keeps the locked cell");

        click (root.sequence.choose);
        presets = dynamic_cast<ui::PresetPanel*> (root.overlay->content.get());
        click (*presets, presets->item (1).getCentre().toFloat());       // eighths
        root.closeOverlay();

        drop (grid, ui::sliceDrag ({ 0, 7 }), { (int) grid.cellBounds (2).getCentreX(), 40 });
        CHECK (patterns::refOf (view, view.pattern.cells[2]) == (SliceRef { 0, 7 }), "drop a slice on a cell");

        click (grid, mid (3));
        auto& bar = root.sequence.bar;
        click (bar.bus1);
        CHECK (view.pattern.cells[3].bus1, "cell bar: bus 1");
        drag (bar.pitch, { 30.f, 12.f }, { 30.f, -23.f });
        CHECK (view.pattern.cells[3].pitch > 0, "cell bar: pitch drag");
        doubleClick (bar.pitch, { 30.f, 12.f });
        CHECK (view.pattern.cells[3].pitch == 0, "cell bar: double-click resets");
        {
            juce::MouseWheelDetails notch {};
            notch.deltaY = 0.1f;
            auto wheel = [&] (juce::Component& c) { c.mouseWheelMove (mouse (c, { 10.f, 10.f }, { 10.f, 10.f }, {}), notch); };
            wheel (bar.pitch);
            wheel (bar.repeats);
            CHECK (view.pattern.cells[3].pitch == 1 && view.pattern.cells[3].repeats == 2, "wheel: one step per notch");
            wheel (root.sequence.division);
            CHECK (view.pattern.division == 24, "wheel: the grid moves one step (1/16 to 1/16T)");
            notch.deltaY = -0.1f;
            wheel (root.sequence.division);
            wheel (bar.pitch);
            wheel (bar.repeats);
            CHECK (view.pattern.division == 16 && view.pattern.cells[3].pitch == 0 && view.pattern.cells[3].repeats == 1,
                   "wheel: and back down");
        }
        click (bar.lock);
        CHECK (view.pattern.cells[3].locked && bar.lock.isOn(), "cell bar: lock icon");
        click (bar.lock);
        CHECK (! view.pattern.cells[3].locked, "and unlock");
        const auto count = cells.size();
        click (bar.remove);
        CHECK (view.pattern.cells.size() == count - 1 && root.ctx.selectedCell == -1, "cell bar: delete");
        {
            click (grid, mid (1));
            const auto before = cells.size();
            grid.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
            CHECK (cells.size() == before - 1 && root.ctx.selectedCell == 1, "Delete removes the selected cell and selects the next");
            grid.keyPressed (juce::KeyPress (juce::KeyPress::backspaceKey));
            CHECK (cells.size() == before - 2, "and again");
            click (root.undo);
            click (root.undo);
            CHECK (cells.size() == before, "undo brings them back");
        }

        click (root.sequence.rndClear);
        auto* rnd = dynamic_cast<ui::RndClearPanel*> (root.overlay->content.get());
        CHECK (rnd != nullptr, "rnd / clear opens");
        if (rnd != nullptr)
        {
            click (rnd->rnd[2]);
            click (rnd->rnd[1]);
            click (rnd->rnd[0]);
            snapshot (*editor, "05_rnd_clear");
            click (rnd->clear[2]);
            bool single = true;
            for (auto& c : view.pattern.cells) single = single && (c.repeats == 1 || c.locked);
            CHECK (single, "clear repeats");
            click (rnd->rnd[0]);
            click (rnd->rnd[2]);
            click (rnd->rnd[4]);
        }
        root.closeOverlay();

        click (root.sequence.gridSettings);
        CHECK (! root.sequence.swing.isVisible() && ! root.sequence.lock.isVisible() && root.sequence.rndClear.isVisible()
                   && ! root.sequence.gridSettings.isOn(), "the sliders button hides the grid settings");
        snapshot (*editor, "05b_grid_settings_hidden");
        click (root.sequence.gridSettings);
        CHECK (root.sequence.swing.isVisible() && root.sequence.unit.isVisible() && root.sequence.gridSettings.isOn(), "and shows them again");

        {
            // x2 / /2 change the speed, as in the original; the bar count has its own box
            const auto before = view.pattern.cells;
            const int total = view.pattern.totalSteps();
            click (root.sequence.twice);
            CHECK (view.pattern.bars == 2 && view.pattern.totalSteps() == 2 * total && view.pattern.cells.size() == before.size()
                       && view.pattern.cells.back().length == 2 * before.back().length,
                   "x2: half speed, everything twice as long");
            CHECK (root.sequence.twice.getTooltip().startsWith ("Half speed"), "x2 says what it does");
            click (root.sequence.half);
            CHECK (view.pattern.bars == 1 && view.pattern.cells.size() == before.size() && view.pattern.cells.back().start == before.back().start,
                   "/2: double speed brings it back");
            auto& barsBox = root.sequence.bars;
            barsBox.mouseWheelMove (mouse (barsBox, { 10.f, 10.f }, { 10.f, 10.f }, {}), juce::MouseWheelDetails { 0.f, 1.f, false, false, false });
            CHECK (view.pattern.bars == 2 && view.pattern.cells.size() == 2 * before.size(), "the bars box: more bars repeat the pattern");
            click (root.undo);
            CHECK (view.pattern.bars == 1, "and undo");
        }

        auto& seq = root.sequence;
        {
            const auto before = view.pattern.cells;
            click (seq.shiftMode);
            CHECK (seq.shiftBySlice && seq.shiftMode.label == "Slice" && seq.gridRight.getTooltip().startsWith ("Slice:"),
                   "shift mode switches to slice");
            snapshot (*editor, "05a_shift_slice");
            click (seq.gridRight);
            std::vector<int> free;
            for (int i = 0; i < (int) before.size(); ++i)
                if (! before[(size_t) i].locked) free.push_back (i);
            bool places = view.pattern.cells.size() == before.size();
            for (size_t i = 0; places && i < before.size(); ++i)
                places = view.pattern.cells[i].start == before[i].start && view.pattern.cells[i].length == before[i].length;
            CHECK (places && free.size() > 1 && view.pattern.cells[(size_t) free[1]].pid == before[(size_t) free[0]].pid,
                   "shift by slice keeps the rhythm");
            click (root.undo);
            click (seq.shiftMode);
            CHECK (! seq.shiftBySlice && seq.shiftMode.label == "Grid", "and back to grid");
        }

        const auto cellCount = view.pattern.cells.size();
        drag (seq.unit, { 17.f, 13.f }, { 17.f, 160.f });
        CHECK (view.pattern.beatUnit == 1, "time signature unit goes down to 1");
        drag (seq.unit, { 17.f, 13.f }, { 17.f, -160.f });
        CHECK (view.pattern.beatUnit == 16, "and up to 16");
        doubleClick (seq.unit, { 17.f, 13.f });
        CHECK (view.pattern.beatUnit == 4, "double-click resets it to 4");
        for (int i = 0; i < 3; ++i) click (root.undo);
        CHECK (view.pattern.beatUnit == 4 && view.pattern.cells.size() == cellCount, "undo brings back the clipped cells");

        // macros, guide, global pitch
        drag (root.macros.knobs[3], { 20.f, 30.f }, { 20.f, -18.f });
        CHECK (proc.macros().tight > 0.2f, "macro knob drives its parameter");
        auto& rndPitch = root.macros.knobs[4];
        CHECK (rndPitch.getTooltip().isNotEmpty() && rndPitch.show (0.f).endsWith ("0 st"), "macro knobs explain themselves");
        root.macros.knobs[3].mouseEnter (mouse (root.macros.knobs[3], { 20.f, 30.f }, { 20.f, 30.f }, {}));
        snapshot (*editor, "06a_macro_hover");
        root.macros.knobs[3].mouseExit (mouse (root.macros.knobs[3], { -5.f, 30.f }, { -5.f, 30.f }, {}));
        click (root.macros.options);
        auto* scalePanel = root.overlay != nullptr ? dynamic_cast<ui::ScalePanel*> (root.overlay->content.get()) : nullptr;
        CHECK (scalePanel != nullptr && proc.macros().scale == patterns::kOctaves, "scale panel opens on Octaves");
        if (scalePanel != nullptr)
        {
            click (scalePanel->scales[1]);
            CHECK (proc.macros().scale == 1, "choose a scale");
            snapshot (*editor, "06_scales");
            click (*scalePanel, scalePanel->keyBounds (1).getCentre().toFloat());
            CHECK (proc.macros().scale == patterns::kCustomScale
                       && patterns::scaleMask (patterns::kCustomScale, proc.macros().notes) == (patterns::scaleMask (1) | 2),
                   "clicking a key adds that note");
            click (*scalePanel, scalePanel->keyBounds (1).getCentre().toFloat());
            CHECK (proc.macros().notes == patterns::scaleMask (1), "and removes it again");
            click (scalePanel->upOnly);
            CHECK (! proc.macros().bipolar, "up only");
            click (scalePanel->upDown);
            snapshot (*editor, "06b_scale_custom");
        }
        root.closeOverlay();
        click (root.top.guide);
        auto* guide = dynamic_cast<ui::GuidePanel*> (root.overlay->content.get());
        if (guide != nullptr) click (guide->types[4]);
        snapshot (*editor, "07_guide");
        root.closeOverlay();
        CHECK (view.guide.type == GuideType::Dubstep, "guide chosen");
        click (root.top.guide);
        guide = dynamic_cast<ui::GuidePanel*> (root.overlay->content.get());
        if (guide != nullptr)
        {
            click (guide->types[8]);
            CHECK (view.guide.type == GuideType::Metronome, "last guide in the menu");
            click (guide->types[4]);
        }
        root.closeOverlay();
        drag (root.top.pitch, { 30.f, 20.f }, { 30.f, -5.f });
        CHECK (view.globalPitch == 3, "global pitch knob");
        click (root.top.midiOnly);
        CHECK (! proc.macros().sequence && root.top.midiOnly.isOn(), "MIDI only button");
        click (root.top.midiOnly);
        CHECK (proc.macros().sequence, "and off again");

        // three loops, then play a bit so the playhead and highlight show
        proc.loadLoop (libDir.getChildFile ("Bass/Low Stabs.wav"));
        proc.loadLoop (libDir.getChildFile ("Melody/Chords.wav"));
        root.ctx.sync();
        click (root.top.randomize);
        click (root.top.slices);
        click (root.top.play);
        {
            juce::AudioBuffer<float> buf (2, 256);
            juce::MidiBuffer midi;
            for (int i = 0; i < 130; ++i) proc.processBlock (buf, midi);
        }
        root.ctx.selectedCell = view.pattern.cells.empty() ? -1 : 0;
        root.tick();
        root.ctx.sync();
        snapshot (*editor, "08_sequence_three_loops");
        {
            // drawing cost on the software renderer (a snapshot adds a large fixed cost of its own)
            juce::Image sw (juce::Image::ARGB, ui::kWidth, ui::kHeight, true, juce::SoftwareImageType());
            auto timeIt = [&] (juce::Component& c, juce::Rectangle<int> clip, int runs)
            {
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < runs; ++i)
                {
                    juce::Graphics gg (sw);
                    gg.reduceClipRegion (clip);
                    c.paintEntireComponent (gg, false);
                }
                return (juce::Time::getMillisecondCounterHiRes() - t0) / runs;
            };
            auto& g = root.sequence.grid;
            std::printf ("paint ms: whole %.2f, circles %.2f, sequence %.2f, playhead strip %.3f\n",
                         timeIt (root, root.getLocalBounds(), 20), timeIt (root.orbs, root.orbs.getLocalBounds(), 20),
                         timeIt (g, g.getLocalBounds(), 50), timeIt (g, { g.getWidth() / 2, 0, 6, g.getHeight() }, 200));

            // before 0.4 this was redrawn 30 times a second even when nothing moved
            juce::RectangleList<int> everyFrame;
            everyFrame.add (root.orbs.getBounds());
            everyFrame.add (root.top.getBounds());
            everyFrame.add (root.getLocalArea (&g, g.getLocalBounds()));
            everyFrame.add (root.macros.getBounds());
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 20; ++i)
            {
                juce::Graphics gg (sw);
                gg.reduceClipRegion (everyFrame);
                root.paintEntireComponent (gg, false);
            }
            std::printf ("paint ms: circles + top bar + grid + macros %.2f\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 20.0);

        }

        // pointing at slices and circles
        auto& orbs = root.orbs;
        auto move = [&] (juce::Point<float> p) { orbs.mouseMove (mouse (orbs, p, p, {})); };
        const SliceRef pointed { 0, 2 };
        move (orbs.dotPosition (pointed));
        CHECK (orbs.hoverRef == pointed && orbs.hoverSlot == 0, "pointing at a dot highlights it");
        CHECK (orbs.sliceInfo (pointed).contains (view.loops[0].name) && orbs.sliceInfo (pointed).contains ("Slice 3"), "and names it");
        CHECK (orbs.tools[ui::Orbs::toolMute].isVisible(), "the loop tools appear");
        snapshot (*editor, "08a_hover_slice");
        click (orbs.tools[ui::Orbs::toolMute]);
        CHECK (view.loops[0].mute, "hover tools: mute");
        click (orbs.tools[ui::Orbs::toolMute]);
        click (orbs.tools[ui::Orbs::toolSolo]);
        CHECK (view.loops[0].solo, "hover tools: solo");
        click (orbs.tools[ui::Orbs::toolSolo]);
        move (orbs.toolArea (0).getCentre().toFloat().translated (0.f, 16.f));
        CHECK (orbs.hoverSlot == 0 && ! orbs.hoverRef.valid(), "tools stay while the pointer is below the circle");
        click (orbs.tools[ui::Orbs::toolDelete]);
        CHECK (view.loadedCount() == 2 && orbs.hoverSlot == -1, "hover tools: delete");
        click (root.undo);
        move (orbs.orbBounds (1).getCentre());
        click (orbs.tools[ui::Orbs::toolReplace]);
        CHECK (root.overlay != nullptr, "hover tools: replace opens the library");
        root.closeOverlay();
        click (orbs.tools[ui::Orbs::toolSettings]);
        CHECK (root.ctx.selectedLoop == 1, "hover tools: settings opens the loop panel");

        // key: naming is free, matching follows the first loop
        click (root.loopPanel.close);
        root.selectLoop (0);
        auto& keys = root.loopPanel;
        keys.setKey (3, true);                                                     // D# Maj
        CHECK (view.loops[0].key == 0 && view.loops[0].keyMajor, "D# major is stored as C minor");
        CHECK (keyName (view.loops[0].key, view.loops[0].keyMajor) == "D# Maj", "and still reads D# Maj");
        root.selectLoop (1);
        keys.setKey (10, false);                                                   // A# Min
        CHECK (view.loops[1].key == 10 && totalSemitones (view, 1) - (float) (view.globalPitch + view.loops[1].pitch) == 2.f,
               "a corrected key moves the loop to match the first");
        {
            SharedProject copy;
            copy.fromValueTree (proc.shared.toValueTree());
            CHECK (copy.snapshot().loops[0].keyMajor && copy.snapshot().loops[1].key == 10, "key is saved");
        }
        snapshot (*editor, "08b_key");
        keys.setKey (-1, false);
        CHECK (view.loops[1].key == -1, "key can be set to unknown");
        click (keys.autoKey);
        CHECK (view.loops[1].key == keys.detectedKey && keys.autoKey.isOn()
                   && keys.keyRoot.label == ui::LoopPanel::rootName (keys.shownRoot()), "auto detects again");
        click (root.loopPanel.close);

        // loop panel and slice editor
        click (root.orbs, root.orbs.orbBounds (0).getCentre().translated (0.f, root.orbs.orbBounds (0).getHeight() * 0.47f));
        CHECK (root.ctx.selectedLoop == 0 && root.loopPanel.isVisible() && root.strip.isVisible(), "clicking a circle opens its panel");
        CHECK (root.orbs.loadedSlots().size() == 1 && ! root.orbs.tools[0].isVisible(), "loop settings show that loop alone");
        auto& panel = root.loopPanel;
        {
            // Play in loop settings: a second click stops the loop instead of starting it again
            juce::AudioBuffer<float> buf (2, 256);
            juce::MidiBuffer midi;
            click (panel.play);
            proc.processBlock (buf, midi);
            root.tick();
            CHECK (proc.engine.player.previewingLoop() == 0 && panel.shownPlaying, "loop Play plays the loop and shows pause");
            click (panel.play);
            proc.processBlock (buf, midi);
            proc.processBlock (buf, midi);
            root.tick();
            CHECK (proc.engine.player.previewingLoop() == -1 && ! panel.shownPlaying, "a second click stops it");
        }        snapshot (*editor, "09_loop_transient");
        click (panel.modes[2]);
        CHECK (panel.pendingCount == 16 && view.loops[0].starts.size() == 8, "pending slicing previews the count");
        snapshot (*editor, "10_loop_fixed");
        click (panel.apply);
        CHECK (view.loops[0].starts.size() == 16, "apply slicing");
        click (panel.modes[3]);
        snapshot (*editor, "11_loop_grid");
        click (panel.mute);
        CHECK (view.loops[0].mute, "mute");
        click (panel.mute);
        click (panel.twice);
        CHECK (std::abs (view.loops[0].tempo - 240.0) < 1.0, "tempo x2");
        click (panel.half);

        auto& strip = root.strip;
        const auto where = juce::Point<float> ((strip.xOf (view.loops[0].starts[3]) + strip.xOf (view.loops[0].starts[4])) * 0.5f, strip.area().getCentreY());
        doubleClick (strip, where);
        CHECK (view.loops[0].starts.size() == 17, "double-click adds a marker");
        doubleClick (strip, where);
        CHECK (view.loops[0].starts.size() == 16, "double-click removes it");
        for (const auto off : { strip.overviewBar().getCentre(), juce::Point<float> (where.x, strip.area().getY() - 12.f),
                                strip.handle (true).getCentre() })
            doubleClick (strip, off);
        CHECK (view.loops[0].starts.size() == 16, "a double-click off the waveform adds no marker");
        {
            click (strip, where);
            CHECK (strip.selected == 3 && strip.startBox.isVisible(), "click selects a slice");
            const int was = view.loops[0].starts[3];
            const double sr = view.loops[0].source->sampleRate;
            strip.startBox.setText (juce::String ((was + 2000) / sr, 4));
            strip.startBox.onReturnKey();
            CHECK (std::abs (view.loops[0].starts[3] - (was + 2000)) <= 3, "typing a start moves the slice");
            snapshot (*editor, "11a_slice_start");
            strip.startBox.setText ("10 ms");
            strip.startBox.onReturnKey();
            CHECK (view.loops[0].starts[3] == view.loops[0].starts[2] + kMinSliceSamples, "a typed start stays after the previous slice");
            strip.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
            CHECK (view.loops[0].starts.size() == 15 && strip.selected == 2, "Delete removes the selected marker");
            click (root.undo);
            click (root.undo);
            click (root.undo);
            CHECK (view.loops[0].starts.size() == 16 && view.loops[0].starts[3] == was, "and it all undoes");
            juce::MouseWheelDetails in {};
            in.deltaY = 0.1f;
            for (int i = 0; i < 6; ++i) strip.mouseWheelMove (mouse (strip, where, where, {}), in);
            CHECK (strip.viewEnd - strip.viewStart < 0.3 && strip.viewStart > 0.0, "the wheel zooms the slice strip around the pointer");
            snapshot (*editor, "11b_strip_zoom");
            strip.setView (0.0, 1.0);
        }
        {
            // a marker dragged moves on release, in one undo step
            const int was = view.loops[0].starts[5];
            const auto at = juce::Point<float> (strip.xOf (was), strip.area().getCentreY());
            drag (strip, at, at.translated ((strip.xOf (view.loops[0].starts[6]) - at.x) * 0.5f, 0.f));
            CHECK (view.loops[0].starts[5] > was && strip.selected == 5, "drag a marker");
            click (root.undo);
            CHECK (view.loops[0].starts[5] == was, "and undo puts it back");
        }
        click (panel.drum);
        CHECK (view.loops[0].drum && panel.drum.isOn(), "Drum switches on at once");
        click (panel.drum);
        CHECK (! view.loops[0].drum, "and off");
        click (panel.wave);
        CHECK (panel.collapsed && panel.getHeight() == 226 && panel.wave.getTooltip() == "Show the slice settings",
               "click the loop's waveform: the slice settings fold away");
        click (panel.wave);
        CHECK (! panel.collapsed && panel.apply.isVisible(), "and open again");
        click (panel.fold);
        CHECK (panel.collapsed && panel.getHeight() == 226 && ! panel.apply.isVisible(), "slice settings fold away");
        click (panel.fold);
        click (root.foldStrip);
        CHECK (! root.loopPanel.isVisible() && root.sequence.isVisible(), "the tab over the strip closes loop settings");
        click (root.orbs, root.orbs.orbBounds (0).getCentre().translated (0.f, root.orbs.orbBounds (0).getHeight() * 0.47f));
        click (panel.close);
        CHECK (! root.loopPanel.isVisible() && root.sequence.isVisible(), "panel closes");

        // keyboard
        click (root.tabs[1]);
        CHECK (root.keyboard.isVisible(), "keyboard tab");
        auto& kb = root.keyboard;
        const int c3 = kRootNote;                         // the first key of the default map: C0 now
        CHECK (kb.firstKey == 0 && view.keyMap[0].valid(), "keyboard opens on C0, where the slices start");
        drop (kb, ui::sliceDrag ({ 1, 2 }), kb.keyBounds (c3 + 13).getCentre().toInt());
        CHECK (view.keyMap[(size_t) (c3 + 13)] == (SliceRef { 1, 2 }), "drop a slice on a key");
        click (kb, kb.keyBounds (c3 + 40).getCentre(), ModifierKeys::rightButtonModifier);
        CHECK (! view.keyMap[(size_t) (c3 + 40)].valid(), "right-click clears a key");
        kb.mouseMove (mouse (kb, kb.keyBounds (c3 + 13).getCentre(), kb.keyBounds (c3 + 13).getCentre(), {}));
        CHECK (kb.focusKey() == c3 + 13, "keyboard: pointing at a key shows its slice");
        snapshot (*editor, "12_keyboard");
        kb.mouseExit (mouse (kb, { -5.f, -5.f }, { -5.f, -5.f }, {}));
        click (kb, kb.keyBounds (c3 + 2).getCentre());
        CHECK (kb.focusKey() == c3 + 2, "keyboard: the last key played stays shown");

        click (kb.higher);
        CHECK (kb.firstKey == c3 + 12, "keyboard: an octave up");
        click (kb, { kb.bar().getX() + 2.f, kb.bar().getCentreY() });
        CHECK (kb.firstKey == 0, "keyboard: the bar jumps to the lowest octaves");
        kb.setFirstKey (48);
        juce::MouseWheelDetails notch {};
        notch.deltaY = 0.1f;
        for (int i = 0; i < 12; ++i)
            kb.mouseWheelMove (mouse (kb, kb.keys().getCentre(), kb.keys().getCentre(), {}), notch);
        CHECK (kb.firstKey == KeyboardViewMaxFirst && ! kb.keyBounds (127).isEmpty(), "keyboard: the wheel reaches G10");
        snapshot (*editor, "12a_keyboard_top");
        click (kb, kb.keyBounds (127).getCentre());
        CHECK (kb.focusKey() == 127, "keyboard: the highest MIDI note plays");
        kb.setFirstKey (c3);

        // effects
        click (root.tabs[2]);
        CHECK (root.effects.isVisible(), "effects tab");
        auto& fx = root.effects;
        {
            auto& empty = *fx.slots[3];
            CHECK (view.chains[2].slots[3].type == FxType::None && ! empty.picks[0].isVisible(), "an empty slot");
            click (empty, { 139.f, 150.f });
            CHECK (empty.picking && empty.picks[0].isVisible(), "+ Add effect opens the picker");
            snapshot (*editor, "13a_effects_picker");
            click (empty.picks[(size_t) FxType::Glitch - 1]);
            CHECK (view.chains[2].slots[3].type == FxType::Glitch && ! empty.picking && empty.type.isVisible(), "the picker adds the effect");
            empty.chooseType (FxType::None);
            CHECK (view.chains[2].slots[3].type == FxType::None, "remove an effect");

            // every mode of every effect, from every other mode (1.4.0 crashed going to a Conv reverb,
            // whose first knob is unused)
            bool allModes = true;
            for (int t = 1; t < kFxTypes; ++t)
            {
                empty.chooseType ((FxType) t);
                for (int from = 0; from < fxModeCount ((FxType) t); ++from)
                    for (int to = 0; to < fxModeCount ((FxType) t); ++to)
                    {
                        empty.chooseMode (from);
                        empty.chooseMode (to);
                        allModes = allModes && view.chains[2].slots[3].type == (FxType) t && view.chains[2].slots[3].mode == to;
                    }
            }
            CHECK (allModes, "every effect switches between all its modes");
            empty.chooseType (FxType::Reverb);
            empty.chooseMode (3);   // Conv Room
            const float convMix = view.chains[2].slots[3].p[7];
            root.ctx.edit ([] (cs::Project& p) { p.chains[2].slots[3].p[7] = 0.123f; });
            empty.chooseMode (8);   // Conv Cathedral: the same knobs, kept
            CHECK (view.chains[2].slots[3].mode == 8 && std::abs (view.chains[2].slots[3].p[7] - 0.123f) < 1e-6f, "Conv to Conv keeps the knobs");
            empty.chooseMode (0);   // Hall: other knobs, back to defaults
            CHECK (view.chains[2].slots[3].mode == 0 && std::abs (view.chains[2].slots[3].p[7] - convMix) < 1e-6f, "Conv to Hall resets the knobs");
            empty.chooseType (FxType::None);
        }
        fx.slots[0]->chooseType (FxType::Dynamics);
        fx.slots[1]->chooseType (FxType::Filter);
        fx.slots[2]->chooseType (FxType::Shaper);
        CHECK (view.chains[2].slots[0].type == FxType::Dynamics && view.chains[2].slots[2].type == FxType::Shaper, "choose effects");
        fx.slots[0]->chooseMode (3);
        CHECK (view.chains[2].slots[0].mode == 3 && juce::String (fx.slots[0]->knobs[0].name) == "Depth", "OTT mode swaps the knobs");
        fx.move (0, 1);
        CHECK (view.chains[2].slots[0].type == FxType::Filter && view.chains[2].slots[1].type == FxType::Dynamics, "reorder slots");
        fx.slots[2]->chooseMode (fxModeCount (FxType::Shaper) - 1);
        auto& curve = fx.slots[2]->curve;
        const auto points = view.chains[2].slots[2].points.size();
        click (curve, curve.toScreen ({ 0.5f, 0.2f }));
        CHECK (view.chains[2].slots[2].points.size() == points + 1, "draw a shaper point");
        click (curve, curve.toScreen ({ 0.75f, 0.9f }));
        snapshot (*editor, "13_effects_master");
        doubleClick (curve, curve.toScreen ({ 0.5f, 0.2f }));
        CHECK (view.chains[2].slots[2].points.size() == points + 1, "remove a shaper point");
        click (fx.tabs[0]);
        CHECK (fx.chain == 0 && view.chains[0].slots[0].type == FxType::Delay, "bus 1 holds the delay");
        snapshot (*editor, "14_effects_bus1");

        // resizing scales the whole interface
        editor->setSize (ui::kWidth * 3 / 4, ui::kHeight * 3 / 4);
        click (root.tabs[0]);
        snapshot (*editor, "15_scaled_75");
        editor->setSize (ui::kWidth, ui::kHeight);

        click (root.clear);
        CHECK (view.loadedCount() == 0 && root.orbs.choose.isVisible(), "clear all");
        click (root.undo);
        CHECK (view.loadedCount() == 3, "clear all can be undone");

        editor.reset();
        std::unique_ptr<juce::AudioProcessorEditor> again (proc.createEditor());
        CHECK (again != nullptr, "editor reopens");
    }

    // The state of the design file's main frame, to lay the two side by side: one loop "Complex"
    // of 219 slices at 130 BPM in E minor, playing at 128 BPM, two bars of 1/16, slice 122 selected
    // with bus 1, gate 78 % and short fades, the pointer on the circle.
    {
        const auto complex = temp.getChildFile ("Complex.wav");
        {
            // 219 hits that ring on until the next one, so every slice fills its cell like a real loop
            constexpr int hits = 219;
            const int len = (int) (8 * 240.0 / 130.0 * kSr), spacing = len / hits;
            juce::AudioBuffer<float> audio (2, len);
            juce::Random rng (11);
            for (int i = 0; i < len; ++i)
            {
                const int h = i / spacing, at = i % spacing;
                const double env = 0.12 + 0.88 * std::exp (-at / (0.02 * kSr));
                const double f = 90.0 * (1.0 + (h * 7) % 13);
                const float v = (float) (env * (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * f * at / kSr)
                                                + 0.35 * (rng.nextFloat() * 2.f - 1.f)));
                audio.setSample (0, i, v);
                audio.setSample (1, i, v);
            }
            writeWav (complex, audio, kSr);
        }
        ChopShopProcessor proc (temp.getChildFile ("settings2"));
        proc.setPlayConfigDetails (0, 2, kSr, 256);
        proc.prepareToPlay (kSr, 256);
        std::unique_ptr<ChopShopEditor> editor (dynamic_cast<ChopShopEditor*> (proc.createEditor()));
        CHECK (editor != nullptr, "editor for the design's state");
        if (editor != nullptr)
        {
            auto& root = *editor->root;
            proc.loadLoop (complex);
            root.ctx.sync();
            const auto found = (int) root.ctx.view.loops[0].starts.size();
            std::printf ("design state: %d slices\n", found);
            CHECK (found > 150, "the design's loop is sliced finely");

            root.ctx.edit ([] (cs::Project& p)
            {
                auto& l = p.loops[0];
                l.tempo = 130.0;
                l.key = 4;   // E minor
                l.keyMajor = false;
                auto& pat = p.pattern;
                pat = {};
                pat.bars = 2;
                pat.division = 16;
                const int slice[] { 59, 92, 29, 143, 187, 206, 122, 13, 59, 92, 29, 143, 187, 206 };
                const int length[] { 2, 2, 4, 2, 2, 2, 4, 2, 2, 2, 2, 2, 2, 2 };
                int step = 0;
                for (size_t i = 0; i < std::size (slice); ++i)
                {
                    cs::Cell c;
                    c.start = step;
                    c.length = length[i];
                    step += length[i];
                    const cs::SliceRef ref { 0, juce::jmin (slice[i], (int) l.starts.size()) - 1 };
                    const auto it = std::find (pat.pids.begin(), pat.pids.end(), ref);
                    c.pid = (int) (it - pat.pids.begin());
                    if (it == pat.pids.end()) pat.pids.push_back (ref);
                    pat.cells.push_back (c);
                }
                pat.cells[0].bus1 = true;
                pat.cells[4].bus2 = true;
                pat.cells[9].repeats = 2;
                auto& chosen = pat.cells[6];
                chosen.bus1 = true;
                chosen.gate = 0.78f;
                chosen.fadeIn = chosen.fadeOut = 0.1f;
            });
            CHECK (root.ctx.view.pattern.cells.size() == 14 && root.ctx.view.pattern.totalSteps() == 32, "the design's pattern");

            root.ctx.setParam (ids::gate, 0.75f);
            root.ctx.setParam (ids::nudge, 0.12f);
            root.ctx.setParam (ids::chance, 1.f);
            root.ctx.setParam (ids::tight, 0.5f);
            root.ctx.setParam (ids::rndPitch, 0.f);
            root.ctx.setParam (ids::gain, (-1.f + 48.f) / 60.f);    // -1.0 dB
            root.ctx.setParam (ids::bpm, (128.f - 40.f) / 200.f);   // 128 BPM
            root.ctx.setParam (ids::play, 1.f);
            root.ctx.selectedCell = 6;
            root.ctx.sync();

            // half a step in, while the first slice still sounds (the design's playhead is one step further)
            juce::AudioBuffer<float> buffer (2, 256);
            juce::MidiBuffer midi;
            for (int i = 0; i < 12; ++i)
            {
                buffer.clear();
                proc.processBlock (buffer, midi);
            }
            CHECK (proc.isRunning(), "the design's state plays");
            root.tick();
            root.orbs.mouseMove (mouse (root.orbs, { 350.f, 30.f }, { 350.f, 30.f }, {}));
            snapshot (*editor, "16_design_state");

            // every theme on six screens, half size, in one sheet; and the main screen at full size
            int number = 0;
            for (const auto& theme : ui::themes())
            {
                editor->setTheme (theme.name);
                const auto file = "17_theme_" + juce::String (number++).paddedLeft ('0', 2) + "_" + theme.name.toLowerCase().replaceCharacter (' ', '_');
                juce::Image sheet (juce::Image::RGB, 1280, 1140, true);
                {
                    juce::Graphics g (sheet);
                    int shotIndex = 0;
                    auto put = [&]
                    {
                        const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
                        if (shotIndex == 0) writeImage (image, file);
                        g.drawImage (image, juce::Rectangle<float> ((float) (shotIndex % 2) * 640.f, (float) (shotIndex / 2) * 380.f, 640.f, 380.f));
                        ++shotIndex;
                    };
                    root.setTab (ui::Tab::sequence);
                    root.ctx.selectedCell = 6;
                    root.refresh();
                    root.orbs.mouseMove (mouse (root.orbs, { 350.f, 30.f }, { 350.f, 30.f }, {}));
                    put();
                    root.selectLoop (0);
                    put();
                    root.setTab (ui::Tab::keyboard);
                    put();
                    root.setTab (ui::Tab::effects);
                    put();
                    root.setTab (ui::Tab::sequence);
                    root.openPresets();
                    put();
                    root.openSettings();
                    put();
                    root.closeOverlay();
                }
                writeImage (sheet, file + "_sheet");

                // the colours text sits on: readable in every theme
                const auto& c = ui::activeTheme;
                const double ratios[] { contrast (c.text, c.space), contrast (c.soft, c.panel), contrast (c.dim, c.lower),
                                        contrast (c.accent, c.panel), contrast (c.warn, c.lane), contrast (c.sliceA, c.lane),
                                        contrast (c.sliceB, c.lane), contrast (c.sliceC, c.lane) };
                std::printf ("theme %-13s text %.1f  soft %.1f  dim %.1f  accent %.1f  warn %.1f  slices %.1f %.1f %.1f\n",
                             theme.name.toRawUTF8(), ratios[0], ratios[1], ratios[2], ratios[3], ratios[4], ratios[5], ratios[6], ratios[7]);
                CHECK (ratios[0] >= 7.0 && ratios[1] >= 4.5 && ratios[2] >= 3.5 && ratios[3] >= 3.0 && ratios[4] >= 3.0
                           && std::min ({ ratios[5], ratios[6], ratios[7] }) >= 1.8,
                       ("theme " + theme.name + ": text, labels, accent and slices stand out").toRawUTF8());

                // the backdrop: dots on the halftone themes, stars on the others; the stage's text readable over them
                const bool dotted = ! c.dots.empty();
                if (dotted)
                {
                    double worstText = 99.0, worstDim = 99.0;
                    for (auto d : c.dots)
                    {
                        const auto under = c.space.interpolatedWith (d, c.dotAlpha);
                        worstText = std::min (worstText, contrast (c.text, under));
                        worstDim = std::min (worstDim, contrast (c.dim, under));
                    }
                    std::printf ("      over the dots: text %.1f  dim %.1f\n", worstText, worstDim);
                    CHECK (worstText >= 4.5 && worstDim >= 3.0, ("theme " + theme.name + ": text stays readable over the dots").toRawUTF8());
                }
                auto& back = root.backdrop;
                const juce::Rectangle<int> stage (260, 120, 1000, 380);
                root.selectLoop (-1);
                const auto plain = paintBackdrop (back);
                const double share = offShare (plain, stage, c.space);
                CHECK (dotted ? share >= 0.02 : share < 0.005, ("theme " + theme.name + ": dots on the stage only when the theme has them").toRawUTF8());
                CHECK (plain.getPixelAt (5, ui::kPanelTop + 5) == c.lower, ("theme " + theme.name + ": no dots on the lower panel").toRawUTF8());
                root.selectLoop (0);
                CHECK (back.panelTop == ui::kTallPanelTop && paintBackdrop (back).getPixelAt (5, ui::kTallPanelTop + 5) == c.lower,
                       ("theme " + theme.name + ": none either with the loop settings open").toRawUTF8());
                root.selectLoop (-1);
                const int b0 = back.halftoneBuilds;
                paintBackdrop (back, 2.f);
                const int b1 = back.halftoneBuilds;
                paintBackdrop (back, 2.f);
                const int b2 = back.halftoneBuilds;
                paintBackdrop (back, 1.f);
                const int b3 = back.halftoneBuilds;
                CHECK (dotted ? (b1 == b0 + 1 && b2 == b1 && b3 == b2 + 1) : b3 == b0,
                       ("theme " + theme.name + ": the dot field is drawn again only for a new size").toRawUTF8());
            }
            editor->setTheme ("Original");
            CHECK (offShare (paintBackdrop (root.backdrop), { 260, 120, 1000, 380 }, ui::col::space) < 0.005,
                   "back to the original: stars, no dots left over");
        }
    }

    // 1.7.1: Departure Mono is wider than Inter; no label of ours may be cut short or run out of its box,
    // apart from names the user gives (loops, files, folders), which are shortened on purpose
    {
        juce::StringArray cut;
        for (const auto& s : ui::overflowed)
            cut.add (s);
        for (const auto& s : cut) std::printf ("  does not fit: \"%s\"\n", s.toRawUTF8());
        CHECK (cut.isEmpty(), "every label fits its box");
    }

    temp.deleteRecursively();
    return testResult();
}
