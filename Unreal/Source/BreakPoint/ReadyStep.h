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
        {
            p.SplitClock=-lead;
            p.SplitAge=0;
        }
        else
        {
            p.SplitClock=std::min(.5f,p.SplitClock+dt);
            p.SplitAge=std::min(.5f,p.SplitAge+dt);
        }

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
    float Moving{},Transfer{},Travel{},Settle{},Lift{};
    ReadyStep(const Player& p,float engage)
    {
        if (p.Alert<=0 || p.ServingStance || p.Feeding) return;
        const float active=Ease(0,1,p.Alert)*(1-engage);
        Weight=active*(1-Ease(.085f,.72f,p.Run));
        Guard=1-Ease(3.8f,9.3f,std::abs(p.Z));
        const float t=p.SplitClock;
        const float bend=Ease(-.174f,-.111f,t)*(1-Ease(-.108f,-.039f,t));
        const float land=Ease(.034f,.118f,t)*(1-Ease(.13f,.307f,t));
        const float flight=std::clamp((t+.071f)/.156f,0.f,1.f);
        Air=4*flight*(1-flight);
        Wide=Ease(-.067f,.071f,t)*(1-Ease(.135f,.337f,t));
        Sink=.026f+.020f*Guard+.023f*bend+.054f*land;
        const float pace=std::hypot(p.VelocityX,p.VelocityZ);
        const float end=p.Z>0 ? -1.f : 1.f;
        const float direction=std::clamp(p.VelocityX*end*p.Hand/2.8f,-1.f,1.f);
        // On a revised interception the first estimate can be very
        // close to contact. Never jump straight to the airborne pose.
        const float pulse=Ease(0,.073f,p.SplitAge)*Ease(-.161f,-.045f,t)*(1-Ease(.136f,.289f,t));
        // Regroup in the air on the way back to court. At a full chase
        // there is only time to shorten the stride, not to stop and hop.
        Moving=active*pulse*(1-.76f*Ease(3.42f,7.21f,pace))*(1-std::abs(p.Pivot));
        Travel=Ease(.12f,1.74f,pace)*Moving;
        Settle=land;
        Lift=Air*(.032f+.006f*Guard);
        Transfer=direction*Ease(.034f,.113f,t)*(1-Ease(.139f,.252f,t))*Moving;
    }

    void Body(Vec (&j)[18]) const
    {
        if (Weight<=0) return;
        const Vec drop{0,Weight*(Lift-Sink),0};
        const Vec reach{0,0,Weight*(.036f+.025f*Guard+.23f*Sink)};
        j[0]=j[0]+drop-reach*.42f;
        for (int i:{1,2,3,10,12,13,15,16})
            j[i]=j[i]+drop+reach*(i==1?.18f:i==3?1.21f:1.f);
        for (int side:{-1,1})
        {
            Vec& shoe=j[side<0?6:9];
            shoe.x+=side*Weight*(.024f+.045f*Wide);
            shoe.y+=Weight*Lift;
            shoe.z+=side*.06f*Weight;
        }
    }

    // Applied after the stride so a moving receiver can still split.
    // The foot on the intended side opens first, the other leg pushes.
    void Landing(Vec (&j)[18],float& hips,float& chest) const
    {
        if (Moving<=0) return;
        const float load=Travel*(.026f+.042f*Settle-Lift);
        const Vec delta{.043f*Transfer,-load,.016f*Travel};
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+delta;
        hips*=1-.42f*Travel;
        chest*=1-.63f*Travel;
        for (int side:{-1,1})
        {
            Vec& shoe=j[side<0?6:9];
            const float release=std::max(0.f,side*Transfer);
            const float spread=side*(.282f+.032f*Wide+.036f*release);
            shoe.x+=(spread-shoe.x)*Travel*.68f;
            shoe.z+=(side*.036f-shoe.z)*Travel*.61f;
            shoe.y+=(.087f+Lift-shoe.y)*Travel*.74f;
            shoe.y+=std::max(0.f,.087f+Lift-shoe.y)*Travel+.042f*release;
        }
    }

    void Hands(Vec (&j)[18],Vec& axis) const
    {
        const float ready=Weight+(1-Weight)*Travel*.85f;
        if (ready<=0) return;
        // Raise the strings at net. Leave the non-dominant palm
        // resting at the throat until the player chooses a wing.
        const Vec palm=j[1]+Vec{.108f,.036f+.081f*Guard,.387f+.038f*Guard};
        const Vec shaft=Vec{-.215f+.058f*Guard,.376f+.074f*Guard,.159f}.Unit();
        j[15]=Mix(j[15],palm,ready);
        axis=Mix(axis,shaft,ready).Unit();
        j[12]=Mix(j[12],palm+shaft*.231f+Vec{-.046f,.006f,.005f},ready);
    }
};
}
