#pragma once
#include "SwingArc.h"

namespace Harbour
{
// A sliding or running shot may carry the player through contact. On a
// loaded groundstroke the planted foot resists the last part of this
// motion. Solve in court space, then return to the left/right-neutral rig.
struct FootPlant
{
    static Vec Origin(const Player& p)
    {
        const float end=(p.Z>0?-1.f:1.f)/p.Scale();
        return {end*p.Hand*p.X,0,end*p.Z};
    }
    static void Record(Player& p,const Vec (&j)[18])
    {
        if (p.Motion<=0) {p.Sole[0]=p.Sole[1]={};return;}
        const Vec origin=Origin(p);
        for (int i:{0,1}) p.Sole[i]=origin+j[i?9:6];
    }

    // A fast direction change can switch the running step to a plant
    // while the shoe is still swinging. Let it finish the short trip
    // in court space, without changing the player's simulated velocity.
    static bool Transition(const Player& p,int side,Vec& ankle)
    {
        const Vec old=p.Sole[side>0];
        if (old.y<=.001f || p.Feeding) return false;
        const Vec from=old-Origin(p);
        const Vec offset=ankle-from;
        const float travel=offset.Length()*p.Scale();
        // Up to 13.2 m/s, keep the original ankle trajectory. Above it
        // ease into a 16.8 m/s limit at the 120 Hz simulation rate.
        constexpr float start=.110f,band=.030f;
        if (travel<=start || travel>1.f) return false;
        const float step=start+band*std::tanh((travel-start)/band);
        ankle=from+offset*(step/travel);
        return true;
    }

    static void Place(const Player& p,int side,Vec& foot,bool advance,float wide=0)
    {
        if (p.Motion<=0 || p.Feeding) return;
        const Vec contact=p.Sole[side>0];
        if (!advance)
        {
            if (contact.y>.001f) foot=contact-Origin(p);
            return;
        }
        const float loaded=(1-p.HighPose)*(1-p.VolleyPose)*Ease(.36f,.69f,p.Preparation);
        if (loaded<=0) return;
        const bool lead=(p.Motion==1)==(side<0);
        const float speed=std::hypot(p.VelocityX,p.VelocityZ);
        const float weight=loaded*(1-Ease(1.74f,4.65f,speed));
        if (weight<=0) return;
        const float phase=p.MotionTime;
        if (phase>.52f)
        {
            // Unweight the shoe during the short recovery step. Stagger
            // the landings to keep a base underneath the returning torso.
            const float step=lead ? Ease(.55f,.926f,phase) : Ease(.712f,.997f,phase);
            const float arc=4*step*(1-step);
            foot.y+=weight*(lead?.064f:.041f)*arc*(1-Ease(.1f,.16f,foot.y));
            return;
        }
        if (contact.y<=.001f) return;
        const float seconds=SwingArc::Seconds(p);
        const float set=lead ? Ease(-.166f,-.091f,seconds)*(1-Ease(.112f,.23f,seconds)) :
            Ease(-.239f,-.164f,seconds)*(1-Ease(-.114f,-.009f,seconds));
        const float brake=lead ? 0.f : Ease(-.146f,-.066f,seconds)*(1-Ease(.028f,.112f,seconds));
        const float traction=p.Steps.Surface==1 ? .64f : 1.f;
        // A player who has already checked the run can put the inside
        // foot down as well. Keep it stable until the push back to court.
        const float grip=lead ? set : set+(brake*traction-set)*wide;
        if (grip<=0) return;
        Vec adjust=contact-Origin(p)-foot;
        adjust.y=0;
        // A runner may skid. Limit the correction and release the
        // anchor as the heel rises, without changing gameplay movement.
        const float budget=lead?.209f:.135f;
        const float distance=adjust.Length();
        const float ground=1-Ease(.099f,.163f,std::max(foot.y,contact.y));
        const float gain=weight*grip*ground;
        foot=foot+adjust*(gain*std::min(1.f,budget/std::max(.0001f,distance)));
    }
};
}
