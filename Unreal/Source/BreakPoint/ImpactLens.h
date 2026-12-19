#pragma once
#include "CourtsideLens.h"
#include "StrokeStudio.h"

namespace Harbour
{
// Two shots and a cutaway share the same sideline. The wide angle lets
// the outside foot, hand and outgoing ball cross the frame together. The
// insert is composed from the striking face at contact, so the spinning
// racket never spins the camera with it.
struct ImpactLens
{
    static CourtsideLens Compose(const StrokeStudio& studio,const Rig& rig,const Moment& scene,Vec shift)
    {
        const auto& director=studio.Director;
        const float time=studio.Seconds();
        const float screen=float(director.Screen(time));
        const auto& p=scene.Players[0];
        const float wing=studio.Wing();
        const bool tall=p.Overhead || p.Motion==0;
        const int stage=director.Cut(time);
        Vec focus,ray;
        float degrees=0,distance=0;
        if (stage==0 && !director.WholeSwing)
        {
            const auto& strike=studio.Reply().Players[0];
            Pose atBall;
            atBall.Sample(rig,strike);
            Vec normal=atBall.bone[16].front;
            normal.x*=strike.Hand;
            const Vec side=Vec{normal.z*wing,0,-normal.x*wing}.Unit();
            const float travel=Ease(-1.22f,1.24f,screen);
            const float edge=Ease(.36f,1.13f,std::abs(screen));
            const float pan=.588f-.329f*Ease(-1.1f,.026f,screen);
            ray=(side*std::cos(pan)+normal*std::sin(pan)+Vec{0,.182f-.146f*travel,0}).Unit();
            Pose current;
            current.Sample(rig,p);
            const auto mark=RacketTrack::Measurement::From(p,current);
            const auto& b=scene.Ball;
            const Vec ball=Vec{b.X,b.Y,b.Z}+shift;
            // Pull back as the ball departs. At the centre of the cut
            // keep the focal plane on the felt and its contact patch.
            focus=Mix(mark.Strings,ball,.51f)+normal*.004f;
            distance=.931f+edge*(tall?1.019f:.651f);
            degrees=24.8f+edge*10.8f;
        }
        else
        {
            const bool wide=studio.Shot().Path==Route::Wide;
            const float sweep=Ease(-2.69f,2.64f,screen);
            const float press=Ease(-.416f,-.022f,time)*(1-Ease(.09f,.493f,time));
            const float rise=tall ? Ease(-.603f,-.051f,time)*(1-Ease(.015f,.27f,time)) : 0;
            const float height=(.946f+.138f*press+.526f*rise)*p.Scale();
            focus={p.X+wing*(.061f+.259f*press),height,p.Z+.112f+.219f*press};
            const float yaw=wing*(.813f+.792f*sweep+(stage>0?.274f:0));
            const float low=tall ? -.121f : -.041f;
            ray=Vec{std::sin(yaw),low+.108f*sweep,std::cos(yaw)}.Unit();
            distance=4.46f-.51f*press+.28f*float(wide)+1.29f*rise;
            degrees=56.4f;
        }
        const auto& optic=studio.Lens;
        const float yaw=std::atan2(ray.x,ray.z)+optic.Orbit;
        const float pitch=std::clamp(std::asin(std::clamp(ray.y,-1.f,1.f))+optic.Tilt,-1.45f,1.45f);
        ray=Vec{std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
        return {focus+ray*distance,focus,std::clamp(degrees/optic.Zoom,10.f,86.f)};
    }
};
}
