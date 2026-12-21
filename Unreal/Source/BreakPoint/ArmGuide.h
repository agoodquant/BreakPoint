#pragma once
#include "TennisRig.h"

namespace Harbour
{
// The recorded limb directions are independent of view, frame rate and
// replay speed. A zero reach is an uninitialised sample, e.g. a menu pose.
struct ArmGuide
{
    Vec Reach{},Hinge{},Palm{},Index{},Grip{},Face{};
    Vec Knuckles{},Thumb{};
    Vec Travel{},Sweep{};

    bool Tracked() const {return Reach.Dot(Reach)>.99f;}

    void Record(const ArmGuide& next)
    {
        const bool valid=Tracked();
        const Vec shift=next.Grip-Grip;
        const Vec turn=next.Index-Index;
        *this=next;
        if (valid) {Travel=shift;Sweep=turn;}
    }

    static ArmGuide Blend(const ArmGuide& a,const ArmGuide& b,float weight)
    {
        if (!a.Tracked() || !b.Tracked()) return b;
        const Vec reach=Mix(a.Reach,b.Reach,weight).Unit();
        const Vec hinge=Mix(a.Hinge,b.Hinge,weight);
        const Vec palm=Mix(a.Palm,b.Palm,weight).Unit();
        const Vec side=Mix(a.Index,b.Index,weight);
        const Vec knuckles=Mix(a.Knuckles,b.Knuckles,weight).Unit();
        const Vec thumb=Mix(a.Thumb,b.Thumb,weight);
        return {reach,(hinge-reach*reach.Dot(hinge)).Unit(),
                palm,(side-palm*palm.Dot(side)).Unit(),Mix(a.Grip,b.Grip,weight),Mix(a.Face,b.Face,weight).Unit(),
                knuckles,(thumb-knuckles*knuckles.Dot(thumb)).Unit(),
                Mix(a.Travel,b.Travel,weight),Mix(a.Sweep,b.Sweep,weight)};
    }
};

// Snapshot the grip on the press. A player caught at the hip can only
// move the strings directly out to the ball, without first lifting them
// into the usual volley position.
struct BlockStart
{
    Vec Grip{},Shaft{};
    float Set{};

    void Capture(const ArmGuide& hand,float ready)
    {
        Grip=hand.Grip;
        Shaft=hand.Index;
        Set=hand.Tracked() ? ready : 0.f;
    }
};
}
