#pragma once
#include "FootPlant.h"
#include "WalkBack.h"
#include "MatchClock.h"

namespace Harbour
{
// The body faces down the path while the feet remember their positions
// on the court. Keep the history in court axes and solve the next stride
// in the athlete's axes. A turn never drags a planted foot with the pelvis.
struct WalkPose
{
    static Player Local(const Player& p)
    {
        Player local=p;
        const Frame turn=Frame::Torso(-p.WalkYaw);
        const Vec origin=FootPlant::Origin(p);
        const Vec v=turn.Apply({p.VelocityX*p.Hand,0,p.VelocityZ});
        local.VelocityX=v.x*p.Hand;
        local.VelocityZ=v.z;
        local.Steps.BeforeStep=turn.Apply(p.Steps.BeforeStep);
        for (int i:{0,1})
        {
            if (p.Sole[i].y>0) local.Sole[i]=origin+turn.Apply(p.Sole[i]-origin);
            local.Steps.Shoe[i].Travel=turn.Apply(p.Steps.Shoe[i].Travel);
            local.Steps.Shoe[i].Yaw-=p.WalkYaw;
        }
        return local;
    }

    // Rotate the shaft along a great circle and wind the grip about it.
    // Blending the three axes independently would collapse a turning wrist.
    static Frame Orient(const Frame& start,const Frame& finish,float u)
    {
        if (u<=0) return start;
        if (u>=1) return finish;
        const Vec up=SwingArc::Between(start.up,finish.up,u);
        const Vec a=SwingArc::Transport(start.up,up,start.right);
        const Vec b=SwingArc::Transport(finish.up,up,finish.right);
        const float angle=std::atan2(up.Dot(a.Cross(b)),a.Dot(b));
        const Vec right=SwingArc::Rotate(a,up,u*angle);
        return {right,up,right.Cross(up)};
    }

    // Use the planted shoe as the start of each adjustment step. Only
    // move it across the baseline during the airborne part. When drawing
    // between physics ticks use the recorded sole, never solve it again.
    static void PositionShoe(const Player& p,int side,bool advance,Vec start,Frame from,
                             Vec goal,Frame to,Vec& ankle,Frame& shoe)
    {
        const auto phase=[side](float t)
        {
            return side<0 ? Ease(0,.508f,t) : Ease(.481f,1,t);
        };
        const float u=phase(p.Gather);
        const int index=side>0;
        const bool hasPrint=p.Sole[index].y>0;
        const auto& turn=p.Steps.Shoe[index];
        const Vec old=hasPrint ? p.Sole[index]-FootPlant::Origin(p) : start;
        const Frame orientation=hasPrint ? Frame::Torso(turn.Yaw,turn.Pitch) : from;
        if (hasPrint && !advance)
        {
            ankle=old;
            shoe=orientation;
            return;
        }
        const float prior=hasPrint ? phase(p.Gather-MatchClock::Step/WalkBack::GatherSeconds) : 0;
        const float moved=Ease(.076f,.924f,prior);
        const float amount=moved>=1 ? 1 : (Ease(.076f,.924f,u)-moved)/(1-moved);
        shoe=Orient(orientation,to,amount);
        ankle=Mix(old,goal,amount);
        const float ground=ShoeRoll(ShoeRoll::Pitch(shoe)).Support(shoe);
        ankle.y=std::max(start.y+(goal.y-start.y)*u,ground)+.169f*u*(1-u);
    }

    // Retain the elbow plane from both grips through a change of stance.
    static Vec Pole(const Frame& torso,int side,Vec arm,Vec before,Vec after,float u)
    {
        const Vec direction=arm.Unit();
        const Vec normal=SwingArc::Between(before,after,u);
        const Vec bend=normal.Cross(direction).Unit();
        const Vec base=torso.Apply({side*.16f,.03f,1.f}).Unit();
        return SwingArc::Transport(direction,base,bend);
    }
};
}
