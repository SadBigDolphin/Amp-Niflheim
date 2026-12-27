#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>

namespace nifl
{
// Short cabinet FIR. Fixed storage, no FFT setup or worker in the callback.
// The writer owns one slot, the audio thread another. Bit 2 marks a new
// kernel in the exchange slot. Only the non-audio writer needs serialisation.
struct Kernel
{
    static constexpr int limit=4096;
    int size=0;
    float samples[2][limit]{};
};

class Impulse
{
    Kernel slots[3], previous;
    std::atomic<int> exchange{1};
    int writer=2, reader=0, position=0, ramp=0, duration=1;
    float sums[2][Kernel::limit]{};

    void add(int ch,const Kernel& kernel,float x)
    {
        using Ops=juce::FloatVectorOperations;
        const int n=std::min(kernel.size,Kernel::limit-position);
        Ops::addWithMultiply(sums[ch]+position,kernel.samples[ch],x,n);
        if (kernel.size>n)
            Ops::addWithMultiply(sums[ch],kernel.samples[ch]+n,x,kernel.size-n);
    }
public:
    void publish(const Kernel& k)
    {
        slots[writer]=k;
        writer=exchange.exchange(writer|4,std::memory_order_acq_rel)&3;
    }
    void startBlock()
    {
        if (ramp==0 && (exchange.load(std::memory_order_acquire)&4))
        {
            previous=slots[reader];
            reader=exchange.exchange(reader,std::memory_order_acq_rel)&3;
            ramp=duration;
        }
    }
    void reset(float rate)
    {
        duration=std::max(1,int(.016f*rate));
        ramp=0;
        startBlock();
        ramp=position=0;
        for (auto& channel:sums) std::fill_n(channel,Kernel::limit,0.f);
    }
    float run(int ch,float x,float fallback,bool active)
    {
        const auto& current=slots[reader];
        const float oldWeight=float(ramp)/duration;
        if (active)
        {
            if (current.size) add(ch,current,x*(1-oldWeight));
            if (ramp && previous.size) add(ch,previous,x*oldWeight);
        }
        const float y=sums[ch][position];
        sums[ch][position]=0;
        return y+fallback*((current.size?0.f:1-oldWeight)+(previous.size?0.f:oldWeight));
    }
    void advance()
    {
        if (++position==Kernel::limit) position=0;
        if (ramp) --ramp;
    }
};
}
