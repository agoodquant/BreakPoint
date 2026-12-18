#pragma once
#include "MatchSamples.h"

namespace Harbour
{
// Offline recorder for deterministic captures. It invokes the same stereo
// render and cue selection as live play, resampling pitched cues in place.
class AudioTrack
{
    SampleRack Samples;
    MatchMix Bus;
    std::vector<float> stereo;
    int events=0;
    int lastStrike=-1;
    static int Index(int tick) {return int((int64_t(tick)*SampleRate+60)/120);}
public:
    bool LoadContacts(const uint8_t* pcm,size_t bytes) {return Samples.LoadContacts(pcm,bytes);}
    bool LoadStands(const uint8_t* pcm,size_t bytes) { return Samples.LoadStands(pcm,bytes); }
    int CuesRecorded() const {return events;}
    int LastStrike() const {return lastStrike;}
    void Tick(int tick,const Session& match,const Controls& input,const Cues& cues)
    {
        Bus.Update(match,input,cues,Session::Step,[&](MatchMix::Cue sound)
        {
            ++events;
            if (cues.Contact && sound.Type<=Effect::Touch && sound.Gain>0)
                lastStrike=match.Game.Hits;
            const auto data=Samples.StereoFor(sound);
            const int count=int(data.size())/2;
            const int offset=Index(tick);
            const int length=int((count-1)/sound.Pitch);
            const size_t needed=2*size_t(offset+length+1);
            if (needed>stereo.size()) stereo.resize(needed);
            for (int i=0;i<length;++i)
            {
                const float start=i*sound.Pitch;
                const int frame=std::min(count-2,int(start));
                const float part=start-frame;
                for (int j=0;j<2;++j)
                {
                    const int k=2*frame+j;
                    stereo[2*(offset+i)+j]+=sound.Gain*(data[k]*(1-part)+part*data[k+2])/32768.f;
                }
            }
        });
    }

    std::vector<uint8_t> Wave(int ticks) const
    {
        const int frames=Index(ticks);
        const int bytes=frames*4;
        std::vector<uint8_t> file;
        file.reserve(44+bytes);
        const auto word=[&](int value)
        {
            file.push_back(uint8_t(value&255));
            file.push_back(uint8_t((value>>8)&255));
        };
        const auto integer=[&](int value) { word(value); word(value>>16); };
        const auto tag=[&](const char* name) {for (int k=0;k<4;++k) file.push_back(uint8_t(name[k]));};
        tag("RIFF"); integer(36+bytes); tag("WAVE"); tag("fmt "); integer(16); word(1); word(2);
        integer(SampleRate); integer(4*SampleRate); word(4); word(16); tag("data"); integer(bytes);
        for (int i=0;i<frames;++i)
        {
            const float fade=std::min({1.f,i/(.068f*SampleRate),(frames-i-1)/(.29f*SampleRate)});
            for (int j=0;j<2;++j)
            {
                const size_t k=2*size_t(i)+j;
                const float sample=k<stereo.size() ? stereo[k] : 0.f;
                word(int(31800.f*fade*std::tanh(1.93f*sample)));
            }
        }
        return file;
    }
};
}
