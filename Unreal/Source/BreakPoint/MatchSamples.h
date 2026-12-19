#pragma once
#include "MatchMix.h"
#include "ContactAudio.h"

namespace Harbour
{
// The renderer and game-footage recorder play the same cues and stereo field.
class SampleRack
{
    using Clip=std::vector<int16_t>;
    ContactAudio Contacts;
    std::array<std::array<Clip,3>,int(Effect::Count)> Takes;
    std::array<std::array<Clip,3>,2> Audience;
public:
    SampleRack()
    {
        for (int I=0;I<int(Effect::Count);++I)
        {
            const auto Voice=Effect(I);
            for (int T=0;T<(Voice<=Effect::Net ? 3 : 1);++T)
                Takes[I][T]=Synthesize(Voice,T);
        }
    }
    bool LoadContacts(const uint8_t* bytes,size_t count) {return Contacts.Load(bytes,count);}

    // A single public-domain audience recording, emitted from two banks
    // separated by the court. Each section has different early reflections.
    // The match decides how quickly the noise builds and subsides.
    bool LoadStands(const uint8_t* pcm,size_t bytes)
    {
        const int count=9*SampleRate/2;
        if (bytes!=size_t(count)*2 || !pcm) return false;
        std::vector<float> field(count);
        float rumble=0;
        for (int i=0;i<count;++i)
        {
            const float v=int16_t(pcm[i*2]+256*pcm[i*2+1])/32768.f;
            rumble+=.009f*(v-rumble);
            field[i]=v-rumble;
        }
        for (int level=0;level<2;++level)
            for (int k=0;k<3;++k)
            {
                const int frames=int((level ? 3.84f-.22f*k : 1.98f+.24f*k)*SampleRate);
                auto& pair=Audience[level][k];
                pair.resize(2*size_t(frames));
                const int skip=level ? k*SampleRate/5 : (8+4*k)*SampleRate/10;
                float high[2]{};
                for (int i=0;i<frames;++i)
                {
                    const int pos=skip+i;
                    const float rise=std::clamp((i-.062f*SampleRate)/(.167f*SampleRate),0.f,1.f);
                    const float fall=std::min(1.f,(frames-i-1)/((level?1.76f:1.36f)*SampleRate));
                    const float gain=std::sqrt(rise)*fall*fall*(3-2*fall);
                    for (int ch=0;ch<2;++ch)
                    {
                        const int delay=ch ? 1145+151*k : 2197-109*k;
                        const float diffuse=field[(pos+delay+count/3)%count];
                        const float echo=field[std::max(0,pos-delay)];
                        const float x=.71f*field[pos]+.37f*diffuse+.21f*echo;
                        high[ch]+=(level?.69f:.52f)*(x-high[ch]);
                        pair[i*2+ch]=int16_t(std::clamp(high[ch]*gain*34920.f,-31500.f,31500.f));
                    }
                }
            }
        return true;
    }

private:
    const Clip& Source(const MatchMix::Cue& cue,ContactAudio::Layers* layers) const
    {
        if (const auto* source=Contacts.Find(cue.Type,cue.Take,cue.Falling,layers)) return *source;
        const auto& voice=Takes[int(cue.Type)];
        return voice[cue.Take].empty()?voice[0]:voice[cue.Take];
    }

public:
    const Clip& operator[](const MatchMix::Cue& cue) const { return Source(cue,nullptr); }

    Clip StereoFor(const MatchMix::Cue& Cue) const
    {
        if (Cue.Type==Effect::Crowd || Cue.Type==Effect::Ovation)
        {
            const auto& live=Audience[Cue.Type==Effect::Ovation?1:0][Cue.Take];
            if (!live.empty()) return live;
        }
        ContactAudio::Layers layers;
        const auto& core=Source(Cue,&layers);
        Clip strike;
        if (Cue.Type<=Effect::Touch && Cue.Stroke.Load>0)
            strike=Cue.Stroke.Impact(Cue.Type,core,layers);
        const auto& Pcm=strike.empty()?core:strike;
        if (Cue.Source)
        {
            auto field=Cue.Source->Stereo(Pcm,Cue.Type);
            if (Cue.Type==Effect::Air) Cue.Stroke.Sweep(field);
            return field;
        }
        const int Count=int(Pcm.size());
        std::vector<int16_t> Stereo(size_t(Count)*2);
        const float Left=std::sqrt(1.f-Cue.Balance);
        const float Right=std::sqrt(1.f+Cue.Balance);
        int Delay=int(std::round(23.f*Cue.Balance));
        const bool Crowd=Cue.Type>=Effect::Crowd && Cue.Type<=Effect::Stadium;
        for (int I=0;I<Count;++I)
        {
            const int L=std::max(0,I-std::max(0,Delay));
            const int R=std::max(0,I+std::min(0,Delay));
            if (Crowd)
            {
                Stereo[I*2]=int16_t(.78f*Pcm[L]+.22f*Pcm[std::max(0,L-537)]);
                Stereo[I*2+1]=int16_t(.78f*Pcm[R]+.22f*Pcm[std::max(0,R-356)]);
            }
            else
            {
                Stereo[I*2]=int16_t(std::clamp(Left*Pcm[L],-32767.f,32767.f));
                Stereo[I*2+1]=int16_t(std::clamp(Right*Pcm[R],-32767.f,32767.f));
            }
        }
        if (Cue.Type==Effect::Air) Cue.Stroke.Sweep(Stereo);
        return Stereo;
    }
};
}
