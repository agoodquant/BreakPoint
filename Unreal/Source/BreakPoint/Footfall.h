#pragma once
#include "FootPlant.h"
#include "CourtMotion.h"

namespace Harbour
{
// Contact sounds and surface marks use the same sole as the renderer.
// Braking can start in flight. Preserve that impulse until the shoe
// lands, but don't play a second scrape on the same change of direction.
struct Footfall
{
    float StepDelay{},SlideDelay{},Pending{};
    float Vx{},Vz{};
    static constexpr float Contact=.0035f;

    static Vec Point(const Player& p,int index)
    {
        const auto& turn=p.Steps.Shoe[index];
        const Frame axes=Frame::Torso(turn.Yaw,turn.Pitch);
        const float z=turn.Pitch<-.014f ? -.052f : turn.Pitch>.48f ? .179f : .124f;
        const Vec pad=p.Sole[index]+axes.Apply(ShoeRoll(turn.Pitch).Local(z));
        const float scale=p.Scale(),end=p.Z>0 ? -scale : scale;
        return {end*p.Hand*pad.x,scale*pad.y,end*pad.z};
    }

    struct Event
    {
        bool Step{},Slide{};
        int Foot=-1;
        Vec Position{};
    };

    Event Update(const Player& p,const Player& before,float pace,float speed,float dt,bool rig,bool quiet)
    {
        StepDelay-=dt;
        SlideDelay-=dt;
        Pending-=dt;
        if (pace>4.5f && speed<pace-.08f && SlideDelay<=0 && Pending<=0)
        {
            Vx=before.VelocityX;
            Vz=before.VelocityZ;
            Pending=.15f;
        }
        Event out;
        if (!rig)
        {
            out.Step=!quiet && speed>1.35f && int(2*p.Stride)!=int(2*before.Stride);
            out.Slide=Pending>0;
        }
        else
        {
            float best=-1.e6f;
            for (int i:{0,1})
            {
                const auto& now=p.Steps.Shoe[i];
                if (now.Gap>Contact || p.Sole[i].y<=0) continue;
                const auto& old=before.Steps.Shoe[i];
                const bool landing=old.Gap>Contact && before.Sole[i].y>0;
                if (!quiet && StepDelay<=0 && speed>1.35f && landing) out.Step=true;
                if (Pending<=0) continue;
                // Prefer the shoe in the direction of the original run.
                const auto pad=Point(p,i);
                const float load=Vx*(pad.x-p.X)+Vz*(pad.z-p.Z);
                if (load<best) continue;
                best=load;
                out.Position=pad;
                out.Foot=i;
                out.Slide=true;
            }
        }
        if (out.Step) StepDelay=.116f;
        if (out.Slide) {SlideDelay=.44f;Pending=0;}
        return out;
    }

    void Print(ShoeMark& mark,const Event& event,const Player& p) const
    {
        mark.Start(p.X,p.Z,Vx,Vz);
        if (event.Foot<0) return;
        mark.X=event.Position.x;
        mark.Z=event.Position.z;
    }
};
}
