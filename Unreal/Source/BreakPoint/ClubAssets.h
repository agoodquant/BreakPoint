#pragma once
#include "StrokePose.h"
#include <cstdint>
#include <cstring>
#include <vector>

namespace Harbour
{
// Fixed-width little-endian geometry written by Tools/venue.py.
struct Reader
{
    const uint8_t* bytes;
    size_t remaining;
    template<class T> bool Take(T& value)
    {
        if (remaining<sizeof(T)) return false;
        std::memcpy(&value,bytes,sizeof(T));
        bytes+=sizeof(T);
        remaining-=sizeof(T);
        return true;
    }
    bool Header(const char* id)
    {
        char magic[4];
        return Take(magic) && !std::memcmp(magic,id,4);
    }
};
struct SkinVertex
{
    Vec point,normal;
    float u{},v{};
    uint8_t primary{},secondary{};
    float mix{};
    void Transform(const Rig& rig,const Pose& pose, Vec& position, Vec& direction) const
    {
        auto skin=[&](int j) { return pose.joint[j]+pose.bone[j].Apply(point-rig.bind[j]); };
        position=skin(primary);
        direction=pose.bone[primary].Apply(normal);
        if (mix>0)
        {
            position=Mix(position,skin(secondary),mix);
            direction=Mix(direction,pose.bone[secondary].Apply(normal),mix);
        }
    }
};
struct Section
{
    Vec tint;
    std::vector<int32_t> indices;
    std::vector<SkinVertex> vertices;
};
struct Athlete
{
    Rig rig{};
    std::vector<Section> parts;
    bool Load(Reader data)
    {
        int32_t n,count;
        if (!data.Header("BPP2") || !data.Take(rig) || !data.Take(n) || n<1 || n>500000) return false;
        std::vector<SkinVertex> source(n);
        for (auto& v:source)
            if (!data.Take(v.point) || !data.Take(v.normal) || !data.Take(v.u) || !data.Take(v.v) ||
                !data.Take(v.primary) ||
                !data.Take(v.secondary) || !data.Take(v.mix) || v.primary>=17 || v.secondary>=17) return false;
        if (!data.Take(count) || count<=0 || count>128) return false;
        parts.resize(count);
        for (auto& part:parts)
        {
            int32_t size;
            if (!data.Take(part.tint) || !data.Take(size) || size<3 || size>3000000 || size%3) return false;
            std::vector<int32_t> remap(n,-1);
            part.indices.resize(size);
            for (auto& index:part.indices)
            {
                int32_t old;
                if (!data.Take(old) || old<0 || old>=n) return false;
                if (remap[old]<0)
                {
                    remap[old]=int32_t(part.vertices.size());
                    part.vertices.push_back(source[old]);
                }
                index=remap[old];
            }
        }
        // The calf narrows beneath the knitted cuff. Leave the ankle and
        // shoe untouched so the sock stays outside the skin while running.
        for (auto& v:parts.front().vertices)
        {
            float cuff=Ease(-.61f,-.66f,v.point.y)*(1-Ease(-.77f,-.83f,v.point.y));
            v.point.z*=1-.29f*cuff;
            v.point.x-=(v.point.x-.104f*Sign(v.point.x))*.21f*cuff;
        }
        return !data.remaining;
    }
};
template<class Visitor> bool LoadClub(Reader data,Visitor visit)
{
    int32_t count;
    if (!data.Header("BPC1") || !data.Take(count) || count<1 || count>128) return false;
    for (int32_t part=0;part<count;++part)
    {
        Vec tint;
        int32_t n,m;
        if (!data.Take(tint) || !data.Take(n) || !data.Take(m) || n<3 || n>1000000 || m<1 || m>2000000) return false;
        std::vector<Vec> vertices(n);
        std::vector<int32_t> indices(3*m);
        for (Vec& v:vertices) if (!data.Take(v)) return false;
        for (int32_t& i:indices) if (!data.Take(i) || i<0 || i>=n) return false;
        visit(part,tint,vertices,indices);
    }
    return !data.remaining;
}
}
