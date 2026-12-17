#pragma once
#include "RacketTrack.h"
#include "Review.h"

namespace Harbour
{
// A replay reads the solved match, including the recorded hand guides,
// foot anchors and vertical reach. Only cache the current hitter's short
// window. Scrubbing through the point leaves the match and its RNG alone.
class ReplayStroke : public RacketTrack
{
    int first=0;
public:
    int Contact=-1,Hitter=-1,Now=0;
    float Speed{},Spin{},TurnTarget{};
    bool Active() const {return Contact>=0;}
    void Close() {Contact=Hitter=-1; Measures.clear();}
    bool InRange() const {return Active() && Now>=0 && Now<=LastSample();}
    int Impact() const {return Contact-first;}
    float Seconds() const {return (Now-Impact())*Step;}

    bool Refresh(const ReviewBuffer& tape,const Rig* rig)
    {
        const int hit=!rig || tape.LineView() ? -1 : tape.NearestStroke();
        if (hit<0) { Close();return false; }
        if (Contact==hit)
        {
            Now=tape.Tick()-first;
            return false;
        }
        Contact=hit;
        const Moment& frame=tape.Recorded(hit);
        Hitter=frame.Note.Hitter;
        const auto& p=frame.Players[Hitter];
        TurnTarget=p.Motion==0 ? 0 : NetGame::TakeTime(p);
        const auto& ball=frame.Ball;
        Speed=BallMotion::Length(ball.Vx,ball.Vy,ball.Vz)*3.6f;
        Spin=BallMotion::Length(ball.Wx,ball.Wy,ball.Wz)/BallMotion::Rpm;
        first=std::max(0,hit-(p.Motion==0 ? 152 : 106));
        const int last=std::min(tape.Count()-1,hit+96);
        Measures.clear();
        Measures.reserve(last-first+1);
        for (int i=first;i<=last;++i)
        {
            const auto& athlete=tape.Recorded(i).Players[Hitter];
            Pose pose;
            pose.Sample(*rig,athlete);
            Measures.push_back(Measurement::From(athlete,pose,Hitter));
        }
        Now=tape.Tick()-first;
        return true;
    }
    bool Open(ReviewBuffer& tape,const Rig* rig)
    {
        const int hit=tape.NearestStroke();
        if (!rig || hit<0) return false;
        Close();
        tape.SeekFrame(hit);
        return Refresh(tape,rig);
    }
};
}
