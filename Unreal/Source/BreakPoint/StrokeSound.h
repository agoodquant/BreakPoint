#pragma once
#include "SoundBank.h"

namespace Harbour
{
// A single launch owns the attack and the body's resonance. Process the
// captured strike itself to retain the timing, pitch and character of
// each take. The input is the stereo pair after distance and reflections.
struct StrokeSound
{
    float Load{},Direction{};
    bool Close{};

    // Constant peak-gain band-pass. Filter state is local to one cue.
    struct Mode
    {
        float A,B,C,x{},xx{},y{},yy{};
        Mode(float frequency,float quality)
        {
            const float w=2*Pi*frequency/SampleRate;
            const float a=std::sin(w)/(2.f*quality);
            A=a/(1+a);
            B=2.f*std::cos(w)/(1+a);
            C=(a-1)/(1+a);
        }
        float Next(float v)
        {
            const float z=A*(v-xx)+B*y+C*yy;
            xx=x; x=v;
            yy=y; y=z;
            return z;
        }
    };

    static int16_t Output(float value)
    {
        // A soft knee on peaks only. Keep headroom for a simultaneous
        // landing and avoid changing the quiet tail of the recording.
        const float excess=std::abs(value)-26300.f;
        if (excess>0) value=std::copysign(26300.f+5500.f*excess/(5500.f+excess),value);
        return int16_t(value);
    }

    void Shape(Effect sound,std::vector<int16_t>& pair) const
    {
        if (Load<=0) return;
        const int count=int(pair.size()/2);
        if (sound==Effect::Air)
        {
            // The swing passes the microphone from the take-back side.
            // Preserve the stereo image of the two sides of the court.
            for (int i=0;i<count;++i)
            {
                const float q=std::clamp((float(i)/SampleRate-.036f)/.124f,0.f,1.f);
                const float pan=Direction*(Close?.34f:.154f)*Load*(1-2*q*q*(3-2*q));
                pair[2*i]=Output(pair[2*i]*(1-pan));
                pair[2*i+1]=Output(pair[2*i+1]*(1+pan));
            }
            return;
        }
        if (sound>Effect::Touch) return;
        Mode throat(115.f+14*Load,3.9f),bed(159.f+11*Load,4.7f),edge(2670.f,1.33f);
        const float power=Load*Load*(Close?1.31f:1.f);
        const float limit=Close?.19f:.136f;
        for (int i=0;i<count && i<SampleRate*limit;++i)
        {
            const float time=float(i)/SampleRate;
            const float fade=std::clamp((limit-time)*28.f,0.f,1.f);
            const float dry=.5f*(pair[2*i]+pair[2*i+1]);
            const float lift=std::clamp(time/.007f,0.f,1.f);
            const float lower=throat.Next(dry)*(.37f+.48f*lift)+bed.Next(dry)*(.17f+.30f*lift);
            const float attack=edge.Next(dry)*.21f*(1-lift);
            const float tone=power*fade*(lower+attack);
            for (int channel=0;channel<2;++channel)
            {
                auto& sample=pair[i*2+channel];
                sample=Output(sample+tone);
            }
        }
    }
};
}
