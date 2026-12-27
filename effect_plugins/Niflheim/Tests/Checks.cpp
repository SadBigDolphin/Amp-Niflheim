#include "../Source/Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
#include <chrono>

using namespace juce;
using namespace nifl;
using Buffer=AudioBuffer<float>;
static constexpr int sr=48000;
static void check(bool ok,String msg)
{
    if (!ok) throw std::runtime_error(msg.toStdString());
}
static void manifest(Processor& p)
{
    auto doc=JSON::parse(File::getCurrentWorkingDirectory().getChildFile("effect_plugins/Niflheim/parameters.json"));
    auto* list=doc["parameters"].getArray();
    check(list && list->size()==p.getParameters().size() && list->size()==nifl::count
        && doc["plugin"].toString()==p.getName() && doc["version"].toString()==JucePlugin_VersionString,"Manifest");
    StringArray names;
    auto near=[](float a,float b){return std::abs(a-b)<.0001f;};
    for (int i=0;i<list->size();++i)
    {
        auto& row=list->getReference(i);
        auto* q=p.state.getParameter(row["id"].toString());
        check(q && p.getParameters()[i]==q && q->getName(100)==row["name"].toString(),"Order or ID");
        auto name=q->getName(100);
        check(q->isAutomatable() && !names.contains(name,true) && row["description"].toString().isNotEmpty(),name);
        names.add(name);
        auto range=q->getNormalisableRange();
        check(near(q->convertFrom0to1(q->getDefaultValue()),float(row["default"])),name+" default");
        if (auto* choices=row["choices"].getArray())
        {
            check(row["type"]=="choice" && q->getNumSteps()==choices->size(),name);
            for (int j=0;j<choices->size();++j)
            {
                float v=float(j)/(choices->size()-1);
                check(q->getText(v,100)==(*choices)[j].toString() && near(q->convertFrom0to1(v),float(j)),name);
            }
        }
        else if (row["type"]=="bool") check(dynamic_cast<AudioParameterBool*>(q)!=nullptr,name);
        else check(row["type"]=="float" && near(range.start,row["min"]) && near(range.end,row["max"])
            && near(range.interval,row["step"]) && near(range.skew,row["skew"]) && q->getLabel()==row["unit"].toString(),name);
        for (float v:{0.f,.5f,1.f})
        {
            auto x=q->convertFrom0to1(v);
            check(near(q->convertFrom0to1(q->convertTo0to1(x)),x),name+" normalisation");
        }
    }
    std::cout << names.size() << " parameters verified\n";
}
static void wav(File path,const Buffer& data)
{
    auto file=path.createOutputStream();
    check(file && file->setPosition(0) && file->truncate().wasOk(),"WAV path");
    std::unique_ptr<OutputStream> stream(std::move(file));
    auto w=WavAudioFormat().createWriterFor(stream,AudioFormatWriterOptions()
        .withSampleRate(sr).withNumChannels(data.getNumChannels()).withBitsPerSample(24));
    check(w && w->writeFromAudioSampleBuffer(data,0,data.getNumSamples()),"WAV");
}
static Buffer phrase()
{
    // Synthetic picked strings. Repeated notes, a pedal tone and dissonant intervals.
    Buffer b(1,5*sr);
    b.clear();
    Random random(875);
    auto pick=[&](int start,int note,int len,float volume)
    {
        double f=440*std::pow(2.,(note-69)/12.)*(.998+.004*random.nextDouble());
        for (int h=1;h<43 && h*f<9300;++h)
        {
            double omega=MathConstants<double>::twoPi*h*f*std::sqrt(1+.000008*h*h)/sr;
            double level=volume*std::sin(h*.38)*std::sin(h*.71)/std::pow(h,.97);
            for (int i=0;i<len;++i)
            {
                double env=std::min({1.,i/27.,(len-i)/285.})*std::exp(-i*(2.+h*.81)/sr);
                b.addSample(0,start+i,float(env*level*std::sin(i*omega)));
            }
        }
        for (int i=0;i<420;++i) b.addSample(0,start+i,float((random.nextDouble()-.5)*.023*std::exp(-i/97.)));
    };
    int notes[]{52,55,54,53,52,59,58,55};
    for (int i=0;i<32;++i)
        pick(i*4500,notes[i/4],4590,.166f);
    for (int i=0;i<8;++i) pick(i*18000,40,17400,.101f);
    for (int i=0;i<3;++i)
    {
        pick(144000+12000*i,52,11800,.13f);
        pick(144000+12000*i,52+(i==0?1:i==1?11:6),11800,.12f);
    }
    pick(180000,40,51100,.2f);
    return b;
}
static void writeParam(Processor& p,int id,float x)
{
    auto* q=p.state.getParameter(defs[id].id);
    q->setValueNotifyingHost(q->convertTo0to1(x));
}
static void interfaceChecks(Processor& p,File out)
{
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto save=[&](String name)
    {
        FileOutputStream stream(out.getChildFile(name+".png"));
        stream.setPosition(0);
        stream.truncate();
        check(PNGImageFormat().writeImageToStream(ed->createComponentSnapshot(ed->getLocalBounds()),stream),"Snapshot");
    };
    auto click=[&](float x,float y)
    {
        Component* panel=ed->getChildComponent(0);
        auto now=Time::getCurrentTime();
        MouseEvent e(Desktop::getInstance().getMainMouseSource(),{x,y},ModifierKeys::leftButtonModifier,
            0,0,0,0,0,panel,panel,now,{x,y},now,1,false);
        panel->mouseDown(e);
        panel->mouseUp(e);
    };
    save("Niflheim");
    check(p.settings()[oversampling]==0,"New instance should use Off");
    click(488,36);
    check(p.settings()[oversampling]==1,"OS button 4x");
    click(379,641);
    check(p.settings()[mode]==0,"Mode switch");
    ed->setSize(880,550);
    save("Stock");
    click(280,661);
    check(p.settings()[power]==0,"Power switch");
    save("Dormant");
    click(280,661);
    click(379,641);
    click(1010,35);
    check(p.preset==1 && p.settings()[cabinet]==1 && p.settings()[hollow]==9,"Next preset");
    click(577,35);
    for (int k=0;k<int(std::size(presets));++k)
    {
        const auto& preset=presets[k];
        auto s=p.settings();
        check(s[oversampling]==1,"Preset must preserve oversampling");
        check(p.preset==k && s[mode]==float(preset.modified) && s[cabinet]==preset.cab,"Preset path");
        for (int i=0;i<11;++i) check(std::abs(s[presence+i]-preset.knobs[i])<.001f,"Preset knob");
        click(1010,35);
    }
    click(488,36);
    check(p.settings()[oversampling]==0,"OS button Off");
    ed->setSize(1440,900);
    click(877,929);
    save("Cab");
    click(701,346);
    check(p.settings()[cabinet]==1,"Cab selection");
    click(1048,933);
    click(355,412);
    check(p.settings()[eqOn]==1,"EQ");
    save("EQ");
    click(529,933);
    save("Gate");
    click(1101,39);
    check(!p.animation,"Motion");
    ed.reset();
    writeParam(p,gain,9.1f);
    ed.reset(p.createEditor());
    check(std::abs(p.settings()[gain]-9.1f)<.001f,"Closed editor automation");
    save("Reopened");
}
static bool same(const Buffer& a,const Buffer& b)
{
    return std::equal(a.getReadPointer(0),a.getReadPointer(0)+a.getNumSamples(),b.getReadPointer(0));
}
static void stateChecks(File out,const Buffer& di)
{
    auto a=std::make_unique<Processor>(),b=std::make_unique<Processor>();
    a->prepareToPlay(sr,128);
    b->prepareToPlay(sr,128);
    MemoryBlock old;
    a->getStateInformation(old);
    auto legacy=a->state.copyState();
    legacy.removeChild(legacy.getChildWithProperty("id","oversampling"),nullptr);
    MemoryBlock v010;
    AudioProcessor::copyXmlToBinary(*legacy.createXml(),v010);
    a->setStateInformation(v010.getData(),int(v010.getSize()));
    check(a->settings()[oversampling]==1,"Legacy 4x recall");
    writeParam(*a,mode,0);
    writeParam(*a,frost,1.4f);
    writeParam(*a,cabinet,3);
    a->animation=false;
    a->preset=3;
    Buffer impulse(1,147);
    impulse.clear();
    impulse.setSample(0,0,.8f);
    impulse.setSample(0,50,-.32f);
    auto file=out.getChildFile("TestImpulse.wav");
    wav(file,impulse);
    check(a->importIR(file),"IR load");
    MemoryBlock data;
    a->getStateInformation(data);
    check(file.deleteFile(),"Remove test IR");
    check(b->settings()==defaults() && b->getIRName().isEmpty(),"Instance isolation");
    b->setStateInformation(data.getData(),int(data.getSize()));
    check(a->settings()==b->settings() && !b->animation && b->preset==3 && b->getIRName()==file.getFileName(),"State");
    a->reset();
    b->reset();
    MidiBuffer m;
    Buffer u(di),v(di);
    a->processBlock(u,m);
    b->processBlock(v,m);
    check(same(u,v),"Embedded IR recall");
    a->setStateInformation(old.getData(),int(old.getSize()));
    check(a->settings()[oversampling]==0 && b->settings()[oversampling]==1,"OS recall isolation");
    a->reset();
    check(a->getIRName().isEmpty() && b->settings()[mode]==0 && b->getIRName().isNotEmpty(),"Reset isolation");
    auto s=b->settings();
    s[cabinet]=0;
    auto engine=std::make_unique<Engine>();
    engine->prepare(sr,128,s);
    Buffer stock(di);
    engine->process(stock,s);
    check(!same(u,stock),"IR must change output");
}

static void soundChecks(File out,const Buffer& di,int quality)
{
    auto s=defaults();
    s[oversampling]=float(quality);
    std::cout << (quality?"4x":"Off") << std::endl;
    auto e=std::make_unique<Engine>();
    e->prepare(sr,128,s);
    auto render=[&](const Settings& target)
    {
        Buffer audio(di);
        e->reset(target);
        e->process(audio,target);
        float peak=audio.getMagnitude(0,di.getNumSamples());
        check(std::isfinite(peak) && peak>.001f && peak<2,"Render peak");
        return audio;
    };
    Buffer modified=render(s);
    s[mode]=0;
    Buffer stock=render(s);
    check(!same(stock,modified),"Mode difference");
    for (int id=frost;id<=storm;++id)
    {
        auto alt=s;
        alt[id]=0;
        check(same(stock,render(alt)),"Stock changed");
        alt[mode]=1;
        check(!same(modified,render(alt)),"Mod inactive");
    }
    const int n=di.getNumSamples();
    Buffer demo(1,2*n);
    for (int j=0;j<2;++j)
    {
        auto& take=j?modified:stock;
        float rms=take.getRMSLevel(0,0,n);
        std::cout << (j?"Modified":"Stock") << " RMS " << Decibels::gainToDecibels(rms)
                  << " dBFS peak " << take.getMagnitude(0,n) << std::endl;
        demo.copyFrom(0,j*n,take,0,0,n);
        demo.applyGain(0,j*n,n,.14f/rms);
    }
    check(demo.getMagnitude(0,2*n)<1,"Demo clips");
    if (!quality) wav(out.getChildFile("Synthetic-DI.wav"),di);
    wav(out.getChildFile(quality?"Stock-Modified-4x.wav":"Stock-Modified.wav"),demo);

    s[power]=0;
    Buffer bypass=render(s);
    int latency=e->latencySamples();
    for (int i=0;i<n;++i)
        check(bypass.getSample(0,i)==(i<latency?0:di.getSample(0,i-latency)),"Latency-aligned bypass");
    std::cout << "Latency " << latency << " samples, tail " << e->tailSeconds() << " s\n";
    s=defaults();
    s[oversampling]=float(quality);
    e->reset(s);
    Buffer buf(2,128);
    auto t=std::chrono::steady_clock::now();
    float last=0,jump=0;
    for (int k=0;k<n/128;++k)
    {
        for (int c=0;c<2;++c) buf.copyFrom(c,0,di,0,k*128,128);
        s[mode]=float((k/9)%2);
        e->process(buf,s);
        for (int i=0;i<128;++i)
        {
            float x=buf.getSample(0,i);
            check(std::isfinite(x),"Non-finite");
            jump=std::max(jump,std::abs(x-last));
            last=x;
        }
    }
    std::cout << "Switching max step " << jump << ", stereo wall time for 5 s: "
              << std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count() << " s\n";
    check(jump<.65f,"Discontinuity");
}

static void automationChecks(const Buffer& di)
{
    auto a=std::make_unique<Engine>(),b=std::make_unique<Engine>();
    Settings s=defaults(),alt=s;
    s[mode]=alt[mode]=0;
    a->prepare(sr,97,s);
    b->prepare(sr,97,s);
    Random rng(914);
    for (int k=0;k<180;++k)
    {
        Buffer u(1,197),v(1,197);
        u.copyFrom(0,0,di,0,k*197,197);
        v.copyFrom(0,0,di,0,k*197,197);
        if (k<90)
            for (int id=frost;id<=storm;++id) alt[id]=rng.nextFloat()*10.f;
        if (k==100) s[mode]=alt[mode]=1;
        if (k==130) { s=alt; a->reset(s); b->reset(alt); }
        if (k==140) a->reset(s);
        a->process(u,s);
        b->process(v,alt);
        if (k<100 || (k>=130 && k<140)) check(same(u,v),"Stock automation or reset");
        if (k==110) check(!same(u,v),"Modified did not use latest settings");
        if (k==140) check(!same(u,v),"Independent engine histories");
    }
    for (int k=0;k<500;++k)
    {
        Buffer u(1,257);
        u.copyFrom(0,0,di,0,k*257,257);
        for (int j=0;j<nifl::count;++j)
            s[j]=rng.nextBool()?defs[j].min:defs[j].max;
        a->process(u,s);
        for (int i=0;i<257;++i)
            check(std::isfinite(u.getSample(0,i)),"Automation stability");
    }
}

static void oversamplingChecks()
{
    auto e=std::make_unique<Engine>();
    for (int rate:{16000,32000,44100,48000,96000,192000})
    {
        auto s=defaults();
        s[razor]=10;
        s[cabOn]=0;
        e->prepare(float(rate),91,s);
        const int latency=e->latencySamples();
        Buffer block(1,193);
        float last=0,jump=0;
        for (int k=0;k<200;++k)
        {
            s[oversampling]=float(k>=40 && k<110);
            for (int i=0;i<193;++i)
                block.setSample(0,i,.07f*std::sin(6.2831853f*117*(193*k+i)/rate));
            e->process(block,s);
            check(e->latencySamples()==latency && block.getMagnitude(0,193)>.01f,"OS switch dropout");
            for (int i=0;i<193;++i)
            {
                float v=block.getSample(0,i);
                check(std::isfinite(v) && std::abs(v)<1,"OS switch stability");
                jump=std::max(jump,std::abs(v-last));
                last=v;
            }
        }
        std::cout << rate << " Hz OS switch, max step " << jump << std::endl;
    }
}
int main() try
{
    ScopedJuceInitialiser_GUI gui;
    auto out=File::getCurrentWorkingDirectory().getChildFile("build/effect_plugins/Niflheim/checks");
    check(out.createDirectory().wasOk(),"Output folder");
    auto p=std::make_unique<Processor>();
    manifest(*p);
    interfaceChecks(*p,out);
    auto di=phrase();
    soundChecks(out,di,0);
    soundChecks(out,di,1);
    oversamplingChecks();
    automationChecks(di);
    stateChecks(out,di);
    std::cout << "All checks passed" << std::endl;
    return 0;
}
catch (const std::exception& ex) { std::cerr << ex.what() << std::endl; return 1; }
