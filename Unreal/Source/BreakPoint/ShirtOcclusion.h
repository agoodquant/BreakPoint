#pragma once
#include "StrokePose.h"
#include "LightCapsule.h"

namespace Harbour
{
// Estimate the diffuse light reaching the shirt. The closest point on
// each limb gives a projected disc over the cloth normal. A raised elbow
// then casts a soft moving shadow, including in the shade of the roof.
struct ShirtOcclusion
{
    using Capsule=LightCapsule;

    struct Arm
    {
        Capsule Upper,Lower;

        Arm(const Pose& pose,int i)
          : Upper(Mix(pose.joint[i],pose.joint[i+1],.16f),pose.joint[i+1],.061f),
            Lower(pose.joint[i+1],Mix(pose.joint[i+1],pose.joint[i+2],1.17f),.047f) {}

        float Cover(Vec point,Vec normal) const
        {
            // The projections overlap at the elbow.
            return std::max(Upper.Cover(point,normal),Lower.Cover(point,normal));
        }
    };

    Arm Left,Right;
    Capsule Ribs,Head;

    explicit ShirtOcclusion(const Pose& pose)
      : Left(pose,10),Right(pose,13),
        Ribs(pose.joint[1]-pose.bone[1].up*.063f,pose.joint[1]+pose.bone[1].up*.197f,.147f),
        Head(pose.joint[3]-pose.bone[3].up*.058f,pose.joint[3]+pose.bone[3].up*.043f,.092f) {}

    float Light(Vec p,Vec n) const
    {
        const float arms=Left.Cover(p,n)+Right.Cover(p,n);
        const float shade=.67f*arms+.598f*Ribs.Cover(p,n)+.415f*Head.Cover(p,n);
        // Under a raised sleeve the knit sees less open sky. Follow
        // the normals of the moving folds right up to the shoulder.
        const float sky=.57f+.43f*Ease(-.91f,.56f,n.y);
        return std::max(.315f,sky*(1.f-shade));
    }
};
}
