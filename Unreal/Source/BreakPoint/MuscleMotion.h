#pragma once
#include "AttachedMass.h"
#include <array>

namespace Harbour
{
// Track the belly of each major limb segment between two fixed tendons.
// Tight muscle follows faster. The motion on screen is a small fraction
// of the freely moving mass and can never change the contact geometry.
struct MuscleMotion
{
    std::array<AttachedMass,8> Mass{};
    bool Warm{};

    static constexpr int Slot(int bone) {return 2*((bone-4)/3)+(bone-4)%3;}

    void Advance(const Vec (&j)[18],Vec stride,float strain)
    {
        for (int arm:{10,13})
        {
            const int leg=arm-6;
            const float taut=strain*(arm==13 ? 1.f : .68f);
            Mass[Slot(arm)].Step(Mix(j[arm],j[arm+1],.61f),stride,85.f+17.f*taut,0,.022f,!Warm);
            Mass[Slot(arm+1)].Step(Mix(j[arm+1],j[arm+2],.34f),stride,105.f+19.f*taut,0,.018f,!Warm);
            Mass[Slot(leg)].Step(Mix(j[leg],j[leg+1],.66f),stride,64.f,0,.025f,!Warm);
            Mass[Slot(leg+1)].Step(Mix(j[leg+1],j[leg+2],.29f),stride,74.f,0,.021f,!Warm);
        }
        Warm=true;
    }

    Vec Offset(int bone,Vec axis,float load) const
    {
        if (!Warm) return {};
        const Vec lag=Mass[Slot(bone)].Offset;
        // A bound fibre can shift across the bone, but has very little
        // give in the direction of the tendon.
        const Vec transverse=lag-axis*(.87f*lag.Dot(axis));
        return transverse*((bone<10 ? .19f : .206f)*(1-.36f*load));
    }

    static MuscleMotion Blend(const MuscleMotion& a,const MuscleMotion& b,float u)
    {
        if (!a.Warm || !b.Warm) return a;
        MuscleMotion result;
        result.Warm=true;
        for (size_t i=0;i<result.Mass.size();++i)
            result.Mass[i]=AttachedMass::Blend(a.Mass[i],b.Mass[i],u);
        return result;
    }
};
}
