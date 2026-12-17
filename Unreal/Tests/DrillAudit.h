#pragma once
#include "../Source/BreakPoint/Session.h"
#include <array>
#include <cstdio>

namespace HarbourTest
{
using namespace Harbour;

// A digital controller has no fractional aim. Simulate realistic reaction
// delays, including aiming an entire keyboard step and planting late.
struct DrillAudit
{
    static Controls Input(const Rally& g,int group)
    {
        Controls k;
        const float error=float((g.CompletedFeeds*7+g.Surface*5)%11-5);
        if (g.Practice==Exercise::Rise && (g.State==Phase::Ready || g.State==Phase::Toss) &&
            g.CompletedFeeds%2) k.Forward=1.f;
        if (k.Serving(g))
        {
            const float release=g.IdealRelease()+(.011f+.012f*group)*error;
            k.Flat=g.State==Phase::Ready || g.Toss()<release;
            if (g.State==Phase::Toss)
                k.Horizontal=float(Sign(std::round((g.GoalX()+g.side*2.1f)/1.65f)));
        }
        else if (g.State==Phase::InPlay && g.Receiver==0)
        {
            const auto& p=g.Players[0];
            float seconds=g.Incoming.Time-g.age;
            float errorX=g.Incoming.X-p.X;
            constexpr float load[]={.516f,.276f,.153f,.084f};
            if (seconds>load[group]+error*.008f && !p.StrokeSide)
            {
                if (std::abs(errorX)>.91f) k.Horizontal=float(Sign(errorX));
                if (g.Incoming.Short || g.drop) k.Forward=1;
                return k;
            }
            if (g.Practice==Exercise::Touch) k.Drop=true;
            else if (g.FromPartner()) k.Flat=true;
            else k.Spin=true;
            if (g.TargetVisible()) k.Horizontal=float(Sign(g.GoalX()));
        }
        return k;
    }

    int Run()
    {
        int fail=0;
        for (int id=0;id<PracticeSession::Count;++id)
        {
            std::printf("Drill %d ",id);
            for (int group=0;group<4;++group)
            {
                int goals=0,total=0,miss=0,low=10;
                for (int home=0;home<TourSize;++home)
                for (int level=0;level<4;++level)
                {
                    Session trial;
                    trial.Setup.Options={home,(home+3+level)%TourSize,(home+level)%3,level,id,int(Event::Practice)};
                    trial.Load(55551+291*level+29*home+id);
                    Controls begin;
                    begin.Accept=true;
                    trial.Update(begin,Session::Step);
                    const auto& g=trial.Game;
                    for (int i=0;i<42000 && g.State!=Phase::Finished;++i)
                    {
                        const auto key=Input(g,group);
                        int prior=g.CompletedFeeds;
                        trial.Update(key,Session::Step);
                        if (g.CompletedFeeds!=prior && g.Grade==Feedback::Miss) ++miss;
                    }
                    if (g.State!=Phase::Finished || g.CompletedFeeds!=10 || trial.Matches ||
                        trial.BestDrills[id]!=g.Goals || g.Scored<0 || g.Scored>=1024)
                        ++fail;
                    goals+=g.Goals;
                    total+=g.CompletedFeeds;
                    low=std::min(low,g.Goals);
                }
                std::printf(" | %d/%d low %d missed %d",goals,total,low,miss);
            }
            std::puts("");
        }
        std::printf("%d incomplete or invalid drills\n",fail);
        return fail>0;
    }
};
}
