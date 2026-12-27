#pragma once
#include "Parameters.h"
#include <algorithm>
#include <cmath>

namespace nifl
{
inline float mix(float a,float b,float t) noexcept { return (1-t)*a+t*b; }
inline float pole(float hz,float sr) { return 1-std::exp(-6.2831853f*hz/sr); }

struct OnePole
{
    float z=0;
    float low(float x,float a) { return z+=a*(x-z); }
    float high(float x,float a) { return x-low(x,a); }
};

// Topology-preserving state variable filter. Band output has unity peak.
struct Tuning
{
    float a,b,c,k;
    static Tuning make(float hz,float q,float sr)
    {
        float g=std::tan(3.14159265f*std::min(.44f,hz/sr)), k=1/q;
        float a=1/(1+g*(g+k));
        return {a,g*a,g*g*a,k};
    }
};
struct Filter
{
    float v1=0,v2=0;
    struct Output { float low,band,high; };
    Output run(float x,const Tuning& t)
    {
        float diff=x-v2;
        float b=t.a*v1+t.b*diff;
        float l=v2+t.b*v1+t.c*diff;
        v1=2*b-v1;
        v2=2*l-v2;
        return {l,t.k*b,x-t.k*b-l};
    }
};

struct AmpRate
{
    float inputHP,bright,interstage,dc,low,high,feedback,transformer,attack,scale;
    explicit AmpRate(float sr=192000)
        : inputHP(pole(48,sr)),bright(pole(1850,sr)),interstage(pole(65,sr)),dc(pole(24,sr)),
          low(pole(245,sr)),high(pole(2070,sr)),feedback(pole(2640,sr)),
          transformer(pole(11900,sr)),attack(pole(38,sr)),scale(6.2831853f/sr) {}
};

// A bounded transfer curve with unity small-signal slope. Subtract each
// stage's idle output so that a bias change cannot inject a DC step.
inline float valve(float x)
{
    x=std::clamp(x,-3.f,3.f);
    const float xx=x*x;
    return x*(27+xx)/(27+9*xx);
}
struct AmpPath
{
    OnePole coupling,edge,plate,block,dc,body,air,loop,iron,output;
    Filter notch;
    float supply=0,feedback=0;

    template<bool mod,bool native>
    float run(float x,const Settings& s,const AmpRate& r)
    {
        const float ice=mod?s[frost]:.16f, sand=mod?s[grit]:.35f;
        const float bite=mod?s[razor]:.25f, scoop=mod?s[hollow]:0.f;
        const float wind=mod?s[storm]:0.f;
        const float drive=s[gain];
        x*=.08f+8.5f*drive*drive*drive;
        x=coupling.high(x,r.scale*(58+305*ice*ice));
        x=valve(3.1f*x+.12f)-valve(.12f);
        x+=edge.high(x,r.bright)*(.18f+1.6f*bite);
        float plateCoeff=r.scale*(4900+5100*bite);
        if constexpr (native)
        {
            // Match the decay of four substeps. Using the 4x integrator
            // directly at host rate can put its pole outside the unit circle.
            float p=1-.25f*plateCoeff;
            plateCoeff=1-(p*p)*(p*p);
        }
        x=plate.low(x,plateCoeff);
        const float bias=.19f+1.14f*sand;
        x=valve(3.05f*block.high(x,r.interstage)+bias)-valve(bias);
        x=dc.high(x,r.dc);
        if constexpr (mod) x=valve(2.7f*x-.16f)+valve(.16f);
        x=valve(1.12f*x);

        // Interacting three-band approximation. Treble loading reduces
        // the low branch and the mid control fills the stack's notch.
        const float t=s[treble],m=s[middle],b=s[bass];
        const float low=body.low(x,r.low), high=air.high(x,r.high);
        const float mid=x-low-high;
        x=low*(.21f+1.53f*b)*(1-.28f*t)+mid*(.23f+.92f*m)*(1-.13f*b)
            +high*(.18f+1.47f*t);
        const float g=.5f*r.scale*(725-350*scoop);
        const float k=1.24f-.42f*scoop, a=1/(1+g*(g+k));
        x-=notch.run(x,{a,g*a,g*g*a,k}).band*(.32f-.24f*m+.57f*scoop);

        // Long-tailed pair, feedback from the transformer and two opposing
        // output banks. Supply follows load more slowly on recovery.
        float fb=feedback-s[presence]*.96f*loop.high(feedback,r.feedback);
        float phase=valve(x*(.35f+2.45f*s[master])-(.44f-.27f*wind)*fb);
        phase*=s[master]*2.7f/(1+supply*(.36f+2.45f*wind));
        float push=.5f*(valve(phase+.23f)-valve(-phase+.23f));
        supply+=(std::abs(push)-supply)*(std::abs(push)>supply?r.attack:r.scale*(5.4f-4.6f*wind));
        feedback=iron.low(push,r.transformer);
        return output.high(feedback,r.inputHP)*(mod?.52f:.402f);
    }
};

struct CabinetRate
{
    Tuning resonance,cone,honk,cut,roll;
    CabinetRate(float sr,int type)
    {
        resonance=Tuning::make(type==1?103.f:88.f,1.04f,sr);
        cone=Tuning::make(type==1?1650.f:type==2?2750.f:3460.f,1.85f,sr);
        honk=Tuning::make(type==2?1410.f:690.f,1.2f,sr);
        cut=Tuning::make(type==0?5400.f:type==1?4090.f:4720.f,.77f,sr);
        roll=Tuning::make(type==0?6600.f:5800.f,.69f,sr);
    }
};
struct Speaker
{
    Filter resonance,cone,honk,cut,roll;
    OnePole ribbon;
    float run(float x,const CabinetRate& c,int type,float blend,float dark)
    {
        x=resonance.run(x,c.resonance).high;
        x+=honk.run(x,c.honk).band*(type==2?.44f:type==1?.16f:-.32f);
        x+=cone.run(x,c.cone).band*(type==1?.26f:.64f);
        x=roll.run(cut.run(x,c.cut).low,c.roll).low;
        return mix(x,1.07f*ribbon.low(x,dark),blend);
    }
};
}
