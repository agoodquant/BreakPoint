#pragma once
#include "SwingArc.h"
#include "ShoeRoll.h"

namespace Harbour
{
// The plant preceding a stroke can begin before a swing has been chosen.
// Lower into the outside knee, trail the free toe, then bring the pelvis
// back inside the base. RunningStroke takes the load through actual contact.
struct ClaySlide
{
    float Side{},Load{},Press{},Recover{},Along{},Drop{},Heel{},LongStep{};
    explicit ClaySlide(const Player& p)
    {
        const auto& stop=p.Steps.Brake;
        if (p.Steps.Surface!=1 || !stop.Side || p.ServingStance || p.Walking || p.Feeding || !p.Motion)
            return;
        const float t=stop.Age;
        const float clay=p.Footwork==1 ? 1.f : 0.f;
        const float duration=stop.Duration+.031f*clay;
        if (t>=duration+.117f) return;
        Side=stop.Side;
        Along=stop.Along;
        const float pace=p.VelocityX*Side*p.Hand*(p.Z>0?-1.f:1.f);
        const float arrive=Ease(.008f,.152f-.019f*clay,t);
        const float turn=Ease(.16f,3.78f,-pace);
        Recover=std::max(turn,Ease(.63f*duration,duration+.083f,t));
        const float away=Ease(duration-.047f,duration+.117f,t);
        const float block=p.Motion<0 ? 1.f : (1-p.HighPose)*(1-p.VolleyPose)*
            (1-Ease(-.344f,-.128f,SwingArc::Seconds(p))+Ease(.263f,.506f,SwingArc::Seconds(p)));
        Load=stop.Intensity*arrive*(1-away)*(1-turn)*block*(1-std::abs(p.Pivot));
        if (Load<=0) return;
        Press=Ease(.032f,duration*.87f,t);
        Drop=.698f-.033f*clay-.042f*Press+.086f*Recover;
        LongStep=.062f*clay+.019f*Ease(4.82f,7.2f,stop.Entry);
        Heel=.31f+.154f*Press+.12f*Recover;
    }

    void Apply(Vec (&j)[18],float& hips,float& chest) const
    {
        if (Load<=0) return;
        const int outer=Side>0 ? 9 : 6;
        const int inner=15-outer;
        const float spread=.571f+LongStep-.093f*Press-.118f*Recover;
        const float trail=.416f+.047f*Press+LongStep-.168f*Recover;
        const Vec foot{Side*spread,.085f,.081f+Along*.29f};
        const Vec drag{-Side*trail,.093f+.132f*Heel+.052f*Recover,-.178f-Along*.26f};
        j[outer]=Mix(j[outer],foot,Load);
        j[inner]=Mix(j[inner],drag,Load);
        const Vec target{Side*(.065f+.089f*Press-.205f*Recover),Drop,-.028f+.082f*Recover};
        const Vec shift=(target-j[0])*Load;
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+shift;
        // The hips arrive first. Shoulders and racket carry a little way
        // out over the plant and trail the first step back into court.
        const Vec upper{Side*(.079f+.052f*Press-.151f*Recover),-.03f,.105f};
        for (int k:{1,2,3,10,12,13,15,16})
            j[k]=j[k]+upper*(Load*(k==1?.49f:1.f));
        hips+=Load*(Side*(.66f-.29f*Press-.43f*Recover)-hips);
        chest+=Load*.52f*(Side*(.77f-.34f*Press-.49f*Recover)-chest);
    }

    void Ground(int side,Vec& foot,const Frame& shoe) const
    {
        if (Load<=0) return;
        const float floor=ShoeRoll(ShoeRoll::Pitch(shoe)).Support(shoe);
        const float touch=1-Ease(.012f,.046f,foot.y-floor);
        const float bearing=side==Side ? 1.f : .78f*(1-Recover);
        foot.y-=bearing*touch*Ease(.17f,.68f,Load)*std::min(.009f,foot.y-floor);
    }

    float Yaw(int side) const
    {
        return Side*(side==Side ? .67f-.281f*Press-.31f*Recover : .913f-.285f*Press-.54f*Recover);
    }
    Vec Knee(int side,Vec pole) const
    {
        return Load>0 ? Mix(pole,Frame::Torso(Yaw(side)).front,Load) : pole;
    }
    Frame Shoe(int side,Frame sole) const
    {
        if (Load<=0) return sole;
        const float yaw=std::atan2(-sole.right.z,sole.right.x);
        const float pitch=ShoeRoll::Pitch(sole);
        const float aim=side==Side ? .022f : Heel;
        return Frame::Torso(yaw+Load*std::remainder(Yaw(side)-yaw,2*Pi),pitch+Load*(aim-pitch));
    }
};
}
