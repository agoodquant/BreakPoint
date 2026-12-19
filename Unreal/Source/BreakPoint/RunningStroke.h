#pragma once
#include "SwingArc.h"

namespace Harbour
{
// A wide ball is played off the outside leg. The ball-side foot brakes
// the run, the inside leg swings back under the body, then both turn for
// the recovery. Times here are seconds either side of actual contact.
struct RunningStroke
{
    float Weight{},Side{},Drive{},Return{},Spring{},Skid{},Outside{},Inside{};
    float Reach{},Gather{},Crossover{},Landing{},CheckStep{},Rebound{},CatchUp{},Time{},Turn{};
    bool Across{};
    explicit RunningStroke(const Player& p)
    {
        if (p.Motion<=0 || p.Steps.Load<=0) return;
        const float t=SwingArc::Seconds(p);
        const float in=Ease(-.294f,-.078f,t)*Ease(-1.f,-.374f,p.MotionTime);
        const float out=(1-Ease(.221f,.446f,t))*(1-Ease(.481f,.933f,p.MotionTime));
        Weight=p.Steps.Load*(1-p.HighPose)*(1-p.VolleyPose)*in*out;
        Time=t;
        Turn=Ease(.42f,.86f,p.Preparation);
        Side=p.Motion==1 ? 1.f : -1.f;
        Across=p.Motion==2 && (!p.Backhand || p.Slice);
        Skid=p.Steps.Surface==1 ? 1.f : 0.f;
        Spring=p.Steps.Surface==0 ? 1.f : Skid ? .14f : .65f;
        Drive=Ease(-.087f,.108f+.031f*Skid,t);
        Return=Ease(.064f,.267f+.021f*Skid,t);
        const float pace=std::max(0.f,Side*p.VelocityX*p.Hand*(p.Z>0?-1.f:1.f))/p.Scale();
        // Place the braking foot ahead of the centre of mass. During
        // the last fraction of a second its sole stays at the landing
        // point while the hips finish covering the remaining distance.
        const float arrive=Ease(-.196f,-.088f,t);
        Reach=arrive*std::min(.154f,std::max(0.f,.034f-t)*pace*.51f)*(1-.46f*Skid);
        const float cross=Ease(-.308f,-.082f,t);
        const float chase=Ease(.212f,.397f,t);
        const float load=p.Steps.Load*(1-p.HighPose)*(1-p.VolleyPose)*Ease(-1.f,-.69f,p.MotionTime)
             *(1-Ease(.84f,.993f,p.MotionTime));
        const float inward=-Side*p.VelocityX*p.Hand*(p.Z>0?-1.f:1.f);
        const float pushOff=load*Ease(.71f,2.46f,inward);
        Gather=4*cross*(1-cross)*load;
        Crossover=4*chase*(1-chase)*pushOff;
        CheckStep=load*Ease(-.344f,-.243f,t)*(1-Ease(-.162f,-.067f,t))*Ease(1.2f,3.05f,pace);
        Landing=load*Ease(-.132f,-.063f,t)*(1-Ease(.042f,.099f,t));
        Rebound=pushOff*Ease(.177f,.222f,t)*(1-Ease(.301f,.366f,t));
        CatchUp=pushOff*Ease(.342f,.406f,t)*(1-Ease(.461f,.537f,t));
        const float clear=Ease(.067f,.218f,t);
        const float push=Ease(.054f,.269f,t);
        Inside=4*clear*(1-clear);
        Outside=4*push*(1-push);
    }

    void Apply(Vec (&j)[18],float& hips,float& chest) const
    {
        if (Weight<=0) return;
        const int outer=Side>0 ? 9 : 6;
        const int inner=15-outer;
        // The anchor can slide on clay. Hold a broader, lower base
        // there. On hard court make a small hop back off the loaded leg.
        const float split=.446f+.042f*Skid;
        const float step=Across ? .196f : .077f;
        const float release=.014f+.075f*Spring;
        const Vec plant{Side*(split+Reach-.158f*Return),
                        .087f+Outside*release,-.043f+.136f*Return};
        const Vec trail{-Side*(.386f-.109f*Inside+.054f*Skid),
                        .087f+.026f*(1-Drive)+(.033f+.093f*Spring)*Inside,
                        step-.214f*Return};
        j[outer]=Mix(j[outer],plant,Weight);
        j[inner]=Mix(j[inner],trail,Weight);
        // The pelvis changes direction before the head and thorax.
        const Vec stance{Side*(.159f-.131f*Drive-.138f*Return),
                         .701f-.027f*Skid+.062f*Drive+.081f*Spring*Outside,
                         -.052f+.104f*Drive};
        const Vec shift=(stance-j[0])*Weight;
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+shift;
        const float lean=Weight*(.059f-.038f*Drive-.068f*Return);
        j[1].x+=Side*lean*.47f;
        for (int k:{2,3}) j[k].x+=Side*lean;
        const float yaw=Side*((Across?.58f:.389f)-.64f*Drive-.221f*Return);
        // A wide base shortens the turn but the belt must still lead
        // the ribs. Save the late braking pivot for a stretched block.
        hips+=(yaw-hips)*Weight*(1-.81f*Turn);
        if (!Across) chest-=Side*.108f*Weight*(1-Drive);
    }

    // Couple the last inside step and the first step back to the actual
    // run. A blend between two flat stances would sweep a planted foot
    // across the court at the runner's full speed.
    void Steps(Vec (&j)[18]) const
    {
        if (Side==0) return;
        const int outer=Side>0 ? 9 : 6;
        const int inner=15-outer;
        const float support=std::clamp(-.118f-4.44f*(Time+.193f),-.441f,.182f);
        j[inner]=Mix(j[inner],{Side*support,.086f,Across?.172f:.085f},CheckStep);
        j[outer].y=std::max(j[outer].y,.085f+std::max(.105f*Gather,.109f*Crossover));
        j[outer].y+=(.087f-j[outer].y)*Landing;
        const float gather=std::clamp(-.458f+3.54f*(Time-.21f),-.48f,-.089f);
        j[inner]=Mix(j[inner],{Side*gather,.086f,-.039f},Rebound);
        const float base=std::clamp(.146f+3.16f*(Time-.398f),.034f,.393f);
        j[outer]=Mix(j[outer],{Side*base,.086f,.089f},CatchUp);
    }

    float Toe(int side,float angle) const
    {
        const float yaw=side==Side ? .873f-.477f*Drive-.486f*Return :
                                    (Across?.383f:-.231f)-.444f*Return;
        float prior=angle+(Side*yaw-angle)*Weight;
        if (side==Side) return prior+(-Side*.075f-prior)*CatchUp;
        return prior+(Side*.63f-prior)*CheckStep+(-Side*.677f-prior)*Rebound;
    }

    Vec Knee(int side,Vec pole) const
    {
        const float yaw=side==Side ? .796f-.58f*Drive-.389f*Return :
                                    (Across?.217f:-.303f)-.384f*Return;
        return Mix(pole,Frame::Torso(Side*yaw).front,Weight);
    }
};
}
