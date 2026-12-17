#pragma once
#include "Competition.h"
#include <cstdint>
#include <vector>
#include <type_traits>

namespace Harbour
{
// A checkpoint is a completed point boundary. We never serialize live actors,
// ball flight, animation, files or raw C++ object memory. The same seed and
// completed rounds recreate the draw, including the results on the other half.
struct CupCheckpoint
{
    bool Available=false;
    Settings Setup;
    HarbourCup Draw;
    Scoreboard Board;
    ShotJournal Journal;
    int Seed=0;
    std::array<int,3> Sequence{};
    using Data=std::vector<int>;
    static constexpr int Version=2,Limit=1000000;

    void Capture(const Settings& settings,const HarbourCup& cup,const Rally& game,int seed)
    {
        Setup=settings;
        Draw=cup;
        Seed=seed;
        Board=static_cast<const Scoreboard&>(game);
        Journal=game.Journal;
        Sequence={game.random.Calls(),game.contactError.Calls(),game.faceAngle.Calls()};
        Available=true;
    }

    void Restore(Rally& game) const
    {
        Setup.Apply(game,Draw.Opponent(),Seed);
        static_cast<Scoreboard&>(game)=Board;
        game.Journal=Journal;
        game.random.SkipTo(Sequence[0]);
        game.contactError.SkipTo(Sequence[1]);
        game.faceAngle.SkipTo(Sequence[2]);
        game.ResetPoint();
    }

    // Integrity check for interrupted writes, combined with bounds checks
    // on the decoded scoreboard, options, rounds and random sequence lengths.
    static int Checksum(const Data& values,size_t count)
    {
        uint32_t sum=2166136261u;
        for (size_t n=0;n<count;++n)
            sum=(sum^uint32_t(values[n]))*16777619u;
        return int(sum&0x7fffffffu);
    }

    // Traversal order defines the save format. Reading and writing deliberately
    // visit the same fields, independent of compiler padding and engine types.
    template<class Ticket,class Field>
    static void Visit(Ticket& ticket,Field field)
    {
        auto& board=ticket.Board;
        for (auto& option:ticket.Setup.Options) field(option);
        field(ticket.Draw.EntrySeed);
        field(ticket.Draw.Round);
        for (auto& result:ticket.Draw.HomeResults)
            for (auto& value:result) field(value);
        for (auto& calls:ticket.Sequence) field(calls);
        field(board.FirstServer);
        field(board.Best);
        for (int i=0;i<2;++i)
        {
            field(board.Score[i]); field(board.Games[i]); field(board.Sets[i]);
            for (auto& set:board.Completed) field(set[i]);
            field(board.Points[i]); field(board.Aces[i]); field(board.Winners[i]);
            field(board.Errors[i]); field(board.Doubles[i]);
            field(board.FirstAttempts[i]); field(board.FirstIn[i]); field(board.SecondIn[i]);
            field(board.ServePointsWon[i]); field(board.BreakOpportunities[i]); field(board.Breaks[i]);
            field(board.NetApproaches[i]); field(board.NetPoints[i]); field(board.FastestServe[i]);
        }
    }

    Data Encode() const
    {
        Data result{Version,int(Available)};
        if (Available)
            Visit(*this,[&](auto value)
            {
                if constexpr (std::is_floating_point_v<decltype(value)>)
                    result.push_back(int(value*1000.f+.5f));
                else result.push_back(value);
            });
        if (Available) Journal.AppendTo(result);
        result.push_back(Checksum(result,result.size()));
        return result;
    }

    bool Decode(const Data& values)
    {
        if (values.size()<3 || values.size()>100+ShotJournal::Capacity*ShotJournal::Stride ||
            (values.front()!=Version && values.front()!=1) ||
            Checksum(values,values.size()-1)!=values.back()) return false;
        if (values[1]==0 && values.size()==3) { *this={}; return true; }
        if (values[1]!=1) return false;
        CupCheckpoint loaded;
        size_t index=2;
        bool valid=true;
        Visit(loaded,[&](auto& value)
        {
            if (index>=values.size()-1) { valid=false; return; }
            const int raw=values[index++];
            if (raw<0 || raw>100000000) { valid=false; return; }
            if constexpr (std::is_floating_point_v<std::remove_reference_t<decltype(value)>>)
                value=float(raw)*.001f;
            else value=raw;
        });
        if (!valid || !loaded.Rebuild()) return false;
        if (values.front()==1) { if (index!=values.size()-1) return false; }
        else if (!loaded.Journal.Read(values,index,values.size()-1)) return false;
        *this=loaded;
        return true;
    }
private:
    bool Rebuild()
    {
        const auto options=Setup.Options;
        Setup.Validate();
        if (Setup.Options!=options || !Setup.IsCup() || Draw.Round>2) return false;
        for (auto count:Sequence) if (count>Limit) return false;
        const int completed=Draw.Round;
        const auto results=Draw.HomeResults;
        Seed=Draw.EntrySeed;
        Draw.Enter(options[Settings::Style],options[Settings::Rival],Seed);
        for (int i=0;i<completed;++i)
        {
            if (results[i][0]<=results[i][1] || results[i][0]>Limit) return false;
            Draw.HomeResults[i]=results[i];
            Draw.Advance(0,options[Settings::Court],Seed);
            Seed=HarbourCup::NextSeed(Seed);
        }
        const int format=options[Settings::Format];
        Board.ShortSet=format==1;
        Board.StandardSet=format>=2;
        Board.SetsNeeded=format==3 ? 2 : 1;
        if (Board.FirstServer>1 || Board.Best>Limit || Board.Sets[0]>=Board.SetsNeeded ||
            Board.Sets[1]>=Board.SetsNeeded) return false;
        for (int i=0;i<2;++i)
        {
            const int cap=!Board.SetPlay() ? 0 : Board.ShortSet ? 2 : 6;
            if (Board.Games[i]>cap || (!Board.ShortSet && Board.Games[i]==6 && Board.Games[1-i]<5) ||
                Board.Score[i]>Limit || Board.Points[i]>Limit || Board.FastestServe[i]>400.f ||
                Board.FirstAttempts[i]>Limit || Board.FirstIn[i]>Board.FirstAttempts[i] ||
                Board.Breaks[i]>Board.BreakOpportunities[i] || Board.NetPoints[i]>Board.NetApproaches[i])
                return false;
            if (Board.Score[i]>=(Board.RegularGame()?4:Board.Target) && Board.Score[i]-Board.Score[1-i]>=2)
                return false;
            for (const auto& set:Board.Completed) if (set[i]>7) return false;
        }
        Available=true;
        return true;
    }
};
}
