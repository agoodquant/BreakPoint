#pragma once
#include "SoundBank.h"
#include <cstring>

namespace Harbour
{
// BPA2 stores four aligned layers for each contact. The remaining rows
// hold bounces by court and speed, then three passes through the air.
// See Tools/court_audio.py. Only the authoring tool decodes recordings.
class ContactAudio
{
    static constexpr int Variants=3,Speeds=3,Surfaces=3;
    static constexpr int Strikes=int(Effect::Bounce)*Variants;
    static constexpr int Bounce=4*Strikes;
    static constexpr int Air=Bounce+Variants*Speeds*Surfaces;
    static constexpr int Count=Air+Variants;
    static constexpr int Frames=SampleRate/2;
    using Clip=std::vector<int16_t>;
    std::array<Clip,Count> Clips;
    static_assert(Count==102 && int(Effect::Bounce)==int(Effect::Touch)+1);
public:
    // The core plays even when no extra weight or brush is requested.
    struct Layers
    {
        const int16_t* Punch{};
        const int16_t* Brush{};
        const int16_t* Edge{};
    };

    bool Load(const uint8_t* bytes,size_t size)
    {
        constexpr size_t Header=16;
        constexpr size_t Length=Frames*sizeof(int16_t);
        if (!bytes || size!=Header+Count*Length || std::memcmp(bytes,"BPA2",4)) return false;
        const uint32_t expected[3]={SampleRate,Frames,Count};
        if (std::memcmp(bytes+4,expected,sizeof(expected))) return false;
        for (int i=0;i<Count;++i)
        {
            Clips[i].resize(Frames);
            std::memcpy(Clips[i].data(),bytes+Header+i*Length,Length);
        }
        return true;
    }

    const Clip* Find(Effect effect,int take,float speed,Layers* layers=nullptr) const
    {
        if (layers) *layers={};
        if (Clips[0].empty() || int(effect)<0 || take<0 || take>=Variants) return nullptr;
        if (effect==Effect::Air) return &Clips[Air+take];
        if (effect>Effect::GrassBounce) return nullptr;
        if (effect>=Effect::Bounce)
        {
            const int surface=int(effect)-int(Effect::Bounce);
            const int level=speed<3.6f ? 0 : speed<6.85f ? 1 : 2;
            return &Clips[Bounce+(surface*Speeds+level)*Variants+take];
        }
        const int index=int(effect)*Variants+take;
        if (layers)
            *layers={Clips[Strikes+index].data(),Clips[2*Strikes+index].data(),Clips[3*Strikes+index].data()};
        return &Clips[index];
    }
};
}
