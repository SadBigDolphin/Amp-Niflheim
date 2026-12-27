#pragma once
#include "Circuit.h"
#include "Impulse.h"
#include <juce_dsp/juce_dsp.h>

namespace nifl
{
class Engine
{
    using Block=juce::dsp::AudioBlock<float>;
    using Oversampler=juce::dsp::Oversampling<float>;
    Oversampler oversampler{2,2,Oversampler::filterHalfBandFIREquiripple,true,true};
    struct Amplifier
    {
        OnePole input;
        AmpPath stock,modified;
        template<bool native>
        float run(float x,const Settings& s,const AmpRate& amp)
        {
            x=valve(2.2f*input.high(x,amp.inputHP)+.09f)-valve(.09f);
            float a=stock.run<false,native>(x,s,amp);
            float b=modified.run<true,native>(x,s,amp);
            return mix(a,b,s[mode]);
        }
    };
    struct Channel
    {
        OnePole eqBass,eqAir;
        Filter eqBody;
        float detector=0,gate=0;
        Amplifier direct,highRate;
        Speaker speakers[3];
    } channel[2];
    struct Frame
    {
        Settings s;
        float blend[4],dry[2],aligned[2];
    };
    std::vector<Frame> frames;
    juce::AudioBuffer<float> delay,directDelay;
    juce::SmoothedValue<float> control[count],weight[4];
    AmpRate amp,nativeAmp;
    int warmup=0;
    CabinetRate cabinets[3]{{48000,0},{48000,1},{48000,2}};
    Tuning midBand{};
    float rate=48000,attack=0,decay=0,dark=0,lo=0,hi=0,peak=0;
    int pos=0,latency=0;
    Impulse impulse;

    static float internal(int i,float x)
    {
        if (i>=presence && i<=storm) return .1f*x;
        if (i==inputTrim || i==outputTrim || i==threshold || (i>=eqLow && i<=eqHigh))
            return juce::Decibels::decibelsToGain(x);
        if (i==releaseMs) return 4605.f/x;
        if (i==mic) return .01f*x;
        return x;
    }
    void target(const Settings& s,bool snap)
    {
        auto set=[snap](auto& v,float x)
        {
            if (snap) v.setCurrentAndTargetValue(x);
            else v.setTargetValue(x);
        };
        for (int i=0;i<count;++i)
            if (i!=oversampling) set(control[i],internal(i,s[i]));
        auto& quality=control[oversampling];
        float next=s[oversampling]>.5f?1.f:0.f;
        if (snap || next!=quality.getTargetValue())
        {
            warmup=0;
            // Only wake a cold path at an endpoint. A reversal mid-fade
            // continues with the existing state of both amplifiers.
            if (!snap && !quality.isSmoothing())
            {
                if (next>0) oversampler.reset();
                else directDelay.clear();
                for (auto& ch:channel)
                {
                    auto& cold=next>0?ch.highRate:ch.direct;
                    auto& live=next>0?ch.direct:ch.highRate;
                    cold=Amplifier{};
                    cold.stock.supply=live.stock.supply;
                    cold.modified.supply=live.modified.supply;
                }
                warmup=2*latency+int(rate*.004f);
            }
            if (next==quality.getCurrentValue()) quality.setCurrentAndTargetValue(next);
            else set(quality,next);
        }
        for (int i=0;i<4;++i) set(weight[i],i==int(s[cabinet])?1.f:0.f);
    }
    void processChunk(Block block)
    {
        const int n=int(block.getNumSamples()), channels=int(block.getNumChannels());
        auto& quality=control[oversampling];
        const bool runDirect=quality.isSmoothing() || quality.getCurrentValue()==0;
        const bool runHigh=quality.isSmoothing() || quality.getCurrentValue()==1;
        for (int i=0;i<n;++i)
        {
            auto& frame=frames[i];
            auto& s=frame.s;
            for (int k=0;k<count;++k)
                s[k]=(k==oversampling && warmup)?quality.getCurrentValue():control[k].getNextValue();
            if (warmup) --warmup;
            for (int k=0;k<4;++k) frame.blend[k]=weight[k].getNextValue();
            for (int c=0;c<channels;++c)
            {
                auto& ch=channel[c];
                auto& x=block.getChannelPointer(c)[i];
                if (!std::isfinite(x)) x=0;
                frame.dry[c]=delay.getSample(c,pos);
                delay.setSample(c,pos,x);
                x=std::clamp(x,-8.f,8.f)*s[inputTrim];
                peak=std::max(peak,std::abs(x));
                ch.detector=std::max(std::abs(x),ch.detector*decay);
                const float open=ch.detector>s[threshold]*(ch.gate>.5f?.68f:1.f)?1.f:0.f;
                ch.gate+=(open-ch.gate)*(open?attack:s[releaseMs]/rate);
                x*=mix(1,ch.gate,s[gateOn])*mix(1,.25118864f,s[sensitivity]);
                if (runDirect)
                {
                    frame.aligned[c]=directDelay.getSample(c,pos);
                    directDelay.setSample(c,pos,ch.direct.run<true>(x,s,nativeAmp));
                }
            }
            if (++pos==latency) pos=0;
        }
        if (runHigh)
        {
            auto up=oversampler.processSamplesUp(block);
            for (int c=0;c<channels;++c)
            {
                auto* data=up.getChannelPointer(c);
                for (int i=0;i<4*n;++i)
                    data[i]=channel[c].highRate.run<false>(data[i],frames[i/4].s,amp);
            }
            oversampler.processSamplesDown(block);
        }
        for (int i=0;i<n;++i)
        {
            const auto& f=frames[i];
            const auto& s=f.s;
            for (int c=0;c<channels;++c)
            {
                auto& ch=channel[c];
                auto& x=block.getChannelPointer(c)[i];
                if (runDirect) x=runHigh?mix(f.aligned[c],x,s[oversampling]):f.aligned[c];
                float cab=0,first=0;
                for (int j=0;j<3;++j)
                {
                    float y=ch.speakers[j].run(x,cabinets[j],j,s[mic],dark);
                    if (j==0) first=y;
                    cab+=f.blend[j]*y;
                }
                cab+=f.blend[3]*impulse.run(c,x,first,f.blend[3]>0);
                x=mix(x,cab,s[cabOn]);
                float eq=ch.eqBass.low(x,lo)*(s[eqLow]-1)
                        +ch.eqBody.run(x,midBand).band*(s[eqMid]-1)
                        +ch.eqAir.high(x,hi)*(s[eqHigh]-1);
                x=mix(f.dry[c],(x+s[eqOn]*eq)*s[outputTrim],s[power]);
            }
            impulse.advance();
        }
    }
public:
    void prepare(float sr,int blockSize,const Settings& s)
    {
        rate=std::max(16000.f,sr);
        frames.resize(std::clamp(blockSize,64,2048));
        oversampler.initProcessing(frames.size());
        latency=juce::roundToInt(oversampler.getLatencyInSamples());
        delay.setSize(2,latency);
        directDelay.setSize(2,latency);
        amp=AmpRate(rate*4);
        nativeAmp=AmpRate(rate);
        for (int i=0;i<3;++i) cabinets[i]=CabinetRate(rate,i);
        attack=pole(950,rate);
        decay=1-pole(14,rate);
        dark=pole(2440,rate);
        lo=pole(160,rate);
        hi=pole(3800,rate);
        midBand=Tuning::make(1000,.84f,rate);
        for (auto& v:control) v.reset(rate,.014);
        for (auto& v:weight) v.reset(rate,.024);
        reset(s);
    }
    void reset(const Settings& s)
    {
        for (auto& c:channel) c=Channel{};
        delay.clear();
        directDelay.clear();
        oversampler.reset();
        impulse.reset(rate);
        target(s,true);
        pos=0;
        peak=0;
    }
    void process(juce::AudioBuffer<float>& buffer,const Settings& s)
    {
        juce::ScopedNoDenormals guard;
        peak=0;
        if (frames.empty() || buffer.getNumChannels()<1 || buffer.getNumChannels()>2) return;
        target(s,false);
        impulse.startBlock();
        Block block(buffer);
        for (size_t i=0;i<block.getNumSamples();i+=frames.size())
            processChunk(block.getSubBlock(i,std::min(frames.size(),block.getNumSamples()-i)));
    }
    int latencySamples() const { return latency; }
    double tailSeconds() const { return .25+Kernel::limit/double(rate); }
    float inputPeak() const { return peak; }
    void publishIR(const Kernel& kernel) { impulse.publish(kernel); }
};
}
