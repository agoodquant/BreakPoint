#pragma once
#include "ContactAngle.h"
#include "NetGame.h"
#include "ReceivingPosition.h"
#include "ServeReturn.h"
#include "ShotIdentity.h"

namespace Harbour
{
// Controllers choose a stroke and direction. The strike converts that
// choice and the actual preparation at contact into one impulse. Nothing
// here advances the point, scores it or alters a ball already in flight.
struct BallStrike
{
    const Situation& Play;
    int Direction;
    bool Computer,OnRise;
    float Release,Loss;

    struct Target
    {
        float X,Depth;
    };

    Target Launch(BallMotion& ball,MatchRandom& tactics,MatchRandom& dispersion,MatchRandom& face) const
    {
        const auto& p=Play.Self;
        const auto [stroke,aim]=Play.Input;
        const bool serve=Play.Serving;
        const bool airborne=p.Volley || p.Overhead;
        auto shape=airborne ? NetGame::Shape(p,stroke) : ShotPhysics::Select(stroke,serve);
        const ShotIdentity style(Play,Loss);
        style.Shape(shape);
        Trajectory shot=serve ? Delivery(shape,tactics) : RallyBall(shape,ball,airborne,tactics,dispersion);
        if (!serve) style.Flight(shot.Depth,shot.Speed,Direction,ball);
        if (OnRise) shot.Speed*=1.19f;
        if (Loss>0) Block(shot,ball);

        float time=std::fmax(.32f,std::abs(shot.Depth-ball.Z)/shot.Speed);
        if (serve) time*=.79f;
        else if (stroke==Stroke::Drive || stroke==Stroke::Topspin) time*=.93f;
        float over=OnRise ? 1.12f : shape.NetHeight;
        if (Loss>0)
        {
            time+=(1.56f+.07f*(ball.Y-.85f)-time)*Loss;
            over+=(2.24f-over)*Loss;
        }
        const float spin=shape.Top+(360-shape.Top)*Loss;
        ball.Launch(shot.X,shot.Depth,time,over,Direction*spin,-p.Hand*shape.Side*(1-Loss));
        const float pitch=serve
            ? ContactAngle::Serve(stroke,p.ServeBias,aim,Computer,Play.Difficulty,Play.Training,face)
            : ContactAngle::RallyBall(p,stroke,aim,Loss,OnRise,Computer,Play.Difficulty,Play.Training,face);
        ContactAngle::Rotate(ball,pitch);
        return {shot.X,shot.Depth};
    }

private:
    struct Trajectory
    {
        float X,Depth,Speed;
    };

    Trajectory Delivery(const ShotPhysics& shape,MatchRandom& rng) const
    {
        const auto& p=Play.Self;
        const auto [stroke,aim]=Play.Input;
        const int box=Direction*Play.Side;
        float x=-box*2.1f+aim*1.65f;
        float depth=Direction*5.8f;
        float speed=(21+.228f*(p.Serve-80)+Release*4)*shape.Pace;
        if (!Play.Training) speed*=ServeReturn::Delivery(p,stroke,Release);
        if (p.TwoHands()) x*=.974f;
        if (!Computer) x+=aim*std::fmax(0.f,.75f-Release)*1.6f;

        // A spin second serve trades pace for a larger service-box margin.
        if (Play.SecondServe && stroke!=Stroke::Drive)
        {
            x=x*.88f-box*.248f;
            depth=Direction*5.53f;
            speed*=.92f;
        }
        if (!Play.Training && !Play.SecondServe)
        {
            x+=box*.276f*Ease(.72f,1.f,aim*box);
            if (Computer)
            {
                const float scatter=(.86f-.105f*Play.Difficulty)*(stroke==Stroke::Drive?1.18f:.85f);
                x+=float(rng.NextDouble()*2-1)*scatter;
                depth+=Direction*float(rng.NextDouble()-.34)*1.34f*scatter;
            }
        }
        if (!Computer && Release<.65f && stroke==Stroke::Drive) depth+=Direction*(.65f-Release)*3.15f;
        if (Computer && Play.Training) speed*=.9f;
        return {x,depth,speed};
    }

    Trajectory RallyBall(ShotPhysics& shape,const BallMotion& ball,bool airborne,
                         MatchRandom& tactics,MatchRandom& dispersion) const
    {
        const auto& p=Play.Self;
        const auto [stroke,aim]=Play.Input;
        const bool power=stroke==Stroke::Drive || stroke==Stroke::Topspin;
        float x=aim*(3.32f+(p.Control-80)*.025f);
        float depth=Direction*(airborne ? NetGame::Depth(p,stroke,x) :
                                          ReceivingPosition::Depth(p,stroke,x,Play.Training));
        float speed=airborne ? NetGame::Speed(p,stroke,std::hypot(ball.Vx,ball.Vz)) :
            16.2f+.19f*(p.Power-80)+(std::abs(p.Z)<7 ? (p.Net-80)*.16f : 2.1f);

        // With time to load against a closing player, drive a dipping lob.
        if (!Play.Training && stroke==Stroke::Lob && std::abs(Play.Opponent.Z)<8.85f)
        {
            const float finish=Ease(.28f,.87f,p.Preparation)*(1-Loss);
            depth+=Direction*finish*.843f;
            shape.NetHeight-=.51f*finish;
            shape.Top+=1480.f*finish;
            shape.Pace+=.106f*finish;
        }
        speed*=shape.Pace;
        if (!airborne && power) speed*=.79f+.21f*p.Preparation;
        if (!airborne && p.Motion==1 && p.Forehand==0) speed*=1.048f;
        if (p.TwoHands()) x*=.974f;
        if (Computer) AdjustOpponent(x,speed,ball.X,tactics);
        speed*=1-p.Fatigue*.112f;
        // Off-centre contact and tired legs increase angular error for
        // both players. Keep dispersion separate from tactical choices.
        const float stretch=std::clamp((p.HitWidth-.75f)/.58f,0.f,1.f);
        const float error=.075f+.59f*stretch+p.Fatigue*.47f+(100-p.Control)*.003f;
        x+=float(dispersion.NextDouble()*2-1)*error;
        depth+=float(dispersion.NextDouble()*2-1)*error*1.8f;
        return {x,depth,speed};
    }

    void AdjustOpponent(float& x,float& speed,float incomingX,MatchRandom& rng) const
    {
        const int level=Play.Difficulty;
        const auto& p=Play.Self;
        const float attack=std::clamp((2.3f-std::abs(incomingX))*.39f+Play.Opponent.Repeats*.14f,0.f,1.f);
        speed*=1+(level-.9f)*.064f+attack*.097f*level;
        if (Play.Input.Shot==Stroke::Drive) x=std::clamp(x*(1.015f+.034f*level),-4.01f,4.01f);
        if (Play.Training) speed*=.9f;
        if (std::abs(x)>3.1f)
        {
            const float error=(.9f-.19f*level)+.012f*(97-p.Control)+.27f*p.Fatigue;
            x*=level==3?.948f:level==2?.97f:level==1?.99f:1.f;
            x+=float(rng.NextDouble()-.5)*error*1.48f;
        }
        if (Play.ReceivingServe)
        {
            const float margin=std::clamp(3.1f-std::fmax(0.f,p.HitWidth-.8f),2.45f,3.1f);
            x=std::clamp(x,-margin,margin);
        }
    }

    void Block(Trajectory& shot,const BallMotion& ball) const
    {
        const auto& p=Play.Self;
        shot.X+=(ball.X*.17f-shot.X)*(.83f*Loss);
        // High contact and pace carry the block deeper. A stretched
        // return or a late ball behind the hip lands short.
        const float carry=5.55f+.045f*(std::abs(ball.Vz)-12)+.42f*(ball.Y-.85f)
            -.58f*std::fmax(0.f,p.HitWidth-.82f)+.46f*std::fmin(0.f,p.HitDepth);
        shot.Depth+=(Direction*std::clamp(carry,4.65f,6.5f)-shot.Depth)*Loss;
    }
};
}
