#pragma once
#include "ShoulderDrape.h"

namespace Harbour
{
// Each strip runs from the waistband to the armhole. Use its measured
// span and shear after the arm and the moving hem have pulled on it.
// An extended flank pulls flat. The other flank has cloth to gather.
struct RibFolds
{
    float Lower,Middle,Upper,Slack,Outboard,Pitch;

    RibFolds(Vec seam,Vec tangent,float x,float z,float twist,float raise)
    {
        const float side=x*x;
        const float span=seam.Length();
        const float rest=.346f+.026f*side-.007f*z;
        const float squeeze=1-Ease(rest-.061f,rest+.047f,span);
        const float shear=std::clamp(seam.Dot(tangent)*3.7f,-1.f,1.f);
        Outboard=Ease(.078f,.966f,std::abs(x));
        Slack=(.195f+.805f*squeeze)*(.46f+.54f*Outboard);
        const float diagonal=x*(.039f*twist+.016f*shear);
        const float drag=.019f*raise*side;
        Lower=.064f+.043f*z*z+.014f*x*z-diagonal+drag;
        Middle=.147f+.064f*side+.023f*x*z-.45f*diagonal+drag-.023f*z;
        Upper=.216f+.074f*side-.024f*z*z+.014f*x+.26f*diagonal+drag;
        Pitch=1.f+.195f*squeeze;
    }

    static float Buckle(float t)
    {
        // A rounded crest and a shallower return under it.
        return ShoulderDrape::Peak(t)-.47f*ShoulderDrape::Peak((t+1.1f)*.88f);
    }

    float Lift(float h) const
    {
        const float edge=Ease(.008f,.063f,h)*(1-Ease(.278f,.339f,h));
        const float low=Buckle((h-Lower)*(22.f*Pitch));
        const float mid=Buckle((h-Middle)*(28.f*Pitch));
        const float high=Buckle((h-Upper)*(26.f*Pitch));
        return Slack*edge*(.0079f*low+.0106f*mid+.0082f*Outboard*high);
    }
};
}
