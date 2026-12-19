#pragma once
#include "DriveTiming.h"

namespace Harbour
{
// Track a lob with the front shoulder high. The rear leg pushes first,
// then the feet exchange places under the body during the smash.
// The jump follows a ballistic arc. StrikeZone still owns final reach.
struct OverheadPose
{
    float Load{},Weight{},Time{},Switch{},Lift{},Recover{},ShoulderLift{},Height{};

    static float Jump(float height)
    {
        return .091f+.142f*Ease(2.256f,2.603f,height);
    }

    explicit OverheadPose(const Player& p,const DriveTiming& timing)
    {
        if (p.Motion<=0 || p.HighPose<=0 || p.Feeding) return;
        const float phase=p.MotionTime;
        Time=timing.Time;
        Load=p.HighPose*(.27f+.73f*Ease(.25f,.84f,p.Preparation))*Ease(-1.f,-.587f,phase)*(1-Ease(.889f,1.f,phase));
        Weight=Load*(1-Ease(.54f,.983f,phase));
        Height=Jump(p.HitHeight/p.Scale());
        Switch=Ease(-.156f,.143f,Time);
        Lift=Ease(-.196f,-.015f,Time)*(1-Ease(.103f,.256f,Time));
        Recover=Ease(.127f,.317f,Time);
        ShoulderLift=Weight*(-.43f+.88f*Ease(-.164f,.046f,Time)-.412f*Ease(.066f,.276f,Time));
    }

    void Apply(Vec (&j)[18],float& hips,float& chest) const
    {
        if (Load<=0) return;
        const float finish=Ease(-.04f,.228f,Time);
        const float turn=58-81*Ease(-.302f,.051f,Time)-12*finish;
        const float release=87-123*Ease(-.219f,.073f,Time)-21*finish;
        hips+=(turn*Pi/180-hips)*Weight;
        chest+=(release*Pi/180-chest)*Weight;

        // Drive out of the crouch, rotate in flight and bend again
        // on landing. The lower leg is free to trail behind the hip.
        const float t=Time+.007f;
        const float air=std::max(0.f,Height-4.905f*t*t);
        const float load=1-Ease(-.283f,-.193f,Time);
        const float land=Ease(.149f,.249f,Time)*(1-Ease(.25f,.41f,Time));
        const float rise=(.866f+air-.093f*load-.087f*land-j[0].y)*Weight;
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k].y+=rise;

        // The front knee lifts on takeoff. Land on the opposite leg
        // and step back into ready position one shoe at a time.
        const float knee=.103f*Ease(-.26f,-.157f,Time)*(1-Switch);
        const float first=Ease(.251f,.387f,Time);
        const float last=Ease(.376f,.513f,Time);
        const float floor=.087f+air;
        j[6]=Mix(j[6],{-.196f,floor+knee+.091f*Lift*(1-Switch),
                        .201f-.405f*Switch},Load*(1-first));
        j[9]=Mix(j[9],{.204f,floor+.12f*Lift,
                       -.205f+.429f*Switch},Load*(1-last));
        j[6].y+=.286f*first*(1-first)*Load;
        j[9].y+=.27f*last*(1-last)*Load;
    }

    float Toe(int side,float rest) const
    {
        const float start=side>0 ? 1.18f : .514f;
        const float angle=start*(1-Switch)-(side>0?.146f:.571f)*Switch;
        return rest+(angle-rest)*Weight;
    }

    Vec Guide(Vec shoulder,Frame spine,Vec hand) const
    {
        if (Weight<=0) return hand;
        const float tuck=Ease(-.215f,-.013f,Time);
        const Vec point{.051f,.514f,.246f};
        const Vec fold=spine.Apply({.109f,-.233f,.316f});
        const Vec sweep=Mix(point,fold,tuck)+Vec{-.795f,.074f,.58f}*(tuck*(1-tuck));
        return Mix(hand,shoulder+sweep,Weight*(1-Recover));
    }
};
}
