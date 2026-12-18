#pragma once
#include "Roster.h"
#include "TennisRig.h"

namespace Harbour
{
// Between points the athlete finishes the stroke, regains balance, then
// lets the racket hang from the hitting hand. A winner pulls the free
// hand in towards the ribs. The support hand opens again on the walk.
struct RecoveryPose
{
    float Rest{},Win{},Loss{},Swing{},Time{},Exhale{},Snap{};
    explicit RecoveryPose(const Player& p)
    {
        Time=p.RestTime;
        if (Time<=0) return;
        Rest=Ease(.23f,.77f,Time)*(1-Ease(1.9f,5.f,std::hypot(p.VelocityX,p.VelocityZ)));
        if (p.Motion>=0) Rest*=Ease(.61f,1.f,p.MotionTime);
        Win=std::max(0.f,p.Reaction)*Rest*Ease(.52f,.81f,Time)*(1-Ease(1.14f,1.59f,Time));
        Loss=std::max(0.f,-p.Reaction)*Rest;
        Exhale=Rest*p.Effort*Ease(.34f,.68f,Time)*(1-Ease(1.46f,2.08f,Time));
        Snap=Ease(.54f,.974f,p.Reaction)*Win*Ease(.721f,.888f,Time)*(1-Ease(.92f,1.24f,Time));
        Swing=std::sin(2*Pi*p.Stride)*std::min(1.f,p.Run*4.3f);
    }

    void Stand(Vec (&joint)[18],float& hip,float& chest,const Player& p) const
    {
        if (Rest<=0) return;
        const float still=Rest*(1-Ease(.14f,1.31f,std::hypot(p.VelocityX,p.VelocityZ)));
        const float transfer=.031f*std::sin(Time*4.2f);
        const float breath=std::sin(Time*4.84f);
        hip+=.09f*still;
        chest+=.21f*still-.27f*Win+.166f*Snap;
        joint[6].x+=(-.154f-joint[6].x)*still;
        joint[9].x+=(.149f-joint[9].x)*still;
        joint[6].z+=(.105f-joint[6].z)*still;
        joint[9].z+=(-.109f-joint[9].z)*still;
        const float height=.928f+.009f*breath-.034f*Exhale-.018f*Snap;
        const Vec delta=(Vec{transfer,height,0}-joint[0])*still;
        joint[0]=joint[0]+delta;
        const Vec trunk=joint[0]+Vec{.012f*breath,.329f+.009f*breath-.022f*Loss-.021f*Exhale,
                                     .018f+.067f*Loss+.062f*Exhale+.034f*Snap};
        joint[1]=Mix(joint[1]+delta,trunk,Rest);
        joint[2]=Mix(joint[2]+delta,trunk+Vec{0,.33f,.027f+.055f*Loss},Rest);
        joint[3]=Mix(joint[3]+delta,trunk+Vec{0,.48f,.067f+.096f*Loss},Rest);
        joint[17].y+=(.063f+.12f*Loss-joint[17].y)*Rest;
    }

    void Arms(Vec (&joint)[18],Vec& shaft) const
    {
        if (Rest<=0) return;
        const float pull=Ease(.8f,1.02f,Time);
        Vec hand=joint[10]+Vec{-.122f,-.593f,.038f-.17f*Swing};
        joint[12]=Mix(joint[12],hand,Rest);
        const Vec fist{.035f+.087f*Snap,-.032f-.18f*pull-.107f*Snap,.384f-.19f*pull-.104f*Snap};
        joint[12]=Mix(joint[12],joint[10]+fist,Win);
        joint[15]=Mix(joint[15],joint[13]+Vec{.13f,-.556f,.15f+.145f*Swing},Rest);
        shaft=Mix(shaft,Vec{.28f,-.68f-.09f*Swing,.51f}.Unit(),Rest).Unit();
    }
};
}
