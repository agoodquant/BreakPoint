#pragma once
#include "Rally.h"

namespace Harbour
{
// Run a full exhibition on the match clock. The only choice this layer
// makes is who owns the near side. Never hand off during a toss, rally,
// let or second serve. Match statistics still belong to this exhibition.
class MatchTV
{
    enum class Seat { Off, Watching, NextPoint, Playing };
    Seat seat=Seat::Off;
    bool served=false;
public:
    bool Active() const {return seat!=Seat::Off;}
    bool Playing() const {return seat==Seat::Playing;}
    bool Queued() const {return seat==Seat::NextPoint;}
    bool AtLine(const Rally& game) const
    {
        return !served && !game.SecondServe && game.State==Phase::Ready;
    }
    bool CanSwitch(const Rally& game) const
    {
        return Active() && game.State!=Phase::Finished && (!Playing() || AtLine(game));
    }

    void Begin(Rally& game,bool watching)
    {
        seat=watching ? Seat::Watching : Seat::Off;
        served=false;
        game.AutoNear=watching;
    }

    void Switch(Rally& game)
    {
        if (!CanSwitch(game)) return;
        if (Playing() || Queued()) seat=Seat::Watching;
        else seat=AtLine(game) ? Seat::Playing : Seat::NextPoint;
        game.AutoNear=!Playing();
    }

    void Step(Rally& game,Phase before)
    {
        if (!Active() || before==game.State) return;
        if (game.State==Phase::Toss) served=true;
        if (game.State==Phase::Point || game.State==Phase::Finished)
        {
            if (Playing() || game.State==Phase::Finished) seat=Seat::Watching;
        }
        if (before==Phase::Point && game.State==Phase::Ready)
        {
            served=false;
            if (Queued()) seat=Seat::Playing;
            // Show the new ball on the first frame back from the walk.
            // Both first and second serves can still use their routine.
            game.PrepareBall();
        }
        game.AutoNear=!Playing();
    }
};
}
