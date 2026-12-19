#pragma once
#include "PlayingStyle.h"
#include "Roster.h"
#include "Flight.h"

namespace Harbour
{
// Reproduce the seeded subtractive sequence of the original desktop match.
class MatchRandom
{
    int values[56]{}, a=0, b=21, calls=0;
    static int Difference(int x,int y) { return x>=y ? x-y : 2147483647-y+x; }
public:
    explicit MatchRandom(int seed)
    {
        int last=161803398-seed, next=1;
        values[55]=last;
        for (int i=1;i<55;i++)
        {
            int k=21*i%55;
            values[k]=next;
            next=Difference(last,next);
            last=values[k];
        }
        for (int j=0;j<4;j++)
            for (int k=1;k<=55;k++)
                values[k]=Difference(values[k],values[1+(k+30)%55]);
    }
    int Calls() const {return calls;}
    void SkipTo(int count) {while (calls<count) NextDouble();}
    double NextDouble()
    {
        ++calls;
        a=a%55+1;
        b=b%55+1;
        values[a]=Difference(values[a],values[b]);
        return values[a]/2147483647.0;
    }
    int Next(int bound) {return int(NextDouble()*bound);}
};

struct ShotPlan
{
    Stroke Shot=Stroke::Drive;
    float Direction{};
};

struct Situation
{
    const Player& Self;
    const Player& Opponent;
    ShotPlan Input;
    int Difficulty,Surface,Side;
    bool Serving,SecondServe,ReceivingServe,Attack,Training;
    float IncomingX{},IncomingY{},IncomingZ{};
    bool ClayFinal{};
    bool BackhandWing() const {return (IncomingX-Self.X)*Self.Hand*(Self.Z>0?-1:1)<0;}
    float OpenSide() const { return Opponent.X>0 ? -1.f : 1.f; }
};

// Shot selection has no authority over the simulation. Both controllers go
// through the same movement, preparation, contact and ball-flight rules.
class IPlayer
{
public:
    virtual ~IPlayer()=default;
    virtual ShotPlan Choose(const Situation& ball,MatchRandom& rng) const=0;
};

class HumanPlayer final : public IPlayer
{
public:
    ShotPlan Choose(const Situation& ball,MatchRandom&) const override
    {
        return {ball.Input.Shot,std::clamp(ball.Input.Direction,-1.f,1.f)};
    }
};

class TourPlayer final : public IPlayer
{
    static ShotPlan Serve(const Situation& ball,MatchRandom& rng)
    {
        const auto tactic=ball.Self.Description().Approach;
        const bool safe=ball.SecondServe || ball.Training;
        const double pattern=rng.NextDouble();
        const float corner=pattern<.38 ? .87f : pattern<.71 ? -.83f : .08f;
        float steer=corner*ball.Side;
        if (safe) steer*=.73f;
        if (ball.Training) steer*=.76f;
        const double value=rng.NextDouble();
        Stroke choice=Stroke::Drive;
        if (safe || tactic==Tactic::Spin) choice=value<.68 ? Stroke::Topspin : Stroke::KickSlice;
        else if (value<.27 && tactic!=Tactic::Serve) choice=Stroke::Topspin;
        else if (value<.41 && tactic!=Tactic::Serve) choice=Stroke::KickSlice;
        else if (value<.56 && (tactic!=Tactic::Serve || value>.35)) choice=Stroke::Slice;
        if (!safe)
        {
            const auto plan=PlayingStyle::Of(ball.Self).Plan;
            if (plan==Pattern::OpenCourt && pattern<.35) choice=Stroke::Slice;
            if (plan==Pattern::BigServe && pattern>.38) choice=Stroke::Drive;
        }
        return {choice,steer};
    }
    // The split and launch estimate come from the flight predictor. Only
    // the opponent's actual position, trajectory and completed shots are
    // available here. There is no access to held buttons or future errors.
    static ShotPlan Receive(const Situation& ball,double pick,float aim,bool aggressive)
    {
        const auto trait=PlayingStyle::Of(ball.Self).Plan;
        if (trait==Pattern::Redirect || trait==Pattern::EarlyReturn)
        {
            if (!ball.SecondServe)
            {
                // Crosscourt from a wide position buys more net clearance.
                // On a body serve, redirect down the middle to deny angles.
                const float wide=Ease(1.98f,3.75f,std::abs(ball.IncomingX));
                const float lane=-float(Sign(ball.IncomingX))*wide*.733f;
                return {pick<.72?Stroke::Drive:Stroke::Topspin,
                        lane+aim*(.23f-.084f*wide)};
            }
            const bool attack=trait==Pattern::EarlyReturn || pick<.63;
            return {attack?Stroke::Drive:Stroke::Topspin,aim*.87f};
        }
        if (trait==Pattern::OpenCourt && !ball.SecondServe &&
            ball.BackhandWing() && pick<.57) return {Stroke::Slice,aim*.65f};
        bool drive=ball.Difficulty>=2 || (aggressive && pick<.62);
        return {drive ? Stroke::Drive : Stroke::Topspin,aim};
    }

    // Build the point from the predicted contact. On a wide ball,
    // buy recovery time with spin. Save touch for a deep opponent.
    static ShotPlan ClayBaseline(const Situation& ball,double pick,float aim,float side,bool wide)
    {
        const float space=std::abs(ball.Opponent.Z);
        if (space<6.f)
        {
            if (pick<.188) return {Stroke::Lob,aim*.91f};
            return {pick>.81 ? Stroke::Topspin : Stroke::Drive,side*.934f};
        }
        if (space>12.24f && std::abs(ball.IncomingZ)<12.71f && !wide && pick<.068)
            return {Stroke::Drop,side*.82f};
        if ((!wide && pick<.521) || pick<.192) return {Stroke::Drive,aim*.975f};
        if (pick>.941 && ball.BackhandWing()) return {Stroke::Slice,aim*.77f};
        return {Stroke::Topspin,aim*.991f};
    }

    static ShotPlan Construct(const Situation& ball,double pick,float aim,float side)
    {
        const auto& skill=PlayingStyle::Of(ball.Self);
        const auto pattern=skill.Plan;
        const float space=std::abs(ball.Opponent.Z);
        const float lateral=std::abs(ball.IncomingX-ball.Self.X);
        const bool wide=lateral>2.55f || std::abs(ball.IncomingX)>3.83f;
        if (ball.ClayFinal && pattern==Pattern::Endurance) return ClayBaseline(ball,pick,aim,side,wide);
        if (space<6.f && pick<.67) return {Stroke::Lob,aim*.86f};
        if (std::abs(ball.Self.Z)<5.5f)
        {
            if (space>9.25f && skill.Touch>=97 && pick<.294)
                return {Stroke::Drop,side*.716f};
            return {pick<.27 ? Stroke::Slice : Stroke::Drive,side*.88f};
        }
        if (pattern==Pattern::ChangePace)
        {
            // Change length when the rival is deep and still moving. Keep
            // the drive available if the other player starts coming in.
            const float retreat=Ease(.3f,3.1f,-ball.Opponent.VelocityZ);
            if (!wide && space>9.63f && pick<.266+.22*retreat)
                return {Stroke::Drop,side*.76f};
            if (pick>.48 && !wide) return {Stroke::Drive,aim};
        }
        if (pattern==Pattern::OpenCourt && ball.BackhandWing() && ball.ClayFinal)
        {
            // Cut under a low skid, then drive or brush a higher ball.
            if (ball.IncomingY<.69f || (wide && pick>.676) || pick>.854)
                return {Stroke::Slice,wide?-.73f*Sign(ball.IncomingX):aim*.874f};
            if (pick<.321) return {Stroke::Topspin,aim*.978f};
            return {Stroke::Drive,aim*.91f};
        }
        if (pattern==Pattern::OpenCourt && ball.BackhandWing() &&
            (ball.IncomingY<.88f || wide || pick<.27))
            return {Stroke::Slice,wide?-.73f*Sign(ball.IncomingX):aim*.874f};
        if (pattern==Pattern::HeavySpin && pick<.827)
        {
            // Shape a high forehand into the opposite backhand pocket,
            // then use the space if they are already covering that side.
            const float pocket=-float(ball.Opponent.Hand);
            const bool occupied=ball.Opponent.X*pocket>1.95f;
            const bool build=pick<.54 && !occupied && !ball.BackhandWing();
            return {Stroke::Topspin,build ? pocket*.821f : aim*.94f};
        }
        if (pattern==Pattern::Redirect && wide)
            return {Stroke::Topspin,-.74f*Sign(ball.IncomingX)};
        if (pattern==Pattern::EarlyDrive && !wide && pick>.168)
            return {Stroke::Drive,aim*.933f};
        const auto tactic=ball.Self.Description().Approach;
        const bool aggressive=tactic==Tactic::Attack || tactic==Tactic::Serve;
        if (ball.ClayFinal && pattern==Pattern::OpenCourt)
        {
            // A narrower drive leaves room for the follow-up volley.
            if (space>10.44f && std::abs(ball.IncomingZ)<14.f && pick<.066)
                return {Stroke::Drop,aim*.8f};
            if (pick<.362) return {Stroke::Topspin,aim*.98f};
            return {Stroke::Drive,aim*.904f};
        }
        if (space>9.f && pick<.065+.027*ball.Difficulty) return {Stroke::Drop,aim*.8f};
        const double rotation=tactic==Tactic::Spin ? .76 : tactic==Tactic::Counter ? .54 : aggressive ? .26 : .4;
        if (pick<rotation+(ball.Surface==1?.083:0)) return {Stroke::Topspin,aim*.98f};
        if (pick>.88 && !aggressive) return {Stroke::Slice,aim*.93f};
        return {Stroke::Drive,aim};
    }
public:
    ShotPlan Choose(const Situation& ball,MatchRandom& rng) const override
    {
        if (ball.Serving) return Serve(ball,rng);
        if (ball.Training) return {Stroke::Topspin,float(rng.NextDouble()-.5)*.69f};
        if (ball.Attack) return {Stroke::Drive,ball.OpenSide()*.81f};
        const auto tactic=ball.Self.Description().Approach;
        const bool aggressive=tactic==Tactic::Attack || tactic==Tactic::Serve;
        float side=ball.OpenSide();
        if (std::abs(ball.Opponent.X)<.36f) side=rng.Next(2)==0 ? -1.f : 1.f;
        float aim=rng.NextDouble()<.43+.136*ball.Difficulty ? side : float(rng.NextDouble()*2-1);
        const double pick=rng.NextDouble();
        return ball.ReceivingServe ? Receive(ball,pick,aim,aggressive) : Construct(ball,pick,aim,side);
    }
};

inline const IPlayer& Controller(bool computer)
{
    static const HumanPlayer Human;
    static const TourPlayer TourOpponent;
    return computer ? static_cast<const IPlayer&>(TourOpponent) : static_cast<const IPlayer&>(Human);
}
}
