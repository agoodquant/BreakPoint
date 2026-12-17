#pragma once
#include "SoundBank.h"
#include <cstring>

namespace Harbour
{
// Recorded rubber transients and modelled string response. Three takes per
// shot, plus three impact speeds per court for first and subsequent bounces.
// Keep identical indexing in Tools/court_audio.py and the two sound mixers.
class ContactAudio
{
    static constexpr int Variants=3,Speeds=3,Surfaces=3;
    static constexpr int Shots=int(Effect::Touch)+1;
    static constexpr int Count=Variants*(Shots+Speeds*Surfaces);
    static constexpr int Frames=SampleRate/2;
    using Clip=std::vector<int16_t>;
    std::array<Clip,Count> Clips;
    static_assert(Count==42 && int(Effect::Bounce)==Shots);
public:
    bool Load(const uint8_t* bytes,size_t size)
    {
        constexpr size_t Header=16;
        constexpr size_t Length=Frames*sizeof(int16_t);
        if (!bytes || size!=Header+Count*Length || std::memcmp(bytes,"BPA1",4)) return false;
        const uint32_t expected[3]={SampleRate,Frames,Count};
        if (std::memcmp(bytes+4,expected,sizeof(expected))) return false;
        for (int i=0;i<Count;++i)
        {
            Clips[i].resize(Frames);
            std::memcpy(Clips[i].data(),bytes+Header+i*Length,Length);
        }
        return true;
    }

    const Clip* Find(Effect effect,int take,float speed) const
    {
        if (Clips[0].empty() || effect>Effect::GrassBounce ||
            int(effect)<0 || take<0 || take>=Variants) return nullptr;
        int row=int(effect);
        if (effect>=Effect::Bounce)
        {
            const int surface=row-int(Effect::Bounce);
            const int level=speed<3.6f ? 0 : speed<6.85f ? 1 : 2;
            row=Shots+surface*Speeds+level;
        }
        return &Clips[row*Variants+take];
    }
};
}
