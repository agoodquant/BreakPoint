#pragma once
#include "Roster.h"
#include "TennisRig.h"

namespace Harbour
{
// One small hop timed to the other racket. Once the feet leave the
// ground, a revised estimate of contact cannot rewind the jump.
struct ReadyStep
{
    static void Advance(Player& p,bool active,float lead,bool chase,float across,float dt)
    {
        const bool preparing=active && !p.ServingStance && !p.Feeding;
        p.Alert=std::clamp(p.Alert+(preparing?4.1f:-5.2f)*dt,0.f,1.f);
        if (preparing && p.SplitClock>=.38f && lead>.054f && lead<=.174f)
            p.SplitClock=-lead;
        else p.SplitClock=std::min(.5f,p.SplitClock+dt);

        // Preserve the chosen outside shoulder as the ball crosses the
        // runner. Changing sign mid-stride would reverse the entire body.
        const float end=p.Z>0?-1.f:1.f;
        const float back=-p.VelocityZ*end;
        const float side=std::abs(p.Pivot)>.03f ? float(Sign(p.Pivot)) :
                         (across*end*p.Hand<0?-1.f:1.f);
        const float pivot=chase && !p.StrokeSide ? side*Ease(1.65f,5.f,back) : 0.f;
        p.Pivot+=std::clamp(pivot-p.Pivot,-3.43f*dt,3.43f*dt);
    }

    float Weight{},Guard{},Air{},Sink{},Wide{};
    ReadyStep(const Player& p,float engage)
    {
        if (p.Alert<=0 || p.ServingStance || p.Feeding) return;
        Weight=Ease(0,1,p.Alert)*(1-Ease(.085f,.72f,p.Run))*(1-engage);
        Guard=1-Ease(3.8f,9.3f,std::abs(p.Z));
        const float t=p.SplitClock;
        const float bend=Ease(-.174f,-.111f,t)*(1-Ease(-.108f,-.039f,t));
        const float land=Ease(.034f,.118f,t)*(1-Ease(.13f,.307f,t));
        const float flight=std::clamp((t+.071f)/.156f,0.f,1.f);
        Air=4*flight*(1-flight);
        Wide=Ease(-.067f,.071f,t)*(1-Ease(.135f,.337f,t));
        Sink=.026f+.020f*Guard+.023f*bend+.054f*land;
    }

    void Body(Vec (&j)[18]) const
    {
        if (Weight<=0) return;
        const float lift=Air*(.032f+.006f*Guard);
        const Vec drop{0,Weight*(lift-Sink),0};
        const Vec reach{0,0,Weight*(.036f+.025f*Guard+.23f*Sink)};
        j[0]=j[0]+drop-reach*.42f;
        for (int i:{1,2,3,10,12,13,15,16})
            j[i]=j[i]+drop+reach*(i==1?.18f:i==3?1.21f:1.f);
        for (int side:{-1,1})
        {
            Vec& shoe=j[side<0?6:9];
            shoe.x+=side*Weight*(.024f+.045f*Wide);
            shoe.y+=Weight*lift;
            shoe.z+=side*.06f*Weight;
        }
    }

    void Hands(Vec (&j)[18],Vec& axis) const
    {
        if (Weight<=0) return;
        // Raise the strings at net. Leave the non-dominant palm
        // resting at the throat until the player chooses a wing.
        const Vec palm=j[1]+Vec{.108f,.036f+.081f*Guard,.387f+.038f*Guard};
        const Vec shaft=Vec{-.215f+.058f*Guard,.376f+.074f*Guard,.159f}.Unit();
        j[15]=Mix(j[15],palm,Weight);
        axis=Mix(axis,shaft,Weight).Unit();
        j[12]=Mix(j[12],palm+shaft*.231f+Vec{-.046f,.006f,.005f},Weight);
    }
};
}
