#pragma once
#include <array>

namespace nifl
{
enum Control {
    power,
    mode,
    sensitivity,
    inputTrim,
    presence,
    bass,
    middle,
    treble,
    master,
    gain,
    frost,
    grit,
    razor,
    hollow,
    storm,
    outputTrim,
    gateOn,
    threshold,
    releaseMs,
    cabOn,
    cabinet,
    mic,
    eqOn,
    eqLow,
    eqMid,
    eqHigh,
    oversampling,
    count
};
using Settings = std::array<float,count>;
enum class Kind { floating, boolean, choice };
struct Definition
{
    const char* id;
    const char* name;
    float min, max, step, initial;
    const char* unit;
    Kind kind = Kind::floating;
    std::array<const char*,4> choices{};
};
inline constexpr Definition defs[] {
    {"power", "Power", 0, 1, 1, 1, "", Kind::boolean},
    {"mode", "Mode", 0, 1, 1, 1, "", Kind::choice, {"Stock", "Modified"}},
    {"sensitivity", "Input Sensitivity", 0, 1, 1, 0, "", Kind::choice, {"High", "Low"}},
    {"inputTrim", "Input Trim", -24, 24, 0.1f, 0, "dB"},
    {"presence", "Presence", 0, 10, 0.01f, 6.5f, ""},
    {"bass", "Bass", 0, 10, 0.01f, 4, ""},
    {"middle", "Middle", 0, 10, 0.01f, 6.5f, ""},
    {"treble", "Treble", 0, 10, 0.01f, 7, ""},
    {"master", "Master", 0, 10, 0.01f, 5.5f, ""},
    {"gain", "Gain", 0, 10, 0.01f, 7, ""},
    {"frost", "Frost", 0, 10, 0.01f, 6, ""},
    {"grit", "Grit", 0, 10, 0.01f, 5.5f, ""},
    {"razor", "Razor", 0, 10, 0.01f, 6, ""},
    {"hollow", "Hollow", 0, 10, 0.01f, 6.5f, ""},
    {"storm", "Storm", 0, 10, 0.01f, 4.5f, ""},
    {"outputTrim", "Output Trim", -36, 12, 0.1f, 0, "dB"},
    {"gateOn", "Gate Enabled", 0, 1, 1, 0, "", Kind::boolean},
    {"threshold", "Gate Threshold", -90, -20, 0.1f, -58, "dB"},
    {"releaseMs", "Gate Release", 20, 600, 1, 140, "ms"},
    {"cabOn", "Cab Enabled", 0, 1, 1, 1, "", Kind::boolean},
    {"cabinet", "Cabinet", 0, 3, 1, 0, "", Kind::choice, {"Frost 1960", "Ancient 412", "Black 412", "User IR"}},
    {"mic", "Mic Blend", 0, 100, 0.1f, 35, "%"},
    {"eqOn", "EQ Enabled", 0, 1, 1, 0, "", Kind::boolean},
    {"eqLow", "EQ Low", -12, 12, 0.1f, 0, "dB"},
    {"eqMid", "EQ Mid", -12, 12, 0.1f, 0, "dB"},
    {"eqHigh", "EQ High", -12, 12, 0.1f, 0, "dB"},
    {"oversampling", "Oversampling", 0, 1, 1, 0, "", Kind::choice, {"Off", "4x"}},
};
static_assert(std::size(defs)==count);
inline Settings defaults()
{
    Settings s{};
    for (int i=0;i<count;++i) s[i]=defs[i].initial;
    return s;
}

struct Preset
{
    const char* name;
    std::array<float,11> knobs;
    int cab;
    bool modified=true;
};
inline constexpr Preset presets[] {
    {"Eternal Winter",    {6.5,4,6.5,7,5.5,7,6,5.5,6,6.5,4.5},0},
    {"Breath of Hel",     {6,5,4.5,6,6,7,5,6,5,9,6},1},
    {"Frozen Throne",     {7,4.5,5,8,6.5,7.5,8.5,6,7.5,5,8.5},0},
    {"Blackened Roots",   {8,2.5,6,8.5,4.5,6.5,9,9,8,7.5,5},1},
    {"Hvergelmir",        {7.5,3.5,5.5,8,6,8,7,8,8.5,4,5.5},2},
    {"Nine Worlds",       {5,6,6,6.5,7,6.5,4,4,5,5,7},2},
    {"Raven's Cry",       {7,4,8,7.5,5,6.5,7,5,9,3,4},2},
    {"Fimbulwinter",      {8,4,5.5,7.5,7.5,9,8,7,8,6,10},0},
    {"The Nameless Dead", {7,2,4,8,4.5,7.5,10,10,7,9,3},1},
    {"Before the Frost",  {5,5,6,6,6.5,6,6,5.5,6,6.5,4.5},1,false}
};
}
