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

    // Only the simulation records decisions. A replay displays the
    // already solved pelvis and chest axes, including between ticks.
    static void ReadLob(Player& p)
    {
        auto& body=p.Trunk;
        const bool preparing=p.Overhead && p.Motion>0 && p.SwingTime<0 && !p.Feeding;
        if (!preparing || !body.Active())
        {
            body.Reversing=false;
            return;
        }
        // A runner can be facing the backhand side even on a forehand.
        // Commit to the shortened turn until the stroke ends or is cancelled.
        body.Reversing=body.Reversing || p.Motion==2 || body.Belt.z>.54f || body.Right.z>.54f;
    }

    // Fit a cubic from the previous angle and angular speed to the
    // shorter coil. The second span meets the ordinary smash at contact.
    // All timings use real seconds left to hit the ball.
    // PeakLead is in seconds. Angles and angular speed use degrees.
    struct Redirection
    {
        float PeakLead,LoadAngle,StrikeAngle,StrikeSpeed;

        void Apply(Frame& f,Vec from,Vec travel,float remaining) const
        {
            const auto yaw=[](Vec v){return std::atan2(-v.z,v.x);};
            constexpr float radians=Pi/180;
            float angle;
            if (remaining>PeakLead)
            {
                const float start=yaw(from);
                // Replan from the actual movement every 120 Hz step.
                const float prior=std::clamp(start-yaw(from-travel),-.128f,.128f);
                const float u=1/(1+120*(remaining-PeakLead));
                angle=start+(LoadAngle*radians-start)*u*u*(3-2*u)+prior*(1-u)*(1-u);
            }
            else
            {
                const float u=1-remaining/PeakLead;
                const float swing=(StrikeAngle-LoadAngle)*u*u*(3-2*u);
                angle=(LoadAngle+swing+StrikeSpeed*remaining*u*u)*radians;
            }
            // Rotate the complete frame so the existing shoulder tilt survives.
            const Frame r=Frame::Torso(angle-yaw(f.right));
            f={r.Apply(f.right),r.Apply(f.up),r.Apply(f.front)};
        }
    };

    static void Redirect(const Player& p,Frame& pelvis,Frame& shoulders)
    {
        const TorsoGuide& body=p.Trunk;
        if (!body.Reversing) return;
        const float full=Ease(.29f,.899f,p.Preparation);
        // The pelvis finishes loading first. A late reach has just a
        // small shoulder lift and a short turn before the strike.
        const Redirection pivot{.074f+.047f*full,5+12*full,-8.4f-10.7f*full,136+72*full};
        const Redirection upper{.062f+.039f*full,11+30*full,-12.1f-7.6f*full,307+262*full};
        pivot.Apply(pelvis,body.Belt,body.Pivot,-p.SwingTime);
        upper.Apply(shoulders,body.Right,body.Turn,-p.SwingTime);
    }

    float Toe(int side,float rest) const
    {
        const float start=side>0 ? 1.18f : .514f;
        const float angle=start*(1-Switch)-(side>0?.146f:.571f)*Switch;
        return rest+(angle-rest)*Weight;
    }

    float Clearance() const
    {
        return Weight*Ease(-.163f,-.041f,Time)*(1-Ease(.025f,.161f,Time));
    }

    // When a backhand preparation becomes a smash, the front of the
    // player's chest can rotate through the old grip position. Lift the
    // racket beside the hitting shoulder, then reach above the ear while
    // the hoop drops behind. Give the last part back to the contact arc.
    void Raise(const Player& p,float seconds,Vec shoulder,Frame spine,Vec& grip) const
    {
        if (Weight<=0.f || Time>=0.f) return;
        const float ready=Ease(-.513f,-.315f,Time);
        const float load=Ease(-.316f,-.168f,Time);
        const float lift=Ease(-.214f,-.096f,Time);
        // Begin bringing the elbow around while it is still bent.
        // Reaching straight up here leaves a wide smash to cross the
        // entire body in the last three ticks.
        const float punch=Ease(-.124f,-.019f,seconds);
        const Vec wind=Mix({-.051f,.057f,.363f},{.133f,.249f,.149f},load);
        const Vec high=Mix(wind,{.142f,.425f,-.116f},lift);
        const Vec drive=Mix(high,{-.054f,.302f,.205f},punch);
        const float path=ready*Ease(0.f,.492f,p.HighPose)*(1-Ease(-.054f,-.002f,seconds));
        grip=Mix(grip,shoulder+spine.Apply(drive),path);
    }

    Vec Guide(Vec shoulder,Frame spine,Vec hand) const
    {
        if (Weight<=0) return hand;
        const float tuck=Ease(-.215f,-.013f,Time);
        const Vec point=spine.Apply({-.051f,.503f,.317f});
        const Vec fold=spine.Apply({.109f,-.233f,.316f});
        const Vec sweep=Mix(point,fold,tuck)+spine.Apply({-.625f,.074f,.342f})*(tuck*(1-tuck));
        return Mix(hand,shoulder+sweep,Weight*(1-Recover));
    }
};
}
