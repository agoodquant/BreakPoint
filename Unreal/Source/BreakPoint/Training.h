#pragma once
#include "Roster.h"

namespace Harbour
{
enum class Exercise { None, Serve, Return, Target, RallySix, Volley, Touch, Overhead, Rise, Count };
enum class Feedback { None, Good, Out, Distance, Miss, Bounce, Drop, High, Late, Drive };

struct PracticeSession
{
    static constexpr int Count=int(Exercise::Count)-1,Balls=10;
    static constexpr float FeedTime=.562f;
    Exercise Practice=Exercise::None;
    Feedback Grade=Feedback::None;
    int CompletedFeeds{},Goals{},Streak{},BestStreak{},Scored{};
    float Error{},Closest=100.f,SetupLead{};
    bool InPractice() const {return Practice!=Exercise::None;}
    bool FromPartner() const {return Practice>=Exercise::Volley;}
    bool AtNet() const {return FromPartner() && Practice!=Exercise::Rise;}
    bool TargetVisible() const
    {
        return Practice==Exercise::Serve || Practice==Exercise::Target || Practice==Exercise::Touch;
    }
    const char* Instruction() const
    {
        switch (Practice)
        {
        case Exercise::Serve: return "Aim with A / D and release in the zone.";
        case Exercise::Return: return "Move first, then hold H or J to return.";
        case Exercise::Target: return "Aim deep into the ring with A or D.";
        case Exercise::RallySix: return "Keep six consecutive shots in play.";
        case Exercise::Volley: return "Hold H to punch before the bounce.";
        case Exercise::Touch: return "Hold K and aim a short volley at the ring.";
        case Exercise::Overhead: return "Get under the lob and hold H to smash.";
        case Exercise::Rise: return "Step in with W. Hold H before the bounce.";
        default: return "";
        }
    }
    float FullTurn() const
    {
        if (Practice==Exercise::Rise) return .352f;
        if (Practice==Exercise::Volley || Practice==Exercise::Touch) return .212f;
        return .32f;
    }
    float TurnWindow() const {return FullTurn()+(AtNet()?.224f:.309f);}
    const char* Cue() const
    {
        if (Practice==Exercise::Touch) return "HOLD  K     /     SOFT HANDS";
        if (Practice==Exercise::Target || Practice==Exercise::RallySix) return "HOLD  J     /     TOPSPIN";
        if (Practice==Exercise::Overhead) return "HOLD  H     /     REACH UP";
        if (Practice==Exercise::Rise) return "HOLD  H     /     STEP IN";
        if (Practice==Exercise::Volley) return "HOLD  H     /     VOLLEY";
        return "HOLD  H  OR  J";
    }
    float GoalX() const
    {
        if (Practice==Exercise::Serve)
        {
            constexpr float positions[]={3.47f,.61f,2.09f};
            return (CompletedFeeds%2 ? 1 : -1)*positions[CompletedFeeds%3];
        }
        return (CompletedFeeds%2 ? -1.f : 1.f)*(Practice==Exercise::Touch?3.24f:3.43f);
    }
    float GoalZ() const {return Practice==Exercise::Serve?5.66f:Practice==Exercise::Touch?2.52f:10.22f;}
    float GoalRadius() const {return Practice==Exercise::Serve?.84f:Practice==Exercise::Touch?1.11f:1.46f;}
    bool OnTarget(float x,float z) const
    {
        return std::hypot(x-GoalX(),z-GoalZ())<=GoalRadius();
    }
    bool ResultOnBounce(int receiver,int contacts) const
    {
        return Practice==Exercise::RallySix ? contacts>=6 : InPractice() && receiver==1;
    }
    bool PartnerPlays(int hits) const
    {
        return !InPractice() || (Practice==Exercise::RallySix && hits<6);
    }
    bool Judge(float x,float z,Stroke shot,bool volley,bool smash,bool rising,bool late)
    {
        Grade=Feedback::Good;
        if (TargetVisible())
        {
            Error=std::hypot(x-GoalX(),z-GoalZ());
            Closest=std::min(Closest,Error);
            if (!OnTarget(x,z)) Grade=Feedback::Distance;
        }
        if (Practice==Exercise::Volley && !volley) Grade=Feedback::Bounce;
        if (Practice==Exercise::Touch && (!volley || shot!=Stroke::Drop)) Grade=Feedback::Drop;
        if (Practice==Exercise::Overhead && !smash) Grade=Feedback::High;
        if (Practice==Exercise::Rise && !rising)
            Grade=(late || (shot==Stroke::Drive && SetupLead<FullTurn())) ? Feedback::Late : Feedback::Drive;
        return Grade==Feedback::Good;
    }
    void FinishBall(bool success,bool fault)
    {
        if (!success && Grade==Feedback::None) Grade=fault ? Feedback::Out : Feedback::Miss;
        ++CompletedFeeds;
        if (success)
        {
            Scored|=1<<(CompletedFeeds-1);
            ++Goals;
            BestStreak=std::max(BestStreak,++Streak);
        }
        else Streak=0;
    }

    // A partner tosses to his forehand and feeds a regular rally ball.
    // Alternating sides, pace and depth make the ten feeds reproducible
    // without being ten copies of a stationary ball.
    float StartDepth() const { return Practice==Exercise::Rise?10.08f:Practice==Exercise::Overhead?5.01f:3.97f; }

    struct Feed { float X,Z,Time,Floor,Spin; };
    Feed Plan(int level) const
    {
        constexpr float lane[]={.91f,-1.16f,.52f,1.65f,-1.96f,-.70f,1.22f,-2.16f,1.75f,-1.47f};
        const int n=CompletedFeeds%Balls;
        const float x=lane[n]*(.89f+.125f*level);
        const float change=float((n*7)%5-2);
        if (Practice==Exercise::Rise)
            return {x,-5.43f-.29f*change,1.6f-.021f*level,2.18f,370};
        if (Practice==Exercise::Overhead)
            return {x,-9.58f-.13f*change,1.476f+.039f*change,2.43f,295};
        return {x,-8.68f-.44f*change,1.067f-.046f*level+.027f*change,1.28f,795+117*change};
    }
};
}
