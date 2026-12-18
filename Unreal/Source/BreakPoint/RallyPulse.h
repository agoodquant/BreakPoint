#pragma once
#include "Roster.h"
#include "Scoreboard.h"

namespace Harbour
{
// The room reacts only to play that has happened. Neither the predicted
// landing nor the chosen shot of the next player enters this calculation.
struct RallyPulse
{
    float Stakes{},Energy{},Peak{},Attention{},Response{};
    float Chase[2]{},Surprise{},Cooldown{},Quiet{};

    void Begin(const Scoreboard& score)
    {
        *this={};
        if (score.MatchPoint(0) || score.MatchPoint(1)) Stakes=1.f;
        else if (score.SetPoint(0) || score.SetPoint(1)) Stakes=.81f;
        else if (score.GamePoint(0) || score.GamePoint(1)) Stakes=.54f;
        else if (score.Score[0]==score.Score[1] && score.Score[0]>=3) Stakes=.37f;
    }

    void Advance(Player (&players)[2],float dt)
    {
        Cooldown=std::max(0.f,Cooldown-dt);
        Quiet+=dt;
        const float decay=.123f+.263f*Ease(.93f,1.89f,Quiet);
        Energy=std::max(0.f,Energy-decay*dt);
        float sprint=0;
        for (int i:{0,1})
        {
            auto& p=players[i];
            const float speed=std::hypot(p.VelocityX,p.VelocityZ);
            const float run=Ease(2.55f,7.22f,speed);
            Chase[i]=std::max(run,Chase[i]-dt*1.26f);
            p.Effort=std::clamp(p.Effort+dt*(run*.527f-.063f),0.f,1.f);
            sprint=std::max(run,sprint);
        }
        const float watch=std::min(1.f,.178f*Stakes+Energy*.74f+sprint*.356f);
        Attention+=(watch-Attention)*std::min(1.f,dt*(watch>Attention ? 5.42f : 2.13f));
    }

    void Strike(Player& p,int hitter,int previous,float time,bool late,bool attack)
    {
        Surprise=Quiet=0;
        if (!previous) return;
        const float reach=Ease(.76f,1.26f,p.HitWidth);
        const float scramble=std::max(p.Steps.Load,Chase[hitter]);
        const float rush=1-Ease(.374f,.831f,time);
        const float save=scramble*(.512f+.294f*reach+.194f*float(late));
        const float close=p.Volley || p.Overhead ? .141f+.163f*rush : 0.f;
        const float pace=std::max(close,.117f*rush+.109f*float(attack));
        p.Effort=std::min(1.f,p.Effort+.038f+.072f*save+.029f*rush);
        Energy=std::min(1.f,Energy+.116f+.285f*save+pace);
        Peak=std::max(Peak,Energy);
        // A single intake of breath after a difficult get. Repeated
        // running on ordinary exchanges does not trigger applause.
        if (previous>=2 && Cooldown<=0 && save>.573f)
        {
            Surprise=std::min(1.f,.79f*save+.21f*Energy);
            Cooldown=2.62f;
        }
        Chase[hitter]=0;
    }

    void Finish(int hits,bool fault)
    {
        const float length=Ease(3.f,13.f,float(hits));
        const float finish=std::max(Energy,Peak*.67f);
        Response=std::min(1.f,.52f*finish+.32f*length+.39f*Stakes);
        if (fault) Response*=hits<4 ? .14f : .62f;
    }
};
}
