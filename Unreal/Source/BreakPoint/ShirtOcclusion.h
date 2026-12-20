#pragma once
#include "StrokePose.h"

namespace Harbour
{
// Estimate the diffuse light reaching the shirt. The closest point on
// each limb gives a projected disc over the cloth normal. A raised elbow
// then casts a soft moving shadow, including in the shade of the roof.
struct ShirtOcclusion
{
    struct Capsule
    {
        Vec Start,Axis,Projection;
        float Radius,Radius2,Limit2;

        Capsule(Vec a,Vec b,float r)
          : Start(a),Axis(b-a),Projection(Axis*(1.f/std::max(1.e-7f,Axis.Dot(Axis)))),
            Radius(r),Radius2(r*r),Limit2(19.f*Radius2) {}

        float Cover(Vec point,Vec normal) const
        {
            const Vec offset=Start-point;
            const Vec gap=offset+Axis*std::clamp(-Projection.Dot(offset),0.f,1.f);
            const float d2=gap.Dot(gap);
            if (d2>=Limit2) return 0;
            const float facing=gap.Dot(normal)+.29f*Radius;
            if (facing<=0) return 0;
            const float distance2=std::max(d2,Radius2);
            const float cosine=std::min(1.f,facing/std::sqrt(distance2));
            return (1-d2/Limit2)*cosine*Radius2/distance2;
        }
    };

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
