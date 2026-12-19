#pragma once
#include "Roster.h"
#include "TennisRig.h"

namespace Harbour
{
// Normalised rotation of the belt and rib cage. Contact is time zero.
// Build the pulses from the signed action phase. An early turn can wait
// in the load and an abbreviated swing still spends the right fraction
// of its available time in each part of the release.
struct DriveTiming
{
    float Time{},Strength{};
    bool Forehand{},OneHand{};

    explicit DriveTiming(const Player& p)
    {
        if (p.Motion<=0 || p.Volley || p.Overhead || p.Feeding || p.Slice ||
            (p.Swing!=Stroke::Drive && p.Swing!=Stroke::Topspin)) return;
        Forehand=p.Motion==1;
        OneHand=p.SingleDrive();
        Time=p.MotionTime*(p.MotionTime<0 ? .56f : p.FollowTime());
        Strength=Ease(.55f,.916f,p.Preparation)*(1-p.HighPose)*(1-p.VolleyPose);
    }

    // Cubic span with prescribed endpoint velocities per second. A
    // shared tangent at each knot keeps the turn moving through contact.
    static float Span(float t,float a,float b,float y0,float y1,float v0,float v1)
    {
        if (t<=a) return y0;
        if (t>=b) return y1;
        const float u=(t-a)/(b-a);
        return y0+(y1-y0)*u*u*(3-2*u)+(b-a)*u*(1-u)*((1-u)*v0-u*v1);
    }

    void Sequence(float& transfer,float& turn,float& rise) const
    {
        if (Strength<=0) return;
        const float t=Time;
        // Load the rear leg first. The belt reaches full speed before
        // the ribs do, then checks as weight passes onto the other leg.
        const float release=OneHand ? -.061f : -.079f;
        const float pelvis=Ease(2*release-.048f,.048f,t);
        const float lift=Ease(OneHand?-.145f:-.149f,OneHand?.135f:.109f,t);
        const float peak=OneHand ? -.044f : Forehand ? -.061f : -.05f;
        const float start=OneHand ? -.215f : -.202f;
        const float q=OneHand ? .258f : .305f;
        const float opening=OneHand ? .563f : .692f;
        const float velocity=OneHand ? 3.35f : 4.85f;
        const float carry=OneHand ? 2.47f : 2.68f;
        const float ribs=t<peak ? Span(t,start,peak,0,q,0,velocity) :
            t<.04f ? Span(t,peak,.04f,q,opening,velocity,carry) :
                      Span(t,.04f,OneHand?.312f:.228f,opening,1,carry,0);
        transfer+=Strength*(pelvis-transfer);
        turn+=Strength*(ribs-turn);
        rise+=Strength*(lift-rise);
    }

    // Tilt the line between the shoulders as the outside leg drives up.
    // Keep the cervical joint nearly level. The ball still owns the root
    // reach correction, and the head will continue to track the contact.
    void Roll(Frame& frame) const
    {
        if (Strength<=0) return;
        const float t=Time;
        const float load=Ease(-.425f,-.178f,t);
        const float rise=Ease(-.122f,.116f,t);
        const float fade=1-Ease(.14f,.367f,t);
        const float side=Forehand ? 1.f : OneHand ? .79f : -.78f;
        const float angle=Strength*side*load*fade*(-.146f+.284f*rise);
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
