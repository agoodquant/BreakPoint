#pragma once
#include "PlayingStyle.h"
#include "DriveTiming.h"
#include "SwingArc.h"

namespace Harbour
{
// The right foot is the lead foot in rig space. A single-hander stays
// side-on longer and opens the arms apart. A second hand on the grip
// calls for a faster turn of the chest and a different recovery step.
struct BackhandDrive
{
    bool Single{},Cut{};
    float Load{},Step{},Turn{},Transfer{},Trail{},Reach{},Rise{},Compact{};
    explicit BackhandDrive(const Player& p,float phase,float block,const DriveTiming& timing)
    {
        if (p.Motion!=2) return;
        Single=!p.Backhand && !p.Slice;
        Cut=p.Slice;
        const bool shortBall=p.Swing==Stroke::Drop;
        const auto plan=PlayingStyle::Of(p).Plan;
        Compact=plan==Pattern::Redirect ? .92f : plan==Pattern::EarlyDrive ? 1.f : 0.f;
        const float full=(1-block)*(1-p.HighPose)*Ease(.23f,.79f,p.Preparation);
        Load=full*Ease(-1.f,-.54f,phase)*(1-Ease(.705f,.996f,phase));
        Step=Ease(-.91f,-.229f,phase);
        Transfer=Ease(-.47f,.206f,phase);
        // Keep the hitting shoulder forward and the chest side-on
        // through a slice. The guide arm opens in the opposite direction.
        Turn=Cut ? Ease(-.196f,.576f,phase) : Ease(-.302f,Single?.442f:.324f,phase);
        Rise=Ease(-.267f,.242f,phase);
        timing.Sequence(Transfer,Turn,Rise);
        Trail=Ease(Single?.132f:.052f,Single?.621f:.572f,phase);
        Reach=(shortBall?0.f:1.f)*full*Ease(.014f,Single?.282f:.251f,phase)*
              (1-Ease(Single?.483f:Cut?.47f:.434f,.987f,phase));
    }

    void Body(Vec (&j)[18],float& hips,float& chest) const
    {
        if (Load<=0) return;
        const float hipsEnd=Single ? .321f : Cut ? .164f : .772f;
        const float wind=Single ? 1.71f : Cut ? 1.413f : 1.58f-.131f*Compact;
        const float finish=Single ? .472f : Cut ? .537f : 1.391f-.118f*Compact;
        hips+=Load*(-.81f+(.81f+hipsEnd)*Transfer-(Single?.205f:.334f)*Trail-hips);
        chest+=Load*(-wind+(wind+finish)*Turn-chest);
        // Place the outside foot, load, then step diagonally across it.
        // The toe stays put until the rear heel has come off the ground.
        const float cross=Single?.035f:Cut?.112f:.198f+.052f*Compact;
        const float stride=Single?.295f:Cut?.238f:.177f-.047f*Compact;
        const float heel=.049f*Transfer*(1-Trail)+.363f*Trail*(1-Trail);
        const float stepLift=.224f*Step*(1-Step);
        j[9]=Mix(j[9],{cross,.087f+stepLift,stride},Load*Step);
        j[6]=Mix(j[6],{-.358f+.051f*Trail,.087f+heel,-.225f+(stride+.225f)*Trail},Load);
        const Vec stance{-.151f+(Single?.119f:.22f)*Transfer-.032f*Trail,
                         .742f+.142f*Rise-.045f*Trail,
                         -.139f+(Single?.296f:.218f)*Transfer+(Single?.055f:.049f)*Trail};
        const Vec delta=(stance-j[0])*Load;
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+delta;
        for (int k:{2,3}) j[k]=j[k]+Vec{-.049f,0,.067f-.04f*Transfer}*Load;
        j[1]=j[1]+Vec{-.017f,0,.021f-.013f*Transfer}*Load;
    }

    float Toe(int side,float prior) const
    {
        const float front=Single ? -.531f+.51f*Trail : -.181f+.398f*Turn;
        const float back=-.914f+.627f*Transfer+(Single?0.f:.306f)*Trail;
        const float w=side>0 ? Step*Load : Load;
        return prior+((side>0?front:back)-prior)*w;
    }

    Vec Knee(int side,Vec prior) const
    {
        const float front=Single ? -.632f+.466f*Transfer : -.29f+.673f*Transfer;
        const float rear=-.834f+1.004f*Transfer-.39f*Trail;
        return Mix(prior,Frame::Torso(side>0 ? front : rear).front,Load);
    }

    // Keep the strings outside the head during the first part of the
    // turn. A direct blend from the ready position cuts across the face.
    static void TakeBack(const Player& p,float t,float block,Vec& grip,Vec& shaft)
    {
        if (p.Motion!=2 || t>=-.42f) return;
        const float takeback=Ease(-.98f,-.792f,t)*(1-Ease(-.72f,-.42f,t))*
                             (1-block)*(1-p.HighPose);
        shaft=SwingArc::Between(shaft,Vec{-.685f,.725f,.061f}.Unit(),takeback);
        grip=grip+Vec{-.058f,.015f,.06f}*takeback;
    }

    // The free hand carries the throat through the unit turn. Release
    // during the drop, then send the arms in opposite directions so the
    // chest stays side-on through a one-handed contact.
    static float Support(const Player& p)
    {
        if (p.Motion!=2 || (p.Backhand && !p.Slice) || p.Feeding) return 0.f;
        const float t=p.MotionTime;
        return Ease(-1.f,-.845f,t)*(1-Ease(-.396f,-.199f,t))*
               Ease(.39f,.761f,p.Preparation)*(1-p.HighPose)*(1-p.VolleyPose);
    }

    static Vec Throat(Vec grip,Vec shaft)
    {
        return grip+shaft*.178f+Vec{-.016f,.002f,0.f};
    }

    Vec Guide(const Player& p,Vec shoulder,Vec free,Vec grip,Vec shaft,float block) const
    {
        if ((!Single && !Cut) || p.Feeding) return free;
        const float t=p.MotionTime;
        const float balance=Load*Ease(-.355f,.063f,t)*(1-Ease(.34f,.748f,t));
        const float lift=Ease(-.023f,.197f,t);
        const Vec counter=Mix({-.377f,-.204f,-.273f},{-.451f,-.071f,-.318f},lift);
        const Vec trailing=Mix(free,shoulder+counter,balance);
        return Mix(trailing,Throat(grip,shaft),Support(p)*(1-block));
    }

    void Extend(Vec shoulder,Vec& grip,Vec& shaft) const
    {
        if (Reach<=0) return;
        if (Single)
        {
            // Keep a long radius past contact. The shoulder carries the
            // hand up and out, then the elbow folds as the back foot lands.
            const Vec high=Mix({.145f,.162f,.583f},{.447f,.269f,.282f},Trail);
            const Vec head=Mix({.21f,.813f,.464f},{.643f,.77f,-.157f},Trail);
            grip=Mix(grip,shoulder+high,Reach);
            shaft=SwingArc::Between(shaft,head.Unit(),Reach);
        }
        else if (Cut)
        {
            // A slice extends below the ball before the racket comes
            // back up. The guide hand stays behind for balance.
            const Vec path=Mix({-.149f,-.293f,.548f},{.002f,-.164f,.534f},Trail);
            const Vec open=Mix({-.514f,-.069f,.851f},{-.395f,.322f,.84f},Trail);
            grip=Mix(grip,shoulder+path,Reach);
            shaft=SwingArc::Between(shaft,open.Unit(),Reach);
        }
        else
        {
            const Vec path=Mix({.308f,.223f,.371f},{.396f,.294f,.199f},Trail);
            const Vec axis=Mix({.252f,.918f,.164f},{.562f,.52f,-.647f},Trail);
            grip=Mix(grip,shoulder+path,Reach);
            shaft=SwingArc::Between(shaft,axis.Unit(),Reach);
        }
    }
};
}
