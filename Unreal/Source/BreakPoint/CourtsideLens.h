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
