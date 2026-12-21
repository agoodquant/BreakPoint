#pragma once
#include "StrokePose.h"
#include "FingerArc.h"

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
    // The free palm lines up before the fingers close. On release it
    // retraces the same curve. Use distance to the upper grip so a late
    // return and a long wind-up both land on the tape without a snap.
    struct Pair
    {
        float Hold{},Seat{},Open{},Spread{};
        float Lift{},Arc{},Reach{1.f};
        Vec Settle{};

        Pair(const Pose& pose,const Player& player)
        {
            const float active=BackhandDrive::GuideHand(player);
            if (active<=0) return;
            const Vec shaft=pose.bone[16].up;
            const Vec offset=pose.joint[12]-pose.joint[15]-shaft*.08f;
            const float miss=offset.Length();
            const float away=Ease(.056f,.38f,miss);
            const float guide=active*(1-away);
            const float open=Ease(.006f,.097f,miss);
            const float drive=BackhandDrive::UpperGrip(player);
            const float turn=drive*(1-Ease(.28f,.89f,std::abs(player.MotionTime)));
            Hold=std::max(turn,guide);
            Seat=active*(1-Ease(.035f,.159f,miss));
            Open=guide*Ease(.35f,1.f,open);
            Spread=guide*Ease(.01f,.37f,open)*(1-.41f*Ease(.65f,1.f,open));
            Lift=.062f*guide*Ease(.19f,1.f,open);
            Arc=.137f*4*guide*away;
            Settle=shaft*(.012f*open*guide)-offset*guide;
            // On a rushed block the second hand is still catching up.
            // Let it take the shorter path until it reaches the handle.
            if (drive>0.f)
            {
                const float rush=1-Ease(.10f,.75f,player.Preparation);
                const float moving=Ease(.055f,.114f,player.Arms[0].Travel.Length());
                const float openSpace=drive*Ease(.012f,.113f,miss);
                Reach=(1-.55f*rush*openSpace)*(1-.42f*moving*openSpace);
            }
            // Once the arm has swung clear, pulling the palm around
            // the shaft again would reverse its path. Fade the guide
            // only at a distance, on the finish and on a running start.
            const float release=Ease(.426f,.687f,player.MotionTime)*(1-Ease(.883f,1.f,player.MotionTime));
            const float early=player.Motion<0 ? 1.f : 1-Ease(-1.f,-.64f,player.MotionTime);
            const float sprint=Ease(.66f,.99f,player.Run)*early;
            Reach*=1-Ease(.10f,.26f,miss)*(drive*release+(1-drive)*sprint);
        }

        Vec Shift(Vec shaft,bool lower,const Frame& hand) const
        {
            if (lower) return shaft*(-.0075f*Seat);
            // Come around the outside of the throat. Project the palm
            // direction onto the grip plane, letting the arc diminish
            // smoothly when the wrist turns edge-on.
            const Vec away=shaft*hand.front.Dot(shaft)-hand.front;
            const Vec shift=shaft*(.0042f*Seat)+Settle+away*Lift-hand.front.Cross(shaft)*Arc;
            // The elbow has already started opening on release. A long
            // pull back toward the shaft can fold the palm across the
            // wrist. Ease out of the guide along its existing arc.
            const float draw=-shift.Dot(hand.right);
            constexpr float free=.026f,room=.023f;
            const float travel=draw>free ? (free+room*std::tanh((draw-free)/room))/draw : 1.f;
            return shift*(travel*Reach);
        }
    };

    FingerArc Curl;
    Frame Wrap;
    float Hold{},Relax{},Stack{},Height{},Spread{};

    void Set(const Frame& hand,Vec shaft,float clasp,float squeeze,float seat)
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
        Stack=.076f*seat;
    }

    // Unthread the guide hand from the end of the tape. The thumb
    // opens while the wrist clears the grip, then both relax as soon
    // as the racket passes. Measure in palm space so either side works.
    Vec ClearHandle(const Frame& hand,Vec toTip)
    {
        if (Hold>=1.f) return {};
        const float x=toTip.Dot(hand.right),y=toTip.Dot(hand.up),z=toTip.Dot(hand.front);
        const float sweep=Ease(.002f,.073f,x)*(1-Ease(.202f,.315f,x))*
            Ease(-.13f,-.02f,y)*(1-Ease(.09f,.23f,y))*
            Ease(-.074f,.027f,z)*(1-Ease(.098f,.186f,z))*(1-Ease(.77f,.988f,Hold));
        if (sweep<=0.f && Hold<=.77f) return {};
        const float nearThumb=Ease(.02f,.061f,x)*(1-Ease(.105f,.181f,x))*
            Ease(-.123f,-.017f,y)*(1-Ease(.08f,.185f,y))*
            Ease(-.026f,.012f,z)*(1-Ease(.091f,.159f,z));
        Spread+=(1-Spread)*.59f*(1-Hold)*nearThumb;
        const float retreat=.034f*Ease(.081f,.168f,x)*(1-Ease(.018f,.114f,z));
        const float lift=.036f*Ease(-.062f,.038f,z)*(1-Ease(.10f,.148f,z));
        return (hand.right*retreat+hand.front*lift)*(-sweep);
    }

    void Apply(Vec open,Vec& point,Vec& normal) const
    {
        if (Spread<=0 && Hold<=0) return;
        const float thumb=Ease(.030f,.054f,open.y)*Ease(.023f,.042f,open.z)*
            (1-Ease(.094f,.115f,open.x));
        if (Spread>0)
        {
            // The four fingertips reach past the far bevel. Pivot the
            // opposed thumb around its base as a single unit so the
            // middle joint opens with the tip and retains its volume.
            const float pads=Ease(.074f,.122f,open.x+.47f*open.z);
            point.x+=Spread*(1-thumb)*pads*.045f*Ease(.087f,.148f,open.x);
            const float turn=Spread*thumb;
            if (turn>0)
            {
                constexpr float diagonal=.70710678f;
                const float x=point.x-.028f,z=point.z-.031f;
                const float lift=.018f*(1-Ease(.36f,.82f,Curl.Amount));
                point.x+=turn*(diagonal*(x-z)-x-lift);
                point.z+=turn*(diagonal*(x+z)-z);
                normal=Mix(normal,{diagonal*(normal.x-normal.z),normal.y,
                                   diagonal*(normal.x+normal.z)},turn).Unit();
            }
        }
        if (Hold<=0.f) return;
        const float press=Hold*Ease(.003f,.05f,point.x+.48f*point.z);
        Vec offset=point-Handle;
        // Bring the fingers together before the second hand closes.
        offset.y*=1.f-Stack;
        // The heel and first knuckles stay planted. Let the finger pads
        // give a little, with the greatest freedom at the last joint.
        // Let the thumb float with the middle pad when pressure drops.
        const float lever=open.x+.39f*open.z;
        const float give=Relax*std::max(Ease(.089f,.161f,lever),1.29f*thumb*Ease(.07f,.109f,lever));
        const float radius=RacketGeometry::HandleRadius(Height+offset.y)-.00013f;
        const Vec radial{offset.x,0,offset.z};
        const float r2=radial.Dot(radial);
        if (give>0 || r2<radius*radius)
        {
            const float r=std::sqrt(r2);
            offset=offset+radial*(std::max(give,radius-r)/std::max(.0001f,r));
        }
        point=Mix(point,Handle+Wrap.Apply(offset),press);
        normal=Mix(normal,Wrap.Apply(normal),press);
    }
};
}
