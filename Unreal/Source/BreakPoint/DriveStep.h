#pragma once
#include "PlayingStyle.h"
#include "SwingArc.h"

namespace Harbour
{
// The legs commit before the racket does. Read the available time and
// spacing during the approach, then carry the same impulse through the
// air, including the first frames after the incoming ball has gone.
struct DriveStep
{
    static void Load(Player& p)
    {
        auto& spring=p.Steps.Spring;
        if (p.Motion<=0 || p.Feeding || p.MotionTime<-.81f)
        {
            spring=0;
            return;
        }
        const float seconds=SwingArc::Seconds(p);
        if (seconds>=-.057f || seconds<-.427f) return;

        const bool attack=!p.Slice && !p.SingleDrive() &&
            (p.Swing==Stroke::Drive || p.Swing==Stroke::Topspin);
        const float width=(p.CrossedHip?-1.f:1.f)*p.HitWidth/p.Scale();
        const float space=Ease(.274f,.635f,width)*(1-Ease(1.024f,1.39f,width));
        const float time=Ease(.67f,.957f,p.Preparation)*Ease(.097f,.353f,p.HitDepth);
        const float base=1-Ease(.12f,.732f,p.Steps.Load);
        const float height=p.HitHeight/p.Scale();
        const float shortBall=Ease(11.25f,8.88f,std::abs(p.Z))*Ease(.611f,.897f,height);
        const auto style=PlayingStyle::Of(p).Plan;
        const float spin=style==Pattern::HeavySpin && p.Motion==1 ? .03f : 0.f;
        const float lift=Ease(1.032f-spin,1.344f-spin,height);
        const float springCourt=p.Steps.Surface==1 ? .817f : 1.f;
        const float quality=float(attack)*space*time*base*(1-p.HighPose)*(1-p.VolleyPose);
        const float goal=quality*springCourt*std::max(lift,shortBall);
        // A new interception estimate shouldn't straighten the knees
        // in a single tick. The final transfer is ballistic.
        spring+=.176f*(goal-spring);
    }

    int Lead=6;
    float Weight{},Lift{},Push{},Settle{},Land{},Free{};
    explicit DriveStep(const Player& p)
    {
        if (p.Motion<=0 || p.Steps.Spring<=.001f) return;
        const float t=SwingArc::Seconds(p);
        const float end=1-Ease(.246f,.441f,t);
        const float energy=p.Steps.Spring*Ease(-.291f,-.164f,t)*end;
        Weight=energy;
        Lead=p.Motion==1 ? 6 : 9;
        // At maximum drive, 220 ms of flight corresponds to a rise
        // of about 6 cm. Flex the trailing knee a little more than this.
        const float u=std::clamp((t+.066f)/.22f,0.f,1.f);
        Lift=4*u*(1-u);
        Push=Ease(-.201f,.152f,t);
        Free=energy*Ease(-.135f,-.051f,t)*(1-Ease(.104f,.205f,t));
        Land=Ease(.075f,.195f,t)*(1-Ease(.198f,.358f,t));
        Settle=Ease(-.218f,-.137f,t)*(1-Ease(-.139f,-.037f,t));
    }

    void Apply(Vec (&j)[18],float& hips,float& chest) const
    {
        if (Weight<=0) return;
        const int rear=15-Lead;
        const float side=Lead==6 ? 1.f : -1.f;
        const Vec drive=Vec{side*(.019f-.061f*Push),
            -.043f*Settle+.064f*Lift-.068f*Land,.128f*Push-.044f*Settle}*Weight;
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+drive;
        hips+=side*Weight*(.112f*Settle-.127f*Push);
        chest+=side*Weight*(.068f*Settle-.089f*Push);
        // The opposite foot lands first. The trailing leg swings
        // through and around the body before the next recovery step.
        j[Lead].z+=Weight*(.153f*Push-.052f*Settle);
        j[Lead].y+=Weight*.091f*Lift;
        j[rear].z+=Weight*(.094f*Push-.139f*Lift);
        j[rear].x+=side*Weight*(.053f*Push+.047f*Lift);
        j[rear].y+=Weight*(.095f*Lift+.038f*Land);
    }
};
}
