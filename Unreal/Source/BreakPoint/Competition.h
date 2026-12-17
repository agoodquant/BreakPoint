#pragma once
#include "Rally.h"
#include <array>

namespace Harbour
{
enum class Event { Exhibition, Cup, Local, Practice };

// A single elimination draw with the human in slot zero. Other matches use
// ratings, surface suitability and a reproducible match-day variance.
struct HarbourCup
{
    int Round=0, EntrySeed=0;
    static constexpr int NextSeed(int value) { return (value+11237)%100000000; }
    std::array<std::array<int,2>,3> HomeResults{};
    std::array<std::array<int,8>,4> Draw{};
    int Champion() const { return Round==3 ? Draw[3][0] : -1; }
    int Opponent() const { return Draw[std::min(Round,2)][1]; }

    void Enter(int home,int rival,int seed)
    {
        Round=0;
        EntrySeed=seed;
        HomeResults={};
        Draw={};
        MatchRandom lots(seed);
        Draw[0][0]=home;
        Draw[0][1]=rival;
        std::array<int,TourSize> pool{};
        int size=0;
        for (int i=0;i<TourSize;++i)
            if (home!=i && rival!=i) pool[size++]=i;
        for (int i=2;i<8;++i)
        {
            int position=lots.Next(size);
            Draw[0][i]=pool[position];
            pool[position]=pool[--size];
        }
    }

    void Advance(int winner,int surface,int seed)
    {
        if (Round>=3) return;
        MatchRandom chance(seed+Round*673);
        auto performance=[&](int slot)
        {
            const auto& p=Profile(Draw[Round][slot]);
            const int priority=surface==1 ? p.Speed+p.Control : surface==2 ? p.Net+p.Serve : p.Power+p.Control;
            const int advantage=(surface==1 && p.Approach==Tactic::Spin) ||
                                (surface==2 && p.Approach==Tactic::Net) ? 11 : 0;
            return p.Serve+p.Power+p.Control+p.Net+p.Speed+priority+advantage+chance.Next(35);
        };
        for (int i=0;i<(8>>Round);i+=2)
        {
            int index=winner;
            if (i>0 || winner<0)
            {
                int first=performance(i);
                index=i+int(performance(i+1)>first);
            }
            Draw[Round+1][i/2]=Draw[Round][index];
        }
        ++Round;
    }

    void MatchCompleted(const Rally& game,int seed)
    {
        if (Round>=3) return;
        const int* values=!game.SetPlay() ? game.Score : game.SetsNeeded>1 ? game.Sets : game.Games;
        HomeResults[Round]={values[0],values[1]};
        Advance(game.LastWinner,game.Surface,seed);
        // A loss still leaves a complete bracket, including a champion.
        if (game.LastWinner!=0)
            while (Round<3) Advance(-1,game.Surface,seed=NextSeed(seed));
    }
};

struct Settings
{
    enum Option { Style, Rival, Court, Level, Format, Mode, OptionCount };
    inline static constexpr int Limits[]={TourSize,TourSize,3,4,4,4};
    std::array<int,OptionCount> Options{0,1,0,1,0,0};
    int Cursor{};
    Event ModeSelected() const { return Event(Options[Mode]); }
    bool IsCup() const {return ModeSelected()==Event::Cup;}
    bool IsTraining() const {return ModeSelected()==Event::Practice;}
    int Choices(int option) const
    {
        return option==Format && IsTraining() ? PracticeSession::Count : Limits[option];
    }
    void Validate()
    {
        for (int i=0;i<OptionCount;++i) Options[i]=std::clamp(Options[i],0,Choices(i)-1);
        if (Options[Rival]==Options[Style]) Options[Rival]=(Options[Style]+1)%TourSize;
        Cursor=std::clamp(Cursor,0,int(OptionCount)-1);
    }
    void Navigate(int row,int delta)
    {
        Cursor=(Cursor+OptionCount+row%OptionCount)%OptionCount;
        if (Cursor==Level && ModeSelected()==Event::Local)
        {
            if (!row) return;
            Cursor=row>0 ? Format : Court;
        }
        int size=Choices(Cursor);
        int& value=Options[Cursor];
        const int old=value;
        value=(value+size+delta%size)%size;
        if (Cursor<=Rival && value==Options[1-Cursor]) Options[1-Cursor]=old;
        if (Cursor==Mode && !IsTraining()) Options[Format]%=Limits[Format];
    }
    void Apply(Rally& game,int opponent=-1,int seed=391) const
    {
        game=Rally{};
        game.random=MatchRandom(seed);
        game.contactError=MatchRandom(seed+7336);
        game.faceAngle=MatchRandom(seed+8712);
        game.Surface=Options[Court];
        game.Difficulty=Options[Level];
        game.Local=ModeSelected()==Event::Local;
        game.ShortSet=!IsTraining() && Options[Format]==1;
        game.StandardSet=!IsTraining() && Options[Format]>=2;
        game.SetsNeeded=!IsTraining() && Options[Format]==3 ? 2 : 1;
        if (IsTraining()) game.Practice=Exercise(Options[Format]+1);
        game.Players[0]=Player::Select(Options[Style]);
        game.Players[1]=Player::Select(opponent<0 ? Options[Rival] : opponent);
        game.ResetPoint();
    }
};
}
