#pragma once
#include "PlayerMovement.h"
#include "Tactics.h"

namespace Harbour
{
// Baseline play for either end. All decisions use the ball just
// struck and visible movement. They never consult the opponent's input.
struct CourtCoverage
{
    float X{},Z{},Pace{};
    bool Chosen{};

    // Bisect the lines to a deep drive and to the shorter crosscourt
    // angle. A defender behind the baseline has to guard the extra
    // width after the bounce, especially from a wide contact.
    static float Bisector(float x,float depth,float home)
    {
        const float gap=std::max(3.f,std::abs(depth));
        auto angle=[&](float corner)
        {
            const float cross=Ease(2.1f,7.47f,std::abs(corner-x));
            const float land=10.63f-2.92f*cross;
            return std::atan2(corner-x,gap+land);
        };
        const float centre=.5f*(angle(-3.78f)+angle(3.78f));
        return std::clamp(x+(gap+home)*std::tan(centre),-.97f,.97f);
    }

    void Start(const Player& p,int court,int level,float x,float depth,bool exposed)
    {
        const float home=ReceivingPosition::Home(p,court);
        const float push=Ease(8.1f,10.94f,std::abs(depth))*(1-Ease(1.7f,3.96f,std::abs(p.X)));
        const float retreat=exposed ? .49f : .17f*p.Steps.Load;
        Z=std::min(ReceivingPosition::RearLimit-.23f,home+retreat-.46f*push);
        X=Bisector(x,std::abs(depth)+1.64f,Z)*(.48f+.16f*level);
        if (p.Z<0) Z=-Z;
        const float gap=std::abs(p.X-X);
        const float drive=Ease(1.16f,4.41f,gap);
        Pace=(p.Footwork==2 ? .566f : .46f)+(.19f+.059f*level)*drive;
    }

    void Recover(Player& p,float dt,bool reading) const
    {
        // Accelerate out of the corner, then check the stride at the
        // opponent's contact. Hold the split while reading the reply.
        const float effort=1-.129f*p.Fatigue;
        const float split=Ease(0,.071f,p.SplitAge)*(1-Ease(.046f,.191f,p.SplitClock));
        const float pace=reading ? 0.f : Pace*effort*(1-.56f*split);
        PlayerMovement::Move(p,X-p.X,Z-p.Z,dt,pace);
    }

    // A player sprinting back towards centre leaves space behind.
    // The final look comes before the forward swing and happens once.
    void Commit(ShotPlan& plan,const Player& hitter,const Player& rival,int level)
    {
        if (Chosen || hitter.SwingTime<-.151f) return;
        Chosen=true;
        if (level<2 || hitter.SwingTime>-.067f || hitter.Preparation<.77f ||
            hitter.Steps.Load>.52f || hitter.Overhead || hitter.Volley ||
            (plan.Shot!=Stroke::Drive && plan.Shot!=Stroke::Topspin)) return;
        const float speed=std::abs(rival.VelocityX);
        const float room=std::abs(rival.X);
        if (speed<(level>2 ? 3.23f : 4.19f) || room>2.07f || std::abs(rival.Z)<7.06f ||
            rival.X*rival.VelocityX>0 || rival.VelocityX*plan.Direction<=0) return;
        const float nearCentre=1-Ease(.38f,2.f,room);
        const float step=Ease(3.11f,6.71f,speed);
        if (step+.81f*nearCentre<.83f) return;
        plan.Direction=-Sign(rival.VelocityX)*(.732f+.127f*step);
    }
};
}
