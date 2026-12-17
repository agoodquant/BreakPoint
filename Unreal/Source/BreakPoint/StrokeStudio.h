#pragma once
#include "Review.h"
#include "RacketTrack.h"

namespace Harbour
{
// A repeatable ball feed for practising observation. Every step is built
// with the live rig, collision model, court and player-specific impulse.
// A separate timeline lets a player inspect a stroke without advancing
// the match, drawing random numbers from it or writing a tournament save.
class StrokeStudio : public RacketTrack
{
public:
    struct Exercise
    {
        const char* Name;
        Stroke Kind;
        int Wing; // 0 service, 1 forehand, 2 backhand, 3/4 volley, 5 overhead
        float Width,Height,Depth;
    };
    static constexpr Exercise Shots[]={
        {"Flat forehand",Stroke::Drive,1,.926f,1.015f,.464f},
        {"Topspin forehand",Stroke::Topspin,1,.95f,1.095f,.488f},
        {"Backhand drive",Stroke::Drive,2,.821f,1.02f,.449f},
        {"Backhand slice",Stroke::Slice,2,.929f,.649f,.413f},
        {"Drop shot",Stroke::Drop,2,.785f,.817f,.476f},
        {"Topspin lob",Stroke::Lob,1,.841f,.838f,.461f},
        {"Forehand volley",Stroke::Drive,3,.772f,1.336f,.54f},
        {"Backhand volley",Stroke::Slice,4,.757f,1.197f,.556f},
        {"Flat serve",Stroke::Drive,0,.17f,ServePath::HitHeight,.255f},
        {"Kick serve",Stroke::Topspin,0,.17f,ServePath::HitHeight,.255f},
        {"Slice serve",Stroke::Slice,0,.17f,ServePath::HitHeight,.255f},
        {"Kick and slice",Stroke::KickSlice,0,.17f,ServePath::HitHeight,.255f},
        {"Overhead",Stroke::Drive,5,.42f,2.49f,.415f}
    };
    static constexpr int Count=int(sizeof(Shots)/sizeof(Shots[0]));

    int Index=0,Camera=0,SpeedIndex=1;
    int Impact=0,Bounce=-1;
    float Clock=0,Speed=0,Rotation=0;
    bool Paused=false,Trace=false,Hidden=false;
    ReplayLens Lens;
    bool Active() const {return !Frames.empty();}
    void Close() {Frames.clear();Measures.clear();Hidden=false;}
    const Exercise& Shot() const {return Shots[Index];}
    float Wing() const
    {
        const auto& p=Frames.front().Players[0];
        return p.Hand*(p.Motion==2 ? -1.f : 1.f);
    }

    float Direction() const
    {
        constexpr float views[]={-.54f,1.457f,2.925f,.10f};
        return Wing()*views[Camera];
    }

    // Both feeds face the same end. Translate the completed players and
    // trajectories together on a cut, keeping the foot anchors fixed as
    // the viewer orbits. The two timelines never share a ball response.
    Vec Lane(int slot) const
    {
        const float side=slot==0 ? -1.f : 1.f;
        const float gap=Shot().Wing==0 || Shot().Wing==5 ? 1.79f : 1.555f;
        const float angle=Direction();
        return Vec{-std::cos(angle),0,std::sin(angle)}*(side*gap);
    }

    // Move one solved feed into its viewing lane. The foot anchors use
    // normalized rig coordinates, while ball and court marks use metres.
    static void Translate(Moment& scene,Vec offset)
    {
        auto& p=scene.Players[0];
        const Vec before=FootPlant::Origin(p);
        p.X+=offset.x;
        p.Z+=offset.z;
        const Vec shift=FootPlant::Origin(p)-before;
        for (Vec& foot:p.Sole)
            if (foot.y>.001f) foot=foot+shift;
        scene.Ball.X+=offset.x;
        scene.Ball.Z+=offset.z;
        auto& effect=scene.Response;
        effect.Landing.X+=offset.x;
        effect.Landing.Z+=offset.z;
        effect.Net.Side+=offset.x;
        for (auto& shoe:effect.Shoes)
        {
            shoe.X+=offset.x;
            shoe.Z+=offset.z;
        }
    }

    float Rate() const
    {
        constexpr float rates[]={.125f,.25f,.5f,1.f};
        return rates[SpeedIndex];
    }
    int End() const {return std::max(0,int(Frames.size())-1);}
    float Position() const {return std::clamp(Clock,0.f,float(End()));}
    float Seconds() const {return (Position()-Impact)*Step;}
    float Mark() const {return Impact/float(std::max(1,End()));}
    float Fraction() const {return Position()/float(std::max(1,End()));}
    int Identity() const {return Frames.front().Players[0].Identity;}
    Moment Picture() const
    {
        const float cursor=Position();
        const int a=int(cursor);
        if (cursor==a || a>=End()) return Frames[a];
        return Moment::Blend(Frames[a],Frames[a+1],cursor-a);
    }

    bool Measured() const {return Active() && Measures.size()==Frames.size();}
    PlayerFocus Performance() const
    {
        if (!Measured()) return {};
        const float cursor=Position();
        const int i=int(cursor);
        return PlayerFocus::Blend(Measure(i).Look,Measure(i+1).Look,cursor-i);
    }
    // The feed starts on the hitter's side of the net. Find the incoming
    // vertical velocity that yields the desired contact height. Translation
    // in the court plane preserves the entire solved trajectory.
    static BallMotion Feed(const Player& p,int count,int surface)
    {
        const bool air=p.Volley || p.Overhead;
        BallMotion feed;
        feed.Y=p.Overhead ? 4.21f : p.Volley ? 1.72f : 1.385f;
        feed.Vx=.938f*p.Hand;
        feed.Vz=p.Overhead ? -9.8f : -16.98f;
        feed.Wx=-(p.Overhead?210.f:1580.f)*BallMotion::Rpm;
        float lo=air ? -10.f : 0.f,hi=air ? 8.f : 8.61f;
        BallMotion arrival;
        for (int i=0;i<15;++i)
        {
            const float value=.5f*(lo+hi);
            feed.Vy=air ? value : -value;
            arrival=feed;
            for (int k=0;k<count;++k)
            {
                float x,z;
                arrival.Advance(Step,surface,x,z);
            }
            if (arrival.Y<p.HitHeight) lo=value;
            else hi=value;
        }
        feed.X=p.X+p.Hand*(p.Motion==2?-1:1)*p.HitWidth-arrival.X;
        feed.Z=p.Z+p.HitDepth-arrival.Z;
        return feed;
    }

    static int Wrap(int at) {return (at%Count+Count)%Count;}
    static int Alternative(int at)
    {
        // Flat/spin, drive/slice, touch/cut, lob/spin, two volley
        // wings, two pairs of serves, then a smash and a first serve.
        constexpr int pairs[]={1,0,3,2,3,1,7,6,9,8,11,10,8};
        static_assert(sizeof(pairs)/sizeof(pairs[0])==Count);
        return pairs[Wrap(at)];
    }

    static float Configure(const Exercise& shot,Player& p)
    {
        const bool serve=shot.Wing==0;
        p.Swing=shot.Kind;
        p.Motion=serve?0:shot.Wing==4 || shot.Wing==2 ? 2 : 1;
        p.Slice=!serve && (p.Swing==Stroke::Slice || p.Swing==Stroke::Drop);
        p.Overhead=shot.Wing==5;
        p.Volley=shot.Wing==3 || shot.Wing==4;
        p.HighPose=float(p.Overhead);
        p.VolleyPose=float(p.Volley);
        p.Z=serve ? -12.33f : p.Volley ? -3.41f : p.Overhead ? -4.76f : -11.18f;
        p.HitWidth=shot.Width+(p.SingleDrive()?.103f:0.f);
        p.HitDepth=shot.Depth+(p.SingleDrive()?.139f:0.f);
        p.HitHeight=shot.Height;
        return serve ? ServePath::Duration(p.Delivery) : p.Volley ? .319f : .56f;
    }

    void Prepare(int id,int other,int surface,int choice,const Rig* skeleton,int companion=-1)
    {
        Index=Wrap(choice);
        const auto& shot=Shot();
        Rally stage;
        stage.State=Phase::InPlay;
        stage.Surface=surface;
        stage.Server=0;
        stage.Players[0]=Player::Select(id);
        stage.Players[1]=Player::Select(other);
        stage.Players[1].Z=12.4f;
        auto& p=stage.Players[0];
        const bool serve=shot.Wing==0;
        const float lead=Configure(shot,p);
        // Keep the original duration of each action. A shorter service
        // motion waits at address while a longer one begins the toss.
        float before=lead,after=p.FollowTime();
        if (companion>=0)
        {
            Player alternate=companion==Index ? stage.Players[1] : p;
            before=std::max(before,Configure(Shots[Wrap(companion)],alternate));
            after=std::max(after,alternate.FollowTime());
            // Compare an overhead with a serve at the same baseline.
            if (p.Overhead && alternate.Motion==0) p.Z=alternate.Z;
        }
        Impact=int(std::ceil(Hz*before));
        Bounce=-1;
        const int last=Impact+int(std::ceil(Hz*after));
        Frames.clear();
        Frames.reserve(last+1);
        Measures.clear();
        if (skeleton) Measures.reserve(last+1);
        PlayerFocus eyes;
        if (!serve) stage.ball=Feed(p,Impact,surface);
        for (int i=0;i<=last;++i)
        {
            const float seconds=(i-Impact)*Step;
            p.SwingTime=seconds;
            p.MotionTime=std::clamp(seconds/(seconds<0?lead:p.FollowTime()),-1.f,1.f);
            p.ServingStance=serve && seconds<0;
            if (serve && i<=Impact)
            {
                const auto ball=ServePath::At(p.Delivery,p.MotionTime+1,p.Scale());
                stage.ball={p.X+p.Hand*ball.x,ball.y,p.Z+ball.z,p.Hand*ball.vx,ball.vy,ball.vz};
            }
            else if (i>0)
            {
                float x,z,instant;
                BallMotion incoming;
                const auto start=stage.Response.Rotation;
                stage.Response.Tick(stage.ball,Step);
                if (stage.ball.Advance(Step,surface,x,z,&incoming,&instant))
                {
                    stage.Response.Rebound(incoming,stage.ball,start,instant,Step);
                    if (i<Impact) Bounce=i;
                }
            }
            if (i==Impact)
            {
                p.HitHeight=stage.ball.Y;
                Strike(stage,p,serve);
            }
            if (skeleton)
            {
                Pose solved;
                BodyPose::Record(*skeleton,p,solved);
                const auto& ball=stage.ball;
                eyes.Track(p,solved,{ball.X,ball.Y,ball.Z},true,false,false,i*Step,Step);
                Measures.push_back(Measurement::From(p,solved));
                Measures.back().Look=eyes;
            }
            stage.Hits=(serve?0:2)+int(i>=Impact);
            Frames.emplace_back(stage);
        }
        Paused=false;
        Clock=0;
    }

    void Angle()
    {
        Camera=(Camera+1)%4;
        Lens={};
    }
    void Scrub(float fraction) {Paused=true;Clock=std::clamp(fraction,0.f,1.f)*End();}
    void Contact() {Paused=true;Clock=float(Impact);}
    void StepBy(int ticks) {Paused=true;Clock=std::clamp(std::round(Position())+ticks,0.f,float(End()));}
    bool Advance(float dt)
    {
        if (Paused) return false;
        Clock+=std::clamp(dt,0.f,.124f)*Hz*Rate();
        if (Clock>=End()+Hz*Rate()*.346f) {Clock=0; return true;}
        return false;
    }

private:
    std::vector<Moment> Frames;
    void Strike(Rally& g,const Player& p,bool serve)
    {
        const Situation play{p,g.Players[1],{p.Swing,.27f},2,g.Surface,1,serve,false,false,false,false};
        MatchRandom tactics(27),scatter(19),angle(9);
        const BallStrike impact{play,1,false,false,1.f,0.f};
        auto& ball=g.ball;
        impact.Launch(ball,tactics,scatter,angle);
        Speed=3.6f*BallMotion::Length(ball.Vx,ball.Vy,ball.Vz);
        Rotation=BallMotion::Length(ball.Wx,ball.Wy,ball.Wz)/BallMotion::Rpm;
        if (serve) g.ServeSpeed=Speed;
    }
};
}
