#pragma once
#include "TennisRig.h"

namespace Harbour
{
// The knee can lead the hip on a low ball, well outside the torso.
// Reserve a lane along the planted thigh in the player's local frame.
// Work in metres and use the same axes on either side of the court.
struct LegClearance
{
    Vec Hip,Axis,Out;

    LegClearance(Vec hip,Vec knee,float side):Hip(hip),Axis((knee-hip).Unit())
    {
        // The leg can point almost straight forward on a deep lunge.
        // Retain an outward component even there.
        Out=Vec{side*std::max(.18f,-Axis.y),side*Axis.x,0}.Unit();
    }

    float Room(Vec point,float radius) const
    {
        const Vec offset=point-Hip;
        const Vec r=offset-Axis*std::clamp(offset.Dot(Axis),-.029f,.416f);
        const float lateral=r.Dot(Out);
        const float across=(r-Out*lateral).Length();
        // A swing that has already crossed the body should continue
        // through its finish. Never swing it back around the near hip.
        const float gate=(1-Ease(.22f*radius,1.73f*radius,across))*Ease(-.178f,-.023f,lateral);
        const float gap=radius-lateral;
        const float edge=std::max(0.f,.043f-std::abs(gap));
        return gate*(std::max(0.f,gap)+edge*edge/.172f);
    }

    Vec Racket(Vec grip,Vec shaft,float seconds,float preparation) const
    {
        // On a late block there is only a tenth of a second to meet the
        // ball. Start yielding the lateral detour as soon as the arm
        // accelerates. A full swing can stay wide until the final 40 ms.
        const float rushed=1-Ease(.26f,.63f,preparation);
        const float opening=Ease(.001f+.009f*rushed,.04f+.064f*rushed,std::abs(seconds));
        const float active=Ease(-.285f,-.161f,seconds)*(1-Ease(.298f,.434f,seconds))*opening;
        if (active<=0) return {};
        // Guide the whole racket, including the hoop as it drops.
        // Combine both needs smoothly so the wrist doesn't jerk when
        // the rim takes over. At contact the ball solution is exact.
        const float base=Room(grip,.212f);
        const float head=Room(grip+shaft*RacketGeometry::Centre,.295f);
        return Out*(active*std::min(.236f,std::sqrt(base*base+head*head)));
    }

    Vec FreeHand(Vec point,Vec grip) const
    {
        // Release the correction as the guide hand joins the handle.
        const float free=Ease(.112f,.29f,(point-grip).Length());
        return Out*(free*std::min(.165f,Room(point,.224f)));
    }

    // Tuck the tossing arm outside the raised leg as the server
    // leaves the ground. Turn the elbow without moving the hand.
    Vec Tuck(Vec middle,Vec direction,Vec bend,float radius,float seconds) const
    {
        const Vec shift=Out*std::min(.165f,Room(middle+bend*radius,.196f));
        const float turn=Ease(-.21f,-.09f,seconds)*(1-Ease(.09f,.25f,seconds));
        const Vec across=shift-direction*direction.Dot(shift);
        return (bend+across*(turn/std::max(radius,.1f))).Unit();
    }
};
}
