#pragma once
#include "Roster.h"
#include "TennisRig.h"

namespace Harbour
{
// Between points the athlete finishes the stroke, regains balance, then
// lets the racket hang from the hitting hand. A routine point needs a
// different recovery from a running winner on break point.
struct RecoveryPose
{
    float Rest{},Win{},Loss{},Swing{},Time{},Exhale{},Snap{},Carry{},Strings{};
    float Fist{},Nod{},Touch{};
    Celebration Finish{};
    explicit RecoveryPose(const Player& p)
    {
        Time=p.RestTime;
        if (Time<=0) return;
        Rest=Ease(.23f,.77f,Time)*(1-Ease(1.9f,5.f,std::hypot(p.VelocityX,p.VelocityZ)));
        if (p.Gather>0) Rest*=1-Ease(0,1,p.Gather);
        if (p.Motion>=0) Rest*=Ease(.61f,1.f,p.MotionTime);
        // Keep a winning fist close on the first step. A small turn
        // to the box follows the pull, then the arm falls on the walk.
        Win=std::max(0.f,p.Reaction)*Rest*Ease(.52f,.81f,Time)*(1-Ease(1.59f,2.04f,Time));
        Loss=std::max(0.f,-p.Reaction)*Rest;
        Finish=p.Description().Finish;
        const float cheer=Ease(.475f,.818f,p.Reaction);
        const float drive=Rest*Ease(.427f,.87f,Time)*(1-Ease(1.528f,2.08f,Time));
        const float turn=Finish==Celebration::Turn ? 1.f : Finish==Celebration::Lift ? .64f : .21f;
        Fist=drive*cheer*(Finish==Celebration::Nod ? .62f+.38f*Ease(.816f,.994f,p.Reaction) : 1.f);
        Carry=turn*cheer*drive*Ease(.967f,1.41f,Time);
        const float down=Finish==Celebration::Nod ? 1.f : Finish==Celebration::LowPull ? .71f : .23f;
        Nod=Win*(1.f-cheer*(1.f-down))*Ease(.818f,1.161f,Time)*(1-Ease(1.248f,1.637f,Time));
        Strings=Ease(.39f,.67f,Loss)*Ease(.79f,1.27f,Time)*(1-Ease(1.648f,2.058f,Time));
        Touch=Strings*Ease(1.041f,1.42f,Time)*(1-Ease(1.605f,1.892f,Time));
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
        chest+=.21f*still-.27f*Fist+.166f*Snap-.19f*Carry+.093f*Strings;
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
        // Keep each pull inside the arm's reach. A low pump comes back
        // to the waist. The high finish rises from the elbow as the
        // head turns, with the forearm still clear of the chin.
        const float rise=Ease(.92f,1.313f,Time);
        Vec fist{.035f+.076f*Snap,-.032f-.171f*pull-.094f*Snap,.384f-.19f*pull-.064f*Snap};
        switch (Finish)
        {
        case Celebration::Nod:     fist=fist+Vec{-.08f,-.109f,.025f}; break;
        case Celebration::LowPull: fist=fist+Vec{.068f,-.166f*pull,.062f}; break;
        case Celebration::Turn:    fist=fist+Vec{.108f,.118f,.066f}*Carry; break;
        case Celebration::Lift:    fist=fist+Vec{-.097f,.281f,.085f}*rise; break;
        }
        joint[12]=Mix(joint[12],joint[10]+fist,Fist);
        joint[15]=Mix(joint[15],joint[13]+Vec{.13f,-.556f,.15f+.145f*Swing},Rest);
        shaft=Mix(shaft,Vec{.28f,-.68f-.09f*Swing,.51f}.Unit(),Rest).Unit();
        // On the other side the wrist lifts the face of the racket
        // for a glance at the strings before the next serve.
        if (Strings<=0) return;
        joint[15]=Mix(joint[15],joint[13]+Vec{.004f,-.373f,.312f},Strings);
        shaft=Mix(shaft,Vec{-.702f,.593f,.36f}.Unit(),Strings).Unit();
        // Lift the frame first. Bring the fingertips to the near edge
        // of the string bed, then free the supporting arm before the
        // racket drops back towards the sideline.
        const Vec reach=joint[15]+shaft*.421f+Vec{-.022f,-.022f,-.071f};
        joint[12]=Mix(joint[12],reach,Touch);
        joint[12].z-=.244f*Touch*(1-Touch);
    }
};
}
