#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
using namespace juce;

static void check(bool ok, String message)
{
    if (!ok) throw std::runtime_error(message.toStdString());
}
int main(int argc, char** argv) try
{
    ScopedJuceInitialiser_GUI gui;
    check(argc == 2, "Pass the VST3 bundle path");
    VST3PluginFormat format;
    OwnedArray<PluginDescription> found;
    format.findAllTypesForFile(found,File::getCurrentWorkingDirectory().getChildFile(argv[1]).getFullPathName());
    check(found.size()==1 && found[0]->name=="Amp-Niflheim" && !found[0]->isInstrument, "Scan failed");
    String error;
    auto p = format.createInstanceFromDescription(*found[0],48000,257,error);
    check(p != nullptr,error);
    StringArray names;
    for (auto* q : p->getParameters())
    {
        auto name = q->getName(128);
        check(!names.contains(name),name);
        names.add(name);
        if (name == "Bypass" || name == "Program") continue;
        check(q->isAutomatable(), name);
        if (name=="Oversampling")
            check(q->getNumSteps()==2 && q->getDefaultValue()==0 && q->getValue()==0,"Default Off");
        const float testValue=q->getNumSteps()==2?0.f:q->getNumSteps()==4?1.f/3.f:.33f;
        q->setValueNotifyingHost(testValue);
        const float goal = q->getValue();
        MemoryBlock data;
        p->getStateInformation(data);
        q->setValueNotifyingHost(1);
        p->setStateInformation(data.getData(),(int)data.getSize());
        check(std::abs(q->getValue()-goal)<.002f,"Recall " + name);
        q->setValueNotifyingHost(q->getDefaultValue());
    }
    std::cout << names.joinIntoString(", ") << std::endl;
    for (auto name : {"Mode","Gain","Frost","Power","Cabinet","EQ Enabled","Oversampling"})
        check(names.contains(name),name);
    for (int channels : {1,2})
    for (int rate : {44100,48000,96000})
    {
        p->setPlayConfigDetails(channels,channels,rate,257);
        check(p->getTotalNumInputChannels()==channels && p->getTotalNumOutputChannels()==channels,"Bus");
        p->prepareToPlay(rate,257);
        AudioBuffer<float> b(channels,257);
        MidiBuffer m;
        float peak=0;
        const int latency=p->getLatencySamples();
        for (int k=0;k<120;++k)
        {
            b.clear();
            for (int i=0;i<257;++i)
                b.setSample(0,i,.13f*std::sin(MathConstants<double>::twoPi*136*(k*257+i)/rate));
            p->getParameters()[names.indexOf("Gain")]->setValueNotifyingHost(k/119.f);
            p->getParameters()[names.indexOf("Mode")]->setValueNotifyingHost(float((k/7)%2));
            p->getParameters()[names.indexOf("Oversampling")]->setValueNotifyingHost(float((k/17)%2));
            p->processBlock(b,m);
            check(p->getLatencySamples()==latency && latency>0,"Latency changed");
            if (channels==2) check(b.getMagnitude(1,0,257)==0,"Crosstalk");
            for (int i=0;i<257;++i)
            {
                const float v=b.getSample(0,i);
                check(std::isfinite(v) && std::abs(v)<2,"Invalid output");
                peak=std::max(peak,std::abs(v));
            }
        }
        check(peak>.01f,"Silent");
        std::cout << rate << " Hz, " << channels << " ch, latency " << latency << ", peak " << peak << std::endl;
        p->releaseResources();
    }
    return 0;
}
catch (const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
