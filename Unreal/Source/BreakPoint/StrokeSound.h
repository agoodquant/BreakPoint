#pragma once
#include "ContactAudio.h"
#include "StringImpact.h"

namespace Harbour
{
// One contact has one onset. The captured ball, frame and felt layers
// share that onset and are mixed before distance, pan and reflections.
struct StrokeSound
{
    float Load{},Direction{};
    bool Close{};
    float Power=.75f,Ready=1.f,Spin=.32f;
    int Take=-1;

    static Effect Voice(Stroke kind,bool serve)
    {
        if (serve) return Effect::Serve;
        switch (kind)
        {
        case Stroke::Topspin: return Effect::Spin;
        case Stroke::Slice: return Effect::Cut;
        case Stroke::Lob: return Effect::Lob;
        case Stroke::Drop: return Effect::Touch;
        default: return Effect::Drive;
        }
    }

    static StrokeSound Contact(Effect voice,const StringImpact& hit,float speed)
    {
        StrokeSound sound;
        // Return pace alone misses the energy of a hard serve blocked back
        // softly. Keep that load, but let a late turn shorten the response.
        sound.Load=hit.Hitter>=0 ? hit.Strength : std::clamp(speed/176.f,.14f,1.f);
        const float pace=std::clamp(speed/Profile(voice).FullSpeed,0.f,1.f);
        sound.Power=.69f*pace+.31f*sound.Load;
        sound.Ready=.15f*hit.Preparation+.20f*hit.Timing+.65f*hit.Preparation*hit.Timing;
        sound.Spin=.78f*std::min(1.f,hit.SpinRPM/3550.f)+.22f*std::abs(hit.Brush);
        if (hit.Hitter>=0)
        {
            // Replaying the same contact should recover the same take.
            // Steps, bounces, UI sounds and seeks cannot change the choice.
            const auto& at=hit.Origin;
            sound.Take=int(997.f*std::abs(at.x)+733.f*std::abs(at.y)+137.f*std::abs(at.z))%3;
        }
        return sound;
    }

    float Gain(Effect voice) const
    {
        const float energy=.258f+.725f*Power;
        return Profile(voice).Gain*energy*(.73f+.27f*Ready);
    }
    float Pitch() const { return .916f+.096f*Power+.018f*Ready; }

private:
    // FullSpeed is a reference in km/h for this family. The other values
    // weight the overall level, compression of the ball and string scrape.
    struct Colour { float FullSpeed,Gain,Punch,Friction; };
    static Colour Profile(Effect sound)
    {
        switch (sound)
        {
        case Effect::Serve: return {210.f,1.f,.54f,.38f};
        case Effect::Spin:  return {124.f,.95f,.53f,.57f};
        case Effect::Cut:   return {112.f,.89f,.18f,.82f};
        case Effect::Lob:   return {96.f,.84f,.41f,.33f};
        case Effect::Touch: return {92.f,.65f,.12f,.19f};
        default:            return {145.f,1.f,.49f,.12f};
        }
    }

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

public:
    std::vector<int16_t> Impact(Effect voice,const std::vector<int16_t>& core,
                                const ContactAudio::Layers& layers) const
    {
        const auto profile=Profile(voice);
        const float pop=.63f+.33f*Ready;
        const float punch=profile.Punch*(.12f+.88f*Power*Power)*(.19f+.81f*Ready);
        const float brush=profile.Friction*(.61f+.45f*Spin)*(.72f+.28f*Power)*(.81f+.19f*Ready);
        const float edge=(.46f+.16f*Load)*(1.f-Ready);
        Mode throat(116.f+17.f*Load,3.9f),bed(154.f+21.f*Load,4.7f);
        const float sustain=Load*Load*Ready*profile.Punch*(Close?1.15f:.85f);
        // A clean strike carries weight after the first snap. A checked
        // racket gives early and leaves a much shorter, hollow clack.
        float low=0;
        const float brilliance=.48f+.22f*Ready+.29f*Power;
        std::vector<int16_t> mono(core.size());
        for (size_t i=0;i<core.size();++i)
        {
            float dry=pop*core[i];
            if (layers.Punch)
                dry+=punch*layers.Punch[i]+brush*layers.Brush[i]+edge*layers.Edge[i];
            low+=brilliance*(dry-low);
            const float time=float(i)/SampleRate;
            const float release=std::clamp((time-.006f)/.053f,0.f,1.f);
            const float lift=std::min(1.f,time/.007f);
            const float body=throat.Next(dry)*(.36f+.48f*lift)+bed.Next(dry)*(.16f+.32f*lift);
            const float tail=1.f-.76f*(1.f-Ready)*release;
            mono[i]=Acoustics::Peak(tail*(low+sustain*body));
        }
        return mono;
    }

    void Sweep(std::vector<int16_t>& pair) const
    {
        if (Load<=0) return;
        // The swing passes the microphone from the take-back side.
        for (int i=0;i<int(pair.size()/2);++i)
        {
            const float q=std::clamp((float(i)/SampleRate-.036f)/.124f,0.f,1.f);
            const float pan=Direction*(Close?.34f:.154f)*Load*(1-2*q*q*(3-2*q));
            pair[2*i]=Acoustics::Peak(pair[2*i]*(1-pan));
            pair[2*i+1]=Acoustics::Peak(pair[2*i+1]*(1+pan));
        }
    }
};
}
