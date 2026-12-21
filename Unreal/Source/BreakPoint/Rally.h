#pragma once
#include "ServePath.h"
#include "Scoreboard.h"
#include "LineReview.h"
#include "Tactics.h"
#include "BallStrike.h"
#include "NetGame.h"
#include "ReturnPlan.h"
#include "ReadyStep.h"
#include "ServeReturn.h"
#include "DepthKey.h"
#include "Interception.h"
#include "CourtMotion.h"
#include "PracticeFeed.h"
#include "ShotJournal.h"
#include "RallyPulse.h"
#include "SolanaSun.h"
#include "CourtCoverage.h"
#include "WalkBack.h"
#include <optional>

namespace Harbour
{
struct Rally : Scoreboard, PracticeSession
{
    Player Players[2];
    bool Approached[2]{}, SecondServe{}, DoubleFault{}, Cord{}, Let{};
    int Server{}, Receiver{}, PointServer{}, Hits{}, LastWinner{};
    int Difficulty=1, Surface=0;
    ShotPlan OpponentShot{};
    CourtCoverage Coverage[2];
    float ServeAim{},ServeSpeed{},ReturnShade{};
    std::optional<float> ServedFrom;
    Phase State=Phase::Ready;
    Stroke LastStroke{}, ServeChoice{}, SecondShot{};
    bool Local{}, Fault{}, LateReturn{}, RisingDrive{}, LastVolley{}, LastSmash{};
    bool AutoNear{},ClayFinal{};
    SolanaSun Afternoon;
    WalkBack ReturnWalk;
    bool Computer(int player) const { return player==0 ? AutoNear : !Local; }
    bool BetweenServes() const { return State==Phase::Point || State==Phase::Retry; }
    ReturnPlan Incoming;
    bool Playable() const
    {
        return Incoming.FirstBounceKnown ? Incoming.ProjectedIn : InCourt(TargetX,TargetZ,Receiver,service,side);
    }
    float LandingX{}, LandingZ{}, TargetX{}, TargetZ{}, LastSpeed{}, Clock{};
    float LastLead{};
    bool SecondPressed{};
    float SecondX{}, SecondZ{};
    static constexpr float Singles=LineReview::Singles,Baseline=LineReview::Baseline;
    static constexpr float ServiceLine=LineReview::ServiceLine,PrintRadius=LineReview::PrintRadius;
    BallMotion ball;
    CourtMotion Response;
    BallMotion::NetImpact NetTouch=BallMotion::NetImpact::Clear;
    ServeTiming Release;
    ShotJournal Journal;
    RallyPulse Pulse;
    bool loose{}, service{}, drop{};
    bool Closing[2]{};
    DepthKey Brakes[2];
    int side{}, bounces{};
    float depth{}, reaction{}, aim{}, age{};
    MatchRandom contactError{7727}, random{391}, faceAngle{9103};

    Rally()
    {
        Players[0]=Player::Select(0);
        Players[1]=Player::Select(1);
        ResetPoint();
    }
    float IdealRelease() const {return Players[Server].Delivery==0 ? .76f : Players[Server].Delivery==1 ? .64f : .71f;}
    float Toss() const
    {
        int delivery=Players[Server].Delivery;
        return Limit(Clock/ServePath::Duration(delivery),0,1);
    }
    bool BallVisible() const {return loose || State==Phase::Toss || State==Phase::InPlay || Players[Server].Routine.Active();}
    // Signed clearance from the edge of the contact patch to the line.
    // Inside distances are positive. Outside a corner, test the actual
    // circular footprint rather than extending both axes independently.
    static float LineMargin(float x,float z,int receiver,bool serve,int serverSide)
    {
        return LineReview::Mark(x,z,receiver,serve,serverSide).Margin;
    }
    static bool InCourt(float x,float z,int receiver,bool serve,int serverSide)
    {
        return LineMargin(x,z,receiver,serve,serverSide)>=0;
    }

    static Stroke ServeType(Stroke shot)
    {
        return shot == Stroke::Lob || shot == Stroke::Drop ? Stroke::Drive : shot;
    }
    static float Limit(float value, float low, float high)
    {
        return std::fmax(low, std::fmin(high, value));
    }

    void Change(Phase phase)
    {
        State = phase;
        Clock = 0;
    }

    int ServiceHalf() const
    {
        const int total=InPractice() ? CompletedFeeds : Score[0]+Score[1];
        return total%2==0 ? 1 : -1;
    }

    struct Position {float X,Z;};
    static Position ServiceMark(int player,int server,int half)
    {
        const float end=player==0 ? 1.f : -1.f;
        const bool serving=player==server;
        return {end*half*(serving ? 1.16f : 2.1f),-end*(serving ? 12.21f : 11.6f)};
    }

    void ResetPoint()
    {
        ReturnWalk={};
        ServedFrom.reset();
        Server=InPractice() ? int(Practice!=Exercise::Serve) : ServerForPoint();
        Approached[0]=Approached[1]=SecondServe=DoubleFault=Cord=Let=false;
        Closing[0]=Closing[1]=false;
        Incoming={};
        Pulse.Begin(*this);
        Coverage[0]=Coverage[1]={};
        Brakes[0]=Brakes[1]={};
        PointServer = Server;
        side=ServiceHalf();
        Hits = bounces = 0;
        Grade=Feedback::None;
        SetupLead=LastLead=0;
        LastVolley=LastSmash=false;
        LateReturn = RisingDrive = false;
        service = false;
        LandingX = LandingZ = 0;
        ServeChoice = Stroke::Drive;
        ReturnShade=0;
        Fault = false;

        for (int i = 0; i < 2; i++)
        {
            Player& p = Players[i];
            const auto mark=ServiceMark(i,Server,side);
            p.X=mark.X;
            p.Z=mark.Z;
            p.Motion = -1;
            p.SwingTime=-10;
            p.Shortfall=0;
            p.Effort=p.RestTime=p.Reaction=p.Pivot=p.ReturnLoad=p.ServeBias=0;
            p.WalkYaw=p.WalkHeading=p.Gather=0;
            p.Walking=p.ToServe=false;
            p.SplitClock=p.SplitAge=.5f;
            p.Steps={};
            p.Sole[0]=p.Sole[1]={};
            p.Trunk={};
            p.Arms[0]=p.Arms[1]={};
            p.Cloth={};
            p.Tissue={};
            p.Impact={};
            p.Routine={};
            p.Alert=float(i!=Server);
            p.Swing=Stroke::Drive;
            p.ServingStance = i == Server && !FromPartner();
            p.Feeding=false;
            if (FromPartner())
            {
                p.X=i ? .31f*p.Hand : 0.f;
                p.Z=i ? 10.81f : -StartDepth();
            }
            p.Run = 0;
            p.VelocityX = p.VelocityZ = p.HeldTime = 0;
            p.StrokeSide = 0;
            p.Preparation = 1;
            p.Stride = 0;
            p.Slice = p.Overhead = p.Volley = p.CrossedHip = false;
            p.HighPose=p.VolleyPose=0;
            p.HitHeight = 1.05f;
            p.HitWidth = .8f;
            p.Fatigue = 0;
            p.LastAim = 0;
            p.Repeats = 0;
        }

        if (!loose) PrepareBall();
        Release={};
        Journal.Cancel();
        Change(Phase::Ready);
    }

    void PlaceToss(float phase)
    {
        auto& p=Players[Server];
        const auto sample=ServePath::At(p.Delivery,phase,p.Scale());
        const int dir=Server==0 ? 1 : -1;
        ball={p.X+dir*p.Hand*sample.x,sample.y,p.Z+dir*sample.z,
              dir*p.Hand*sample.vx,sample.vy,dir*sample.vz};
    }

    void SettleServe()
    {
        auto& p=Players[Server];
        if (State!=Phase::Ready || FromPartner() || p.Routine.Active()) return;
        PrepareBall();
        p.Routine.Begin(p.Scale(),Surface);
        p.Run=p.VelocityX=0;
    }

    void PrepareBall()
    {
        loose = false;
        Response={};
        bounces = 0;
        PlaceToss(0);
    }

    void Point(int winner)
    {
        loose=true;
        if (InPractice())
        {
            LastWinner=Practice==Exercise::RallySix && Hits<6 ? 1 : winner;
            FinishBall(LastWinner==0,Fault);
            Change(CompletedFeeds>=Balls ? Phase::Finished : Phase::Point);
            return;
        }
        LastWinner=winner;
        Pulse.Finish(Hits,Fault);
        if (Hits==1 && winner==Server) ++Aces[winner];
        else if (!Fault) ++Winners[winner];
        if (Fault && !DoubleFault) ++Errors[1-winner];
        if (Server==winner) ++ServePointsWon[winner];
        if (RegularGame() && GamePoint(1-Server))
        {
            ++BreakOpportunities[1-Server];
            if (winner!=Server) ++Breaks[winner];
        }
        for (int i=0;i<2;i++)
        {
            if (!Approached[i]) continue;
            ++NetApproaches[i];
            if (winner==i) ++NetPoints[i];
        }
        Change(Award(winner) ? Phase::Finished : Phase::Point);
    }

    void Miss(bool let=false)
    {
        loose=true;
        Let=let;
        Fault=!let;
        if (!service) { Point(Receiver); return; }
        if (!let && !SecondServe) ++FirstAttempts[Server];
        if (!let && Practice==Exercise::Serve) { Point(Receiver); return; }
        if (let || !SecondServe || (InPractice() && Server==1))
        {
            if (!let) SecondServe=true;
            Change(Phase::Retry);
            return;
        }
        DoubleFault=true;
        ++Doubles[Server];
        Point(Receiver);
    }

    void CountServe()
    {
        if (SecondServe) ++SecondIn[Server];
        else { ++FirstAttempts[Server]; ++FirstIn[Server]; }
        FastestServe[Server]=std::max(FastestServe[Server],LastSpeed);
    }

    ShotPlan Choose(int i,Stroke shot,float steer,bool serve)
    {
        const bool cpu=Computer(i);
        auto plan=Controller(cpu).Choose({Players[i],Players[1-i],{shot,steer},Difficulty,
            Surface,side,serve,SecondServe,service && !serve,Incoming.Short,InPractice(),
            Incoming.X,Incoming.Y,Incoming.Z,ClayFinal},random);
        // Serve patterns are relative to the box. Rally targets and
        // human input already use the horizontal court coordinate.
        if (!i && cpu && serve) plan.Direction=-plan.Direction;
        return plan;
    }

    // Missing the ideal strike zone costs control before it costs the point.
    // The ball remains live only while the racket can physically reach it.
    static float Rushed(Player& player, bool jammed)
    {
        const float window=NetGame::TakeTime(player);
        float timing=Limit((window-player.HeldTime)/(window-.085f),0,1);
        float behind = Limit((.18f - player.HitDepth)/.65f, 0, 1);
        float stretch = Limit((player.HitWidth - 1.16f)/.36f, 0, 1);
        float loss = std::fmax(timing, std::fmax(behind, stretch));
        return jammed ? 1 : loss*loss*(3-2*loss);
    }

    void Hit(int i, float steer, Stroke stroke, bool serve)
    {
        int dir = i == 0 ? 1 : -1;
        Player& p = Players[i];
        bool returningServe = !serve && service;
        bool jammed = !serve && (ball.X-p.X)*dir*p.Hand*p.StrokeSide < -.12f;
        // Keep the prepared side when jammed. CrossedHip reaches across
        // the body and Rushed reduces the quality of the resulting block.
        p.ServingStance = false;
        p.Motion = serve ? 0 : p.StrokeSide > 0 ? 1 : 2;
        if (serve)
        {
            // The server can run several metres before a fault is called.
            // Remember the lateral position after the last adjustment to
            // the toss, before the follow-through and first recovery step.
            ServedFrom=p.X;
            p.Slice=false;
        }
        else if (p.HeldTime<=0 || stroke!=p.Swing) p.Slice=stroke==Stroke::Slice || stroke==Stroke::Drop;
        const bool airborne=!serve && !service && !bounces;
        LastSmash=p.Overhead=airborne && ball.Y>1.89f;
        LastVolley=p.Volley=airborne && !p.Overhead;
        p.HighPose=float(p.Overhead);
        p.VolleyPose=float(p.Volley);
        p.HitHeight = ball.Y;
        p.Shortfall=0;
        p.HitWidth = std::abs(ball.X - p.X);
        p.CrossedHip=!serve && (ball.X-p.X)*dir*p.Hand*p.StrokeSide<0;
        p.HitDepth = (ball.Z - p.Z) * dir;
        LastLead=serve ? ServePath::Duration(p.Delivery) : p.HeldTime;
        if (i==0 && !serve && InPractice()) SetupLead=LastLead;
        float loss = serve ? 0 : Rushed(p, jammed);
        if (returningServe) loss=std::max(loss,ServeReturn::Block(p));
        LateReturn = loss > .42f;
        RisingDrive = Incoming.Short && bounces == 1 && ball.Vy > 0 && ball.Y >= .68f &&
            stroke == Stroke::Drive && loss < .2f && p.Preparation >= .8f;
        p.MotionTime = 0;
        p.SwingTime = 0;
        p.FollowPace=1.f;
        p.Swing=stroke;
        p.StrokeSide = 0;
        p.HeldTime = 0;
        service = serve;
        Cord=false;
        if (serve) PlaceToss(1);

        const bool ai=Computer(i);
        float quality=ai ? .65f+Difficulty*.092f : Release.Quality;
        if (serve && SecondServe && ai) quality=std::max(.83f,quality);
        LastStroke = stroke;
        if (!serve)
        {
            bool same = std::abs(p.LastAim - steer) < .27f;
            p.Repeats = same ? p.Repeats + 1 : 0;
            p.LastAim = steer;
        }

        const Situation atContact{p,Players[1-i],{stroke,steer},Difficulty,Surface,side,
            serve,SecondServe,returningServe,Incoming.Short,InPractice()};
        const BallStrike impact{atContact,dir,ai,RisingDrive,quality,loss};
        const BallMotion incident=ball;
        const auto landing=impact.Launch(ball,random,contactError,faceAngle);
        Response.Strings.Strike(i,incident,ball,serve ? 1.f : p.Preparation,serve ? quality : 1.f-loss);
        p.Impact=ContactLoad::From(incident,ball,i,p.Hand);
        TargetX=landing.X;
        TargetZ=depth=landing.Depth;
        drop=stroke==Stroke::Drop;
        LastSpeed = (float)std::sqrt(ball.Vx*ball.Vx + ball.Vy*ball.Vy + ball.Vz*ball.Vz) * 3.6f;
        if (serve) ServeSpeed=LastSpeed;
        const auto contactType=serve ? (SecondServe?ContactType::SecondServe:ContactType::FirstServe) :
            p.Overhead ? ContactType::Smash :
            p.Volley ? (p.Motion==1 ? ContactType::ForehandVolley : ContactType::BackhandVolley) :
            p.Motion==1 ? ContactType::Forehand : ContactType::Backhand;
        Journal.Launch(i,stroke,contactType,LastSpeed,returningServe,LateReturn);
        if (!InPractice()) Pulse.Strike(p,i,Hits,age,LateReturn,RisingDrive);
        age = 0;
        bounces = 0;
        Receiver = 1 - i;
        Brakes[i]={};
        Closing[i]=ai && !InPractice() && NetPosition::Follow(p,serve,SecondServe,LateReturn,
            RisingDrive,depth,Surface,Points[0]+Points[1],Hits);
        if (ClayFinal && ai && !serve && !LateReturn && !Closing[i])
            Closing[i]=NetPosition::FollowDrive(p,Players[Receiver],dir,TargetX,depth);
        if (ai && !serve && !Closing[i] && !InPractice() && Difficulty>0)
            Coverage[i].Start(p,Surface,Difficulty,TargetX,depth,LateReturn);
        else if (ai) Coverage[i]={};
        PredictReturn();
        Hits++;
        Best = std::max(Best, Hits);
        reaction = .338f - Difficulty * .074f + (float)random.NextDouble() * .197f;
        if (Incoming.Short) reaction = std::fmin(reaction, .23f);
        if (serve)
        {
            reaction=.17f-.015f*Difficulty+.05f*(float)random.NextDouble();
            if (!InPractice()) reaction-=.0027f*(PlayingStyle::Of(Players[Receiver]).Return-91);
        }
        if ((i==0 || AutoNear) && !serve && p.Repeats>0)
            reaction -= std::fmin(.14f, p.Repeats * .042f);
        if ((i==0 || AutoNear) && !serve && std::abs(steer)<.25f)
            reaction *= .44f;
        if (Computer(Receiver))
        {
            const auto& reader=Players[Receiver];
            if (Incoming.RunBack) reaction=NetPosition::LobReaction(reader,Difficulty,reaction);
            else if (Incoming.TakeVolley) reaction=std::min(reaction,.177f-.024f*Difficulty-.0038f*(reader.Net-92));
            OpponentShot=Choose(Receiver,Stroke::Drive,0,false);
            Coverage[Receiver].Chosen=false;
            aim=OpponentShot.Direction;
        }
        Change(Phase::InPlay);
    }

    float ReturnDepth() const
    {
        return Incoming.StandAt(Players[Receiver],Receiver,depth,drop,service);
    }

    void PredictReturn()
    {
        Incoming=ReturnPlan::Trace(ball,Players[Receiver],{Receiver,Surface,side,depth,LastStroke,
            service,drop,InPractice(),AtNet(),Closing[Receiver]});
    }

    bool StretchedReturn(bool human,float width) const
    {
        return !human && !service && !Incoming.Short && std::abs(width)>.95f;
    }

    bool MissesWideBall(MatchRandom& stream) const
    {
        return stream.NextDouble()<.13-Difficulty*.041;
    }

    // A press commits the player to a side. The load can start early and
    // wait for the ball. A rushed swing gets a shorter, less powerful turn.
    void PrepareStroke(Player& p,const Interception& zone,Stroke requested,float dt)
    {
        const int dir=zone.Direction;
        const bool human=zone.Human;
        float seconds=Incoming.Time-age;
        if (p.HeldTime==0)
        {
            p.BlockGrip.Capture(p.Arms[1],p.Steps.Receive);
            p.FollowPace=1.f;
            p.Impact={};
            float lateral=Incoming.X-p.X-p.VelocityX*Limit(seconds,0,.14f);
            p.StrokeSide=lateral*dir*p.Hand>=0 ? 1 : -1;
            p.ReturnLoad=service && !InPractice() ? ServeReturn::Load(p,ServeSpeed,Incoming.X-p.X,seconds) : 0.f;
            p.Preparation=Limit(seconds/.44f,.18f,1)*(1.f-.48f*p.ReturnLoad);
        }
        p.PrepareGrip(requested);
        p.HeldTime+=dt;
        p.Motion=p.StrokeSide==1 ? 1 : 2;

        const float spacing=PlayerMovement::Spacing(p,p.StrokeSide);
        const float x=Incoming.X-dir*p.Hand*p.StrokeSide*spacing;
        const float run=human ? 1.14f : service ? .97f+Difficulty*.069f :
            Incoming.RunBack ? NetPosition::RetreatSpeed(p,Difficulty,age-reaction) : .72f+Difficulty*.14f;
        const float z=ReturnDepth();
        auto approach=[&](Player& runner)
        {
            float slow=Limit(runner.HeldTime/.48f,0,1);
            float footwork=1-(human?.63f:.39f)*slow*slow*(3-2*slow);
            float energy=Limit(1-Hits*.022f-runner.Fatigue*.27f,.49f,1);
            PlayerMovement::Move(runner,x-runner.X,z-runner.Z,dt,run*footwork*energy,human);
        };
        approach(p);
        Interception::Contact target{seconds,(Incoming.X-p.X)*dir*p.Hand,Incoming.Y,.46f,
            !service && bounces==0 && Incoming.Y>1.89f && std::abs(Incoming.Z)<std::abs(depth)};
        bool found=zone.Find(p,ball,bounces,dt,target,approach);
        if (found) seconds=target.Time;
        // The seeded opponent sometimes cannot cover the last quarter
        // metre. Anticipate the same decision on a copy of the stream.
        // This changes the reach pose only. The ruling and random draw
        // still happen at interception, once, at the original time.
        float gap=0;
        if (found && seconds<.195f && StretchedReturn(human,target.Width))
        {
            auto preview=random;
            if (MissesWideBall(preview)) gap=.287f*Ease(.195f,.041f,seconds);
        }
        p.Shortfall+=std::clamp(gap-p.Shortfall,-2.9f*dt,3.4f*dt);
        // The first swept interception replaces an early estimate.
        // Ease the correction while loading, using signed width so a
        // ball passing the hip cannot teleport to the other side.
        const float smooth=p.HeldTime>dt ? Ease(.083f,.228f,found ? seconds : StrokeTiming::Hold) : 0.f;
        const float blend=1-smooth*(1-std::min(1.f,dt/.042f));
        const float from=p.HitWidth*(p.CrossedHip?-1.f:1.f);
        const float across=from+(target.Width*p.StrokeSide-from)*blend;
        p.HitWidth=std::abs(across);
        p.CrossedHip=across<0;
        p.HitHeight+=(target.Height-p.HitHeight)*blend;
        p.HitDepth+=(target.Depth-p.HitDepth)*blend;
        p.Overhead=found && target.High;
        p.Volley=found && target.Volley;
        const float step=dt/std::max(dt,std::min(.126f,seconds));
        p.HighPose+=std::clamp(float(p.Overhead)-p.HighPose,-step,step);
        p.VolleyPose+=std::clamp(float(p.Volley)-p.VolleyPose,-step,step);
        StrokeTiming::Aim(p,seconds,found,dt);
    }

    static void CancelStroke(Player& p, float dt)
    {
        if (p.StrokeSide == 0) return;
        p.HeldTime = 0;
        p.MotionTime -= dt / .312f;
        p.SwingTime-=dt;
        if (p.MotionTime > -1) return;
        p.Motion = -1;
        p.HighPose=p.VolleyPose=0;
        p.Volley=p.Overhead=false;
        p.StrokeSide = 0;
    }

    void AdvanceBall(float dt)
    {
        age += dt;
        float px, pz;
        const auto travel=ball;
        const auto start=Response.Rotation;
        Response.Tick(travel,dt);
        float oldX = ball.X, oldY = ball.Y, oldZ = ball.Z;
        float instant=0;
        BallMotion incident;
        if (ball.Advance(dt,Surface,px,pz,&incident,&instant))
        {
            Response.Rebound(incident,ball,start,instant,dt);
            bounces++;
            if (!loose && bounces == 1)
            {
                LandingX = px;
                LandingZ = pz;
                Response.Landing.Judged=true;
                Response.Landing.Court=LineReview::Bounds(Receiver,service,side);
                const auto edge=Response.Landing.Print.Judge(px,pz,Receiver,service,side);
                Response.Landing.Margin=edge.Margin;
                Response.Landing.EdgeX=edge.X;
                Response.Landing.EdgeZ=edge.Z;
                if (service && Cord && edge.Margin>=0) Journal.Cancel();
                else Journal.Record(px,pz,edge.Margin<0?Placement::Out:Placement::In);
                if (Response.Landing.Margin<0) Miss();
                else if (service && Cord) Miss(true);
                else
                {
                    if (service) CountServe();
                    if (ResultOnBounce(Receiver,Hits))
                        Point(Judge(px,pz,LastStroke,LastVolley,LastSmash,RisingDrive,LateReturn) ? 0 : 1);
                }
            }
            else if (!loose) Point(1-Receiver);
        }
        const auto net=ball.CrossNet(oldX,oldY,oldZ);
        NetTouch=net;
        if (net!=BallMotion::NetImpact::Clear)
        {
            const float f=net==BallMotion::NetImpact::Tape ? oldZ/(oldZ-ball.Z) : 0.f;
            Response.Net.Hit(travel,net==BallMotion::NetImpact::Tape ? oldX+(ball.X-oldX)*f : ball.X,
                             net==BallMotion::NetImpact::Tape ? ball.Y : (oldY+ball.Y)*.5f,net);
        }
        if (net==BallMotion::NetImpact::Tape && !loose && !bounces)
        {
            Cord=true;
            if (!service)
            {
                age=0;
                PredictReturn();
            }
        }
        if ((ball.HitFence() || ball.Rolling || net==BallMotion::NetImpact::Stopped) && !loose)
        {
            if (!bounces)
            {
                const bool blocked=net==BallMotion::NetImpact::Stopped;
                Journal.Record(ball.X,blocked?0.f:ball.Z,blocked?Placement::Net:Placement::Fence);
                Miss();
            }
            else Point(1-Receiver);
        }
    }

    void MoveKeys(Player& p, int dir, float x, float z, float dt, bool receiving)
    {
        float speed = PlayerMovement::RunSpeed(p, 1.14f) / std::max(1.f, std::sqrt(x*x + z*z));
        float vx = x*speed, vz = z*speed;
        if (receiving && age < Incoming.Time && (bounces || Playable()))
        {
            float gap = Incoming.X - p.X;
            int sideOfBody = Sign(gap)*dir*p.Hand;
            vx = PlayerMovement::ApproachSpeed(vx, gap, PlayerMovement::Spacing(p,sideOfBody));
            vz=Brakes[dir<0].Apply(vz,ReturnDepth()-p.Z);
        }
        else if (dir>0 && Practice==Exercise::Rise && (State==Phase::Ready || State==Phase::Toss))
        {
            // A player may start the instructed approach before the
            // partner sends the feed. Leave the last stride for its flight.
            vz=Brakes[0].Apply(vz,Plan(Difficulty).Z-2.98f-p.Z);
        }
        else Brakes[dir<0]={};
        PlayerMovement::Stride(p, vx, vz, dt, false);
    }

    // Each player's left/right keys refer to screen space at either end of the court.
    static constexpr float PlantTime = ServePath::Release;
    void PositionServer(float axis, float dt, float strength)
    {
        Player& p = Players[Server];
        int half = (Server == 0 ? 1 : -1) * side;
        float previous = p.X;
        float next = previous + Limit(axis, -1, 1) * 2.8f * dt * strength;
        p.X = half * Limit(half * next, .38f, Singles - .38f);
        float step = std::abs(p.X - previous);
        p.VelocityX=(p.X-previous)/dt;
        p.Stride=std::fmod(p.Stride+step/p.StrideLength(step/dt),1.f);
        p.Run = std::fmin(1.f, step/(dt*2.8f));
        if (!loose) ball.X = p.X;
    }

    void Recover(float dt)
    {
        const bool retry=State==Phase::Retry;
        for (int i=0;i<2;++i)
        {
            auto& p=Players[i];
            p.RestTime=Clock;
            const float response=State==Phase::Finished ? 1.f :
                Fault ? .18f+.42f*Pulse.Response : Hits==1 ? .46f+.48f*Pulse.Stakes :
                .462f+std::max(.538f*Pulse.Response,.364f*Ease(2,8,float(Hits)));
            const float disappointed=Fault ? .77f+.217f*Pulse.Response :
                .27f+.41f*Ease(2,7,float(Hits))+.294f*Pulse.Response;
            p.Reaction=retry || InPractice() ? 0.f : i==LastWinner ? response : -disappointed;
            // Carry momentum through the call. The server keeps the chosen
            // baseline position across first and second serves.
            if (ReturnWalk.Enabled && Clock>.57f)
            {
                Position mark=ServiceMark(i,ServerForPoint(),ServiceHalf());
                if (retry && i==Server && ServedFrom) mark.X=*ServedFrom;
                ReturnWalk.Advance(p,i,mark.X-p.X,mark.Z-p.Z,Clock,dt);
                continue;
            }
            const bool walk=!retry && !InPractice() && Clock>.57f && Clock<1.87f;
            if (walk)
            {
                // Start walking to the next box as soon as the score is
                // known. Do not bring both players to rest on the centre
                // mark before cutting to the opposite side of the line.
                const Position goal=State==Phase::Point ? ServiceMark(i,ServerForPoint(),ServiceHalf()) :
                    Position{0.f,i==0 ? -11.72f : 11.72f};
                const float speed=.193f*Ease(.57f,.78f,Clock)*(1-Ease(1.43f,1.87f,Clock));
                PlayerMovement::Move(p,goal.X-p.X,goal.Z-p.Z,dt,speed);
            }
            else
                PlayerMovement::Stride(p,0,0,dt,false);
        }
    }

    void ReadOpponent(int index,float dt)
    {
        const bool serving=State==Phase::Ready || State==Phase::Toss;
        const bool rally=State==Phase::InPlay;
        const Player& other=Players[1-index];
        float lead=1.f;
        if (State==Phase::Toss && index!=Server)
            lead=(FromPartner()?FeedTime:ServePath::Duration(other.Delivery))-Clock;
        else if (rally && Receiver!=index)
            lead=other.StrokeSide ? -other.SwingTime : Incoming.Time-age;
        const bool chase=rally && Receiver==index && Incoming.RunBack;
        Player& p=Players[index];
        ReadyStep::Advance(p,rally || (serving && index!=Server),lead,chase,Incoming.X-p.X,dt);
        const float end=index ? -1.f : 1.f;
        const bool follow=p.Motion>0 && !p.StrokeSide && p.SwingTime>=0;
        p.Steps.Advance(p.VelocityX*end*p.Hand,p.VelocityZ*end,p.StrokeSide,follow,Surface,dt);
        p.Steps.Chase(p.VelocityX*end*p.Hand,(Incoming.X-p.X)*end*p.Hand,Incoming.Time-age,
                      rally && Receiver==index && !follow && !Incoming.RunBack,dt);
    }

    void Step(float dt, float horizontal, float forward, bool pressing, Stroke shot)
    {
        NetTouch=BallMotion::NetImpact::Clear;
        if (dt <= 0)
            return;
        Clock += dt;
        if (State==Phase::InPlay && !InPractice()) Pulse.Advance(Players,dt);
        if (loose) AdvanceBall(dt);
        for (int i = 0; i < 2; i++)
        {
            Player& p = Players[i];
            ReadOpponent(i,dt);
            if (p.StrokeSide != 0)
            {
                if (State != Phase::InPlay) CancelStroke(p, dt);
                continue;
            }
            if (p.Motion >= 0)
            {
                p.SwingTime+=dt;
                // A fast counter can arrive during a long follow-through.
                // Clear the racket as soon as the opponent starts the reply.
                const bool counter=State==Phase::InPlay && Receiver==i && p.MotionTime>.48f;
                const float hurry=p.Motion>0 && State==Phase::InPlay && Receiver!=i ?
                    1-Ease(.52f,.76f,Incoming.Time) : 0.f;
                const float clear=1+.82f*hurry*Ease(.21f,.46f,p.MotionTime);
                p.MotionTime+=dt*(counter ? 2.6f : clear)/p.FollowTime();
                if (p.MotionTime > 1)
                {
                    p.Motion = -1;
                    p.HighPose=p.VolleyPose=0;
                    p.Volley=p.Overhead=false;
                }
            }
        }

        if (State==Phase::Finished || BetweenServes()) Recover(dt);
        if (State==Phase::Finished) return;
        if (BetweenServes())
        {
            const bool walking=ReturnWalk.Enabled;
            const bool retry=State==Phase::Retry;
            if (walking)
            {
                if (!ReturnWalk.AtLine(Players,ServerForPoint(),Clock,dt)) return;
            }
            else if (Clock<=(retry ? 1.37f : InPractice() ? 1.29f : 2.1f)) return;

            const bool second=SecondServe;
            const float start=ServedFrom.value_or(Players[Server].X);
            ResetPoint();
            if (retry)
            {
                SecondServe=second;
                Players[Server].X=start;
            }
            // Show the new ball in the server's hand after they have
            // walked into position, including a let or second serve.
            if (walking) PrepareBall();
            return;
        }

        if (FromPartner() && (State==Phase::Ready || State==Phase::Toss))
        {
            MoveKeys(Players[0],1,horizontal,forward,dt,false);
            if (State==Phase::Ready)
            {
                if (Clock<.776f) return;
                // The old ball may have kept bouncing behind the baseline
                // between points. The partner now takes a fresh ball.
                loose=false;
                bounces=0;
                Response={};
                Change(Phase::Toss);
            }
            Player& partner=Players[1];
            partner.Feeding=true;
            if (PracticeFeed::Toss(partner,ball,Clock))
            {
                partner.Feeding=false;
                PracticeFeed::Send(*this,ball,Difficulty);
                LastStroke=Stroke::Drive;
                LastSpeed=3.6f*std::sqrt(ball.Vx*ball.Vx+ball.Vy*ball.Vy+ball.Vz*ball.Vz);
                Receiver=0;
                Hits=1;
                age=0;
                depth=TargetZ=Plan(Difficulty).Z;
                TargetX=Plan(Difficulty).X;
                drop=false;
                PredictReturn();
                Change(Phase::InPlay);
            }
            return;
        }

        if (State == Phase::Ready)
        {
            auto& server=Players[Server];
            const bool autoServe=Computer(Server);
            if (autoServe && !InPractice() && (!loose || AutoNear) && Clock<=dt) SettleServe();
            if (server.Routine.Active())
            {
                server.Routine.Advance(ball,Response,dt,server.Scale(),Surface);
                if (server.Routine.Active()) return;
            }
            if (!autoServe) PositionServer(Server==0 ? horizontal : SecondX,dt,1);
            if (autoServe ? Clock>.85f : Server ? SecondPressed : pressing)
            {
                ShotPlan selected=Choose(Server,Server ? SecondShot : shot,Server ? SecondX : horizontal,true);
                ServeChoice=ServeType(selected.Shot);
                ServeAim=selected.Direction;
                if (Computer(1-Server) && !InPractice())
                    ReturnShade=ServeReturn::Shade(Journal,SecondServe,Difficulty,Server);
                PrepareBall();
                Change(Phase::Toss);
            }
            return;
        }

        if (State == Phase::Toss)
        {
            Player& p = Players[Server];
            float u = Toss();
            const bool autoServe=Computer(Server);
            if (!autoServe)
                PositionServer(Server == 0 ? horizontal : SecondX, dt, std::fmax(0.f, 1-u/PlantTime));
            if (Computer(1-Server))
            {
                // Shade toward the wide angle opened by the server's stance.
                const float end=Server ? -1.f : 1.f;
                Player& receiver=Players[1-Server];
                const float readyX=InPractice() ? -side*(2.385f+.105f*std::abs(p.X)) :
                    ServeReturn::ReadyX(p.X,side,ReturnShade);
                const auto& skill=PlayingStyle::Of(receiver);
                const float step=!InPractice() && SecondServe ? .704f*Ease(84,97,float(skill.Return)) : 0.f;
                PlayerMovement::Move(receiver,end*readyX-receiver.X,end*(11.54f-step)-receiver.Z,dt,.62f);
            }
            p.Motion = 0;
            p.MotionTime = u - 1;
            p.SwingTime=-std::ceil((ServePath::Duration(p.Delivery)-Clock)/dt-.0001f)*dt;
            PlaceToss(u);
            bool held = Server == 1 ? SecondPressed : pressing;
            // J and I can arrive on different ticks in either order. Once
            // selected, keep the mixed serve even if one key comes up first.
            const bool canMix=ServeChoice==Stroke::Topspin || (Server==0 && ServeChoice==Stroke::Slice);
            if (!autoServe && !Release.Locked() && held && canMix &&
                (Server == 0 ? shot : SecondShot) == Stroke::KickSlice)
                ServeChoice = Stroke::KickSlice;
            p.Swing=ServeChoice;
            if (!autoServe)
            {
                Release.Register(u,IdealRelease(),ServePath::Duration(p.Delivery),held);
                p.ServeBias=Release.FaceBias(u,IdealRelease());
            }

            if (u >= 1)
                Hit(Server,autoServe ? ServeAim : Server ? SecondX : horizontal,ServeChoice,true);
            return;
        }

        AdvanceBall(dt);
        if (State != Phase::InPlay) return;

        // Hit ends this tick. Move the recovering player first so that
        // neither end loses a stride sample when the other player hits.
        for (int i : {1-Receiver,Receiver})
        {
            Player& p = Players[i];
            int dir = i == 0 ? 1 : -1;
            const bool human=!Computer(i);
            auto& cover=Coverage[i];
            bool held = i == 0 ? pressing : SecondPressed;
            if (std::abs(p.Z)<5.5f) Approached[i]=true;
            bool assist = Receiver == i && (human ? held : age >= reaction);
            if (!human && !PartnerPlays(Hits)) assist=false;
            if (!Playable() && bounces == 0 && std::abs(p.Z) > std::abs(depth) - .5f)
                assist = false;
            const Interception zone{dir,Surface,Difficulty,human,service,service || (Incoming.Short && (!human || Practice==Exercise::Rise))};
            if (assist)
            {
                // Better opponents use the free-running window before committing.
                if (!human && Incoming.RunBack && Incoming.Time-age>.415f && p.StrokeSide==0)
                {
                    PlayerMovement::Move(p,Incoming.X-p.X,ReturnDepth()-p.Z,dt,NetPosition::RetreatSpeed(p,Difficulty,age-reaction));
                    continue;
                }
                if (!human && Incoming.Short && Incoming.Time-age > .68f && p.StrokeSide == 0)
                {
                    PlayerMovement::Move(p, Incoming.X-p.X, Incoming.AttackZ-p.Z, dt, .99f + .05f*Difficulty);
                    continue;
                }
                if (!human && !Incoming.Short && !service && Incoming.Time-age > .64f - .045f * Difficulty &&
                    std::abs(Incoming.X-p.X) > 1.6f && p.StrokeSide == 0)
                {
                    // Run toward the hitting side. Leave part of the swing
                    // space now so the last clay slide can commit the rest.
                    float gap=Incoming.X-p.X;
                    if (ClayFinal)
                    {
                        const int wing=Sign(gap)*dir*p.Hand;
                        gap-=Sign(gap)*.6f*PlayerMovement::Spacing(p,wing);
                    }
                    PlayerMovement::Move(p, gap, ReturnDepth()-p.Z, dt, .79f + .115f * Difficulty);
                    continue;
                }
                Stroke requested=human ? (i==0 ? shot : SecondShot) : OpponentShot.Shot;
                PrepareStroke(p,zone,requested,dt);
                if (!human && !service && !InPractice())
                {
                    cover.Commit(OpponentShot,p,Players[1-i],Difficulty);
                    aim=OpponentShot.Direction;
                }
            }
            else
            {
                CancelStroke(p, dt);
                // Hold the return position during the split step. Recovering to
                // the centre here used to take the receiver away from the serve.
                if (!human && Receiver == i && service)
                {
                    PlayerMovement::Move(p, 0, 0, dt, 0);
                    continue;
                }
                if (!human && Receiver!=i && Closing[i])
                    PlayerMovement::Move(p,NetPosition::CoverX(TargetX,TargetZ)-p.X,dir*-3.62f-p.Z,dt,
                        .93f+.034f*Difficulty);
                else if (!human && Receiver==i && (Incoming.TakeVolley || Incoming.RunBack))
                    PlayerMovement::Move(p,0,Incoming.RunBack ? 0 : ReturnDepth()-p.Z,dt,.65f);
                else if (!human && cover.Pace>0)
                    cover.Recover(p,dt,Receiver==i);
                else if (!human || held)
                    PlayerMovement::Move(p, -p.X, -dir * ReceivingPosition::Home(p,Surface) - p.Z, dt, p.Footwork == 2 ? .59f : .47f);
                else
                    MoveKeys(p, dir, i == 0 ? horizontal : SecondX, i == 0 ? forward : SecondZ, dt, Receiver == i);
                continue;
            }
            if (!zone.Reach(p,ball,bounces)) continue;
            if (StretchedReturn(human,ball.X-p.X) && MissesWideBall(random))
            {
                // The racket has already accelerated. Complete the empty
                // swing instead of playing the stroke backwards to ready.
                p.StrokeSide=0;
                p.HeldTime=p.SwingTime=p.MotionTime=0;
                reaction = 100;
                continue;
            }

            const auto selected=human ? Choose(i,i==0?shot:SecondShot,i==0?horizontal:SecondX,false) : OpponentShot;
            Hit(i,selected.Direction,selected.Shot,false);
            break;
        }
    }
};

}
