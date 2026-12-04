// Names, knobs and defaults of every effect, so the UI can be built generically.
#include "Fx.h"
#include <cmath>

namespace cs
{
namespace
{
using U = FxUnit;
const FxParamInfo off {};

std::vector<FxModeInfo> delayModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Time", 0.64f, U::division },
        { "Feedback", 0.45f, U::percent, 0.f, 95.f },
        { "Low Pass", 0.8f, U::hz, 200.f, 20000.f },
        { "High Pass", 0.15f, U::hz, 20.f, 4000.f },
        { "Flutter", 0.1f, U::percent },
        { "Duck", 0.0f, U::percent },
        off,
        { "Mix", 0.3f, U::percent } }};
    return { { "Digital", p }, { "Tape", p }, { "Ping Pong", p }, { "Ambient", p } };
}

std::vector<FxModeInfo> reverbModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Decay", 0.6f, U::percent },
        { "Pre-delay", 0.1f, U::ms, 0.f, 200.f },
        { "Damping", 0.4f, U::percent },
        { "Low Cut", 0.2f, U::hz, 20.f, 1000.f },
        { "Width", 1.0f, U::percent },
        off, off,
        { "Mix", 0.3f, U::percent } }};
    auto shimmer = p;
    shimmer[5] = { "Shimmer", 0.5f, U::percent };
    auto conv = p;
    conv[0] = conv[2] = off;
    return { { "Hall", p }, { "Plate", p }, { "Shimmer", shimmer },
             { "Conv Room", conv }, { "Conv Chamber", conv }, { "Conv Spring", conv },
             { "Conv Gated", conv }, { "Conv Reverse", conv }, { "Conv Cathedral", conv } };
}

std::vector<FxModeInfo> dynamicsModes()
{
    const std::array<FxParamInfo, kFxParams> comp {{
        { "Threshold", 0.6f, U::db, -48.f, 0.f },
        { "Ratio", 0.3f, U::ratio, 1.f, 20.f },
        { "Attack", 0.15f, U::ms, 0.1f, 100.f },
        { "Release", 0.25f, U::ms, 10.f, 600.f },
        { "Gain", 0.5f, U::db, -18.f, 18.f },
        { "Clip", 0.0f, U::toggle },
        { "Auto Gain", 1.0f, U::toggle },
        { "Mix", 1.0f, U::percent } }};
    const std::array<FxParamInfo, kFxParams> ott {{
        { "Depth", 0.5f, U::percent },
        { "Time", 0.35f, U::percent },
        { "Low", 0.5f, U::db, -12.f, 12.f },
        { "Mid", 0.5f, U::db, -12.f, 12.f },
        { "High", 0.5f, U::db, -12.f, 12.f },
        { "Output", 0.5f, U::db, -18.f, 18.f },
        off,
        { "Mix", 1.0f, U::percent } }};
    return { { "Smooth", comp }, { "Punch", comp }, { "Natural", comp }, { "OTT", ott } };
}

std::vector<FxModeInfo> distortionModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Drive", 0.4f, U::percent },
        { "Tone", 1.0f, U::hz, 500.f, 20000.f },
        { "Bias", 0.5f, U::bipolar },
        { "Output", 0.5f, U::db, -18.f, 18.f },
        off, off, off,
        { "Mix", 1.0f, U::percent } }};
    const std::array<FxParamInfo, kFxParams> crush {{
        { "Bits", 0.4f, U::bits, 16.f, 2.f },
        { "Downsample", 0.3f, U::percent },
        { "Tone", 1.0f, U::hz, 500.f, 20000.f },
        { "Output", 0.5f, U::db, -18.f, 18.f },
        off, off, off,
        { "Mix", 1.0f, U::percent } }};
    return { { "Soft Clip", p }, { "Hard Clip", p }, { "Fuzz", p }, { "Fold", p }, { "Crunch", p }, { "Bit Crush", crush } };
}

std::vector<FxModeInfo> filterModes()   // the mode is the LFO shape
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Cutoff", 0.7f, U::hz, 30.f, 20000.f },
        { "Resonance", 0.2f, U::percent },
        { "Morph", 0.0f, U::percent },
        { "Env Amount", 0.5f, U::bipolar },
        { "Env Decay", 0.3f, U::ms, 20.f, 800.f },
        { "LFO Rate", 0.73f, U::division },
        { "LFO Amount", 0.0f, U::percent },
        { "Mix", 1.0f, U::percent } }};
    return { { "Sine LFO", p }, { "Triangle LFO", p }, { "Saw LFO", p }, { "Square LFO", p } };
}

std::vector<FxModeInfo> glitchModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Stutter", 0.3f, U::percent },
        { "Drop", 0.1f, U::percent },
        { "Reverse", 0.15f, U::percent },
        { "Octave", 0.1f, U::percent },
        { "Rate", 0.45f, U::division },
        off, off,
        { "Mix", 1.0f, U::percent } }};
    auto free = p;                                     // Free reads the knob as events a second
    free[4] = { "Rate", 0.45f, U::hz, 1.f, 16.f };
    return { { "Free", free }, { "Sync", p } };
}

std::vector<FxModeInfo> grainModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Spawn", 0.2f, U::division },
        { "Spawn Rnd", 0.2f, U::percent },
        { "Size", 0.35f, U::ms, 10.f, 400.f },
        { "Size Rnd", 0.2f, U::percent },
        { "Pitch", 0.5f, U::semis, -12.f, 12.f },
        { "Rnd Octave", 0.2f, U::percent },
        { "Feedback", 0.2f, U::percent, 0.f, 90.f },
        { "Mix", 0.5f, U::percent } }};
    auto free = p;                                     // Free reads the knob as grains a second, fewer to the right
    free[0] = { "Spawn", 0.2f, U::hz, 60.f, 2.f };
    return { { "Free", free }, { "Sync", p } };
}

std::vector<FxModeInfo> shaperModes()
{
    const std::array<FxParamInfo, kFxParams> p {{
        { "Rate", 0.73f, U::division },
        { "Depth", 1.0f, U::percent },
        { "Smooth", 0.2f, U::ms, 0.f, 40.f },
        { "Phase", 0.0f, U::percent },
        off, off, off,
        { "Mix", 1.0f, U::percent } }};
    return { { "Pump", p }, { "Gate", p }, { "Ramp Up", p }, { "Ramp Down", p },
             { "Triangle", p }, { "Trance", p }, { "Custom", p } };
}

const std::vector<FxModeInfo>& modesOf (FxType type)
{
    static const std::array<std::vector<FxModeInfo>, kFxTypes> all {
        std::vector<FxModeInfo> { FxModeInfo {} }, delayModes(), reverbModes(), dynamicsModes(), distortionModes(),
        filterModes(), glitchModes(), grainModes(), shaperModes() };
    return all[(size_t) juce::jlimit (0, kFxTypes - 1, (int) type)];
}

const std::vector<std::vector<ShapePoint>>& shapes()
{
    static const std::vector<std::vector<ShapePoint>> all = []
    {
        std::vector<std::vector<ShapePoint>> s {
            { { 0.f, 0.f }, { 0.08f, 0.05f }, { 0.35f, 0.7f }, { 0.65f, 1.f }, { 1.f, 1.f } },               // Pump
            { { 0.f, 1.f }, { 0.5f, 1.f }, { 0.5f, 0.f }, { 1.f, 0.f } },                                    // Gate
            { { 0.f, 0.f }, { 1.f, 1.f } },                                                                  // Ramp Up
            { { 0.f, 1.f }, { 1.f, 0.f } },                                                                  // Ramp Down
            { { 0.f, 0.f }, { 0.5f, 1.f }, { 1.f, 0.f } },                                                   // Triangle
            { { 0.f, 1.f }, { 0.2f, 1.f }, { 0.2f, 0.f }, { 0.25f, 0.f }, { 0.25f, 1.f }, { 0.45f, 1.f },
              { 0.45f, 0.f }, { 0.5f, 0.f }, { 0.5f, 1.f }, { 0.6f, 1.f }, { 0.6f, 0.f }, { 0.75f, 0.f },
              { 0.75f, 1.f }, { 0.95f, 1.f }, { 0.95f, 0.f }, { 1.f, 0.f } },                                // Trance
            { { 0.f, 1.f }, { 1.f, 1.f } },                                                                  // Custom start
        };
        return s;
    }();
    return all;
}

constexpr const char* divisionNames[] { "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
                                        "1/4", "1/4D", "1/2", "1 Bar" };
}

const char* fxName (FxType t)
{
    static const char* names[kFxTypes] { "Empty", "Delay", "Reverb", "Dynamics", "Distortion", "Filter",
                                         "Glitch", "Grains", "Shaper" };
    return names[juce::jlimit (0, kFxTypes - 1, (int) t)];
}

int fxModeCount (FxType t) { return (int) modesOf (t).size(); }

const FxModeInfo& fxInfo (FxType t, int mode)
{
    const auto& m = modesOf (t);
    return m[(size_t) juce::jlimit (0, (int) m.size() - 1, mode)];
}

juce::String fxValueText (FxType t, int mode, int param, float v)
{
    const auto& i = fxInfo (t, mode).params[(size_t) juce::jlimit (0, kFxParams - 1, param)];
    if (i.name == nullptr) return {};
    v = juce::jlimit (0.f, 1.f, v);
    const float lin = i.lo + (i.hi - i.lo) * v;
    switch (i.unit)
    {
        case FxUnit::percent:  return juce::String (juce::roundToInt (i.hi > 1.f ? lin : v * 100.f)) + " %";
        case FxUnit::bipolar:  return juce::String (juce::roundToInt (v * 200.f - 100.f)) + " %";
        case FxUnit::hz:
        {
            const float f = i.lo * std::pow (i.hi / i.lo, v);
            return f >= 1000.f ? juce::String (f / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz";
        }
        case FxUnit::ms:       return juce::String (lin, lin < 10.f ? 1 : 0) + " ms";
        case FxUnit::seconds:  return juce::String (lin, 2) + " s";
        case FxUnit::db:       return juce::String (lin, 1) + " dB";
        case FxUnit::semis:    return juce::String (juce::roundToInt (lin)) + " st";
        case FxUnit::division: return divisionNames[juce::roundToInt (v * 11.f)];
        case FxUnit::ratio:    return juce::String (lin, 1) + ":1";
        case FxUnit::toggle:   return v >= 0.5f ? "On" : "Off";
        case FxUnit::bits:     return juce::String (juce::roundToInt (lin)) + " bit";
        case FxUnit::none:     break;
    }
    return juce::String (v, 2);
}

FxSlot defaultSlot (FxType type, int mode, bool onSendBus)
{
    FxSlot s;
    s.type = type;
    s.mode = juce::jlimit (0, fxModeCount (type) - 1, mode);
    const auto& info = fxInfo (type, s.mode);
    for (int i = 0; i < kFxParams; ++i)
        s.p[(size_t) i] = info.params[(size_t) i].def;
    if (onSendBus && (type == FxType::Delay || type == FxType::Reverb))
        s.p[kMixParam] = 1.f;
    if (type == FxType::Shaper)
        s.points = { { 0.f, 1.f }, { 1.f, 1.f } };
    return s;
}

const std::vector<ShapePoint>& shaperPreset (int mode)
{
    return shapes()[(size_t) juce::jlimit (0, (int) shapes().size() - 1, mode)];
}
}
