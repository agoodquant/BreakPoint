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
    Vec Station{};
    float Side=1;
    int Last=-1;
public:
    // Start the close reaction just ahead of the longest reach. This
    // keeps the face in the first sun shadow cascade throughout the
    // walk, including under the visor. Distances here are in metres.
    static constexpr float PortraitNear(float focusDistance)
    {
        return std::max(.10f,focusDistance-2.15f);
    }

    // Pick a fixed lens position for the close reaction. Split the
    // impending turn, allowing for the angle lost as the player walks
    // towards the baseline. With a short shuffle favour the free arm.
    CourtsideLens Portrait(const Player& p,int subject,Vec head,Vec front,float dt,bool cut)
    {
        cut|=Last!=subject;
        Last=subject;
        const float scale=p.Scale();
        if (cut)
        {
            const float end=subject ? -1.f : 1.f;
            const float route=p.Walking ? p.WalkHeading : 0.f;
            const float bend=Ease(.46f,1.47f,std::abs(route));
            const float start=(.49f-.18f*bend)*p.WalkYaw;
            const float angle=start+(.43f+.126f*bend)*route-.44f*(1-bend);
            const Vec ray{7.94f*end*p.Hand*std::sin(angle),-.128f,7.94f*end*std::cos(angle)};
            Station=head+ray*CourtsideLens::ClearFraction(head,ray,true);
        }
        // Follow the eyes with just enough anticipation to absorb
        // the operator's lag. Let the nod and step play in the frame.
        dt=std::clamp(dt,0.f,.125f);
        const Vec chest=head+(front*.076f-Vec{0,.064f,0})*scale;
        const float lead=cut ? 0.f : std::max(0.f,.084f-.5f*dt);
        Mark.Update(chest+Vec{p.VelocityX,0,p.VelocityZ}*lead,25.f,dt,cut);
        const float distance=std::max(.6f,(Station-Mark.Position).Length());
        const float halfHeight=.277f*scale;
        return {Station,Mark.Position,360.f/Pi*std::atan((16.f/9.f)*halfHeight/distance)};
    }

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
