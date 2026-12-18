#pragma once
#include "Review.h"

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

    enum class Finish { Watch, Ready, Playing, Pause, Result };
    Finish Stage=Finish::Watch;
    int StartHit{},WonMask{},Attempts{};
    float FirstSpeed{};
    bool Blocked{},CanCompare{};
    float EndTime{};
    const char* Hint="";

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
        if (!Trying()) return Paused ? 0.f : Rate();
        return Live() || (Stage==Finish::Result && EndTime<1.66f) ? 1.f : 0.f;
    }

    bool Active() const {return Index>=0;}
    int Subject() const {return Trying() || Angle<3 ? -1 : Angle-3;}
    float Fraction() const {return Position/std::max(1,End);}
    float Rate() const {return 1.f/float(1<<Speed);}
    int Next() const
    {
        for (int hit:Contacts) if (hit>Position+.5f) return hit;
        return Contacts.empty() ? 0 : Contacts.front();
    }
};
}
