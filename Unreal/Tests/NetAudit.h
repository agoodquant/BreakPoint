#pragma once
#include "../Source/BreakPoint/MatchPilot.h"
#include <cstdio>
#include <array>
#include <cstdlib>

namespace HarbourTest
{
using namespace Harbour;

// Follow whole seeded tiebreaks. Forced feeds test mechanics, but only a
// live opponent can show whether a style produces those shots in a match.
struct NetAudit
{
    struct Totals
    {
        int points{},netPoints{},netWins{},volleys{},smashes{},lobReplies{},recovered{};
        int attacks{},drives{},touch{},slices{},spin{},wins{},contacts{};
        int faced{},returned{},longest{},rallies{},late{};
        float nearest=20;
        void Contact(const Rally& g,bool lob)
        {
            ++contacts;
            if (g.LastVolley) ++volleys;
            if (g.LastSmash) ++smashes;
            if (g.RisingDrive) ++attacks;
            if (g.LateReturn) ++late;
            if (!g.service)
            {
                if (g.LastStroke==Stroke::Drive) ++drives;
                if (g.LastStroke==Stroke::Drop) ++touch;
                if (g.LastStroke==Stroke::Slice) ++slices;
                if (g.LastStroke==Stroke::Topspin) ++spin;
                if (lob) ++recovered;
            }
        }
        void Print(const char* name) const
        {
            std::printf("%-8s %4d points wins %3.0f%% net %3d won %3d volleys %3d smash %2d "
                "lobs %3d/%3d rise %3d short %3d returns %3d/%3d shots %4.2f long %2d dist %.2f\n",
                name,points,100.*wins/std::max(1,points),netPoints,netWins,volleys,smashes,
                recovered,lobReplies,attacks,late,returned,faced,double(rallies)/std::max(points,1),longest,nearest);
        }
    };
    std::array<Totals,TourSize> Computer{};
    Totals Human,Combined;
    std::array<Totals,4> Level{};
    int Play(int repeats)
    {
        int failures=0;
        for (int round=0;round<repeats;++round)
        for (int cpu=0;cpu<TourSize;++cpu)
        for (int surface=0;surface<3;++surface)
        for (int level=0;level<4;++level)
        {
            const int scheme=83*round+17*cpu+surface*4+level;
            const int home=(cpu+1+(round+3*surface+level)%(TourSize-1))%TourSize;
            Session match;
            match.Setup.Options={home,cpu,surface,level,0,0};
            match.Load(8831+453*scheme);
            Controls select;
            select.Accept=true;
            match.Update(select,Session::Step);
            const auto& g=match.Game;
            bool lob=false;
            Totals* both[]={&Computer[cpu],&Combined,&Level[level]};
            for (int i=0;i<120*900 && g.State!=Phase::Finished;++i)
            {
                const bool playing=g.State==Phase::InPlay;
                const auto event=match.Update(MatchPilot::Play(g,scheme),Session::Step);
                if (g.State==Phase::InPlay)
                {
                    for (auto* side:both) side->nearest=std::min(side->nearest,g.Players[1].Z);
                    Human.nearest=std::min(Human.nearest,-g.Players[0].Z);
                }
                if (event.Contact)
                {
                    const bool behind=g.LastStroke==Stroke::Lob && !g.service &&
                        std::abs(g.Players[g.Receiver].Z)<8.8f;
                    if (g.Receiver==1)
                    {
                        Human.Contact(g,lob);
                        if (behind) for (auto* side:both) ++side->lobReplies;
                    }
                    else
                    {
                        for (auto* side:both) side->Contact(g,lob);
                        if (behind) ++Human.lobReplies;
                    }
                    lob=behind;
                }
                if (!playing || (g.State!=Phase::Point && g.State!=Phase::Finished)) continue;
                auto finish=[&](Totals& t,int side)
                {
                    ++t.points;
                    t.wins+=int(g.LastWinner==side);
                    t.rallies+=g.Hits;
                    t.longest=std::max(t.longest,g.Hits);
                    t.netPoints+=int(g.Approached[side]);
                    t.netWins+=int(g.Approached[side] && g.LastWinner==side);
                    if (g.PointServer!=side && !g.DoubleFault)
                    {
                        ++t.faced;
                        t.returned+=int(g.Hits>1);
                    }
                };
                lob=false;
                finish(Human,0);
                for (auto* side:both) finish(*side,1);
            }
            if (g.State!=Phase::Finished)
            {
                ++failures;
                std::printf("Overtime profile %d court %d level %d game %d/%d hits %d stage %d\n",
                    cpu,surface,level,g.Points[0],g.Points[1],g.Hits,int(g.State));
            }
        }
        for (int i=0;i<TourSize;++i) Computer[i].Print(Profile(i).Family);
        for (int i=0;i<4;++i)
        {
            char text[]="LEVEL 0";
            text[6]=char('0'+i);
            Level[i].Print(text);
        }
        Combined.Print("CPU");
        Human.Print("PILOT");
        std::printf("%d unfinished tiebreaks\n",failures);
        return failures>0;
    }
};
}
