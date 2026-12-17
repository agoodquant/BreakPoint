#pragma once
#include "Tactics.h"

namespace Harbour
{
// The launch solver chooses an ideal line. A small angular error at the
// string bed changes the initial velocity. Gravity and spin then decide
// whether the ball can clear the tape, with no correction during flight.
struct ContactAngle
{
    static void Rotate(BallMotion& ball,float pitch)
    {
        const float horizontal=std::hypot(ball.Vx,ball.Vz);
        if (horizontal<.1f) return;
        const float s=std::sin(pitch),c=std::cos(pitch);
        const float scale=(c*horizontal-s*ball.Vy)/horizontal;
        ball.Vy=ball.Vy*c+horizontal*s;
        ball.Vx*=scale;
        ball.Vz*=scale;
    }

    static float Serve(Stroke shot,float bias,float aim,bool ai,int level,bool training,MatchRandom& variation)
    {
        if (ai && training) return 0;
        const float aggression=shot==Stroke::Drive ? 1.f : shot==Stroke::Slice ? .72f : .36f;
        // A late contact closes the face toward the net. An early one
        // leaves it open, risking the service line. Alter launch pitch in
        // radians, letting the real flight and the court decide the call.
        const float pressure=ai ? .0365f-.003f*level : .002f+.015f*std::abs(bias);
        const float toss=ai ? -.002f : bias*(bias>0 ? .009f : .018f);
        const float spread=float(2*variation.NextDouble()-1);
        return aggression*(spread*pressure*(.74f+.29f*std::abs(aim))+toss);
    }

    static float RallyBall(const Player& player,Stroke shot,float aim,float loss,bool attack,
                           bool ai,int level,bool training,MatchRandom& variation)
    {
        if (training || loss>.41f || shot==Stroke::Lob || shot==Stroke::Topspin) return 0;
        const float wide=std::clamp((std::abs(aim)-.4f)*1.67f,0.f,1.f);
        float risk=.003f+.010f*wide+.022f*player.Fatigue+.028f*loss;
        if (attack) risk+=.007f;
        if (ai) risk+=.017f-.0046f*level;
        if (shot==Stroke::Drop || shot==Stroke::Slice) risk*=.65f;
        return float(variation.NextDouble()*2-1)*risk;
    }
};
}
