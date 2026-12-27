#include "Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace nifl
{
using namespace juce;
static AudioProcessorValueTreeState::ParameterLayout layout()
{
    AudioProcessorValueTreeState::ParameterLayout result;
    for (const auto& d:defs)
    {
        ParameterID id{d.id,1};
        if (d.kind==Kind::boolean)
            result.add(std::make_unique<AudioParameterBool>(id,d.name,d.initial>.5f));
        else if (d.kind==Kind::choice)
            result.add(std::make_unique<AudioParameterChoice>(id,d.name,StringArray(d.choices.data(),int(d.max)+1),int(d.initial)));
        else
            result.add(std::make_unique<AudioParameterFloat>(id,d.name,
                NormalisableRange<float>(d.min,d.max,d.step),d.initial,AudioParameterFloatAttributes().withLabel(d.unit)));
    }
    return result;
}
Processor::Processor() : AudioProcessor(BusesProperties()
    .withInput("Input",AudioChannelSet::stereo(),true)
    .withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"Niflheim",layout())
{
    for (int i=0;i<count;++i) raw[i]=state.getRawParameterValue(defs[i].id);
}
Settings Processor::settings() const
{
    Settings s{};
    for (int i=0;i<count;++i)
    {
        const auto& d=defs[i];
        auto x=raw[i]->load(std::memory_order_relaxed);
        s[i]=std::isfinite(x)?std::clamp(x,d.min,d.max):d.initial;
    }
    return s;
}
bool Processor::isBusesLayoutSupported(const BusesLayout& b) const
{
    auto s=b.getMainOutputChannelSet();
    return s==b.getMainInputChannelSet() && (s==AudioChannelSet::mono() || s==AudioChannelSet::stereo());
}
void Processor::prepareToPlay(double sr,int n)
{
    const ScopedLock lock(irLock);
    irRate=sr;
    if (irData.getSize()) setIR(irData,irName);
    engine.prepare(float(sr),n,settings());
    setLatencySamples(engine.latencySamples());
    peak.store(0);
}
void Processor::reset()
{
    engine.reset(settings());
    peak.store(0);
}
void Processor::processBlock(AudioBuffer<float>& b,MidiBuffer&)
{
    engine.process(b,settings());
    auto prev=peak.load();
    if (prev<engine.inputPeak()) peak.store(engine.inputPeak());
}
void Processor::processBlockBypassed(AudioBuffer<float>& b,MidiBuffer&)
{
    auto s=settings();
    s[power]=0;
    engine.process(b,s);
    peak.store(0);
}
static constexpr size_t maxBytes=4*1024*1024;
bool Processor::importIR(const File& file)
{
    MemoryBlock data;
    return file.getSize()>0 && file.getSize()<=maxBytes && file.loadFileAsData(data)
        && setIR(data,file.getFileName());
}
String Processor::getIRName() const
{
    const ScopedLock lock(irLock);
    return irName;
}
bool Processor::setIR(const MemoryBlock& data,const String& name)
{
    const ScopedLock lock(irLock);
    Kernel kernel;
    if (data.getSize())
    {
        if (data.getSize()>maxBytes) return false;
        WavAudioFormat format;
        std::unique_ptr<AudioFormatReader> r(format.createReaderFor(new MemoryInputStream(data,false),true));
        if (!r || r->lengthInSamples<=0 || r->numChannels<1 || r->numChannels>2
               || !(r->sampleRate>=8000 && r->sampleRate<=384000)) return false;
        const double ratio=r->sampleRate/irRate;
        const int n=int(std::min<int64>(r->lengthInSamples,int64(Kernel::limit*ratio)+32));
        AudioBuffer<float> src(int(r->numChannels),n);
        if (!r->read(&src,0,n,0,true,true)) return false;
        kernel.size=std::min(Kernel::limit,int(std::ceil(n/ratio)));
        double maxEnergy=0;
        // Windowed sinc resampling and a short taper for truncated files.
        const double cutoff=std::min(1.,1/ratio);
        for (int ch=0;ch<2;++ch)
        {
            double energy=0;
            auto* samples=src.getReadPointer(std::min(ch,src.getNumChannels()-1));
            for (int i=0;i<kernel.size;++i)
            {
                double t=i*ratio, sum=0;
                for (int j=std::max(0,int(t)-23);j<std::min(n,int(t)+25);++j)
                {
                    double a=MathConstants<double>::pi*(j-t), w=.5+.5*std::cos(a/24);
                    sum+=samples[j]*w*(std::abs(a)<1.e-9?cutoff:std::sin(a*cutoff)/a);
                }
                if (n/ratio>Kernel::limit) sum*=std::min(1.,(Kernel::limit-i)/64.);
                if (!std::isfinite(sum) || std::abs(sum)>1000) return false;
                kernel.samples[ch][i]=float(sum);
                energy+=sum*sum;
            }
            maxEnergy=std::max(maxEnergy,energy);
        }
        if (maxEnergy<1.e-12) return false;
        for (auto& channel:kernel.samples)
            FloatVectorOperations::multiply(channel,float(.42/std::sqrt(maxEnergy)),kernel.size);
    }
    if (&data!=&irData) irData=data;
    irName=data.getSize()?name:String{};
    engine.publishIR(kernel);
    return true;
}
void Processor::getStateInformation(MemoryBlock& data)
{
    auto tree=state.copyState();
    tree.setProperty("preset",preset.load(),nullptr);
    tree.setProperty("motion",animation.load(),nullptr);
    {
        const ScopedLock lock(irLock);
        tree.setProperty("wav",irData.toBase64Encoding(),nullptr);
        tree.setProperty("filename",irName,nullptr);
    }
    if (auto xml=tree.createXml()) copyXmlToBinary(*xml,data);
}
void Processor::setStateInformation(const void* data,int size)
{
    auto xml=getXmlFromBinary(data,size);
    if (!xml || !xml->hasTagName("Niflheim")) return;
    auto tree=ValueTree::fromXml(*xml);
    // 0.1.0 had a fixed 4x circuit. Only newly created instances start at Off.
    if (!tree.getChildWithProperty("id",defs[oversampling].id).isValid())
        tree.appendChild(ValueTree("PARAM",{{"id",defs[oversampling].id},{"value",1.f}}),nullptr);
    for (const auto& d:defs)
        if (!tree.getChildWithProperty("id",d.id).isValid())
            tree.appendChild(ValueTree("PARAM",{{"id",d.id},{"value",d.initial}}),nullptr);
    preset.store(std::clamp(int(tree.getProperty("preset",0)),0,int(std::size(presets))-1));
    animation.store(bool(tree.getProperty("motion",true)));
    MemoryBlock wav;
    auto encoded=tree["wav"].toString();
    if (encoded.length()>int(maxBytes*2) || encoded.getIntValue()<0 || encoded.getIntValue()>int(maxBytes)
        || !wav.fromBase64Encoding(encoded) || !setIR(wav,tree["filename"].toString()))
        setIR({},{});
    tree.removeAllProperties(nullptr);
    state.replaceState(tree);
}

class Editor final : public AudioProcessorEditor
{
    std::unique_ptr<Component> panel;
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p)
    {
        Bindings b{{},p.peak,p.preset,p.animation,
            [&p](const File& file){return p.importIR(file);},[&p]{return p.getIRName();}};
        for (int i=0;i<count;++i) b.params[i]=p.state.getParameter(defs[i].id);
        panel=makePanel(std::move(b));
        addAndMakeVisible(*panel);
        setResizable(true,true);
        getConstrainer()->setFixedAspectRatio(1.6);
        setResizeLimits(880,550,1920,1200);
        setSize(1120,700);
    }
    void resized() override
    {
        panel->setTransform(AffineTransform::scale(getWidth()/float(width),getHeight()/float(height)));
    }
};
AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new nifl::Processor; }
