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
    int Dragging=-1;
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
            Pending=rig && p.Steps.Surface==1 ? .227f : .15f;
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
                // Let the outside shoe take the load before the scrape.
                // A heel still in flight cannot start a mark under the
                // other shoe just because the runner has begun braking.
                const auto& brake=p.Steps.Brake;
                if (brake.Age<.18f && brake.Intensity>.43f &&
                    (brake.Age<.073f || i!=int(brake.Side>0))) continue;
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

    void Track(ShoeMark& mark,const Player& p)
    {
        if (Dragging<0) return;
        if (mark.Age>.43f || p.Steps.Surface!=1 || p.Steps.Shoe[Dragging].Gap>.018f)
        {
            Dragging=-1;
            return;
        }
        const Vec pad=Point(p,Dragging);
        const float x=pad.x-mark.X,z=pad.z-mark.Z;
        const float dx=x-mark.TrailX,dz=z-mark.TrailZ;
        // Lift the brush when the athlete changes direction. A new
        // footprint must never bridge two discontinuous positions.
        if (dx*mark.Vx+dz*mark.Vz<-.025f || dx*dx+dz*dz>.0225f || x*x+z*z>3.24f)
        {
            Dragging=-1;
            return;
        }
        if (dx*dx+dz*dz<.000004f) return;
        mark.TrailX=x;
        mark.TrailZ=z;
        mark.TravelTime=mark.Age;
    }

    void Print(ShoeMark& mark,const Event& event,const Player& p)
    {
        Dragging=p.Steps.Surface==1 ? event.Foot : -1;
        mark.Start(p.X,p.Z,Vx,Vz);
        if (event.Foot<0) return;
        mark.X=event.Position.x;
        mark.Z=event.Position.z;
    }
};
}
