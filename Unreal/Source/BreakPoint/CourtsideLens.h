#pragma once
#include "Roster.h"
#include "TennisRig.h"
#include "CameraSpring.h"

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

    struct Projection
    {
        float Depth,Distance;

        float Cover(float radius) const
        {
            return Ease(-.03f,.043f,Depth)*(1-Ease(radius,radius+.118f,Distance));
        }
    };

    // Both the soft falloff around a subject and a foreground object
    // directly in the sightline use the same point on a limb.
    static Projection ProjectSegment(Vec a,Vec b,Vec axis)
    {
        const float from=a.Dot(axis),to=b.Dot(axis);
        if (std::max(from,to)<-.02f) return {-1,0};
        const Vec u=a-axis*from;
        const Vec v=b-axis*to-u;
        const float t=std::clamp(-u.Dot(v)/std::max(1.e-6f,v.Dot(v)),0.f,1.f);
        return {from+(to-from)*t,(u+v*t).Length()};
    }

    static float Cover(Vec a,Vec b,Vec axis,float radius)
    {
        return ProjectSegment(a,b,axis).Cover(radius);
    }

    // Test only the horizontal frustum planes. A 6.5 metre sphere
    // around the chest covers the reach of the racket and the shadow
    // cast by an overhead at the lowest afternoon sun. A near-vertical
    // view has no stable horizontal axis, so keep both players there.
    static bool Outside(Vec chest,Vec forward,float horizontalDegrees)
    {
        if (horizontalDegrees<=0 || horizontalDegrees>=178) return false;
        constexpr float radius=6.5f;
        const float depth=chest.Dot(forward);
        if (depth< -radius) return true;
        const float span=std::hypot(forward.x,forward.z);
        if (span<.001f) return false;
        const float lateral=std::abs(chest.x*forward.z-chest.z*forward.x)/span;
        const float half=horizontalDegrees*Pi/360.f;
        return lateral*std::cos(half)-depth*std::sin(half)>radius;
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
        return Compose({p.X,0,p.Z},p.Scale(),subject,serving ? 1.f : 0.f,overhead);
    }

    static CourtsideLens Compose(Vec position,float scale,int subject,float serve,float overhead)
    {
        const float end=subject==0 ? 1.f : -1.f;
        const float net=1-Ease(3.1f,9.65f,std::abs(position.z));
        const float lateral=5.12f+.61f*net;
        const float margin=4.62f+.94f*Ease(8.6f,11.7f,std::abs(position.z))-position.x;
        // Round the turn onto the sideline arc before reaching the camera
        // well. Clamping at the end stops the background in a single tick.
        const float bend=std::max(0.f,.72f-std::abs(lateral-margin));
        const float across=std::min(lateral,margin)-bend*bend/(4*.72f);
        const float length=std::sqrt(7.65f*7.65f-across*across);
        const float aim=1.124f+.416f*serve+.242f*overhead*(1-serve);
        const float gap=net*(1.81f-.46f*overhead);
        const float width=34.f+11.5f*serve+5.6f*overhead*(1-serve);
        const float depth=position.z+.24f*end;
        return {{position.x+across,1.395f+gap,depth+length*end},
                {position.x,aim*scale,depth},width+(scale-1)*29.f};
    }
};

// Move the viewing arc and its pivot together. Following just the camera
// with an interpolator changes the apparent size of the runner on every
// reversal. The framing stays wide through the service landing, then
// eases back in as the return crosses the net.
class CourtsideRig
{
    CameraSpring<Vec> Centre;
    CameraSpring<float> Toss,Lift;
    int Last=-1;
public:
    float ServiceFrame() const {return Toss.Position;}

    CourtsideLens Update(const Player& p,int subject,bool serving,float high,float dt,bool cut)
    {
        cut|=Last!=subject;
        Last=subject;
        dt=std::clamp(dt,0.f,.125f);
        const float lead=cut ? 0.f : std::max(0.f,.057f-.5f*dt);
        Centre.Update({p.X+lead*p.VelocityX,0,p.Z+lead*p.VelocityZ},29.f,dt,cut);
        Toss.Update(serving ? 1.f : 0.f,9.2f,dt,cut);
        Lift.Update(std::clamp(high,0.f,1.f),23.f,dt,cut);
        return CourtsideLens::Compose(Centre.Position,p.Scale(),subject,Toss.Position,Lift.Position);
    }
};
}
