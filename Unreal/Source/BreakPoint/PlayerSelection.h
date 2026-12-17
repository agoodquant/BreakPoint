#pragma once
#include "Competition.h"

namespace Harbour
{
// Edits live in a temporary pairing until the player chooses Apply.
// In particular, visiting the roster never changes a saved cup draw.
struct PlayerSelection
{
    static constexpr int Columns=4;
    static constexpr int Rows=TourSize/Columns;
    static_assert(Rows*Columns==TourSize);
    int Slot=-1;
    int Pair[2]{0,1};

    bool Open() const {return Slot>=0;}
    int Current() const {return Pair[std::max(0,Slot)];}
    void Begin(const Settings& setup,int focus)
    {
        Slot=focus>=0 ? std::min(1,focus) : int(setup.Cursor==Settings::Rival);
        Pair[0]=setup.Options[Settings::Style];
        Pair[1]=setup.Options[Settings::Rival];
    }
    void Move(int column,int row,int tile,int slot)
    {
        if (slot>=0) Slot=slot%2;
        int next=Current();
        if (tile>=0 && tile<TourSize) next=tile;
        else
        {
            int x=(next%Columns+Columns+column%Columns)%Columns;
            int y=(next/Columns+Rows+row%Rows)%Rows;
            next=y*Columns+x;
        }
        if (Pair[1-Slot]==next) Pair[1-Slot]=Current();
        Pair[Slot]=next;
    }
    void Commit(Settings& setup) const
    {
        setup.Options[Settings::Style]=Pair[0];
        setup.Options[Settings::Rival]=Pair[1];
        setup.Cursor=Slot;
    }
    void Preview(Rally& game) const
    {
        for (int i:{0,1})
        {
            if (game.Players[i].Identity==Pair[i]) continue;
            auto& p=game.Players[i];
            auto card=Player::Select(Pair[i]);
            card.X=p.X;
            card.Z=p.Z;
            p=card;
        }
    }
};
}
