#pragma once
#include "LightCapsule.h"
#include <vector>

namespace Harbour
{
// A soft footprint of the moving hand for the close ball material. Read
// the fitted skin once per frame. The shader only needs twelve centres
// in world axes, independent of the angular velocity of the ball.
struct PalmLight
{
    static constexpr int Count=12;
    struct Site { int Vertex,Zone; };
    std::vector<Site> Skin;
    Vec Pads[Count]{};
    LightCapsule Ball{{},{},BallMotion::Radius};
    bool Active{};

    static int Zone(Vec p)
    {
        // Classify the open hand once. A curling fingertip cannot jump
        // into a neighbouring finger's group when the two come together.
        if (p.z>.034f && p.x<.105f && p.y>.024f) return p.x<.068f ? 2 : 3;
        if (p.x<.081f) return p.y>.015f ? 0 : 1;
        const int finger=p.y>.037f ? 0 : p.y>.011f ? 1 : p.y>-.016f ? 2 : 3;
        const float tip[]={.121f,.138f,.131f,.114f};
        return 4+2*finger+int(p.x>tip[finger]);
    }

    template<class Mesh>
    void Bind(const Mesh& vertices)
    {
        Skin.clear();
        for (int i=0;i<int(vertices.size());++i)
        {
            const auto& v=vertices[i];
            if (v.Segment==11 && v.Weight>.95f) Skin.push_back({i,Zone(v.PositionB)});
        }
    }

    template<class Read>
    void Measure(Vec ball,float scale,Read read)
    {
        Active=false;
        Ball=LightCapsule(ball,ball,BallMotion::Radius/scale);
        // A single closest vertex can alternate between joints. Use
        // proximity-weighted directions, retaining the nearest distance.
        struct Spot { Vec Axis{}; float Nearest=.0802f; };
        Spot spots[Count];
        for (const auto site:Skin)
        {
            const Vec delta=(read(site.Vertex)-ball)*scale;
            const float d2=delta.Dot(delta);
            if (d2>=.0802f*.0802f) continue;
            const float distance=std::sqrt(d2);
            const float nearPad=1-Ease(.033f,.0802f,distance);
            const float support=nearPad*nearPad;
            auto& zone=spots[site.Zone];
            zone.Axis=zone.Axis+delta*(support*support);
            zone.Nearest=std::min(zone.Nearest,distance);
        }
        for (int i=0;i<Count;++i)
        {
            const auto& site=spots[i];
            const float radius=i<2 ? .0149f : i<4 ? .0104f : .0088f;
            Pads[i]={};
            if (site.Axis.Dot(site.Axis)<1.e-10f) continue;
            Pads[i]=site.Axis.Unit()*((site.Nearest+radius)/scale);
            Active=true;
        }
    }

    float Shade(float existing,Vec point,Vec normal) const
    {
        return Active ? existing+(1-existing)*.776f*Ball.Cover(point,normal) : existing;
    }
};
}
