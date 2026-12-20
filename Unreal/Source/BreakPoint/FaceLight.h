#pragma once
#include "LightCapsule.h"
#include "StrokePose.h"

namespace Harbour
{
// Diffuse light lost to the shoulders, arms and collar. Work in the
// skull's frame in metres so each of the six joints transforms once per
// pose. No clock or filter state has to be restored after a replay seek.
class FaceLight
{
    struct Sleeve
    {
        LightCapsule Shoulder,Arm,Forearm;
        bool Raised;

        Sleeve(Vec shoulder,Vec elbow,Vec hand)
            : Shoulder(shoulder,Mix(shoulder,elbow,.25f),.084f),
              Arm(Mix(shoulder,elbow,.28f),Mix(shoulder,elbow,.98f),.061f),
              Forearm(elbow,Mix(elbow,hand,1.11f),.049f),
              Raised(Near(Forearm)) {}

        static bool Near(const LightCapsule& limb)
        {
            const Vec gap=limb.Start+limb.Axis*std::clamp(-limb.Projection.Dot(limb.Start),0.f,1.f);
            return gap.Dot(gap)<.52f*.52f;
        }

        float Cover(Vec p,Vec n) const
        {
            const float sleeve=std::max(Shoulder.Cover(p,n),Arm.Cover(p,n));
            const float forearm=Raised ? Forearm.Cover(p,n) : 0;
            return std::max(sleeve,forearm)+.26f*std::min(sleeve,forearm);
        }
    };

    Vec Sky;
    Sleeve Left,Right;
    LightCapsule Chest;

    struct Skull
    {
        const Pose& Body;
        Vec Axis(Vec v) const
        {
            const Frame& head=Body.bone[3];
            return {head.right.Dot(v),head.up.Dot(v),head.front.Dot(v)};
        }
        Vec Joint(int i) const {return Axis(Body.joint[i]-Body.joint[3]);}
        Sleeve Side(int i) const {return {Joint(i),Joint(i+1),Joint(i+2)};}
    };

    explicit FaceLight(Skull local)
        : Sky(local.Axis({0,1,0})),Left(local.Side(10)),Right(local.Side(13)),
          Chest(local.Joint(1)+local.Axis(local.Body.bone[1].up*.105f),
                local.Joint(1)+local.Axis(local.Body.bone[1].up*.184f),.15f) {}

public:
    explicit FaceLight(const Pose& pose) : FaceLight(Skull{pose}) {}

    float Cover(Vec p,Vec n) const
    {
        const float lower=1.f-Ease(-.049f,.014f,p.y);
        if (lower==0) return 0;
        const float sleeves=Left.Cover(p,n)+Right.Cover(p,n);
        const float chest=Chest.Cover(p,n);
        const float under=Ease(.19f,.92f,-n.Dot(Sky));
        const float sky=.285f*under;
        const float blocked=std::min(.76f,.735f*sleeves+.548f*chest);
        return lower*(sky+blocked*(1.f-sky));
    }
};
}
