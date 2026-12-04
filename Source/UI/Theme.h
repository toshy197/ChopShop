#pragma once

// Colours, fonts, icons and the small widgets every view uses. Colours and sizes follow the
// design file, design/screens/main-screen.pdf.
#include "../PluginProcessor.h"
#include "Icons.h"
#include <ChopShopFonts.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

namespace ui
{
constexpr int kWidth = 1280, kHeight = 760;
constexpr int kStageTop = 100;                 // the circles start below the top bar
constexpr int kPanelTop = 520;                 // the lower panel on every tab
constexpr int kTallPanelTop = 580;             // ... in loop settings: the slice strip
constexpr int kBarTop = 716;                   // the footer

// Every colour the interface draws with. Theme {} is the design file's ("Original"); the others are
// made from a few colours of a palette each (makeTheme). Since 1.7 the default is Fuji morning. One
// theme is active at a time, for every window of the plugin; `col::` names its colours, so a switch
// shows at the next repaint.
struct Theme
{
    juce::String name { "Original" };   // "Default" until 1.6
    bool light = false;                   // dark text on a light background
    std::vector<juce::Colour> swatch { juce::Colour (0xff17162a), juce::Colour (0xff5a68ff), juce::Colour (0xffa6a9ff),
                                       juce::Colour (0xff5fe0ff), juce::Colour (0xffff56e8) };   // shown in Settings

    juce::Colour space   { 0xff0a0612 };   // background
    juce::Colour panel   { 0xff17162a };   // buttons, boxes, popovers
    juce::Colour raised  { 0xff23213a };
    juce::Colour line    { 0xff3f3c66 };   // borders
    juce::Colour accent  { 0xffa6a9ff };
    juce::Colour text    { 0xffe9e9f7 };
    juce::Colour soft    { 0xffb4b1ce };   // text on buttons and values
    juce::Colour dim     { 0xff8582a8 };   // labels
    juce::Colour faint   { 0xff605d80 };
    juce::Colour warn    { 0xffff6fb5 };   // locked cells, the strip's range
    juce::Colour lower   { 0xff111021 };   // lower panel
    juce::Colour footer  { 0xff0d0c1c };
    juce::Colour lane    { 0xff0d0b1a };   // sequence lane
    juce::Colour step    { 0xff252238 };   // lane step lines
    juce::Colour beat    { 0xff403c62 };   // lane beat lines
    juce::Colour label   { 0xff676383 };   // lane bar.beat numbers
    juce::Colour tag     { 0xffd4d0ef };
    juce::Colour chosen  { 0xff282344 };   // selected cell
    juce::Colour on      { 0xff34305a };   // a button that is on
    juce::Colour bar     { 0xff1e1b33 };   // the selected cell's bar
    juce::Colour barEdge { 0xff4d476f };
    juce::Colour ring    { 0xff7773a5 };   // Pitch and Out dials
    juce::Colour dot     { 0xff8c85b5 };   // every slice in a circle
    juce::Colour play    { 0xff2a2753 };   // the transport button
    juce::Colour track   { 0xff242039 };   // view bars
    juce::Colour thumb   { 0xff67628e };

    juce::Colour edge     { 0xff4a466d };   // popover and loop panel border
    juce::Colour divider  { 0xff333155 };   // lines inside popovers
    juce::Colour well     { 0xff1b1930 };   // small knob discs, the <> tab
    juce::Colour knobEdge { 0xff57537f };
    juce::Colour grid     { 0xff2b2946 };   // the shaper's grid, slice lines in the strip
    juce::Colour frame    { 0xff3a3760 };   // effect slots, the library's search box
    juce::Colour field    { 0xff221f3a };   // an effect slot's type box
    juce::Colour inset    { 0xff14132a };   // the library's search box
    juce::Colour picked   { 0xff1f1d33 };   // the library's selected row
    juce::Colour grip     { 0xff3a1f3f };   // the strip's range handles
    juce::Colour keyEdge  { 0xff343155 };   // keyboard tab: key borders
    juce::Colour empty    { 0xff1e1c30 };   // ... a key without a slice
    juce::Colour keyTrack { 0xff423f6b };
    juce::Colour scaleIn  { 0xff7370de };   // scale panel: a black key in the scale
    juce::Colour scaleOut { 0xff1b182e };   // ... out of it
    juce::Colour whiteOut { 0xff403b5b };   // ... a white key out of it
    juce::Colour scaleInk { 0xff2a2850 };   // ... note names on keys in the scale
    juce::Colour orbA { 0xff2a2447 }, orbB { 0xff211a3d }, orbC { 0xff1b1236 }, orbRim { 0xff32204f };   // a circle, centre to rim
    juce::Colour orbEdge  { 0xff7770b0 };
    juce::Colour sliceA { 0xff5fe0ff }, sliceB { 0xff5a68ff }, sliceC { 0xffff56e8 };   // along a loop
    juce::Colour lit { 0xff5fe0ff };   // the sounding slice and the playhead's glow
    std::array<juce::Colour, 5> marks { juce::Colour (0xffa6a9ff), juce::Colour (0xff5fe0ff), juce::Colour (0xff9d7bff),
                                        juce::Colour (0xffff6fb5), juce::Colour (0xff6a84ff) };   // preset list: one per slice
    juce::Colour hot   { 0xffffffff };   // strongest text: on a lit button, a held slider, the slice under the pointer
    juce::Colour glow  { 0xffffffff };   // the halo round slices in use
    juce::Colour shade { 0xff000000 };   // laid over: gated audio, the page behind the library
    juce::Colour rim   { 0xff08070f };   // round waveforms
    juce::Colour star  { 0xff8582a8 };

    // A still halftone field on the stage in place of the stars (1.6): dots in these colours, drawn
    // with this opacity. No colours: the stars.
    std::vector<juce::Colour> dots;
    float dotAlpha = 0.f;
};

// A theme from a palette: B the background, L the borders (a darker colour of the palette on a dark
// theme, a middle one on a light theme), X the text, A the accent, W the warning, and the three slice
// colours. Everything else is mixed from those in the proportions the default theme has.
inline Theme makeTheme (const char* name, bool light, std::initializer_list<juce::uint32> palette,
                        juce::uint32 b, juce::uint32 l, juce::uint32 x, juce::uint32 a, juce::uint32 w,
                        juce::uint32 s1, juce::uint32 s2, juce::uint32 s3)
{
    const juce::Colour B (b), L (l), X (x), A (a), W (w);
    auto bl = [&] (float t) { return B.interpolatedWith (L, t); };                // background to border
    auto lx = [&] (float t) { return L.interpolatedWith (X, light ? juce::jmin (1.f, t * 1.3f + 0.04f) : t); };   // border to text
    auto tinted = [&] (float t, float toAccent) { return B.interpolatedWith (L.interpolatedWith (A, toAccent), t); };

    Theme th;
    th.name = name;
    th.light = light;
    th.swatch.clear();
    for (auto c : palette) th.swatch.push_back (juce::Colour (c));

    th.space = B;            th.lower = bl (0.17f);   th.footer = bl (0.10f);  th.lane = bl (0.09f);
    th.panel = bl (0.28f);   th.raised = bl (0.48f);  th.line = L;             th.beat = L;
    th.step = bl (0.49f);    th.track = bl (0.48f);   th.bar = bl (0.39f);
    th.chosen = tinted (0.57f, 0.12f);   th.on = tinted (0.80f, 0.15f);   th.play = tinted (0.70f, 0.35f);
    th.accent = A;           th.warn = W;             th.text = X;
    th.soft = lx (0.70f);    th.dim = lx (0.42f);     th.faint = lx (0.19f);   th.label = lx (0.22f);
    th.tag = lx (0.88f);     th.ring = lx (0.35f);    th.dot = lx (0.47f);     th.thumb = lx (0.25f);
    th.barEdge = lx (0.08f);

    th.edge = lx (0.06f);    th.divider = bl (0.78f); th.well = bl (0.35f);    th.knobEdge = lx (0.10f);
    th.grid = bl (0.63f);    th.frame = bl (0.90f);   th.field = bl (0.47f);   th.inset = bl (0.24f);
    th.picked = bl (0.40f);  th.grip = B.interpolatedWith (W, 0.22f);
    th.keyEdge = bl (0.80f); th.empty = bl (0.38f);   th.keyTrack = lx (0.02f);
    th.scaleIn = A.interpolatedWith (B, 0.25f);       th.scaleOut = bl (0.33f); th.whiteOut = bl (0.95f);
    th.scaleInk = light ? B : bl (0.60f);
    th.orbA = bl (0.62f);    th.orbB = bl (0.45f);    th.orbC = bl (0.33f);    th.orbRim = B.interpolatedWith (A, 0.25f);
    th.orbEdge = lx (0.35f);
    th.sliceA = juce::Colour (s1); th.sliceB = juce::Colour (s2); th.sliceC = juce::Colour (s3);
    th.lit = light ? A : th.sliceA;   // the first slice colour is too pale on a light theme
    th.marks = { A, th.sliceA, th.sliceB.interpolatedWith (th.sliceC, 0.5f), W, th.sliceB };
    th.hot = light ? X.interpolatedWith (juce::Colours::black, 0.4f) : juce::Colours::white;
    th.glow = juce::Colours::white;
    th.shade = light ? B : juce::Colours::black;
    th.rim = light ? lx (0.30f) : B.interpolatedWith (juce::Colours::black, 0.3f);
    th.star = light ? bl (0.60f) : th.dim;
    return th;
}

// A theme that draws the halftone field, in these colours at this opacity.
inline Theme withDots (Theme t, std::initializer_list<juce::uint32> dots, float alpha)
{
    for (auto c : dots) t.dots.push_back (juce::Colour (c));
    t.dotAlpha = alpha;
    return t;
}

// The design's own first, then the owner's palettes, in the order they were sent. Colours not in a
// palette (text white, warnings, lighter slice colours) are marked "picked" in docs/decisions.md.
inline const std::vector<Theme>& themes()
{
    static const std::vector<Theme> all {
        Theme {},
        makeTheme ("Akane", false, { 0xffdcd7d8, 0xfff44f62, 0xff382442, 0xff111327 },
                   0xff111327, 0xff4c3954, 0xffe7e3e4, 0xfff44f62, 0xfff6a04d, 0xffe3aeb5, 0xfff44f62, 0xff9c5b9e),
        makeTheme ("Koke", false, { 0xffdde2b7, 0xffaab771, 0xff637549, 0xff283c32 },
                   0xff141e19, 0xff42563c, 0xffe4e8c8, 0xffaab771, 0xffe39a5b, 0xffdde2b7, 0xffaab771, 0xff7a8d58),
        makeTheme ("Ruri", false, { 0xff19213d, 0xff3e60bc, 0xff87aede, 0xffe4e8e4 },
                   0xff101528, 0xff283a70, 0xffe4e8e4, 0xff87aede, 0xfff2a65a, 0xffe4e8e4, 0xff87aede, 0xff5073c8),
        makeTheme ("Kyoto dusk", false, { 0xff0a1633, 0xff1e3d6e, 0xff8294a8, 0xffebae7e, 0xffe66c27 },
                   0xff0a1633, 0xff1e3d6e, 0xfff3e9df, 0xffe66c27, 0xfff2617a, 0xff8294a8, 0xffebae7e, 0xffe66c27),
        makeTheme ("Moss light", true, { 0xffdfe3d3, 0xffa6b79c, 0xff5d765d, 0xff223225, 0xff090d0a },
                   0xffdfe3d3, 0xffa6b79c, 0xff223225, 0xff5d765d, 0xffb5543c, 0xff8fa587, 0xff5d765d, 0xff223225),
        makeTheme ("Aurora field", false, { 0xff8aaedb, 0xff9bc79f, 0xff487f48, 0xff0f271a, 0xff050807 },
                   0xff050807, 0xff204128, 0xffe3eee6, 0xff9bc79f, 0xffe58fb0, 0xff8aaedb, 0xff9bc79f, 0xff5c9a5c),
        makeTheme ("Low tide", false, { 0xffc8d5c7, 0xff86b1ac, 0xff3e767e, 0xff173c4a, 0xff0a1a24 },
                   0xff0a1a24, 0xff25505c, 0xffe4ece3, 0xff86b1ac, 0xffe8a26a, 0xffc8d5c7, 0xff86b1ac, 0xff4f8d95),
        makeTheme ("Fuji morning", true, { 0xfff4eae2, 0xffecc8b8, 0xffc0b7be, 0xff7989a7, 0xff3e5079 },
                   0xfff4eae2, 0xffc0b7be, 0xff2b3855, 0xff5e6e95, 0xffc8654c, 0xffd9a08a, 0xff9a92b0, 0xff3e5079),
        makeTheme ("Plum ember", false, { 0xff2a0e16, 0xff8f302b, 0xffbb866c, 0xff8cbbc4, 0xffd8d3dc },
                   0xff1b090e, 0xff501b1e, 0xffe6e2ea, 0xff8cbbc4, 0xffe8c26a, 0xffa95140, 0xffbb866c, 0xff8cbbc4),
        makeTheme ("Shrine gate", false, { 0xff10121e, 0xff2d1827, 0xff7c2d32, 0xffc57b71, 0xffe2d3ce },
                   0xff10121e, 0xff491f2b, 0xffe9deda, 0xffc57b71, 0xffe8b04a, 0xff924445, 0xffc57b71, 0xffe2d3ce),
        // 1.6: three halftone palettes (they draw the dot field) and one from a photo of blurred leaves
        withDots (makeTheme ("Riso halftone", true, { 0xfff6f1e7, 0xfff1e9da, 0xffffb800, 0xffff4f7b, 0xff3a5bff },
                             0xfff6f1e7, 0xffc9bfae, 0xff1c1b19, 0xff3a5bff, 0xffd93a63, 0xffc99000, 0xffff4f7b, 0xff3a5bff),
                  { 0xff3a5bff, 0xffff4f7b, 0xffffb800 }, 0.35f),
        withDots (makeTheme ("Halftone cyan", true, { 0xffffffff, 0xffeef6ff, 0xffff5cae, 0xff00a3d9, 0xff0b3d91 },
                             0xffffffff, 0xffb9cbe0, 0xff0b3d91, 0xff0088b8, 0xffe0388f, 0xff00a3d9, 0xffff5cae, 0xff0b3d91),
                  { 0xff00a3d9, 0xff3f7fd0, 0xffff5cae }, 0.25f),
        withDots (makeTheme ("Night halftone", false, { 0xffd9fbff, 0xff47c6ff, 0xff1f3fff, 0xff0f1218, 0xff08090c },
                             0xff08090c, 0xff1f2a3d, 0xffd9fbff, 0xff47c6ff, 0xffffb800, 0xffd9fbff, 0xff47c6ff, 0xff1f3fff),
                  { 0xff47c6ff, 0xff1f3fff }, 0.22f),
        makeTheme ("Leaf blur", false, { 0xff2d562f, 0xff4e7b4a, 0xff76984c, 0xffb1bc50, 0xffa4c0cc, 0xffbdd6e6 },
                   0xff0c160d, 0xff2d562f, 0xffecf3ea, 0xffb1bc50, 0xffe8936a, 0xffbdd6e6, 0xffb1bc50, 0xff76984c),
    };
    return all;
}

// The theme of a first start, and of a saved name no theme has: "Default" from 1.4 to 1.6 among them.
constexpr const char* kDefaultTheme = "Fuji morning";

inline Theme activeTheme;   // what col:: reads; change it with setTheme. The editor sets it on opening.

// The product and its version, as Settings shows them; the number is CMake's project version.
inline juce::String versionText() { return "Chopcorn " + juce::String (CHOPSHOP_VERSION); }

// Makes the named theme active (any case); an unknown name gives the default. False if unknown.
inline bool setTheme (const juce::String& name)
{
    for (const auto& t : themes())
        if (t.name.equalsIgnoreCase (name)) { activeTheme = t; return true; }
    for (const auto& t : themes())
        if (t.name == kDefaultTheme) activeTheme = t;
    return false;
}

namespace col
{
inline juce::Colour& space = activeTheme.space;
inline juce::Colour& panel = activeTheme.panel;
inline juce::Colour& raised = activeTheme.raised;
inline juce::Colour& line = activeTheme.line;
inline juce::Colour& accent = activeTheme.accent;
inline juce::Colour& text = activeTheme.text;
inline juce::Colour& soft = activeTheme.soft;
inline juce::Colour& dim = activeTheme.dim;
inline juce::Colour& faint = activeTheme.faint;
inline juce::Colour& warn = activeTheme.warn;
inline juce::Colour& lower = activeTheme.lower;
inline juce::Colour& footer = activeTheme.footer;
inline juce::Colour& lane = activeTheme.lane;
inline juce::Colour& step = activeTheme.step;
inline juce::Colour& beat = activeTheme.beat;
inline juce::Colour& label = activeTheme.label;
inline juce::Colour& tag = activeTheme.tag;
inline juce::Colour& chosen = activeTheme.chosen;
inline juce::Colour& on = activeTheme.on;
inline juce::Colour& bar = activeTheme.bar;
inline juce::Colour& barEdge = activeTheme.barEdge;
inline juce::Colour& ring = activeTheme.ring;
inline juce::Colour& dot = activeTheme.dot;
inline juce::Colour& play = activeTheme.play;
inline juce::Colour& track = activeTheme.track;
inline juce::Colour& thumb = activeTheme.thumb;
inline juce::Colour& edge = activeTheme.edge;
inline juce::Colour& divider = activeTheme.divider;
inline juce::Colour& well = activeTheme.well;
inline juce::Colour& knobEdge = activeTheme.knobEdge;
inline juce::Colour& grid = activeTheme.grid;
inline juce::Colour& frame = activeTheme.frame;
inline juce::Colour& field = activeTheme.field;
inline juce::Colour& inset = activeTheme.inset;
inline juce::Colour& picked = activeTheme.picked;
inline juce::Colour& grip = activeTheme.grip;
inline juce::Colour& keyEdge = activeTheme.keyEdge;
inline juce::Colour& empty = activeTheme.empty;
inline juce::Colour& keyTrack = activeTheme.keyTrack;
inline juce::Colour& scaleIn = activeTheme.scaleIn;
inline juce::Colour& scaleOut = activeTheme.scaleOut;
inline juce::Colour& whiteOut = activeTheme.whiteOut;
inline juce::Colour& scaleInk = activeTheme.scaleInk;
inline juce::Colour& orbEdge = activeTheme.orbEdge;
inline juce::Colour& lit = activeTheme.lit;
inline juce::Colour& hot = activeTheme.hot;
inline juce::Colour& glow = activeTheme.glow;
inline juce::Colour& shade = activeTheme.shade;
inline juce::Colour& rim = activeTheme.rim;
inline juce::Colour& star = activeTheme.star;
}

//==============================================================================
// Three faces, built into the binary, all under the SIL Open Font License (Resources/fonts/OFL*.txt):
// Pixelify Sans for titles from 17 pt, Departure Mono for every other text (the owner's picks in
// 1.7.1: Pixelify's strokes blur below 17 pt, Departure Mono is drawn for small sizes), and Inter for
// tooltips only. Departure Mono has one weight; the weights below choose Pixelify's.
enum class Weight { regular = 0, medium, semibold, bold };
constexpr float kTitlePoints = 17.f;

inline juce::Typeface::Ptr inter (Weight w)
{
    static const juce::Typeface::Ptr faces[] {
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::InterRegular_ttf, ChopShopFonts::InterRegular_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::InterMedium_ttf, ChopShopFonts::InterMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::InterSemiBold_ttf, ChopShopFonts::InterSemiBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::InterBold_ttf, ChopShopFonts::InterBold_ttfSize) };
    return faces[(int) w];
}

inline juce::Typeface::Ptr typeface (Weight w, float points = 0.f)
{
    static const juce::Typeface::Ptr mono =
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::DepartureMonoRegular_otf, ChopShopFonts::DepartureMonoRegular_otfSize);
    static const juce::Typeface::Ptr pixel[] {
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::PixelifySansRegular_ttf, ChopShopFonts::PixelifySansRegular_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::PixelifySansMedium_ttf, ChopShopFonts::PixelifySansMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::PixelifySansSemiBold_ttf, ChopShopFonts::PixelifySansSemiBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChopShopFonts::PixelifySansBold_ttf, ChopShopFonts::PixelifySansBold_ttfSize) };
    return points >= kTitlePoints ? pixel[(int) w] : mono;
}

// Design sizes are point sizes; `tracking` spreads capitals as in the design's small labels.
inline juce::Font pt (float size, Weight w = Weight::regular, float tracking = 0.f)
{
    return juce::Font (juce::FontOptions (typeface (w, size)).withPointHeight (size).withKerningFactor (tracking));
}

// The CHOPCORN wordmark in square pixels, 5 x 7 a letter. Pixelify's capital C has only a notch for
// an opening, and in spaced capitals the footer read "OHOPOORN"; this C is open on the whole right
// side. Only the wordmark's letters are drawn; others leave a gap.
inline const char* const* pixelGlyph (juce::juce_wchar c)
{
    static const char* const C[] { ".XXXX", "X....", "X....", "X....", "X....", "X....", ".XXXX" };
    static const char* const H[] { "X...X", "X...X", "X...X", "XXXXX", "X...X", "X...X", "X...X" };
    static const char* const O[] { ".XXX.", "X...X", "X...X", "X...X", "X...X", "X...X", ".XXX." };
    static const char* const P[] { "XXXX.", "X...X", "X...X", "XXXX.", "X....", "X....", "X...." };
    static const char* const R[] { "XXXX.", "X...X", "X...X", "XXXX.", "X.X..", "X..X.", "X...X" };
    static const char* const N[] { "X...X", "XX..X", "X.X.X", "X.X.X", "X..XX", "X...X", "X...X" };
    switch (c)
    {
        case 'C': return C;  case 'H': return H;  case 'O': return O;
        case 'P': return P;  case 'R': return R;  case 'N': return N;
        default:  return nullptr;
    }
}

// Width in cells: 5 a letter, 2 between letters.
inline int pixelTextCells (const juce::String& s) { return s.isEmpty() ? 0 : s.length() * 7 - 2; }

// `s` from `leftCentre` (its left edge, its middle row), `cell` units a square. Squares are snapped
// to whole device pixels, so they stay sharp at every interface size.
inline void drawPixelText (juce::Graphics& g, const juce::String& s, juce::Point<float> leftCentre, float cell, juce::Colour c)
{
    const float px = juce::jlimit (0.25f, 8.f, g.getInternalContext().getPhysicalPixelScaleFactor());
    auto snap = [px] (float v) { return std::round (v * px) / px; };
    const float unit = juce::jmax (1.f, std::round (cell * px)) / px;
    const float x0 = snap (leftCentre.x), y0 = snap (leftCentre.y - unit * 3.5f);
    juce::RectangleList<float> squares;
    for (int i = 0; i < s.length(); ++i)
        if (const auto* rows = pixelGlyph (s[i]))
            for (int row = 0; row < 7; ++row)
                for (int col = 0; col < 5; ++col)
                    if (rows[row][col] == 'X')
                        squares.addWithoutMerging ({ x0 + (float) (i * 7 + col) * unit, y0 + (float) row * unit, unit, unit });
    g.setColour (c);
    g.fillRectList (squares);
}

// The UI test turns this on: every text that does not fit the box it is drawn in is listed.
inline bool recordOverflow = false;
inline juce::StringArray overflowed;

inline void noteFit (const juce::Font& f, const juce::String& s, juce::Rectangle<int> r)
{
    if (! recordOverflow) return;
    const float w = juce::GlyphArrangement::getStringWidth (f, s);
    if (w > (float) r.getWidth() + 0.5f)
        overflowed.addIfNotAlreadyThere (s + "  (" + juce::String (w, 1) + " px in " + juce::String (r.getWidth()) + ", "
                                         + juce::String (f.getHeightInPoints(), 1) + " pt)");
}

inline void drawLabel (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, juce::Colour c, float size,
                       juce::Justification j = juce::Justification::centredLeft, Weight w = Weight::regular, float tracking = 0.f)
{
    const auto f = pt (size, w, tracking);
    noteFit (f, s, r);
    g.setColour (c);
    g.setFont (f);
    g.drawText (s, r, j, true);
}

// An icon's box as drawn in the design.
inline juce::Point<float> iconSize (const icons::Icon& icon)
{
    const auto& l = icons::load (icon);
    return { l.w, l.h };
}

// An icon from Icons.h, its box fitted into `r`, in `c`. Strokes keep their width in pixels
// when the icon is drawn larger, as the design's icons do at their different sizes; drawn
// smaller they thin with it, down to 1 px, so a small icon (the sparkle in "Rnd ✧") stays an outline.
inline void drawIcon (juce::Graphics& g, const icons::Icon& icon, juce::Rectangle<float> r, juce::Colour c)
{
    const auto& l = icons::load (icon);
    const float scale = juce::jmin (r.getWidth() / l.w, r.getHeight() / l.h);
    const auto at = r.getCentre() - juce::Point<float> (l.w, l.h) * (scale * 0.5f);
    const auto t = juce::AffineTransform::scale (scale).translated (at);
    g.setColour (c);
    for (const auto& s : l.shapes)
    {
        if (s.fill) g.fillPath (s.path, t);
        if (s.stroke > 0.f)
        {
            const float w = scale >= 0.85f ? s.stroke : juce::jmax (1.f, s.stroke * scale);
            g.strokePath (s.path, juce::PathStrokeType (w, s.joint, s.cap), t);
        }
    }
}
// Same, at the icon's own size (as drawn in the design) centred on `centre`.
inline void drawIconAt (juce::Graphics& g, const icons::Icon& icon, juce::Point<float> centre, juce::Colour c, float scale = 1.f)
{
    const auto size = iconSize (icon) * scale;
    drawIcon (g, icon, juce::Rectangle<float> (size.x, size.y).withCentre (centre), c);
}

// A rounded box with a 1 px border, as the design's buttons and fields.
inline void rbox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge = col::line, float radius = 4.f)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);
    if (! edge.isTransparent())
    {
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.f);
    }
}

// the theme's three slice colours along a loop (cyan, blue, magenta by default); each loop slot starts at a different point
inline juce::Colour sliceColour (int loop, float position)
{
    const float x = std::fmod (juce::jlimit (0.f, 1.f, position) * 0.999f + 0.27f * (float) juce::jmax (0, loop), 1.f);
    const auto a = activeTheme.sliceA, b = activeTheme.sliceB, c = activeTheme.sliceC;
    return x < 0.5f ? a.interpolatedWith (b, x * 2.f) : b.interpolatedWith (c, x * 2.f - 1.f);
}

// `size` is the line height, as the views written before the 1.0 design use it.
inline juce::Font font (float size, bool bold = false)
{
    // which face: Inter's line height is about 1.22 times its point size
    return juce::Font (juce::FontOptions (typeface (bold ? Weight::semibold : Weight::regular, size * 0.82f)).withHeight (size));
}

inline void drawText (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, juce::Colour c,
                      float size = 13.f, juce::Justification j = juce::Justification::centred, bool bold = false)
{
    const auto f = font (size, bold);
    noteFit (f, s, r);
    g.setColour (c);
    g.setFont (f);
    g.drawText (s, r, j, true);
}

inline void box (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fill, juce::Colour edge = col::line)
{
    g.setColour (fill);
    g.fillRect (r);
    g.setColour (edge);
    g.drawRect (r, 1);
}

// Min / max outline of part of a sample inside `r`. Only the columns inside the clip are
// worked out, so redrawing a thin strip (the playhead) stays cheap.
// With `outline` (not transparent): drawn in `fill` with a 1 px rim in `outline` round it, as the
// design's sequence cells.
inline void drawWave (juce::Graphics& g, const cs::Sample& s, int from, int to, juce::Rectangle<float> r, float gain = 1.f,
                      juce::Colour fill = {}, juce::Colour outline = {})
{
    from = juce::jlimit (0, s.length(), from);
    to = juce::jlimit (from, s.length(), to);
    const int columns = juce::jmax (1, (int) r.getWidth());
    if (to - from < 2 || r.getWidth() < 1.f) return;
    const auto clip = g.getClipBounds().toFloat();
    const int first = juce::jlimit (0, columns, (int) std::floor (clip.getX() - r.getX()) - 1);
    const int last = juce::jlimit (first, columns, (int) std::ceil (clip.getRight() - r.getX()) + 1);
    if (first >= last) return;

    const float* d = s.audio.getReadPointer (0);
    const float mid = r.getCentreY(), half = r.getHeight() * 0.5f;
    auto height = [&] (int x)
    {
        const int a = from + (int) ((juce::int64) (to - from) * x / columns);
        const int b = juce::jmax (a + 1, from + (int) ((juce::int64) (to - from) * (x + 1) / columns));
        const int step = juce::jmax (1, (b - a) / 64);
        float peak = 0.f;
        for (int i = a; i < b && i < to; i += step)
            peak = juce::jmax (peak, std::abs (d[i]));
        return juce::jmax (0.5f, juce::jmin (1.f, peak * gain) * half);
    };
    if (outline.isTransparent())
    {
        for (int x = first; x < last; ++x)
        {
            const float h = height (x);
            g.fillRect (r.getX() + (float) x, mid - h, 1.f, 2.f * h);
        }
        return;
    }
    // the rim first, one pixel wider each way, then the fill over it
    std::vector<float> hs ((size_t) (last - first));
    for (int x = first; x < last; ++x) hs[(size_t) (x - first)] = height (x);
    g.setColour (outline);
    for (int x = first; x < last; ++x)
    {
        const float h = hs[(size_t) (x - first)];
        g.fillRect (r.getX() + (float) x - 1.f, mid - h - 1.f, 3.f, 2.f * h + 2.f);
    }
    g.setColour (fill);
    for (int x = first; x < last; ++x)
    {
        const float h = hs[(size_t) (x - first)];
        g.fillRect (r.getX() + (float) x, mid - h, 1.f, 2.f * h);
    }
}

//==============================================================================
struct LookAndFeel : juce::LookAndFeel_V4
{
    LookAndFeel()
    {
        setDefaultSansSerifTypeface (typeface (Weight::regular));   // menus and text boxes: Departure Mono
        apply();
    }

    // Tooltips stay in Inter (the owner's call in 1.7.1), laid out as JUCE's own: 13 px, up to 400 px a line.
    static juce::Font tooltipFont() { return juce::Font (juce::FontOptions (inter (Weight::semibold)).withHeight (13.f)); }
    static juce::TextLayout tooltipLayout (const juce::String& text, juce::Colour c)
    {
        juce::AttributedString s;
        s.setJustification (juce::Justification::centred);
        s.append (text, tooltipFont(), c);
        juce::TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, 400.f);
        return tl;
    }
    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> at, juce::Rectangle<int> parent) override
    {
        const auto tl = tooltipLayout (tip, juce::Colours::black);
        const int w = (int) (tl.getWidth() + 14.f), h = (int) (tl.getHeight() + 6.f);
        return juce::Rectangle<int> (at.x > parent.getCentreX() ? at.x - (w + 12) : at.x + 24,
                                     at.y > parent.getCentreY() ? at.y - (h + 6) : at.y + 6, w, h).constrainedWithin (parent);
    }
    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        const auto r = juce::Rectangle<int> (width, height).toFloat();
        g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (findColour (juce::TooltipWindow::outlineColourId));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
        tooltipLayout (text, findColour (juce::TooltipWindow::textColourId)).draw (g, r);
    }
    // the active theme's colours for JUCE's own widgets; again after a theme change
    void apply()
    {
        setColour (juce::ComboBox::backgroundColourId, col::raised);
        setColour (juce::ComboBox::outlineColourId, col::line);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::arrowColourId, col::accent);
        setColour (juce::PopupMenu::backgroundColourId, col::panel);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::chosen);
        setColour (juce::PopupMenu::highlightedTextColourId, col::hot);
        setColour (juce::PopupMenu::headerTextColourId, col::dim);
        setColour (juce::TextEditor::backgroundColourId, col::raised);
        setColour (juce::TextEditor::outlineColourId, col::line);
        setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::CaretComponent::caretColourId, col::accent);
        setColour (juce::ScrollBar::thumbColourId, col::line);
        setColour (juce::TooltipWindow::backgroundColourId, col::panel);
        setColour (juce::TooltipWindow::textColourId, col::text);
        setColour (juce::TooltipWindow::outlineColourId, col::accent);
    }
};

//==============================================================================
// Rounded button as in the design: dark fill, thin border, an optional icon in the accent colour
// before or after the label. `isOn` makes it show as selected.
struct Btn : juce::Component, juce::SettableTooltipClient
{
    // bare: icon or text only, no box even when on. chip: a dark chip without a border; on, lit with an accent border.
    // row: a menu row, text at the left; on, filled with a check mark at the right.
    enum class Look { box, flat, bare, chip, row };

    juce::String label;
    std::function<void()> onClick;
    std::function<bool()> isOn, isEnabledNow;
    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> icon;   // instead of the label
    const icons::Icon* glyph = nullptr;   // design icon: alone, or beside the label
    bool glyphAfter = false;              // the icon after the label, at the right edge
    float glyphScale = 1.f;
    float textSize = 13.f;                // line height, for views older than the 1.0 design
    float points = 0.f;                   // > 0: design text size in points, set with `text`
    int padLeft = 10, padRight = 10, gap = 8;   // with an icon beside the label
    const juce::Colour* ink = &col::text;   // a theme colour, so it follows a theme change
    Look look = Look::box;
    juce::Justification align = juce::Justification::centred;

    Btn() = default;
    Btn (juce::String l, std::function<void()> click) : label (std::move (l)), onClick (std::move (click)) {}

    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const bool usable = ! isEnabledNow || isEnabledNow();
        const bool over = isMouseOver() && usable;
        auto r = getLocalBounds().toFloat();
        if (look == Look::box)
            rbox (g, r, on ? col::on : (over ? col::panel.brighter (0.12f) : col::panel), on ? col::accent : (over ? col::line.brighter (0.3f) : col::line));
        else if (look == Look::flat && (on || over))
            rbox (g, r, on ? col::on : col::panel.brighter (0.08f), juce::Colours::transparentBlack);
        else if (look == Look::chip)
            rbox (g, r, on ? col::on : (over ? col::panel.brighter (0.08f) : col::panel), on ? col::accent : juce::Colours::transparentBlack);
        else if (look == Look::row)
        {
            if (on || over) rbox (g, r, on ? col::chosen : col::panel.brighter (0.06f), juce::Colours::transparentBlack);
            drawLabel (g, label, getLocalBounds().withTrimmedLeft (9), on ? col::text : col::soft, 10.f);
            if (on)   // a check mark, 8 x 6, 22 px from the right
            {
                juce::Path tick;
                const float x = r.getRight() - 26.f, y = r.getCentreY();
                tick.startNewSubPath (x, y);
                tick.lineTo (x + 3.f, y + 3.f);
                tick.lineTo (x + 8.f, y - 3.f);
                g.setColour (col::accent);
                g.strokePath (tick, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            return;
        }

        const auto textColour = usable ? (on && look != Look::bare ? col::hot : *ink) : col::faint;
        const auto iconColour = usable ? (on && look == Look::bare ? col::text : col::accent) : col::faint;
        if (icon) { icon (g, r.withSizeKeepingCentre (14.f, 14.f), textColour); return; }

        auto inner = getLocalBounds().withTrimmedLeft (padLeft).withTrimmedRight (padRight);
        if (glyph != nullptr && label.isEmpty())
        {
            drawIconAt (g, *glyph, r.getCentre(), iconColour, glyphScale);
            return;
        }
        if (glyph != nullptr)
        {
            const float w = iconSize (*glyph).x * glyphScale;
            const auto slot = glyphAfter ? inner.removeFromRight ((int) std::ceil (w)) : inner.removeFromLeft ((int) std::ceil (w));
            drawIconAt (g, *glyph, slot.toFloat().getCentre(), iconColour, glyphScale);
            if (! glyphAfter) inner.removeFromLeft (gap);
        }
        if (points > 0.f) drawLabel (g, label, glyph != nullptr || align != juce::Justification::centred ? inner : getLocalBounds().reduced (3, 0),
                                     textColour, points, glyph != nullptr ? juce::Justification::centredLeft : align);
        else drawText (g, label, getLocalBounds().reduced (3, 0), textColour, textSize);
    }
    // Design text: size in points and colour.
    Btn& text (float size, const juce::Colour& c = col::text) { points = size; ink = &c; return *this; }
    Btn& text (float, juce::Colour&&) = delete;   // a col:: colour, which a theme change updates
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onClick && getLocalBounds().contains (e.getPosition()) && (! isEnabledNow || isEnabledNow()))
        {
            const juce::Component::SafePointer<Btn> self (this);
            auto click = onClick;     // the click may delete the overlay holding this button
            click();
            if (self != nullptr) self->repaint();
        }
    }
};

// The design's on / off switch: a pill with a knob. Disabled, it is drawn faded.
struct Toggle : Btn
{
    void paint (juce::Graphics& g) override
    {
        const bool on = isOn && isOn();
        const bool usable = ! isEnabledNow || isEnabledNow();
        const auto r = getLocalBounds().toFloat();
        const float d = r.getHeight() - 4.f;
        g.setOpacity (usable ? 1.f : 0.45f);
        g.setColour (on ? col::accent : col::line);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? juce::Colours::white : (isMouseOver() && usable ? col::soft : col::dim));
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ on ? r.getRight() - r.getHeight() * 0.5f : r.getX() + r.getHeight() * 0.5f,
                                                                   r.getCentreY() }));
    }
};

// A value edited by dragging up / down (or left / right as a bar). Double-click resets.
// The value is normalised 0..1; the owner maps it.
struct Drag : juce::Component, juce::SettableTooltipClient
{
    // knob: the older small knob. macro: the design's disc with an arc, an icon, name and value.
    // dial: the design's small ring with an icon (Pitch, Out), name and a line under it.
    // slider: the design's popover slider: name and value on a line, a 5 px track under them.
    // mini: the design's small effect knob, a disc of `disc` px with a tick, name and value under it.
    enum class Style { knob, box, bar, macro, dial, slider, mini };

    Style style = Style::box;
    juce::String name;
    std::function<float()> get;
    std::function<void (float, const juce::ModifierKeys&)> set;
    std::function<juce::String (float)> show;
    std::function<juce::String()> sub;   // dial: the line under the name; the value shows while held
    std::function<void()> begin, end;
    const icons::Icon* glyph = nullptr;  // macro and dial
    float def = 0.5f;
    float pixels = 160.f;             // drag distance for the full range
    int steps = 0;                    // > 0: the value has steps + 1 positions; the wheel moves one per notch
    bool hoverValue = false;          // knob: the value replaces the name while hovered or dragged
    bool centred = false;             // knob, macro: the arc grows from the middle
    bool frame = true;                // box: the border
    float points = 11.f;              // box: text size
    float disc = 19.f;                // mini: the knob's size
    const juce::Colour* boxFill = &col::panel;   // box: the fill, a col:: colour
    bool over = false, held = false;

    void paint (juce::Graphics& g) override
    {
        const float v = get ? juce::jlimit (0.f, 1.f, get()) : 0.f;
        const auto value = show ? show (v) : juce::String (juce::roundToInt (v * 100.f));
        auto r = getLocalBounds();

        if (style == Style::macro)
        {
            const auto c = juce::Point<float> ((float) getWidth() * 0.5f, 20.f);
            constexpr float a0 = -2.36f, a1 = 2.36f;
            g.setColour (col::panel);
            g.fillEllipse (juce::Rectangle<float> (36.f, 36.f).withCentre (c));
            g.setColour (over || held ? col::line.brighter (0.3f) : col::line);
            g.drawEllipse (juce::Rectangle<float> (38.f, 38.f).withCentre (c), 2.f);
            const float origin = centred ? 0.f : a0, tip = a0 + (a1 - a0) * v;
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, 19.f, 19.f, 0.f, juce::jmin (origin, tip), juce::jmax (origin, tip), true);
            g.setColour (col::accent);
            g.strokePath (arc, juce::PathStrokeType (2.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (glyph != nullptr) drawIconAt (g, *glyph, c, col::accent);
            drawLabel (g, name, { 0, 47, getWidth(), 14 }, col::soft, 9.f, juce::Justification::centred, Weight::medium);
            drawLabel (g, value, { 0, 70, getWidth(), 14 }, col::dim, 9.f, juce::Justification::centred);
            return;
        }
        if (style == Style::slider)
        {
            drawLabel (g, name, { 0, 0, getWidth() / 2, 16 }, col::text, 10.f);
            drawLabel (g, value, { getWidth() / 2, 0, getWidth() - getWidth() / 2 - 8, 16 }, col::text, 10.f, juce::Justification::centredRight);
            const juce::Rectangle<float> track (0.f, 23.f, (float) getWidth(), 5.f);
            g.setColour (col::lane);
            g.fillRoundedRectangle (track, 2.5f);
            g.setColour (col::accent);
            g.fillRoundedRectangle (track.withWidth (juce::jmax (0.f, track.getWidth() * v)), 2.5f);
            const float x = juce::jlimit (3.f, track.getRight() - 3.f, track.getWidth() * v);
            g.setColour (over || held ? col::hot : col::text);
            g.fillRoundedRectangle (juce::Rectangle<float> (6.f, 13.f).withCentre ({ x, track.getCentreY() }), 2.f);
            return;
        }
        if (style == Style::mini)
        {
            const juce::Point<float> c ((float) getWidth() * 0.5f, disc * 0.5f);
            g.setColour (col::well);
            g.fillEllipse (juce::Rectangle<float> (disc, disc).withCentre (c));
            g.setColour (over || held ? col::accent : col::knobEdge);
            g.drawEllipse (juce::Rectangle<float> (disc - 1.f, disc - 1.f).withCentre (c), 1.f);
            const float angle = -2.36f + 4.72f * v, s = std::sin (angle), k = -std::cos (angle);
            g.setColour (col::text);
            g.drawLine (c.x + s * disc * 0.12f, c.y + k * disc * 0.12f, c.x + s * (disc * 0.5f - 3.f), c.y + k * (disc * 0.5f - 3.f), 1.5f);
            drawLabel (g, name, { 0, (int) disc + 3, getWidth(), 13 }, col::text, 10.f, juce::Justification::centred);
            drawLabel (g, value, { 0, (int) disc + 15, getWidth(), 13 }, col::soft, 10.f, juce::Justification::centred);
            return;
        }
        if (style == Style::dial)
        {
            const auto c = juce::Point<float> ((float) getWidth() * 0.5f, 17.f);
            g.setColour (col::panel);
            g.fillEllipse (juce::Rectangle<float> (30.f, 30.f).withCentre (c));
            g.setColour (over || held ? col::accent : col::ring);
            g.drawEllipse (juce::Rectangle<float> (32.f, 32.f).withCentre (c), 2.f);
            if (glyph != nullptr) drawIconAt (g, *glyph, c, col::accent);
            drawLabel (g, name, { 0, 36, getWidth(), 14 }, col::text, 10.f, juce::Justification::centred);
            drawLabel (g, held || ! sub ? value : sub(), { 0, 49, getWidth(), 14 }, col::dim, 9.f, juce::Justification::centred);
            return;
        }

        if (style == Style::knob)
        {
            const auto label = r.removeFromBottom (14);
            const auto readout = hoverValue ? juce::Rectangle<int>() : r.removeFromBottom (12);
            const float d = (float) juce::jmin (r.getWidth(), r.getHeight()) - 4.f;
            const auto c = r.toFloat().getCentre();
            constexpr float a0 = -2.4f, a1 = 2.4f;
            juce::Path track, arc;
            track.addCentredArc (c.x, c.y, d * 0.5f, d * 0.5f, 0.f, a0, a1, true);
            const float origin = centred ? (a0 + a1) * 0.5f : a0, tip = a0 + (a1 - a0) * v;
            arc.addCentredArc (c.x, c.y, d * 0.5f, d * 0.5f, 0.f, juce::jmin (origin, tip), juce::jmax (origin, tip), true);
            g.setColour (col::line);
            g.strokePath (track, juce::PathStrokeType (2.5f));
            g.setColour (col::accent);
            g.strokePath (arc, juce::PathStrokeType (2.5f));
            const float angle = a0 + (a1 - a0) * v;
            g.drawLine (c.x, c.y, c.x + std::sin (angle) * d * 0.38f, c.y - std::cos (angle) * d * 0.38f, 2.f);
            if (! hoverValue) drawText (g, value, readout, col::dim, 10.5f);
            drawText (g, hoverValue && (over || held) ? value : name, label, col::text, 11.5f);
            return;
        }

        rbox (g, r.toFloat(), over || held ? boxFill->brighter (frame ? 0.f : 0.12f) : *boxFill,
              ! frame ? juce::Colours::transparentBlack : over || held ? col::line.brighter (0.3f) : col::line, frame ? 4.f : 3.f);
        if (style == Style::bar)
        {
            g.setColour (col::accent.withAlpha (0.85f));
            g.fillRoundedRectangle (r.reduced (1).withWidth (juce::roundToInt ((float) (r.getWidth() - 2) * v)).toFloat(), 3.f);
        }
        if (style == Style::box)
            drawLabel (g, name.isEmpty() ? value : name + "  " + value, r.reduced (3, 0), col::soft, points, juce::Justification::centred);
        else
            drawText (g, name.isEmpty() ? value : name + "  " + value, r.reduced (3, 0),
                      v > 0.55f ? col::space : col::text, 12.f);
    }

    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        held = true;
        startValue = get ? get() : 0.f;
        if (begin) begin();
        if ((style == Style::bar || style == Style::slider) && set) apply ((float) e.x / (float) juce::jmax (1, getWidth()), e.mods);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (style == Style::bar || style == Style::slider)
            apply ((float) e.x / (float) juce::jmax (1, getWidth()), e.mods);
        else
            apply (startValue + (float) (-e.getDistanceFromDragStartY() + e.getDistanceFromDragStartX())
                                    / (e.mods.isShiftDown() ? pixels * 4.f : pixels), e.mods);
    }
    void mouseUp (const juce::MouseEvent&) override { held = false; if (end) end(); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (begin) begin();
        apply (def, e.mods);
        if (end) end();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float delta = w.deltaY != 0.f ? w.deltaY : w.deltaX;
        if (delta == 0.f) return;
        const float step = steps > 0 ? 1.f / (float) steps : 1.f / juce::jmin (pixels, 100.f);
        if (begin) begin();
        apply ((get ? get() : 0.f) + (delta > 0.f ? step : -step), e.mods);
        if (end) end();
    }

private:
    void apply (float v, const juce::ModifierKeys& mods)
    {
        if (set) set (juce::jlimit (0.f, 1.f, v), mods);
        repaint();
    }
    float startValue = 0.f;
};

//==============================================================================
// Everything the views share. `view` is a private copy of the project, refreshed after edits.
struct Context
{
    explicit Context (ChopShopProcessor& p) : proc (p) { view = proc.shared.snapshot(); }

    ChopShopProcessor& proc;
    cs::Project view;
    int seenVersion = -1;
    int selectedLoop = -1;            // loop panel open when >= 0
    int selectedCell = -1;
    std::function<void()> changed;    // views re-read `view`

    void sync()
    {
        seenVersion = proc.shared.version.load();
        view = proc.shared.snapshot();
        if (selectedLoop >= 0 && ! view.loops[(size_t) selectedLoop].loaded()) selectedLoop = -1;
        if (selectedCell >= (int) view.pattern.cells.size()) selectedCell = -1;
        if (changed) changed();
    }
    void edit (const std::function<void (cs::Project&)>& fn, bool undoable = true)
    {
        proc.shared.edit (fn, undoable);
        sync();
    }

    // Drags make many edits but one undo step.
    void beginGesture() { gestureRecorded = false; }
    void gestureEdit (const std::function<void (cs::Project&)>& fn)
    {
        if (! gestureRecorded) proc.shared.pushUndo();
        gestureRecorded = true;
        edit (fn, false);
    }

    float param (const char* id) const { return proc.apvts.getParameter (id)->getValue(); }
    void setParam (const char* id, float normalised)
    {
        proc.apvts.getParameter (id)->setValueNotifyingHost (normalised);
    }
    // Wires a Drag to a host parameter, with automation gestures.
    void attach (Drag& d, const char* id)
    {
        auto* p = proc.apvts.getParameter (id);
        d.get = [p] { return p->getValue(); };
        d.set = [p] (float v, const juce::ModifierKeys&) { p->setValueNotifyingHost (v); };
        d.show = [p] (float v) { return p->getText (v, 16); };
        d.begin = [p] { p->beginChangeGesture(); };
        d.end = [p] { p->endChangeGesture(); };
        d.def = p->getDefaultValue();
        const int n = p->getNumSteps();
        d.steps = n > 1 && n <= 200 ? n - 1 : 0;   // choices and switches step; fine ranges glide
    }

private:
    bool gestureRecorded = false;
};

// Drag-and-drop payload for a slice.
inline juce::var sliceDrag (cs::SliceRef r) { return "slice:" + juce::String (r.loop) + ":" + juce::String (r.slice); }
inline cs::SliceRef draggedSlice (const juce::var& v)
{
    const auto t = juce::StringArray::fromTokens (v.toString(), ":", "");
    if (t.size() != 3 || t[0] != "slice") return {};
    return { t[1].getIntValue(), t[2].getIntValue() };
}

//==============================================================================
// A floating panel above everything; clicking outside it closes it.
struct Overlay : juce::Component
{
    std::unique_ptr<juce::Component> content;
    std::function<void()> close;
    bool shade = false;

    Overlay (std::unique_ptr<juce::Component> c, juce::Rectangle<int> where, bool dim) : content (std::move (c)), shade (dim)
    {
        addAndMakeVisible (*content);
        content->setBounds (where);
    }
    void paint (juce::Graphics& g) override
    {
        if (shade) g.fillAll (col::shade.withAlpha (0.65f));
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        if (close) close();
    }
};

// The design's popover: a rounded panel, a title at the top left and a close icon at the top right.
// Derived panels place `closeButton` (see placeClose) and call Popover::paint first.
struct Popover : juce::Component
{
    juce::String title;
    bool caps = false;      // small letter-spaced capitals ("GUIDE DRUM"); otherwise a 13 pt heading
    Btn closeButton;

    Popover (juce::String t, bool smallCaps) : title (std::move (t)), caps (smallCaps)
    {
        closeButton.glyph = &icons::close;
        closeButton.look = Btn::Look::bare;
        closeButton.setTooltip ("Close");
        closeButton.onClick = [this] { if (auto* o = findParentComponentOfClass<Overlay>()) if (o->close) o->close(); };
        addAndMakeVisible (closeButton);
    }
    // the close icon, `size` px, its right edge `right` px in from the panel's right, its top at `top`
    void placeClose (float size, int right, int top)
    {
        closeButton.glyphScale = size / iconSize (icons::close).x;
        const int s = (int) std::ceil (size) + 8;
        closeButton.setBounds (getWidth() - right - s + 4, top - 4, s, s);
    }
    void paint (juce::Graphics& g) override
    {
        rbox (g, getLocalBounds().toFloat(), col::panel, col::edge, 8.f);
        if (caps) drawLabel (g, title, { 16, 16, getWidth() - 60, 12 }, col::dim, 9.f, juce::Justification::centredLeft, Weight::semibold, 0.08f);
        else      drawLabel (g, title, { 16, 16, getWidth() - 140, 18 }, col::text, 13.f, juce::Justification::centredLeft, Weight::semibold);
    }
};
}
