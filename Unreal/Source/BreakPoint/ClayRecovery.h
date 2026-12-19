#pragma once
#include "RunningStroke.h"

namespace Harbour
{
// After a wide plant the first step back lands inside the court.
// Give each shoe a separate flight and bearing phase. A stride is
// measured in metres travelled under the hips, at the actual run speed.
struct ClayRecovery
{
    float Side{},Energy{},Across{},Forward{},Time{},First{},Second{},Rise{},Push{},Sweep{};
    explicit ClayRecovery(const Player& p,const RunningStroke& stroke)
    {
        if (!stroke.Skid || !stroke.Side || p.Feeding) return;
        Time=stroke.Time;
        if (Time<-.124f || Time>.453f) return;
        Side=stroke.Side;
        const float facing=p.Z>0 ? -1.f : 1.f;
        const float velocity=-facing*p.VelocityX*p.Hand*Side;
        const float reversing=Ease(1.07f,3.17f,velocity);
        const float travel=Ease(-.124f,-.012f,Time)*(1-Ease(.336f,.453f,Time));
        Energy=travel*reversing*Ease(.14f,.72f,p.Steps.Load)*(1-p.HighPose)*(1-p.VolleyPose)*
               (1-Ease(.73f,.966f,p.MotionTime));
        if (Energy<=0) return;
        Across=std::min(6.72f,velocity/p.Scale());
        Forward=std::clamp(facing*p.VelocityZ/p.Scale(),-2.34f,2.34f);
        First=Ease(.064f,.133f,Time)*(1-Ease(.195f,.276f,Time));
        Second=Ease(.252f,.314f,Time)*(1-Ease(.374f,.46f,Time));
        const auto arc=[](float n) {return 4*n*(1-n);};
        Rise=arc(Ease(-.104f,.132f,Time));
        Push=arc(Ease(-.045f,.319f,Time));
        Sweep=arc(Ease(.186f,.426f,Time));
    }

    void Body(Vec (&j)[18]) const
    {
        if (Energy<=0) return;
        // Carry the centre of mass up, absorb the return step, push again.
        const Vec shift{-Side*(.052f*First-.018f*Sweep),
                         .046f*Rise*Ease(.001f,.042f,Time)-.031f*First+.023f*Sweep,.046f*Sweep};
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+shift*Energy;
    }

    void Steps(Vec (&j)[18]) const
    {
        if (Energy<=0) return;
        const int out=Side>0 ? 9 : 6;
        const int in=15-out;
        const float reach=std::clamp((Time-.124f)*Across,-.033f,.378f);
        const float land=std::clamp((Time-.302f)*Across,-.083f,.287f);
        const Vec first{Side*(-.532f+reach-.249f*Ease(.243f,.423f,Time)),
                         .085f+.113f*Rise+.154f*Sweep,
                         -.025f+.11f*Rise-.18f*Sweep-Forward*std::clamp(Time-.155f,-.042f,.071f)};
        const Vec second{Side*(.522f+land-.383f*Ease(.044f,.301f,Time)),
                          .085f+.205f*Push,
                          .017f+.198f*Push-Forward*std::clamp(Time-.317f,-.073f,.062f)};
        j[in]=Mix(j[in],first,Energy);
        j[out]=Mix(j[out],second,Energy);
    }

    float Hold(int side) const { return Energy*(side==Side ? Second : First); }

    float Toe(int side,float current) const
    {
        const float target=side==Side ? .46f-.74f*Ease(-.067f,.19f,Time) :
            -.68f-.16f*Sweep;
        return current+Energy*(Side*target-current);
    }

    void Ground(int side,Vec& foot,const Frame& shoe) const
    {
        const float support=Hold(side);
        if (support<=0) return;
        const float floor=ShoeRoll(ShoeRoll::Pitch(shoe)).Support(shoe);
        const float gap=foot.y-floor;
        foot.y-=support*(1-Ease(.018f,.051f,gap))*std::min(.009f,gap);
    }
};
}
