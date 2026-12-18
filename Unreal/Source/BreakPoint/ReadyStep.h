#pragma once
#include "Roster.h"
#include "SwingArc.h"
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
        // A receiver first brings the feet in, then opens them on the
        // way down. Filter an opponent's revised contact estimate so it
        // can't drag a recovery step backwards or restart the hop.
        auto& steps=p.Steps;
        steps.Tempo+=dt;
        const float gather=preparing ? Ease(.56f,.19f,lead)*Ease(.025f,.144f,lead) : 0.f;
        steps.Gather+=std::clamp(gather-steps.Gather,-8.45f*dt,6.32f*dt);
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
    float Gather{},Shift{},Pulse{},Support{},Counter{},Release{},Ready{};
    float Brace{},Shade{};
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
        const float cadence=6.37f+.29f*p.Footwork+.117f*(p.Identity%4);
        const float beat=p.Steps.Tempo*cadence+.918f*p.Identity;
        Gather=p.Steps.Gather;
        Shift=std::sin(beat)*(.029f+.013f*Gather)*(1-Wide);
        Pulse=std::sin(2*beat-.317f)*(1-Wide);
        Counter=direction*(.049f+.044f*Ease(.65f,4.f,pace));
        // As the hitter crosses back, let the hoop travel low ahead of
        // the moving hip. The free hand finds the throat on deceleration.
        const float sprint=Ease(2.2f,5.54f,pace);
        Support=1-sprint;
        Brace=p.Steps.Receive*Support;
        Shade=p.Steps.SideBias*Support;
        Release=p.Motion<0 ? 0.f : Ease(.448f,.986f,p.MotionTime);
        Ready=std::max(active,Release*Ease(0,1,p.Alert))*(1-std::abs(p.Pivot));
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
        const Vec drop{Weight*(Shift*(1-.61f*Brace)+.039f*Shade),
                       Weight*(Lift-Sink+.008f*Pulse+.015f*Gather-.039f*Brace),
                       Weight*(.038f*Gather+.067f*Wide+.023f*Brace)};
        const Vec reach{0,-.012f*Weight,Weight*(.064f+.025f*Guard+.29f*Sink+.026f*Settle)};
        j[0]=j[0]+drop-reach*.42f;
        for (int i:{1,2,3,10,12,13,15,16})
            j[i]=j[i]+drop+reach*(i==1?.35f:i==3?1.51f:1.f);
        for (int side:{-1,1})
        {
            Vec& shoe=j[side<0?6:9];
            const float close=Gather*(1-Wide);
            const float pick=4*close*(1-close);
            shoe.x+=side*Weight*(.054f+.075f*Wide-.092f*close);
            shoe.y+=Weight*(Lift+.018f*pick*(side<0?1.f:.61f));
            shoe.z+=Weight*(side*(.067f-.03f*close)+.081f*Wide+.037f*close);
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
        const float ready=std::max(Ready*(.67f+.33f*Support),Weight+(1-Weight)*Travel*.88f);
        if (ready<=0) return;
        // The net guard is high and compact. A receiver at the back
        // holds the racket around belt level, tipping the strings up
        // on the split. A fast chase frees the off arm for balance.
        const float raise=.12f*Guard+.031f*Wide+.013f*Pulse;
        const Vec palm=j[1]+Vec{.122f+Counter-.55f*Shift+.093f*(1-Support)+.062f*Shade,
                               -.103f+raise-.064f*(1-Support)+.063f*Brace,.39f+.018f*Settle};
        const Vec shaft=Vec{-.252f+Counter*1.48f+.089f*Guard+.034f*Pulse+.118f*Brace+.215f*Shade,
                            .162f+.218f*Guard+.043f*Wide+.019f*Pulse-.086f*(1-Support)+.091f*Brace,
                            .336f-.119f*Guard-.032f*Brace}.Unit();
        j[15]=Mix(j[15],palm,ready);
        axis=SwingArc::Between(axis,shaft,ready);
        const float catchUp=std::max(Support,Travel);
        j[12]=Mix(j[12],j[15]+axis*.239f+Vec{-.039f,.008f,-.017f},ready*catchUp);
    }
};
}
