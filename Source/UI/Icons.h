#pragma once

// Icons are SVG files in Resources/icons, exported from the design file and built into the binary
// (ChopShopIcons). Each file is read once into its outlines and strokes; ui::drawIcon draws them in
// one colour, so the colours inside the files don't matter. To change an icon, replace its file.
//
// Supported in the files: <path d>, <rect x y width height rx>, <circle cx cy r>, with fill and
// stroke (none or any colour), stroke-width, stroke-linecap and stroke-linejoin, on the element or
// on the <svg> root. The box is the root's width and height.
#include <ChopShopIcons.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <vector>

namespace ui::icons
{
struct Icon { const char* file; };   // file name in Resources/icons

struct Shape
{
    juce::Path path;
    bool fill = false;
    float stroke = 0.f;              // width in screen pixels; 0 = no stroke
    juce::PathStrokeType::JointStyle joint = juce::PathStrokeType::mitered;
    juce::PathStrokeType::EndCapStyle cap = juce::PathStrokeType::butt;
};

struct Loaded
{
    float w = 16.f, h = 16.f;
    std::vector<Shape> shapes;
};

namespace detail
{
inline juce::String svgText (const char* file)
{
    for (int i = 0; i < ChopShopIcons::namedResourceListSize; ++i)
        if (juce::String (ChopShopIcons::getNamedResourceOriginalFilename (ChopShopIcons::namedResourceList[i])) == file)
        {
            int size = 0;
            if (const char* data = ChopShopIcons::getNamedResource (ChopShopIcons::namedResourceList[i], size))
                return juce::String::fromUTF8 (data, size);
        }
    jassertfalse;   // no such file in Resources/icons
    return {};
}

inline bool painted (const juce::String& v) { return v.isNotEmpty() && v != "none"; }

inline Loaded parse (const juce::String& text)
{
    Loaded out;
    const auto root = juce::XmlDocument::parse (text);
    if (root == nullptr || ! root->hasTagName ("svg")) { jassertfalse; return out; }

    out.w = (float) root->getDoubleAttribute ("width", 16.0);
    out.h = (float) root->getDoubleAttribute ("height", 16.0);

    auto attr = [&root] (const juce::XmlElement& e, const char* name)
    {
        return e.hasAttribute (name) ? e.getStringAttribute (name) : root->getStringAttribute (name);
    };

    for (auto* e : root->getChildIterator())
    {
        Shape s;
        if (e->hasTagName ("path"))
        {
            s.path = juce::Drawable::parseSVGPath (e->getStringAttribute ("d"));
        }
        else if (e->hasTagName ("rect"))
        {
            const juce::Rectangle<float> r ((float) e->getDoubleAttribute ("x"), (float) e->getDoubleAttribute ("y"),
                                            (float) e->getDoubleAttribute ("width"), (float) e->getDoubleAttribute ("height"));
            const float rx = (float) e->getDoubleAttribute ("rx");
            if (rx > 0.f) s.path.addRoundedRectangle (r, juce::jmin (rx, r.getWidth() * 0.5f, r.getHeight() * 0.5f));
            else          s.path.addRectangle (r);
        }
        else if (e->hasTagName ("circle"))
        {
            const float cx = (float) e->getDoubleAttribute ("cx"), cy = (float) e->getDoubleAttribute ("cy"),
                        r = (float) e->getDoubleAttribute ("r");
            s.path.addEllipse (cx - r, cy - r, 2.f * r, 2.f * r);
        }
        else continue;

        s.fill = painted (attr (*e, "fill"));
        if (painted (attr (*e, "stroke")))
        {
            const auto w = attr (*e, "stroke-width");
            s.stroke = w.isNotEmpty() ? w.getFloatValue() : 1.f;
        }
        const auto cap = attr (*e, "stroke-linecap"), join = attr (*e, "stroke-linejoin");
        s.cap   = cap == "round" ? juce::PathStrokeType::rounded : cap == "square" ? juce::PathStrokeType::square : juce::PathStrokeType::butt;
        s.joint = join == "round" ? juce::PathStrokeType::curved : join == "bevel" ? juce::PathStrokeType::beveled : juce::PathStrokeType::mitered;
        if (s.fill || s.stroke > 0.f) out.shapes.push_back (std::move (s));
    }
    return out;
}
}

// The parsed icon; read on first use (message thread only).
inline const Loaded& load (const Icon& icon)
{
    // made first, so JUCE's Path counter outlives the cache and a Debug build reports no false leak
    static const juce::Path first;
    static std::map<juce::String, Loaded> cache;
    auto it = cache.find (icon.file);
    if (it == cache.end()) it = cache.emplace (icon.file, detail::parse (detail::svgText (icon.file))).first;
    return it->second;
}

// top bar
inline constexpr Icon drag        { "drag.svg" };          // "Drag Audio to DAW"
inline constexpr Icon chevronDown { "chevronDown.svg" };   // dropdowns
inline constexpr Icon chevronUp   { "chevronUp.svg" };     // collapse
inline constexpr Icon refresh     { "refresh.svg" };       // the button next to Drag Audio
inline constexpr Icon music       { "music.svg" };         // Sound Lib
inline constexpr Icon sparkle     { "sparkle.svg" };       // Randomize
inline constexpr Icon shuffle     { "shuffle.svg" };       // Samples, Slices, cell shuffle
inline constexpr Icon pitch       { "pitch.svg" };         // Pitch dial
inline constexpr Icon out         { "out.svg" };           // Out dial
inline constexpr Icon play        { "play.svg" };          // play a loop or a sound
inline constexpr Icon pause       { "pause.svg" };         // transport while playing
inline constexpr Icon pauseLine   { "pauseLine.svg" };     // stop a preview
// stage and macros
inline constexpr Icon swap        { "swap.svg" };          // replace a loop
inline constexpr Icon trash       { "trash.svg" };         // delete
inline constexpr Icon trashPlain  { "trashPlain.svg" };    // delete, in loop settings
inline constexpr Icon sliders     { "sliders.svg" };       // loop settings, grid settings
inline constexpr Icon close       { "close.svg" };         // close a panel or popover
inline constexpr Icon gate        { "gate.svg" };
inline constexpr Icon nudge       { "nudge.svg" };
inline constexpr Icon chance      { "chance.svg" };
inline constexpr Icon tight       { "tight.svg" };
inline constexpr Icon rndPitch    { "rndPitch.svg" };
inline constexpr Icon dots        { "dots.svg" };          // macro options
inline constexpr Icon corner      { "corner.svg" };        // top-left corner of the stage frame
// sequence, footer, keyboard
inline constexpr Icon lock        { "lock.svg" };
inline constexpr Icon copy        { "copy.svg" };
inline constexpr Icon undo        { "undo.svg" };
inline constexpr Icon redo        { "redo.svg" };
inline constexpr Icon logo        { "logo.svg" };          // the CC mark in the footer
inline constexpr Icon dice        { "dice.svg" };          // randomize keys
inline constexpr Icon fadeIn      { "fadeIn.svg" };
inline constexpr Icon fadeOut     { "fadeOut.svg" };
// slice modes
inline constexpr Icon modeTransient { "modeTransient.svg" };
inline constexpr Icon modeRms       { "modeRms.svg" };
inline constexpr Icon modeFixed     { "modeFixed.svg" };
inline constexpr Icon modeGrid      { "modeGrid.svg" };
inline constexpr Icon modeOneShot   { "modeOneShot.svg" };
// library
inline constexpr Icon search      { "search.svg" };
inline constexpr Icon folder      { "folder.svg" };
inline constexpr Icon allSounds   { "allSounds.svg" };
// every icon, for the contact sheet in the UI test
inline constexpr const Icon* all[] {
    &drag, &chevronDown, &chevronUp, &refresh, &music, &sparkle, &shuffle, &pitch, &out, &play, &pause, &pauseLine,
    &swap, &trash, &trashPlain, &sliders, &close, &gate, &nudge, &chance, &tight, &rndPitch, &dots, &corner,
    &lock, &copy, &undo, &redo, &logo, &dice, &fadeIn, &fadeOut,
    &modeTransient, &modeRms, &modeFixed, &modeGrid, &modeOneShot, &search, &folder, &allSounds };
}
