#pragma once
#include "PlayingStyle.h"
#include "DriveTiming.h"
#include "SwingArc.h"

namespace Harbour
{
// One local right-handed rig, mirrored only at the court boundary.
// Use swing phase for the loading step (which can be held) and seconds
// relative to impact for events that must stay with the ball.
struct ForehandDrive
{
    bool Cut{};
    float Load{},Rise{},Follow{},Settle{},Wrap{},Lift{},Compact{},Push{},Running{};
    explicit ForehandDrive(const Player& p,float phase,float block,const DriveTiming& timing)
    {
        if (p.Motion!=1) return;
        Cut=p.Slice;
        const auto plan=PlayingStyle::Of(p).Plan;
        Compact=plan==Pattern::EarlyDrive ? 1.f : plan==Pattern::Redirect ? .67f : 0.f;
        Lift=p.Swing==Stroke::Topspin ? (plan==Pattern::HeavySpin ? 1.f : .71f) :
             p.Swing==Stroke::Lob ? .84f : plan==Pattern::HeavySpin ? .33f : .06f;
        const float weight=(1-block)*(1-p.HighPose)*Ease(.28f,.88f,p.Preparation);
        Load=weight*Ease(-1.f,-.56f,phase)*(1-Ease(.60f,.98f,phase));
        // The ground reaction starts under the outside leg. It drives
        // the pelvis forward before the shoulder and racket come round.
        Push=Ease(-.481f,Cut?.346f:.204f,phase);
        Rise=Ease(-.234f,.243f,phase);
        timing.Legs(Push,Rise);
        Follow=Ease(.015f,.517f,phase);
        Settle=Ease(.11f,.64f,phase);
        if (Cut) return;
        Wrap=Ease(.003f,.23f,phase)*(1-Ease(.532f,.989f,phase))*weight;
        if (p.Swing==Stroke::Topspin || p.Swing==Stroke::Lob)
            Running=p.Steps.Load*Ease(.069f,.317f,phase);
    }

    void Body(Vec (&j)[18]) const
    {
        if (Load<=0) return;

        // The inside foot stays down. The opposite heel lifts, the
        // femur turns in, then the foot steps round to form a new base.
        const float semiOpen=.059f*Lift+.032f*Compact;
        const float transfer=.79f*Push+.21f*Follow;
        const float leg=Cut ? .64f : 1.f;
        const Vec stance{.14f-.249f*transfer,
                         .733f+leg*(.154f*Rise-.044f*Settle),
                         -.147f+.251f*transfer};
        const Vec move=(stance-j[0])*Load;
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+move;
        j[6]=Mix(j[6],{-.306f,.087f,.212f-semiOpen},Load);
        const float heel=4*Settle*(1-Settle);
        const float lift=.072f*Push*(1-Settle)+.107f*heel;
        j[9]=Mix(j[9],{.321f-.079f*Settle+.052f*heel,.087f+lift*leg,-.225f+semiOpen+.527f*Settle*leg},Load);

        // Keep the rib cage above the pelvis with a slight lean into
        // contact. The head and racket are solved independently below.
        const float tilt=Load*(.044f+.048f*Rise);
        j[1]=j[1]+Vec{tilt*.36f,0,.024f*Load*(1-Push)};
        for (int k:{2,3}) j[k]=j[k]+Vec{tilt,0,.051f*Load*(1-Push)};
    }

    float Toe(int side,float rest) const
    {
        const float angle=side>0 ? 1.18f-1.317f*Push-.351f*Settle : .053f-.648f*Follow;
        return rest+Load*((Cut?.72f:1.f)*angle-rest);
    }

    Vec Knee(int side,Vec neutral) const
    {
        const float angle=side>0 ? 1.056f-1.432f*Push-.184f*Settle : .173f-.766f*Push;
        return Mix(neutral,Frame::Torso((Cut?.72f:1.f)*angle).front,Load);
    }

    // Extend the guide hand across the body while coiling. As the
    // torso opens, the elbow folds to the ribs and the open palm stays
    // above the belt, clear of the racket on its way across the chest.
    Vec Balance(const Player& p,Vec shoulder,Frame spine,Vec original) const
    {
        const Vec mark{.516f,-.054f,.269f};
        const Vec fold=spine.Apply({-.064f+.243f*Rise,-.073f+.052f*Rise,.38f-.083f*Rise});
        const Vec hand=Mix(original,shoulder+Mix(mark,fold,Push),Load);
        if (Load<=0.f) return hand;

        // For a ball into the body, tuck the free hand before the
        // racket accelerates. Let it come back as the forearm passes.
        const float room=(p.CrossedHip ? -1.f : 1.f)*p.HitWidth/p.Scale();
        const float close=1-Ease(.548f,.712f,room);
        const float t=p.MotionTime;
        const float curl=Ease(-.363f,-.106f,t)*(1-Ease(.148f,.53f,t));
        return hand+spine.Apply({-.205f,-.061f,-.021f})*(Load*close*curl);
    }

    // Only the follow-through is authored here. The impact circle
    // owns the wrist and shaft throughout the actual strike.
    void Finish(Vec shoulder,Vec& grip,Vec& shaft) const
    {
        if (Wrap<=0) return;
        const Vec high{-.262f+.192f*Lift,.356f+.09f*Lift,.305f-.032f*Lift};
        const Vec end{-.413f+.224f*Lift,.279f+.115f*Lift,.132f+.096f*Compact};
        const Vec fold=Mix(high,end,Settle);
        const Vec travel=Mix({-.795f,.483f,.322f},{-.68f,.041f,-.728f},Settle);
        const Vec top=Mix({-.44f,.867f,.173f},{-.93f,.22f,-.26f},Settle);
        // A stretched lift can finish over the hitting shoulder while
        // the feet are already returning. Keep the hoop above the head.
        const Vec up=Mix({.163f,.384f,.31f},{.115f,.488f,.136f},Settle);
        const Vec loop=Mix({.132f,.93f,.14f},{-.73f,.65f,-.163f},Settle);
        grip=Mix(grip,shoulder+Mix(fold,up,Running),Wrap);
        shaft=SwingArc::Between(shaft,Mix(Mix(travel,top,Lift),loop,Running).Unit(),Wrap);
    }
};
}
