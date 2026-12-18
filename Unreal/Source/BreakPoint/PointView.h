#pragma once
#include "ShotFocus.h"
#include "BaselineLens.h"

namespace Harbour
{
// Only playback controls and timeline marks are needed by the HUD. The
// captured simulation lives in WatchPoints, outside the player's session.
struct PointView
{
    int Index=-1,Count{},End{},Angle{},Speed{};
    const char* Name="";
    float Position{};
    bool Paused{},Hidden{};
    ReplayLens Lens;
    std::vector<int> Contacts;
    ShotFocus Focus;

    int FeaturedHit() const
    {
        auto after=std::upper_bound(Contacts.begin(),Contacts.end(),Position);
        if (after==Contacts.begin()) return 0;
        const int previous=int(after-Contacts.begin())-1;
        if (Paused && after!=Contacts.end() && *after-Position<Position-Contacts[previous])
            return previous+1;
        return previous;
    }

    void Follow(int index,const Rally& impact)
    {
        if (!Focus.Active()) Focus={Position,Angle,Speed,Paused,Lens};
        Focus.Frame(Contacts,End,index);
        Focus.Hitter=1-impact.Receiver;
        Focus.BallSpeed=impact.LastSpeed;
        Position=float(Focus.First);
        Angle=3+Focus.Hitter;
        Speed=0;
        Paused=false;
        Lens={};
    }

    void ReturnToPoint()
    {
        if (!Focus.Active()) return;
        Position=Focus.Position;
        Angle=Focus.Angle;
        Speed=Focus.Speed;
        Paused=Focus.Paused;
        Lens=Focus.Lens;
        Focus={};
    }

    enum class Finish { Watch, Ready, Playing, Pause, Result };
    Finish Stage=Finish::Watch;
    int StartHit{},WonMask{},Attempts{};
    float FirstSpeed{};
    bool Blocked{},CanCompare{};
    float EndTime{};
    const char* Hint="";

    // Copy only the interpolated picture into the exhibition's display
    // copy. The captured tape and the live attempt keep their exact ticks.
    static void Display(Rally& screen,const Moment& sample)
    {
        for (int i:{0,1}) screen.Players[i]=sample.Players[i];
        screen.Response=sample.Response;
        screen.ball=sample.Ball;
        screen.Pulse.Attention=sample.Attention;
    }

    bool Trying() const {return Stage!=Finish::Watch;}
    bool Live() const {return Stage==Finish::Playing;}
    bool Complete(int index) const {return (WonMask & (1<<index))!=0;}
    int Wins() const
    {
        int total=0;
        for (int i=0;i<Count;++i) total+=int(Complete(i));
        return total;
    }
    int NextFinish() const
    {
        for (int step=1;step<Count;++step)
        {
            int choice=(Index+step)%Count;
            if (!Complete(choice)) return choice;
        }
        return (Index+1)%Count;
    }
    float DisplaySpeed() const
    {
        if (!Trying()) return Paused ? 0.f : Rate()*Focus.Rate(Position);
        return Live() || (Stage==Finish::Result && EndTime<1.66f) ? 1.f : 0.f;
    }

    bool Active() const {return Index>=0;}
    // The two courtside orbits keep their original indices. A player can
    // hand control over from the rail without an unexpected camera cut.
    static constexpr int Rail=5,Angles=6;
    int Subject() const {return !Trying() && (Angle==3 || Angle==4) ? Angle-3 : -1;}
    int Mount() const {return Angle==Rail ? BaselineLens::Tracking : Angle<3 ? Angle : 0;}
    int BeginTick() const {return Focus.Active() ? Focus.First : 0;}
    int EndTick() const {return Focus.Active() ? Focus.Last : End;}
    float Fraction(float tick) const {return (tick-BeginTick())/std::max(1,EndTick()-BeginTick());}
    float Fraction() const {return Fraction(Position);}
    float At(float fraction) const {return BeginTick()+fraction*(EndTick()-BeginTick());}
    float Rate() const {return 1.f/float(1<<Speed);}
    int Next() const
    {
        for (int hit:Contacts) if (hit>Position+.5f) return hit;
        return Contacts.empty() ? 0 : Contacts.front();
    }
};
}
