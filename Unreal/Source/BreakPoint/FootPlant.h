#pragma once
#include "SwingArc.h"
#include "ShoeRoll.h"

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
    static void Record(Player& p,const Vec (&j)[18],const Frame (&bone)[17])
    {
        const Vec origin=Origin(p);
        for (int i:{0,1})
        {
            const int foot=i?9:6;
            const Vec next=origin+(p.WalkYaw!=0 ? Frame::Torso(p.WalkYaw).Apply(j[foot]) : j[foot]);
            const Vec travel=p.Sole[i].y>.001f ? next-p.Sole[i] : Vec{};
            p.Sole[i]=next;
            const auto& r=bone[foot];
            const float pitch=ShoeRoll::Pitch(r);
            p.Steps.Shoe[i]={std::atan2(-r.right.z,r.right.x)+p.WalkYaw,pitch,travel,
                              std::max(0.f,next.y-ShoeRoll(pitch).Support(r))};
        }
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
        if (travel>1.f) return false;
        const auto& shoe=p.Steps.Shoe[side>0];
        const Vec prior=shoe.Travel;
        const float speed=std::hypot(p.VelocityX,p.VelocityZ);
        const float sprint=Ease(1.6f,6.f,speed);
        // Carry the inertia of a moving leg in court space. A two-pole
        // response brakes before a change of direction as well as easing
        // into the push, so a toe can't vibrate between plant and flight.
        const float r=p.Motion==0 || p.ServingStance ? .23f : .493f-.093f*sprint;
        Vec delta=prior*(r*r)+offset*((1-r)*(1-r));
        const float gain=.017f+.013f*sprint;
        auto bound=[](Vec v,float radius)
        {
            const float len=v.Length();
            const float width=.26f*radius;
            if (len<=radius-width) return v;
            return v*((radius-width+width*std::tanh((len-radius+width)/width))/len);
        };
        delta=prior+bound(delta-prior,gain/p.Scale());
        // Cushion the plant vertically. Finish on the tread rather than
        // floating centimetres above the floor for several extra ticks.
        const float rest=1-Ease(.002f,.019f,shoe.Gap);
        const float anchor=rest*(1-Ease(.004f,.021f,prior.Length()))*
            (1-Ease(.003f,.014f,travel));
        delta=Mix(delta,offset,anchor);
        delta.y+=(offset.y-delta.y)*rest*(1-Ease(.001f,.014f,std::abs(offset.y)));
        if (p.Motion>0 && (p.Motion==1)==(side<0))
        {
            // Preserve the braking foot when it carries the body's
            // weight. Release it as the shoe lifts or the body runs on.
            const float t=SwingArc::Seconds(p);
            const float support=Ease(-.179f,-.104f,t)*(1-Ease(.078f,.196f,t));
            const float grip=support*Ease(.46f,.71f,p.Preparation)*(1-p.HighPose)*(1-p.VolleyPose)
                *(1-Ease(1.46f,3.87f,speed))*(1-Ease(.112f,.166f,std::max(from.y,ankle.y)));
            const float slow=1-Ease(.017f,.063f,prior.Length());
            delta.x*=1-grip*slow;
            delta.z*=1-grip*slow;
        }
        const Vec step=bound(delta,(.068f+.054f*sprint)/p.Scale());
        ankle=from+step;
        return true;
    }

    // A straight trailing leg rolls off its toe before the hip has to
    // drag a locked knee along. Share the last part of that extension
    // between closing the stride and lifting the unweighted heel.
    static void Retract(const Player& p,Vec hip,Vec& ankle)
    {
        if (p.Motion==0 || p.ServingStance || p.Feeding) return;
        const Vec axis=ankle-hip;
        const float length=axis.Length();
        const float pace=Ease(2.12f,5.8f,std::hypot(p.VelocityX,p.VelocityZ));
        const float reach=.878f-.021f*pace;
        const float radius=.018f+.044f*pace;
        if (length<reach-radius) return;
        const float bend=std::max(0.f,radius-std::abs(length-reach));
        const float excess=std::max(0.f,length-reach)+bend*bend/(4*radius);
        Vec correction=axis*(excess/length);
        // When slowing down, favour a heel raise over a sideways scuff.
        if (axis.y<-.5f)
        {
            const float rise=(1-pace)*.91f;
            correction=Mix(correction,{0,excess*length/axis.y,0},rise);
        }
        ankle=ankle-correction;
    }

    static void Place(const Player& p,int side,Vec& foot,bool advance,float wide=0)
    {
        const Vec contact=p.Sole[side>0];
        if (!advance)
        {
            if (contact.y>.001f) foot=contact-Origin(p);
            return;
        }
        if (p.Motion<=0 || p.Feeding) return;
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
        // The outside foot opens before the other foot steps across.
        // Land both before a held wind-up. The rest of a backhand step
        // and the airborne phase of a split already live in their clips.
        const float plant=lead ? Ease(-.793f,-.512f,phase) : Ease(-.994f,-.695f,phase);
        const float hop=4*plant*(1-plant)*weight*(1-wide);
        if (!lead || p.Motion==1)
            foot.y+=hop*(lead?.031f:.044f)*(1-Ease(.101f,.156f,foot.y));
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

    // Tilt the rear shoe around the pad while the player drives forward.
    // A rising ankle does not necessarily mean the foot is airborne.
    static void Roll(const Player& p,int side,Vec& ankle,Frame& shoe,bool advance,float wide,float airborne,float recovery=0)
    {
        const int which=side>0;
        const Vec contact=p.Sole[which];
        const auto previous=p.Steps.Shoe[which];
        const bool tracked=contact.y>.001f;
        if (!advance && tracked)
        {
            shoe=Frame::Torso(previous.Yaw,previous.Pitch);
            ankle.y=std::max(ankle.y,ShoeRoll(previous.Pitch).Support(shoe));
            return;
        }
        const bool swing=p.Motion>0 && !p.Feeding;
        const bool lead=(p.Motion==1)==(side<0);
        const float time=SwingArc::Seconds(p);
        const float lift=std::max(0.f,ankle.y-.087f);
        const float net=p.VolleyPose;
        const float full=swing ? (1-p.HighPose)*Ease(.31f,.74f,p.Preparation) : 0.f;
        const float drive=full*(1-net)*(1-wide)*(lead?0.f:
            Ease(-.304f,-.172f,time)*(1-Ease(.044f,.155f,time)));
        const float press=swing && !lead ? net*Ease(-.165f,-.093f,time)*(1-Ease(.026f,.085f,time)) : 0.f;
        const float roll=std::max(drive,press)*(1-airborne);
        float yaw=std::atan2(-shoe.right.z,shoe.right.x);
        float pitch=ShoeRoll::Pitch(shoe);
        // The heel can rise approximately 5 cm before the toe comes
        // free. Ease the pitch into the flight angle once unloaded.
        const float rise=std::min(.581f,lift*(9.f+26.f*lift));
        pitch+=roll*(rise-pitch);
        if (tracked)
        {
            const float change=std::remainder(yaw-previous.Yaw,2*Pi);
            yaw=previous.Yaw+std::clamp(change,-.132f,.132f);
            pitch=previous.Pitch+std::clamp(pitch-previous.Pitch,-.102f,.102f);
        }
        shoe=Frame::Torso(yaw,pitch);
        const ShoeRoll sole(pitch);
        const float floor=sole.Support(shoe);
        const float flat=swing ? 1-Ease(.0871f,.099f,ankle.y) : 0.f;
        ankle.y+=(floor-ankle.y)*std::max(roll,flat);
        ankle.y=std::max(ankle.y,floor);
        if (!tracked || p.Feeding) return;
        // The fixed point is under the metatarsals, not at the ankle.
        // Retain a deliberate clay slide and allow the free foot to pass.
        const Vec prev=contact-Origin(p);
        const Frame before=Frame::Torso(previous.Yaw,previous.Pitch);
        const ShoeRoll old(previous.Pitch);
        const Vec pivot=old.Local(ShoeRoll::Pad);
        Vec d=prev+before.Apply(pivot)-ankle-shoe.Apply(sole.Local(ShoeRoll::Pad));
        d.y=0;
        const float distance=d.Length();
        const float traction=p.Steps.Surface==1 ? .53f : 1.f;
        const float last=previous.Gap;
        const float adjust=1-Ease(.034f,.118f,distance);
        const float netStep=lead ? Ease(.041f,.083f,time)*(1-Ease(.162f,.32f,time)) :
            Ease(-.146f,-.085f,time)*(1-Ease(.002f,.089f,time));
        float hold=std::max({roll,net*netStep*float(swing),recovery});
        if (swing && !lead) hold=std::max(hold,wide*traction*Ease(-.124f,-.075f,time)*(1-Ease(.045f,.097f,time)));
        // Keep an ankle that already has a firm plant stable around
        // impact. Its heel can swivel on release in the follow-through.
        const float lock=lead && swing ? full*(1-net)*(1-Ease(.086f,.17f,std::abs(time))) : 0.f;
        const float pin=std::max(hold,adjust*.992f)*(1-lock);
        // Static friction resists the first centimetres of travel. Once
        // the free leg has to change position it unweights before passing
        // the planted shoe. The red court deliberately permits a slide.
        const float release=(1-lock)*(1-hold)*traction*float(p.Motion!=0 && !p.ServingStance);
        const float riseOff=.039f*release*Ease(.023f,.122f,distance);
        const float gap=std::max(ankle.y-floor,std::min(last+.0105f,riseOff));
        ankle.y=floor+gap;
        const float pressed=1-Ease(.0015f,.022f,std::max(gap,last));
        const float push=(1-Ease(.001f,.016f,last))*(1-Ease(.012f,.046f,previous.Travel.Length()));
        const float resist=pressed*pin;
        const float takeoff=push*release*std::min(1.f,.091f/std::max(.00001f,distance));
        const float reach=.107f+.087f*std::max(hold,lead?0.f:net*float(swing));
        ankle=ankle+d*std::max(takeoff,resist*std::min(1.f,reach/std::max(.00001f,distance)));
    }
};
}
