#pragma once
#include "TennisRig.h"

namespace Harbour
{
// A court shoe bends across the metatarsals. The last 7 cm can stay
// against the surface as the ankle rolls out of a step. Positions and
// normals use the same circular section, with a rigid heel and toe box.
struct ShoeRoll
{
    static constexpr float Sole=-.084f;
    static constexpr float Begin=.079f, End=.139f, Pad=.109f;
    static constexpr float Clear=.00082f;
    float Bend{},Sin{},Cos=1,Raise{},Advance{};

    static float Arch(float z)
    {
        const float toe=Ease(.115f,.223f,z);
        return .013f*toe*toe+.004f*(1-Ease(-.088f,-.045f,z));
    }

    static float Rubber(float z)
    {
        return Sole+Arch(z)+.007f*Ease(-.012f,.032f,z)*(1-Ease(.04f,.092f,z));
    }

    static float Pitch(const Frame& shoe)
    {
        return std::asin(std::clamp(-shoe.front.y,-1.f,1.f));
    }

    ShoeRoll()=default;
    explicit ShoeRoll(float pitch)
    {
        // A curved forefoot can flatten against the ground at the start
        // of the push. Once the shoe has flexed fully the toes roll off.
        Bend=std::clamp(.961f*pitch,0.f,.454f);
        if (Bend<.0001f) { Bend=0; return; }
        Sin=std::sin(Bend);
        Cos=std::cos(Bend);
        Raise=Sin/(1+Cos)*(End-Begin)*Sin/Bend;
        Advance=(End-Begin)*Sin/Bend;
    }

    void Flex(Vec& point,Vec& normal) const
    {
        if (Bend==0 || point.z<=Begin) return;
        const float h=point.y-Sole;
        const float d=std::max(0.f,point.z-End);
        float s=Sin,c=Cos,raise=Raise,move=Advance;
        if (point.z<End)
        {
            const float a=(point.z-Begin)*(Bend/(End-Begin));
            s=std::sin(a);
            c=std::cos(a);
            move=(End-Begin)*s/Bend;
            raise=move*s/(1+c);
        }
        point.y=Sole+raise+h*c+d*s;
        point.z=Begin+move+d*c-h*s;
        const float y=normal.y;
        normal.y=y*c+normal.z*s;
        normal.z=normal.z*c-y*s;
    }

    Vec Local(float z) const
    {
        Vec p{0,Rubber(z),z},n{};
        Flex(p,n);
        return p;
    }
    // Evaluate the underside of the actual tread, including both rocker
    // curves. The floor constraint is in metres of unscaled rig space.
    float Support(const Frame& shoe) const
    {
        const bool toe=shoe.front.y<=0;
        float base=0;
        constexpr float fore[]={.108f,.117f,.123f,.13f,.136f,.142f,.15f,.16f,.174f,.19f,.201f,.212f};
        constexpr float rear[]={-.088f,-.082f,-.075f,-.067f,-.06f,-.055f,-.05f,-.045f};
        auto press=[&](float z)
        {
            const Vec p=Local(z);
            base=std::max(base,-(p.y*shoe.up.y+p.z*shoe.front.y));
        };
        if (toe) for (float z:fore) press(z);
        else for (float z:rear) press(z);
        return base+Clear;
    }
};
}
