#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

namespace nifl
{
struct Bindings
{
    std::array<juce::RangedAudioParameter*,count> params;
    std::atomic<float>& peak;
    std::atomic<int>& preset;
    std::atomic<bool>& animation;
    std::function<bool(const juce::File&)> importIR;
    std::function<juce::String()> irName;
};
inline constexpr int width=1586,height=992;
std::unique_ptr<juce::Component> makePanel(Bindings);
}
