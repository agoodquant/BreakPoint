#pragma once

#include "Flight.h"
#include <array>
#include <cstdint>
#include <vector>

namespace Harbour
{
enum class Effect
{
    Serve, Drive, Spin, Cut, Lob, Touch, Bounce, ClayBounce, GrassBounce,
    Brake, ClaySlide, GrassSlide, Step, ClayStep, GrassStep, Air, Tape, Net,
    Crowd, Ovation, Hush, Stadium, Choose, Start, Count
};
constexpr int SampleRate=44100;

// Local effects and a fallback for missing field recordings. Render the
// resonators before play with a random stream separate from the match.
namespace Acoustics
{
// Leave headroom for coincident effects. A soft knee keeps hot attacks
// from breaking up when the closer microphone takes more of the signal.
inline int16_t Peak(float sample)
{
    const float excess=std::abs(sample)-26300.f;
    if (excess<=0) return int16_t(sample);
    return int16_t(std::copysign(26300.f+5500.f*excess/(5500.f+excess),sample));
}

class Recording
{
    uint32_t state;
    float Random()
    {
        state=1664525*state+1013904223;
        return float(state>>8)/16777216.f;
    }
    float Range(float a,float b) {return a+(b-a)*Random();}
    float White() {return 2*Random()-1;}
    std::vector<float> sound;
    static constexpr float Tau=2*Pi;
    static constexpr float Dt=1.f/SampleRate;
    int Size() const {return int(sound.size());}
    void Length(float seconds) { sound.assign(size_t(seconds*SampleRate),0); }

    // Exponentially decaying mode. A stretched ball or string bed starts
    // above its free frequency and relaxes rapidly after the collision.
    void Ring(float delay,float hz,float life,float volume,float bend=.04f,float rise=.00042f)
    {
        const int start=int(delay*SampleRate);
        int count=std::min(Size()-start,int(7*life*SampleRate));
        float phase=0,relax=1,gain=volume;
        float step=Tau*hz*Dt,decay=std::exp(-Dt/life);
        float onset=Dt/rise;
        for (int i=0;i<count;++i)
        {
            phase+=step*(1+bend*relax);
            sound[start+i]+=std::sin(phase)*gain*std::min(1.f,i*onset);
            relax*=.9952f;
            gain*=decay;
        }
    }

    // Difference of two one-pole filters, excited by a new impulse each time.
    void Scatter(float delay,float life,float gain,float high,float low,float rise=.00055f)
    {
        const int start=int(delay*SampleRate);
        int count=std::min(Size()-start,int(7*life*SampleRate));
        const float decay=std::exp(-Dt/life);
        float a=0,b=0,onset=Dt/rise;
        for (int i=0;i<count;++i)
        {
            float input=White();
            a+=high*(input-a);
            b+=low*(input-b);
            sound[start+i]+=(a-b)*gain*std::min(1.f,i*onset);
            gain*=decay;
        }
    }

    void Impact(Effect e)
    {
        Length(.57f);
        bool serve=e==Effect::Serve,cut=e==Effect::Cut,touch=e==Effect::Touch;
        const bool lob=e==Effect::Lob;
        float pressure=serve?1.1f:touch?.69f:cut?.81f:lob?.76f:e==Effect::Spin?.94f:1.f;
        float pitch=pressure*Range(.972f,1.029f);
        // Rubber compression, frame recoil, main and cross string modes.
        Ring(.00025f,193*pitch,.018f,.57f,.57f);
        Ring(.00224f,109*pitch,.032f,.19f,.32f);
        Ring(.00075f,303*pitch,.013f,.44f,.55f);
        Ring(.00208f,574*pitch,.042f,.235f,.22f);
        Ring(.0013f,609*pitch,.033f,.14f,.20f);
        // String-bed slap and the airy cut across the felt. Strike location
        // shifts the relative strengths of the upper modes between takes.
        Ring(.00073f,Range(935,1107),.022f,.10f,.09f);
        Ring(.00345f,Range(1720,2080),.012f,.075f,.03f);
        Scatter(.00008f,.0018f,serve?2.11f:touch?.54f:1.42f,.98f,.31f,.0001f);
        Ring(.0022f,847*pitch,.024f,.11f,.12f);
        Ring(.0021f,1114*pitch,.014f,.14f,.12f);
        Ring(.0014f,1517*pitch,.009f,.079f,.07f);
        Ring(.0014f,2017*pitch,.012f,.05f,.02f);
        Scatter(0,.0057f,1.46f,.95f,.11f,.00031f);
        Scatter(.00184f,.011f,1.26f,.57f,.029f);
        Scatter(.0041f,.032f,.51f,.17f,.016f);
        if (lob)
        {
            Ring(.0023f,441*pitch,.041f,.29f,.098f);
            Ring(.0035f,612*pitch,.028f,.14f,.087f);
            Scatter(.001f,.021f,.29f,.54f,.11f);
        }
        if (!touch && !cut && !lob)
        {
            Scatter(.0064f,.0062f,.65f,.87f,.21f);
            Ring(.0043f,2840*pitch,.0038f,.24f,.38f);
        }
        if (e==Effect::Spin || cut)
        {
            Scatter(.001f,.024f,.94f,.96f,.43f);
            Scatter(.008f,.033f,.55f,.62f,.06f);
            for (int k=0;k<7;++k)
                Scatter(.003f+k*.00234f,.0036f,.42f,.94f,.12f);
        }
        if (serve)
        {
            Scatter(.002f,.025f,.69f,.32f,.012f);
            Ring(.0014f,451,.022f,.34f,.14f);
        }
    }

    void Bounce(Effect e)
    {
        Length(.44f);
        bool grass=e==Effect::GrassBounce,clay=e==Effect::ClayBounce;
        float pitch=(grass?.79f:clay?.90f:1.f)*Range(.964f,1.036f);
        Ring(.0013f,146*pitch,.023f,.74f,.66f);
        Ring(.0008f,213*pitch,.012f,.51f,.82f);
        Ring(.002f,361*pitch,.013f,.29f,.42f);
        Ring(.0004f,634*pitch,.0076f,.32f,.23f);
        Scatter(.00018f,.009f,grass?.42f:1.f,.71f,.16f);
        Scatter(.00061f,.019f,.76f,.24f,.017f);
        if (clay || grass)
            Scatter(.0021f,.031f,grass?.50f:.72f,grass?.32f:.84f,.16f);
        if (!grass && !clay) Ring(.0039f,902,.0061f,.14f);
    }

    void Foot(Effect e)
    {
        bool hard=e==Effect::Brake || e==Effect::Step;
        bool clay=e==Effect::ClaySlide || e==Effect::ClayStep;
        bool plant=e==Effect::Step || e==Effect::ClayStep || e==Effect::GrassStep;
        Length(plant?.29f:.49f);
        // Heel to toe: low heel transient, then a shorter midsole slap.
        Ring(.0011f,102,.024f,.52f,.27f);
        Ring(.0038f,73,.019f,.42f,.12f);
        Scatter(.0003f,.016f,1.41f,.23f,.01f);
        Scatter(.017f,.010f,.97f,hard?.76f:.44f,.066f);
        Ring(.018f,269,.016f,.18f);
        if (!hard)
        {
            const float span=plant?.05f:.24f;
            int grains=plant?14:92;
            for (int i=0;i<grains;++i)
            {
                float p=Random();
                Scatter(.0048f+p*span,.0035f,Range(.25f,.76f)*(1-p*.77f),clay?.81f:.51f,.14f);
            }
            Scatter(.009f,span*.69f,.98f,clay?.79f:.36f,clay?.21f:.052f,span*.29f);
        }
        if (!plant && hard)
        {
            // Slip-stick rubber. Interrupt and re-excite the partials as
            // the foot pivots on the front inside edge.
            float phase=0,drift=0;
            const float f=Range(918,1892);
            const float length=Range(.067f,.169f),slide=Range(-330.f,461.f);
            for (int i=0;i<int(length*SampleRate);++i)
            {
                const float t=i*Dt;
                const float p=t/length;
                drift+=.016f*(White()-drift);
                phase+=Dt*Tau*(f+slide*p+66*std::sin(88*t)+657*drift+129*White());
                float press=.62f+.38f*std::sin(94*t+.43f);
                float tone=.18f*std::sin(phase)+.071f*std::sin(phase*1.996f)+.125f*White();
                sound[i+798]+=tone*std::sin(Pi*std::sqrt(p))*press;
            }
        }
    }

    void Stands(Effect e)
    {
        bool cheer=e==Effect::Crowd || e==Effect::Ovation;
        bool big=e==Effect::Ovation, ambient=e==Effect::Stadium;
        const float seconds=ambient?6.f:big?3.52f:cheer?2.32f:1.14f;
        Length(seconds);
        float air=0,mid=0,bass=0;
        for (int i=0;i<Size();++i)
        {
            float t=Dt*i,noise=White();
            air+=.33f*(noise-air);
            mid+=.069f*(noise-mid);
            bass+=.019f*(noise-bass);
            // Ambient beds use equal-power crossfades. A gasp has a short
            // front edge and no applause, a winner blooms over a longer tail.
            float attack=std::min(1.f,t/(ambient?.71f:cheer?.29f:.132f));
            float release=std::min(1.f,(seconds-t)/(ambient?.71f:cheer?1.31f:.79f));
            float env=std::sin(1.5707963f*attack*release);
            float body=.62f*mid+.24f*bass+(cheer?.18f:.08f)*(air-mid);
            sound[i]+=env*body*(.76f+.19f*std::sin(4.18f*t)+.051f*std::cos(41.7f*t));
        }
        // A moving cluster of distant vowel resonances above the diffuse sound.
        for (int k=0;k<(big?43:23);++k)
        {
            float seed=Range(0,Tau),rise=Range(.038f,.31f),start=Range(.05f,seconds*.39f);
            float life=Range(.29f,seconds*.61f);
            float hz=Range(264,595);
            float phase=seed;
            int first=int(start*SampleRate);
            int count=std::min(Size()-first,int(life*SampleRate));
            for (int i=0;i<count;++i)
            {
                float t=i*Dt,p=float(i)/count;
                float wobble=1+rise*std::sin(4.6f*p)+.013f*std::sin(27*t+seed);
                phase+=hz*Tau*Dt*(wobble+.043f*White());
                float voiced=std::sin(phase)+.53f*std::sin(2*phase+.42f)+.31f*std::sin(3*phase);
                sound[first+i]+=.026f*voiced*std::sin(p*Pi);
            }
        }
        if (!cheer) return;
        for (int k=0;k<(big?66:36);++k)
        {
            float left=Range(.10f,.66f);
            float period=Range(.209f,.381f);
            float level=Range(.054f,.355f);
            for (float t=left;t<seconds-.18f;t+=period+Range(-.026f,.049f))
            {
                float g=level*std::min(1.f,(seconds-.18f-t)*1.05f)*Range(.54f,1.16f);
                float pitch=Range(632,1586);
                Scatter(t,.0086f,g,.86f,.058f);
                Scatter(t+.002f,.016f,g*.46f,.61f,.042f);
                Ring(t,pitch,.0061f,g*.41f,.12f);
            }
        }
        if (big)
        {
            for (int k=0;k<2;++k)
            {
                float phase=0;
                int start=int((.52f+k*.35f)*SampleRate);
                for (int i=0;i<SampleRate/4;++i)
                {
                    float u=i*4*Dt;
                    phase+=Tau*Dt*(1691+341*std::sin(2.7f*u)+9*White());
                    sound[start+i]+=.035f*std::sin(phase)*std::sin(Pi*u);
                }
            }
        }
    }

    void Air()
    {
        Length(.31f);
        const float life=Range(.032f,.039f);
        const float centre=Range(.092f,.103f);
        float bass=0,low=0,high=0,treble=0;
        for (int i=0;i<Size();++i)
        {
            const float t=(i*Dt-centre)/life;
            const float envelope=std::exp(-.72f*t*t);
            const float tone=.061f+.152f*envelope;
            const float x=White();
            bass+=.024f*(x-bass);
            low+=tone*(x-low);
            high+=.51f*(x-high);
            treble+=.887f*(x-treble);
            sound[i]=envelope*((low-bass)+.155f*(treble-high));
        }
    }

    void Net(Effect e)
    {
        Length(.51f);
        bool tape=e==Effect::Tape;
        Scatter(0,.017f,1.18f,.76f,.032f);
        for (int i=0;i<14;++i)
        {
            const float t=Range(.004f,.072f);
            Scatter(t,.016f,.29f,.55f,.058f);
            Ring(t,Range(138,406),.026f,.09f);
        }
        Ring(.001f,88,.048f,.32f);
        if (tape)
        {
            Ring(.001f,221,.027f,.48f,.29f);
            Ring(.004f,415,.021f,.29f,.31f);
            Ring(.006f,917,.034f,.13f,.06f);
        }
    }

    void Menu(Effect e)
    {
        Length(.42f);
        Ring(.001f,642,.020f,.32f);
        Ring(.001f,963,.018f,.21f);
        Scatter(0,.004f,.52f,.77f,.09f);
        if (e==Effect::Start)
        {
            Ring(.024f,856,.049f,.31f,.003f);
            Ring(.053f,1284,.069f,.13f,.003f);
            Ring(.024f,214,.065f,.18f);
        }
    }

    void Reflect()
    {
        // A short, bright reflection off the near wall followed by the
        // quieter, low-passed returns off the stands on either side.
        float low=0;
        for (int i=0;i<Size();++i)
        {
            float tap=0;
            if (i>=1784) sound[i]+=.114f*sound[i-1784];
            if (i>=2467) tap+=.104f*sound[i-2467];
            if (i>=3354) tap+=.061f*sound[i-3354];
            if (i>=5280) tap+=.076f*sound[i-5280];
            if (i>=6614) tap+=.049f*sound[i-6614];
            if (i>=8189) tap+=.032f*sound[i-8189];
            low+=.43f*(tap-low);
            sound[i]+=low;
        }
    }
public:
    explicit Recording(uint32_t seed):state(seed) {}
    std::vector<int16_t> Make(Effect effect)
    {
        if (effect<=Effect::Touch) Impact(effect);
        else if (effect<=Effect::GrassBounce) Bounce(effect);
        else if (effect<=Effect::GrassStep) Foot(effect);
        else if (effect==Effect::Air) Air();
        else if (effect<=Effect::Net) Net(effect);
        else if (effect<=Effect::Stadium) Stands(effect);
        else Menu(effect);
        if (effect<=Effect::Net) Reflect();
        // Remove DC and subsonic rumble before normalizing individual takes.
        float mean=0;
        for (float& y:sound)
        {
            mean+=.0034f*(y-mean);
            y-=mean;
        }
        float peak=.001f;
        for (float y:sound) peak=std::max(peak,std::abs(y));
        // Soft limiting retains space above a strike for an overlapping
        // footstep and the first reflection from the stand.
        std::vector<int16_t> pcm(sound.size());
        for (int i=0;i<Size();++i)
        {
            float wet=sound[i]/peak;
            wet*=std::min(1.f,(Size()-1-i)/327.f);
            pcm[i]=int16_t(27000.f*wet*(1.39f-.39f*wet*wet));
        }
        return pcm;
    }
};
}

inline std::vector<int16_t> Synthesize(Effect effect,int variant=0)
{
    // The lob is new. Preserve the noise sequences of the other voices.
    const auto seed=effect==Effect::Lob ? uint32_t(Effect::Count)-1u :
        uint32_t(effect)-uint32_t(effect>Effect::Lob);
    Acoustics::Recording room(3571u+15389u*seed+29191u*uint32_t(variant));
    return room.Make(effect);
}
}
