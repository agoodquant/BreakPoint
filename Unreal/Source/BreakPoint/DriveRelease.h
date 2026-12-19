#pragma once
#include "Roster.h"

namespace Harbour
{
// A hard groundstroke has two clocks. The arm accelerates as the hips
// open. The head of the racket lags behind the hand, catches up at the
// strike and still has angular momentum as the elbow starts to fold.
// Both arcs pass through zero on the exact grip solution.
struct DriveRelease
{
    float Arm{},Head{},Reach{};

    DriveRelease(const Player& p,Vec ball,float t,float prepared,float takeBack,
                 float armAngle,float headAngle,float length)
        : Arm(armAngle),Head(headAngle)
    {
        if (prepared<=0 || p.Feeding || p.Swing==Stroke::Lob) return;
        const bool fore=p.Motion==1;
        const bool one=p.SingleDrive();
        const bool lift=p.Swing==Stroke::Topspin;
        const float width=fore ? ball.x : -ball.x;
        const float lane=Ease(.334f,.686f,width)*(1-Ease(1.14f,1.411f,width));
        const float time=Ease(.078f,.363f,ball.z)*Ease(.50f,.89f,p.Preparation);
        const float space=Ease(.23f,.614f,ball.y)*(1-Ease(1.66f,2.17f,ball.y));
        const float blend=prepared*lane*time*space;
        if (blend<=0) return;

        const float pace=1.f+.006f*(p.Power-95.f);
        // Slide the maximum hand speed into the last part of the drop.
        // This lets the palm lead the hoop out of the slot. Match both
        // value and tangent where the driven hand begins to slow down.
        const float lead=fore ? .025f : one ? .018f : .024f;
        const float span=(fore ? .86f : one ? .847f : .786f)*takeBack;
        const float spin=(fore ? 17.5f : one ? 16.4f : 15.57f)*pace;
        const float pole=std::tanh(lead*spin/span);
        const float across=fore ? 1.51f : one ? 1.35f : 1.39f;
        const float hand=t<0 ? span*(std::tanh((t+lead)*spin/span)-pole) :
                                across*std::tanh(spin*(1-pole*pole)*t/across);
        Arm+=blend*(hand-Arm);

        // Give the elbow room to lengthen. Don't try to stretch a long
        // lever any further on a wide ball. The bend returns on the wrap.
        const float draw=fore ? .085f : one ? .061f : .053f;
        const float room=std::max(0.f,.645f-length);
        const float slope=fore ? .87f : one ? .66f : .084f;
        if (t<0) Reach=draw*std::tanh(t*slope/draw);
        else if (room>.0001f)
            Reach=room*std::tanh(t*slope/room);
        if (!fore && !one)
        {
            // With two hands the turning shoulder already lengthens
            // the lower arm. Carry a soft elbow across the body rather
            // than snapping into the reach limit a frame after impact.
            const float give=Ease(.54f,.634f,length)*Ease(0.f,.047f,t);
            Reach-=.012f*give*(1-Ease(.066f,.156f,t));
        }
        Reach-=Ease(.069f,.196f,t)*(fore?.087f:one?.029f:.045f);
        Reach*=blend;

        // The frame loses some speed to the ball. Integrate that loss
        // over a short pulse, rather than stopping the pose for a frame.
        const float extent=t<0 ? (fore ? 1.33f : one ? 1.26f : 1.13f)*takeBack :
                                  fore ? (lift?2.31f:2.067f) : one ? 1.87f : 1.969f;
        const float rate=(fore ? (lift?52.5f:49.8f) : one ? 39.f : 36.f)*pace;
        const float going=t<0 ? t : .824f*t+.0011f*(1.f-std::exp(-160.f*t));
        const float hoop=extent*std::tanh(rate*going/extent);
        Head+=blend*(hoop-Head);
    }
};
}
