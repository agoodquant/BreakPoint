#pragma once
#include "TennisRig.h"

namespace Harbour
{
// The artist's hand axes differ between players. Recover the neutral
// rotation from the same skin normals expressed in both bone frames.
struct WristMount
{
    Frame Palm;
    bool Fitted{};

    template<class Mesh>
    void Fit(const Mesh& vertices,int side)
    {
        const int joint=11+3*side;
        Vec a{},b{};
        Fitted=false;
        for (const auto& v:vertices)
        {
            if (v.Segment!=joint) continue;
            if (a.Dot(a)<.5f)
            {
                a=v.NormalA.Unit();
                b=v.NormalB.Unit();
                continue;
            }
            const Vec c=a.Cross(v.NormalA),d=b.Cross(v.NormalB);
            if (c.Dot(c)<.8f || d.Dot(d)<.8f) continue;
            const Vec x=c.Unit(),y=d.Unit();
            // A left palm has the opposite handedness in bind space.
            auto transfer=[&](Vec n)
            {
                return b*n.Dot(a)+y.Cross(b)*n.Dot(x.Cross(a))+y*(n.Dot(x)*(side ? 1.f : -1.f));
            };
            Palm={transfer({1,0,0}),transfer({0,1,0}),transfer({0,0,1})};
            Fitted=true;
            return;
        }
    }
};

// Separate forearm rotation from wrist flexion. Mixing the two bone
// endpoints directly can flatten the heel of the hand on a full finish.
struct WristTurn
{
    float Cos=1,Sin{},Bend{};
    Vec Hinge;

    void Set(const WristMount& rest,const Frame& arm,const Frame& hand)
    {
        if (!rest.Fitted) return;
        const Vec x=hand.Apply(rest.Palm.right),z=hand.Apply(rest.Palm.front);
        const Vec y=hand.Apply(rest.Palm.up);
        // Project the twist onto the arm. Keep it as a unit pair so
        // a turn across 180 degrees is continuous in reverse replay too.
        const float c=x.Dot(arm.right)+z.Dot(arm.front);
        const float s=z.Dot(arm.right)-x.Dot(arm.front);
        const float r=std::sqrt(c*c+s*s);
        if (r<.001f) return;
        Cos=c/r;
        Sin=s/r;
        Bend=std::max(0.f,2*(1-y.Dot(arm.up)));
        Hinge=arm.up.Cross(y).Unit();
    }

    void Roll(float weight,Vec& point,Vec& normal) const
    {
        // Bring the forearm around before it meets the palm. Bound the
        // correction when the two axes point in opposite directions.
        const float t=Ease(0,.38f,weight);
        const float c=1+t*(Cos-1),s=t*Sin;
        const float k=1.f/std::sqrt(std::max(.59f,c*c+s*s));
        auto turn=[&](Vec v){return Vec{k*(c*v.x+s*v.z),v.y,k*(c*v.z-s*v.x)};};
        point=turn(point);
        normal=turn(normal);
    }

    void Flex(float weight,Vec wrist,Vec& point,Vec& normal) const
    {
        // Restore part of the radius lost to the chord on the outside
        // of a bend. Leave room for soft tissue on the compressed side.
        if (Bend<=.001f) return;
        const float chord=std::max(.4f,1-Bend*weight*(1-weight));
        const float k=.5f*(1.f/std::sqrt(chord)-1)*Ease(.05f,.33f,weight);
        const Vec r=point-wrist;
        point=point+(r-Hinge*r.Dot(Hinge))*k;
        normal=(normal+(normal-Hinge*normal.Dot(Hinge))*k).Unit();
    }
};
}
