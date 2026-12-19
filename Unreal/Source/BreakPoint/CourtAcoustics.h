#pragma once
#include "SoundBank.h"

namespace Harbour
{
// A pair of courtside microphones behind the baseline. Keep the direct
// sound on the strike frame. Only the reflections travel the extra path
// to each wall. The existing mono takes supply the late, diffuse tail.
struct CourtAcoustics
{
    float X,Z;
    float Depth() const {return std::clamp((Z+12.f)/24.f,0.f,1.f);}
    float Balance() const {return std::clamp(X*(.082f-.031f*Depth()),-.52f,.52f);}

    std::vector<int16_t> Stereo(const std::vector<int16_t>& pcm,Effect type) const
    {
        const int count=int(pcm.size());
        std::vector<int16_t> out(size_t(count)*2);
        const float pan=Balance(),depth=Depth();
        const bool foot=type>=Effect::Brake && type<=Effect::GrassStep;
        const float cutoff=(foot?.847f:.968f)-.418f*depth;
        const float wet=(foot?.081f:.117f)*(.80f+.57f*depth);
        const float left=std::sqrt(1.f-pan),right=std::sqrt(1.f+pan);
        const int lead=int(std::round(23.f*pan));
        auto path=[](float x,float z){return std::sqrt(x*x+(z+17.6f)*(z+17.6f)+3.1f*3.1f);};
        const float direct=path(X,Z);
        auto delay=[&](float x,float z)
        {
            return std::max(1,int((path(x,z)-direct)*(SampleRate/343.f)+.5f));
        };
        const int dl=delay(-25.2f-X,Z),dr=delay(25.2f-X,Z);
        const int endWall=delay(X,37.7f-Z);
        const int al=std::max(0,lead),ar=std::max(0,-lead);
        float nearL=0,nearR=0,bankL=0,bankR=0;
        auto at=[&](int i){return i>=0 ? float(pcm[i]) : 0.f;};
        auto limit=[type](float sample)
        {
            if (type<=Effect::Touch) return Acoustics::Peak(sample);
            return int16_t(std::clamp(sample,-32767.f,32767.f));
        };
        for (int i=0;i<count;++i)
        {
            nearL+=cutoff*(at(i-al)-nearL);
            nearR+=cutoff*(at(i-ar)-nearR);
            const float end=.56f*at(i-endWall);
            // The side banks return to the nearer channel first.
            bankL+=.388f*(at(i-dl)+end-.426f*at(i-dr-293)-bankL);
            bankR+=.388f*(at(i-dr)+end-.426f*at(i-dl-293)-bankR);
            const float tail=std::min(1.f,(count-1-i)/355.f);
            out[2*i]=limit((left*nearL+wet*bankL)*tail);
            out[2*i+1]=limit((right*nearR+wet*bankR)*tail);
        }
        return out;
    }
};
}
