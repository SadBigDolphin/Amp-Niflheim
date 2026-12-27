#pragma once
#include "Engine.h"
#include "Panel.h"

namespace nifl
{
class Processor final : public juce::AudioProcessor
{
public:
    Processor();
    juce::AudioProcessorValueTreeState state;
    std::atomic<float> peak{0};
    std::atomic<int> preset{0};
    std::atomic<bool> animation{true};
    Settings settings() const;
    bool importIR(const juce::File&);
    juce::String getIRName() const;
    void prepareToPlay(double,int) override;
    void reset() override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    const juce::String getName() const override { return JucePlugin_Name; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return engine.tailSeconds(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
private:
    Engine engine;
    std::array<std::atomic<float>*,count> raw{};
    mutable juce::CriticalSection irLock;
    juce::MemoryBlock irData;
    juce::String irName;
    double irRate=48000;
    bool setIR(const juce::MemoryBlock&,const juce::String&);
};
}
