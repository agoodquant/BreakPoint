#pragma once
#include "CourtsideLens.h"
#include "PointHighlight.h"
#include "StrokeStudio.h"

namespace Harbour
{
// Two shots and a cutaway share the same sideline. The wide angle lets
// the outside foot, hand and outgoing ball cross the frame together. The
// insert is composed from the striking face at contact, so the spinning
// racket never spins the camera with it.
struct ImpactLens
{
    // A low, diagonal view can put the net or its post between the
    // camera and a player finishing a short lob. At the net, let the
    // motion travel along the sideline on the hitter's own half.
    static float Sideline(float depth,float sweep,bool finish)
    {
        const float angle=.813f+.792f*sweep+(finish?.274f:0);
        const float gap=std::abs(depth);
        const float turn=1-Ease(3.38f,7.72f,gap);
        const float side=1.508f+.274f*sweep+(finish?.154f:0)+.23f*(1-Ease(1.45f,3.24f,gap));
        return angle+turn*(side-angle);
    }

    static CourtsideLens Compose(const StrokeStudio& studio,const Rig& rig,const Moment& scene,Vec shift)
    {
        return Frame({studio.Director,studio.Reply().Players[studio.Subject],studio.Subject,studio.Seconds(),
                    studio.Shot().Path==Route::Wide,studio.Hidden,studio.Lens},rig,scene,shift);
    }
    static CourtsideLens Winner(const PointHighlight& shot,const ReviewBuffer& tape,
                                 const Rig& rig,const Moment& scene,Vec shift)
    {
        return Frame({shot.Director(),shot.Strike(tape).Players[shot.Subject],shot.Subject,shot.Seconds(),
                     false,true,{}},rig,scene,shift);
    }
private:
    struct Framing
    {
        const ImpactClock& Director;
        const Player& Strike;
        int Subject;
        float Time;
        bool Wide,Hidden;
        ReplayLens Lens;
    };
    static CourtsideLens Frame(const Framing& shot,const Rig& rig,const Moment& scene,Vec shift)
    {
        const auto& director=shot.Director;
        const float time=shot.Time;
        const float screen=float(director.Screen(time));
        const auto& p=scene.Players[shot.Subject];
        const auto& strike=shot.Strike;
        const float end=shot.Subject ? -1.f : 1.f;
        const float wing=strike.Hand*(strike.Motion==2 ? -1.f : 1.f);
        const bool serve=strike.Motion==0;
        const bool tall=strike.Overhead || serve;
        const int stage=director.Cut(time);
        Vec focus,ray;
        float degrees=0,distance=0;
        if (stage==0 && !director.WholeSwing)
        {
            Pose atBall;
            atBall.Sample(rig,strike);
            Vec normal=atBall.bone[16].front;
            normal.x*=strike.Hand*end;
            normal.z*=end;
            const Vec side=Vec{normal.z*wing,0,-normal.x*wing}.Unit();
            const float travel=Ease(-1.22f,1.24f,screen);
            const float edge=Ease(.36f,1.13f,std::abs(screen));
            const float pan=.588f-.329f*Ease(-1.1f,.026f,screen);
            ray=(side*std::cos(pan)+normal*std::sin(pan)+Vec{0,.182f-.146f*travel,0}).Unit();
            Pose current;
            current.Sample(rig,p);
            const auto mark=RacketTrack::Measurement::From(p,current,shot.Subject);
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
            const bool wide=shot.Wide;
            const float sweep=Ease(-2.69f,2.64f,screen);
            const float press=Ease(-.416f,-.022f,time)*(1-Ease(.09f,.493f,time));
            // Lead the toss by a few beats. Ride the complete service arc,
            // including the outside shoe when the knees unload. Keep the
            // controls clear of the shoes even with the longest delivery.
            const float lift=serve ? Ease(-.957f,-.49f,time/ServePath::Duration(strike.Delivery)) :
                tall ? Ease(-.603f,-.051f,time) : 0;
            const float rise=lift*(1-Ease(.027f,.307f,time));
            const float reserve=shot.Hidden ? 0.f : 1.f;
            const float height=(.946f+.138f*press+.625f*rise-.081f*reserve)*p.Scale();
            focus={p.X+end*wing*(.061f+.259f*press),height,p.Z+end*(.112f+.219f*press)};
            const float yaw=wing*Sideline(strike.Z,sweep,stage>0);
            const float low=tall ? -.121f : -.041f;
            ray=Vec{std::sin(yaw)*end,low+.108f*sweep,std::cos(yaw)*end}.Unit();
            distance=(4.46f-.51f*press+.28f*float(wide)+2.34f*rise+
                      reserve*(.72f+.444f*rise))*p.Scale();
            degrees=56.4f;
        }
        const auto& optic=shot.Lens;
        const float yaw=std::atan2(ray.x,ray.z)+optic.Orbit;
        const float pitch=std::clamp(std::asin(std::clamp(ray.y,-1.f,1.f))+optic.Tilt,-1.45f,1.45f);
        ray=Vec{std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
        return {focus+ray*distance,focus,std::clamp(degrees/optic.Zoom,10.f,86.f)};
    }
};
}
