#pragma once
#include "Roster.h"
#include "TennisRig.h"

namespace Harbour
{
// Court coordinates in metres. Slide along a constant-radius arc near
// the sideline. Moving the endpoint without compensating its depth zooms
// unexpectedly and can put the camera inside the umpire's chair.
struct CourtsideLens
{
    Vec Eye,Focus;
    float Fov;
    // Orbit in court metres. End boards sit at 18.85 m, with line
    // judges and cameras in front of them. Keep a little room behind
    // the lens. Ray clipping preserves the direction of the drag.
    static float ClearFraction(Vec focus,Vec ray,bool study)
    {
        float keep=1.f;
        const auto plane=[&](float distance,float advance)
        {
            if (advance>.0001f) keep=std::min(keep,distance/advance);
        };
        plane(17.60f-focus.z,ray.z);
        plane(17.60f+focus.z,-ray.z);
        plane(10.25f-focus.x,ray.x);
        plane(10.25f+focus.x,-ray.x);
        plane(focus.y-.36f,-ray.y);
        // The near-net comparison feed looks across the umpire's chair.
        if (study) plane(5.74f+4.51f*Ease(5.5f,10.f,std::abs(focus.z))-focus.x,ray.x);
        return std::clamp(keep,.01f,1.f);
    }

    static float Reframe(float degrees,float keep)
    {
        // Preserve the width of the plane through the subject.
        if (keep>=1.f) return degrees;
        const float half=std::tan(degrees*Pi/360.f);
        return std::min(109.f,std::atan(half/keep)*360.f/Pi);
    }

    static CourtsideLens Follow(const Player& p,int subject,bool serving,float overhead)
    {
        const float end=subject==0 ? 1.f : -1.f;
        const float net=1-Ease(3.1f,9.65f,std::abs(p.Z));
        const float lateral=5.12f+.61f*net;
        const float margin=4.62f+.94f*Ease(8.6f,11.7f,std::abs(p.Z));
        const float across=std::min(lateral,margin-p.X);
        const float length=std::sqrt(7.65f*7.65f-across*across);
        const float aim=serving?1.54f:1.124f+.242f*overhead;
        const float gap=net*(1.81f-.46f*overhead);
        const float width=serving?45.5f:34.f+5.6f*overhead;
        const float depth=p.Z+.24f*end;
        const float scale=p.Scale();
        return {{p.X+across,1.395f+gap,depth+length*end},
                {p.X,aim*scale,depth},width+(scale-1)*29.f};
    }
};
}
