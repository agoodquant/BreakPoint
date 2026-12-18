#pragma once
#include "CourtsideLens.h"

namespace Harbour
{
// A second courtside operator covers the walk between points. Frame the
// upper legs and free hand as well as the face. Follow the path on the
// ground so a breath, shrug or fist pump moves inside a stable frame.
class ReactionLens
{
    CameraSpring<Vec> Mark;
    float Side=1;
    int Last=-1;
public:
    CourtsideLens Update(const Player& p,int subject,float dt,bool cut)
    {
        const float forward=subject ? -1.f : 1.f;
        cut|=Last!=subject;
        Last=subject;
        // Prefer the free arm. When the player runs wide, look back
        // across the court from inside the doubles alley. Keep that
        // shoulder through the whole shot, even when crossing centre.
        if (cut) Side=std::abs(p.X)>2.15f ? (p.X<0 ? 1.f : -1.f) : -forward*p.Hand;
        Mark.Update({p.X,0,p.Z},15.f,dt,cut);
        const Vec spot=Mark.Position;
        const float scale=p.Scale();
        const float walk=Ease(.69f,2.29f,p.RestTime);
        const float atNet=1-Ease(2.6f,6.8f,std::abs(spot.z));
        const float lateral=.519f+.202f*atNet+.034f*walk;
        const float depth=std::sqrt(1-lateral*lateral);
        const float radius=4.87f-.234f*walk;
        const Vec look{Side*lateral,0,forward*depth};
        const Vec focus=spot+Vec{.052f*Side,1.334f*scale,.088f*forward};
        const Vec eye=focus+look*radius+Vec{0,.145f+.148f*atNet,0};
        const float halfHeight=.824f*scale;
        const float fov=360.f/Pi*std::atan((16.f/9.f)*halfHeight/4.87f);
        return {eye,focus,fov};
    }
};
}
