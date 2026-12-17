#pragma once
#include "../Source/BreakPoint/MatchPilot.h"
#include <array>
#include <cstdio>

namespace HarbourTest
{
using namespace Harbour;

// Exercise the live aim, toss, landing and receiver logic. Count an ace,
// an overhit return and an in-play defensive block separately.
struct ServeAudit
{
    struct Count
    {
        int Total{},In{},Miss{},Late{},Contact{},Play{};
        float Pace{},ReceiverGap{},Clock{},Reach{},Prep{},ReturnSpeed{};
        void Print(const char* name,int id) const
        {
            double n=std::max(1,In),m=std::max(1,Contact);
            std::printf("%-6s %d  %d/%d in  %.1f km/h gap %.2fm lead %.3fs  %d aces %.1f%% "
                "reach %.2fm prep %.2f late %.1f%% pace %.1f playable %.1f%%\n",name,id,
                In,Total,Pace/n,ReceiverGap/n,Clock/n,Miss,100.*Miss/n,Reach/m,
                Prep/m,100.*Late/m,ReturnSpeed/m,100.*Play/n);
        }
    };
    std::array<Count,4> Level{},Serve{};
    std::array<Count,3> Side{},Surface{},Stance{};
    Count All;

    int Run(int rounds=2)
    {
        constexpr Stroke Types[]={Stroke::Drive,Stroke::Topspin,Stroke::Slice,Stroke::KickSlice};
        int seed=72;
        for (int trial=0;trial<rounds;++trial)
        for (int athlete=0;athlete<TourSize;++athlete)
        for (int surface=0;surface<3;++surface)
        for (int level=0;level<4;++level)
        for (int kind=0;kind<4;++kind)
        for (int spot=0;spot<3;++spot)
        for (int lane=0;lane<3;++lane)
        {
            const int cpu=(athlete+1+(trial*3+level+surface)%(TourSize-1))%TourSize;
            Rally g;
            g.Players[0]=Player::Select(athlete);
            g.Players[1]=Player::Select(cpu);
            g.Difficulty=level;
            g.Surface=surface;
            g.ResetPoint();
            ++seed;
            g.random=MatchRandom(seed*13+27);
            g.faceAngle=MatchRandom(seed*5+87);
            g.contactError=MatchRandom(seed+169);
            g.side=trial%2 ? -1 : 1;
            auto& server=g.Players[0];
            auto& receiver=g.Players[1];
            server.X=g.side*1.16f;
            receiver.X=-g.side*2.54f;
            const float aim=float((lane-1)*g.side);
            const Stroke shot=Types[kind];
            constexpr float dt=Session::Step;
            for(int t=0;t<115;++t) g.Step(dt,float((spot-1)*g.side),0,false,shot);
            g.Step(dt,0,0,true,shot);
            for(int t=0;t<300 && !g.Hits;++t)
                g.Step(dt,g.Toss()>.24f?aim:0,0,g.Toss()<g.IdealRelease(),shot);
            if (g.Hits!=1) return 2;
            const float distance=std::abs(receiver.X-g.Incoming.X);
            const float time=g.Incoming.Time;
            const float pace=g.LastSpeed;
            bool entered=false;
            for(int t=0;t<720 && g.State==Phase::InPlay && (g.Hits==1 || !g.bounces);++t)
            {
                if (g.Hits==1 && g.bounces>0) entered=true;
                g.Step(dt,0,0,false,Stroke::Drive);
            }
            for (auto* result:{&All,&Serve[kind],&Side[lane],&Stance[spot],&Surface[surface],&Level[level]})
            {
                ++result->Total;
                if (!entered && g.Hits<2) continue;
                ++result->In;
                result->Pace+=pace;
                result->ReceiverGap+=distance;
                result->Clock+=time;
                if (g.Hits==1) {++result->Miss;continue;}
                ++result->Contact;
                result->Reach+=receiver.HitWidth;
                result->Prep+=receiver.Preparation;
                result->Late+=g.LateReturn;
                result->Play+=g.Hits==2 && g.bounces==1 && !g.Fault && g.State==Phase::InPlay;
                result->ReturnSpeed+=g.LastSpeed;
            }
        }
        for (int i=0;i<4;++i)
        {
            Serve[i].Print("stroke",i);
            Level[i].Print("level",i);
        }
        for (int i=0;i<3;++i)
        {
            Side[i].Print("lane",i);
            Stance[i].Print("stance",i);
            Surface[i].Print("court",i);
        }
        All.Print("total",rounds);
        return All.In && All.Play>All.In*.75 ? 0 : 1;
    }
};
}
