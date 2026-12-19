#pragma once
#include "Roster.h"
#include "TennisRig.h"

namespace Harbour
{
// Leg drive, shoulder tilt and shoulder blade motion share the same clock.
// Build the pulses from the signed action phase. An early turn can wait
// in the load and an abbreviated swing still spends the right fraction
// of its available time in each part of the release.
struct DriveTiming
{
    float Time{},Strength{};
    bool Forehand{},OneHand{};

    explicit DriveTiming(const Player& p)
    {
        if (p.Motion<=0) return;
        Time=p.MotionTime*(p.MotionTime<0 ? .56f : p.FollowTime());
        if (p.Volley || p.Overhead || p.Feeding || p.Slice ||
            (p.Swing!=Stroke::Drive && p.Swing!=Stroke::Topspin)) return;
        Forehand=p.Motion==1;
        OneHand=p.SingleDrive();
        Strength=Ease(.55f,.916f,p.Preparation)*(1-p.HighPose)*(1-p.VolleyPose);
    }

    // The outside leg pushes across the court before extending up.
    // A short swing can borrow some leg drive without a full wind-up.
    void Legs(float& transfer,float& rise) const
    {
        if (Strength<=0) return;
        const float release=OneHand ? -.061f : -.079f;
        const float push=Ease(2*release-.048f,.048f,Time);
        const float lift=Ease(OneHand?-.145f:-.149f,OneHand?.135f:.109f,Time);
        transfer+=Strength*(push-transfer);
        rise+=Strength*(lift-rise);
    }

    // Tilt the line between the shoulders as the outside leg drives up.
    // Keep the cervical joint nearly level. The ball still owns the root
    // reach correction, and the head will continue to track the contact.
    void Roll(Frame& frame) const
    {
        if (Strength<=0) return;
        const float t=Time;
        // The spine already leans into the shot. Steer its existing
        // shoulder line instead of adding a second full tilt, especially
        // when the runner reaches across the body for a low backhand.
        const float load=Ease(-.46f,-.224f,t);
        const float fade=1-Ease(.209f,.429f,t);
        const bool two=!Forehand && !OneHand;
        const float start=Forehand ? -.066f : OneHand ? -.202f : -.124f;
        const float low=Forehand ? -.219f : OneHand ? -.235f : .259f;
        const float high=Forehand ? .164f : OneHand ? .162f : -.108f;
        const float dip=two ? Ease(-.183f,-.019f,t) : Ease(-.259f,-.093f,t);
        const float rise=two ? Ease(.002f,.184f,t) : Ease(OneHand?-.089f:-.063f,.142f,t);
        const float target=(start+(low-start)*dip)*(1-rise)+high*rise;
        const float current=std::atan2(frame.right.y,frame.up.y);
        const float angle=Strength*load*fade*(target-current);
        const float c=std::cos(angle),s=std::sin(angle);
        const Vec x=frame.right,y=frame.up;
        frame.right=x*c+y*s;
        frame.up=y*c-x*s;
    }

    // The shoulder blade slides on the chest. The free shoulder travels
    // with the reaching guide hand, then tucks as the hitting arm extends.
    Vec Shoulder(int side) const
    {
        if (Strength<=0) return {};
        const float t=Time;
        const float load=Strength*Ease(-.383f,-.17f,t)*(1-Ease(.112f,.32f,t));
        const float reach=Ease(-.135f,.043f,t);
        const float active=side>0 ? 1.f : -1.f;
        const float offset=Forehand ? -.018f+.053f*reach :
                            OneHand ? .032f-.054f*reach : .024f-.042f*reach;
        return Vec{-.008f*active*reach,.011f*active*(reach-.45f),active*offset}*load;
    }
};
}
