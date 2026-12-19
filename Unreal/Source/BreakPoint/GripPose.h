#pragma once
#include "StrokePose.h"

namespace Harbour
{
// The forearm tightens and the fingertips close on the same impulse.
// A drop, even if prepared early, should be held with a softer hand.
struct StrokeTension
{
    float Time,Effort,Squeeze;

    explicit StrokeTension(const Player& p)
    {
        Time=p.Motion<0 ? 1.f : SwingArc::Seconds(p);
        const bool service=p.Motion==0 || p.Overhead;
        const float prep=service ? 1.f : .31f+.69f*p.Preparation;
        const float intent=p.Swing==Stroke::Drop ? .37f : p.Volley ? .61f : p.Slice ? .65f : 1.f;
        Effort=p.Motion>=0 && !p.Feeding ? prep*intent : 0.f;
        Squeeze=Effort*Ease(-.128f,-.013f,Time)*(1-Ease(.03f,.17f,Time));
    }
};

// The hand skin is fitted once around a straight handle in fit_limbs.py.
// Rotate just the closed part about its point of grasp. The wrist remains
// free to bend and the same mesh can open to toss a ball or check strings.
struct GripPose
{
    static constexpr Vec Handle{.067f,.019f,.034f};
    Frame Wrap;
    float Hold{},Relax{};

    void Set(const Frame& hand,Vec shaft,float clasp,float squeeze)
    {
        Hold=Ease(.76f,.987f,clasp);
        if (Hold<=0.f) return;
        Vec axis{shaft.Dot(hand.right),shaft.Dot(hand.up),shaft.Dot(hand.front)};
        // A free hand can momentarily cross the handle on the way in.
        // It has no defined roll about the shaft until the thumb is across.
        Hold*=Ease(.29f,.71f,axis.y);
        if (Hold<=0.f) return;
        Wrap=Frame::Segment(axis,1.f);
        Relax=.00195f*(1-squeeze);
    }

    void Apply(Vec open,Vec& point,Vec& normal) const
    {
        if (Hold<=0.f) return;
        const float press=Hold*Ease(.003f,.05f,point.x+.48f*point.z);
        Vec offset=point-Handle;
        // The heel and first knuckles stay planted. Let the finger pads
        // give a little, with the greatest freedom at the last joint.
        const float give=Relax*Ease(.089f,.161f,open.x+.39f*open.z);
        if (give>0) offset=offset+Vec{offset.x,0,offset.z}.Unit()*give;
        point=Mix(point,Handle+Wrap.Apply(offset),press);
        normal=Mix(normal,Wrap.Apply(normal),press);
    }
};
}
