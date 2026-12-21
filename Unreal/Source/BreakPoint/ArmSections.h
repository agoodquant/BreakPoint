#pragma once
#include "TennisRig.h"
#include <array>
#include <vector>

namespace Harbour
{
// The two bind segments meet at u=1. The anatomical centre of the
// forearm can be more than a centimetre off the elbow-to-wrist line.
// Measure it on the full mesh and share it with every level of detail.
class ArmSections
{
    static constexpr int Rate=16,First=6,Last=30,Count=Last-First+1;
    struct Section
    {
        Vec Min{4,0,4},Max{-4,0,-4};
        void Include(Vec p)
        {
            Min.x=std::min(Min.x,p.x);
            Min.z=std::min(Min.z,p.z);
            Max.x=std::max(Max.x,p.x);
            Max.z=std::max(Max.z,p.z);
        }
    };
    std::array<Vec,Count> Centres[2]{};

    struct Site
    {
        int Side;
        float Along;
        Vec Point,Normal;
    };
    template<class Vertex>
    static Site Read(const Vertex& v)
    {
        const bool wrist=v.Segment==11 || v.Segment==14;
        const Vec p=wrist ? v.PositionA : Mix(v.PositionA,v.PositionB,v.Weight);
        const Vec n=wrist ? v.NormalA : Mix(v.NormalA,v.NormalB,v.Weight);
        const float u=(wrist ? 1.f : v.Weight)-p.y;
        return {int(v.Segment>=13),u,p,n};
    }

public:
    template<class Vertex>
    void Fit(const std::vector<Vertex>& vertices)
    {
        Section rings[2][Count];
        for (const auto& v:vertices)
        {
            if (v.Segment<10) continue;
            const auto s=Read(v);
            if (s.Along<.29f || s.Along>1.96f) continue;
            const int slot=int(Rate*s.Along+.5f)-First;
            // Overlap adjacent rows for sparse vertices along the ulna.
            for (int i=std::max(0,slot-1);i<=std::min(Count-1,slot+1);++i)
                rings[s.Side][i].Include(s.Point);
        }
        for (int side:{0,1})
        for (int i=0;i<Count;++i)
        {
            Vec sum{};
            float total=0;
            for (int k=std::max(0,i-1);k<=std::min(Count-1,i+1);++k)
            {
                const auto& ring=rings[side][k];
                if (ring.Max.x<=ring.Min.x || ring.Max.z<=ring.Min.z) continue;
                const float w=k==i ? 2.f : 1.f;
                sum=sum+(ring.Max+ring.Min)*(.5f*w);
                total+=w;
            }
            Centres[side][i]=sum*(1/std::max(1.f,total));
        }
    }

    struct SectionPoint
    {
        int Side;
        float Along;
        Vec Radial;
    };
    template<class Vertex>
    SectionPoint Locate(const Vertex& v) const
    {
        const auto s=Read(v);
        const float u=std::clamp(Rate*s.Along-First,0.f,float(Count-1));
        const int i=std::min(Count-2,int(u));
        const auto& rows=Centres[s.Side];
        const Vec c=Mix(rows[i],rows[i+1],u-i);
        // Keep fine anatomical ridges without letting a hard normal on
        // a UV cut produce an abrupt change in muscle direction.
        const Vec p=s.Point-c+s.Normal*.012f;
        return {s.Side,std::clamp(s.Along,0.f,2.2f),Vec{p.x,0,p.z}.Unit()};
    }
};
}
