#pragma once
#include <algorithm>
#include <cmath>

namespace Harbour
{
// All dimensions refer to the outer edge of the painted line. The disk
// intersection at a corner is radial, never an expanded rectangular box.
struct LineReview
{
    static constexpr float Singles=4.115f,Baseline=11.885f,ServiceLine=6.4f,PrintRadius=.014f;
    struct Decision
    {
        float Margin,X,Z;
    };

    struct Limits {float Left,Right,End;};
    static Limits Bounds(int receiver,bool serving,int side)
    {
        const int sign=receiver==1 ? 1 : -1;
        const float left=serving && sign*side<0 ? -.026f : -Singles;
        const float right=serving && sign*side>0 ? .026f : Singles;
        return {left,right,sign*(serving ? ServiceLine : Baseline)};
    }

    static Decision Mark(float x,float z,int receiver,bool serving,int side,float radius=PrintRadius)
    {
        const auto area=Bounds(receiver,serving,side);
        const float direction=receiver==1 ? 1.f : -1.f;
        const float along=direction*z;
        const float lo=area.Left,hi=area.Right,end=direction*area.End;
        const float across=std::max(lo-x,x-hi),deep=along-end;
        const bool corner=across>0 && deep>0;
        const float distance=corner ? std::hypot(across,deep) : std::max(across,deep);
        const float margin=radius-distance;
        if (along<margin) return {along,x,0.f};
        const float edge=lo-x>x-hi ? lo : hi;
        if (corner) return {margin,edge,end*direction};
        if (across>deep) return {margin,edge,z};
        return {margin,x,end*direction};
    }
};
}
