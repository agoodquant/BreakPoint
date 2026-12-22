#pragma once
#include "GripPose.h"
#include "FreeFingers.h"
#include "TossGrip.h"
#include "WristTurn.h"
#include "ElbowVolume.h"

namespace Harbour
{
// The reference body is fitted once during authoring. Each joint stores one
// orthonormal basis for normals and the corresponding scaled basis for points.
struct LimbBasis
{
    Vec Origin;
    Frame Position,Normal;
    Vec Point(Vec p) const { return Origin+Position.Apply(p); }
    void Segment(Vec top,Vec end,Vec lateral)
    {
        Origin=top;
        Vec y=(top-end).Unit();
        Vec z=lateral.Cross(y);
        if (z.Dot(z)<1.e-6f)
            z=Frame::Along(y).front;
        else z=z.Unit();
        Vec x=y.Cross(z);
        Normal={x,y,z};
        Position={x,top-end,z};
    }
};

struct BodyPose
{
    LimbBasis Parts[16];
    ArmGuide Guides[2];
    ElbowVolume Elbows[2];
    GripPose Fingers[2];
    FreeFingers Guide;
    WristTurn Wrists[2];
    static constexpr Vec Handle=GripPose::Handle;
    static Vec Perpendicular(Vec v,Vec axis,Vec preferred)
    {
        Vec result=v-axis*v.Dot(axis);
        if (result.Dot(result)<1.e-5f)
            result=preferred-axis*preferred.Dot(axis);
        return result.Dot(result)<1.e-6f ? Frame::Along(axis).front : result.Unit();
    }

    void Arm(const Pose& pose,const Player& player,int j,bool advance,float squeeze,const GripPose::Pair& pair)
    {
        const bool racket=j==13;
        const float side=racket ? 1.f : -1.f;
        const Vec shoulder=pose.joint[j],grip=pose.joint[j+2];
        Vec elbow=pose.joint[j+1];
        Vec approach=(grip-elbow).Unit();
        Vec shaft=pose.bone[16].up;
        // A tennis grip rolls with the string bed. Referencing the
        // arm alone flips the palm when forearm and shaft line up.
        const Vec face=pose.bone[16].front;
        Vec t=Perpendicular(approach,shaft,face);
        Vec direction=shaft;
        float close=1.f;
        float clasp=1.f;
        if (!racket)
        {
            // The tossing palm stays under the ball while the hitting hand
            // maintains its grip. At the ready position the left hand steadies
            // the throat. A two-handed drive transfers it to the handle.
            const float two=pair.Hold;
            const float ready=player.Motion<0 ? 1.f :
                1-Ease(-1.f,-.706f,player.MotionTime)*(1-Ease(.66f,1.f,player.MotionTime));
            const float support=player.ServingStance ? 0.f : ready*(1-player.Run);
            const float wind=player.Motion<0 ? 0.f : player.MotionTime+1.f;
            float hold=player.ServingStance ?
                1-Ease(ServePath::Release,ServePath::Release+.17f,wind) : 0.f;
            if (player.Feeding) hold=1-Ease(PracticeFeed::Release,.38f,player.MotionTime+1);
            const RecoveryPose rest(player);
            const float guide=BackhandDrive::Support(player);
            const float onThroat=guide>0.f ? guide*(1-Ease(.021f,.092f,
                (grip-BackhandDrive::Throat(pose.joint[15],shaft)).Length())) : 0.f;
            clasp=std::max({two,.59f*support,.77f*onThroat})*(1-rest.Rest);
            const float turn=player.Routine.Active() ? player.Routine.Turn() : 0.f;
            const Vec under=player.Feeding ? Vec{.25f,.15f,1.f} : TossGrip::Under(wind,turn);
            Vec palm=Mix(approach,under.Unit(),hold).Unit();
            const Vec thumb=approach.Cross(pose.ElbowAxis[0]).Unit();
            Vec index=Perpendicular(Mix(thumb,Vec{-1.f,0,0},hold),palm,pose.bone[1].front);
            if (turn>0) index=SwingArc::Rotate(index,palm,-2.53f*turn);
            Vec bend=SwingArc::Between(palm,t,clasp);
            Vec follow=SwingArc::Transport(palm,bend,index);
            Vec goal=SwingArc::Transport(t,bend,direction);
            direction=SwingArc::Between(follow,goal,clasp);
            t=bend;
            constexpr float loose=.085f;
            const float cup=player.ServingStance && !player.Feeding ? TossGrip::Curl(wind)-loose : .19f;
            close=loose+.915f*clasp+cup*hold+.17f*rest.Rest+.74f*rest.Fist+.065f*rest.Touch;
            if (player.Routine.Active()) close-=(TossGrip::Held-TossGrip::Open)*player.Routine.Open();
            if (player.Motion==1 && !player.Volley && !player.Overhead && !player.Feeding)
            {
                // The guide palm opens during the turn, then gathers
                // against the ribs as the hitting hand accelerates past.
                const float release=Ease(-.194f,.035f,player.MotionTime);
                const float relax=1-Ease(.24f,.798f,player.MotionTime);
                close+=.308f*(1-clasp)*release*relax*player.Preparation;
            }
        }
        const int slot=int(racket);
        ArmPath::Wrist(player.Arms[slot],t,direction,racket,advance);
        Guides[slot]={(grip-shoulder).Unit(),pose.ElbowAxis[slot],t,direction,grip,pose.bone[16].front};
        // The handle lies diagonally across the base of the fingers. Let the
        // wrist incline along it while preserving the centre of the grasp.
        const float lean=clasp*(.105f+.24f*approach.Dot(direction));
        const float u=std::cos(lean),v=std::sin(lean);
        const Vec across=t*u+direction*v;
        direction=direction*u-t*v;
        t=across;
        ArmPath::Support(approach,t,direction);
        ArmPath::Flex(player.Arms[slot],t,direction,advance);
        Guides[slot].Knuckles=t;
        Guides[slot].Thumb=direction;
        Vec inward=t.Cross(direction)*side;
        Frame hand{t,direction,inward};
        const Vec palmPoint=Mix({.082f,.017f,.007f},Handle,close);
        if (!racket && pair.Spread>0)
        {
            // Open the fingers without unseating the base of the palm.
            close=std::max(.095f,close-.69f*pair.Open);
            Fingers[slot].Spread=pair.Spread;
        }
        // Shift both hands along the grip, taking the wrists and
        // forearm skin with them. Keep the string bed on its solved arc.
        const Vec anchor=grip-hand.Apply(palmPoint);
        auto& fingers=Fingers[slot];
        fingers.Curl=FingerArc(close);
        fingers.Set(hand,shaft,clasp,squeeze,pair.Seat);
        Vec wrist=anchor+pair.Shift(shaft,racket,hand);
        if (!racket && !player.ServingStance && !player.Feeding)
        {
            const Vec tip=pose.joint[16]+shaft*RacketGeometry::TrimTop;
            wrist=wrist+fingers.ClearHandle(hand,tip-wrist);
        }
        if (!racket) Guide.Follow(player,clasp,fingers.Spread);
        if (!racket && (wrist-anchor).Dot(wrist-anchor)>1.e-10f)
            ArmPath::FollowGrip(shoulder,anchor,elbow,wrist);
        fingers.Height=(grip-pose.joint[15]+(wrist-anchor)).Dot(shaft);
        // The preferred elbow plane also works on a straight arm (the cross
        // product of a fully extended forearm and humerus is nearly zero).
        Vec x=pose.ElbowAxis[int(racket)];
        Parts[j].Segment(shoulder,elbow,x.Unit());
        Parts[j+1].Segment(elbow,wrist,x.Unit());
        Elbows[slot].Set(Parts[j].Normal,Parts[j+1].Normal);
        Parts[j+2]={wrist,hand,hand};
    }

    BodyPose(const Pose& pose,const Player& player,bool advance=false)
    {
        for (int j : {4,7})
        {
            Vec x=Mix(pose.bone[j+2].right,pose.bone[0].right,.29f);
            Parts[j].Segment(pose.joint[j],pose.joint[j+1],x);
            Parts[j+1].Segment(pose.joint[j+1],pose.joint[j+2],x);
        }
        const StrokeTension load(player);
        const GripPose::Pair pair(pose,player);
        Arm(pose,player,10,advance,load.Squeeze,pair);
        Arm(pose,player,13,advance,load.Squeeze,pair);
    }

    // Capture the new anatomical axes once per simulation step. A hand pose
    // sampled for display, frame interpolation or review is read-only.
    static void Record(const Rig& rig,Player& player)
    {
        Pose pose;
        Record(rig,player,pose);
    }
    static void Record(const Rig& rig,Player& player,Pose& pose)
    {
        DriveStep::Load(player);
        OverheadPose::ReadLob(player);
        pose.Sample(rig,player,true);
        const BodyPose body(pose,player,true);
        const float tick=(player.Z>0 ? -1.f : 1.f)/(120.f*player.Scale());
        const Vec stride{tick*player.Hand*player.VelocityX,0,tick*player.VelocityZ};
        const Vec travel=player.WalkYaw!=0 ? Frame::Torso(-player.WalkYaw).Apply(stride) : stride;
        player.Cloth.Advance(pose.joint,pose.bone,travel,player.Effort);
        const float taut=player.Motion>=0 ? 1-Ease(.037f,.213f,std::abs(SwingArc::Seconds(player))) : 0.f;
        player.Tissue.Advance(pose.joint,travel,taut);
        FootPlant::Record(player,pose.joint,pose.bone);
        player.Trunk.Record(pose.joint[0],pose.joint[1],pose.bone[1],pose.bone[0]);
        for (int side:{0,1}) player.Arms[side].Record(body.Guides[side]);
    }
};
}
