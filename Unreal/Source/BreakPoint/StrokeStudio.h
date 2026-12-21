#pragma once
#include "Review.h"
#include "RacketTrack.h"
#include "StudioRun.h"
#include "ImpactClock.h"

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
        Route Path=Route::Set;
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
        {"Overhead",Stroke::Drive,5,.42f,2.49f,.415f},
        {"Running forehand",Stroke::Topspin,1,1.117f,.841f,.44f,Route::Wide},
        {"Wide backhand",Stroke::Drive,2,.974f,.793f,.393f,Route::Wide},
        {"Low volley",Stroke::Drive,3,.807f,.541f,.557f,Route::Close},
        {"Serve return",Stroke::Drive,1,.983f,.874f,.462f,Route::Receive}
    };
    static constexpr int Count=int(sizeof(Shots)/sizeof(Shots[0]));

    int Index=0,Camera=0,SpeedIndex=1;
    int Impact=0,Bounce=-1,Subject=0;
    float Clock=0,Speed=0,Rotation=0;
    bool Paused=false,Trace=false,Hidden=false;
    bool PlayerCam=false;
    unsigned Edition=0;
    ImpactClock Director;
    ReplayLens Lens;
    bool Active() const {return !Frames.empty();}
    void Close() {Frames.clear();Measures.clear();Hidden=PlayerCam=false;Recorded={};Director={};Subject=0;}
    const Exercise& Shot() const {return Recorded.Name ? Recorded : Shots[Index];}
    float Wing() const
    {
        const auto& p=Frames[Recorded.Name ? Impact : 0].Players[Subject];
        return p.Hand*(p.Motion==2 ? -1.f : 1.f);
    }

    static constexpr float Views[]={-.54f,1.457f,2.925f,.10f};
    float Direction() const {return Wing()*Views[Camera];}

    // Work out one camera and two fixed court offsets per view. With
    // opposite hands the runners may start almost three metres closer
    // than at contact. Moving the lanes every tick would slide the shoes.
    void Align(const StrokeStudio& companion)
    {
        const float normal=Shot().Wing==0 || Shot().Wing==5 ? 3.58f : 3.11f;
        const size_t count=std::min(Frames.size(),companion.Frames.size());
        for (int c=0;c<4;++c)
        {
            const float angle=Wing()*Views[c];
            const float cosine=std::cos(angle),sine=std::sin(angle);
            float inward=0,outward=0,depth=0;
            for (size_t tick=0;tick<count;++tick)
            {
                const auto& a=Frames[tick].Players[0];
                const auto& b=companion.Frames[tick].Players[0];
                const float x=b.X-a.X,z=b.Z-a.Z;
                const float across=-cosine*x+sine*z;
                inward=std::max(inward,-across);
                outward=std::max(outward,across);
                depth=std::max(depth,std::abs(cosine*z+sine*x));
            }
            const float separation=std::max(normal,2.17f+inward);
            Lanes[c].Side=Vec{-cosine,0,sine}*(separation*.5f);
            // A wider run needs headroom, as does a route towards the
            // lens. Keep the scale fixed through contact and on seeks.
            Lanes[c].Scale=1.f+.142f*(separation+outward-normal)+.061f*depth;
        }
    }

    float PairScale() const {return Lanes[Camera].Scale;}

    // Both feeds face the same end. Translate the completed players and
    // trajectories together on a cut, keeping the foot anchors fixed as
    // the viewer orbits. The two timelines never share a ball response.
    Vec Lane(int slot) const
    {
        return Lanes[Camera].Side*(slot==0 ? -1.f : 1.f);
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
        if (Director.Enabled) return Director.Rate(Seconds());
        constexpr float rates[]={.125f,.25f,.5f,1.f};
        return rates[SpeedIndex];
    }
    int End() const {return std::max(0,int(Frames.size())-1);}
    float Position() const {return std::clamp(Clock,0.f,float(End()));}
    float Seconds() const {return (Position()-Impact)*Step;}
    double ScreenTime(float tick) const {return Director.Screen((double(tick)-Impact)/Hz);}
    float AtScreenTime(double seconds) const {return float(Impact+Hz*Director.Court(seconds));}
    float Progress(float tick) const
    {
        if (!Director.Enabled || !End()) return tick/std::max(1,End());
        const double start=ScreenTime(0);
        return float((ScreenTime(tick)-start)/(ScreenTime(float(End()))-start));
    }
    float Mark() const {return Progress(float(Impact));}
    float Fraction() const {return Progress(Position());}
    int Identity() const {return Frames[Impact].Players[Subject].Identity;}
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
    static BallMotion Feed(const Player& p,int count,int surface,Route path=Route::Set)
    {
        const bool air=p.Volley || p.Overhead;
        BallMotion feed;
        feed.Y=p.Overhead ? 4.21f : p.Volley ? 1.72f : 1.385f;
        feed.Vx=.938f*p.Hand;
        feed.Vz=p.Overhead ? -9.8f : path==Route::Receive ? -27.2f : -16.98f;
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
        // wings, two pairs of serves, a smash and a first serve, then
        // moving strokes against the equivalent planted strokes.
        constexpr int pairs[]={1,0,3,2,3,1,7,6,9,8,11,10,8,1,2,6,0};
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

    // Import a solved reply without feeding another ball or running the IK
    // a second time. Offset is constant throughout both recordings so a
    // planted foot stays in place. Every timing sample is a match tick.
    void LoadReply(std::vector<Moment> frames,int hit,Vec offset,const Rig* rig,int subject=0)
    {
        Close();
        Subject=subject;
        ++Edition;
        Frames=std::move(frames);
        Impact=hit;
        const auto& strike=Frames[Impact];
        const auto& p=strike.Players[Subject];
        const int wing=p.Overhead ? 5 : p.Motion+(p.Volley ? 2 : 0);
        const char* serve=p.Swing==Stroke::Topspin ? "Kick serve" :
            p.Swing==Stroke::Slice ? "Slice serve" : p.Swing==Stroke::KickSlice ? "Kick and slice" : "Flat serve";
        const char* label=p.Motion==0 ? serve : strike.Note.Blocked ? "Block" : p.Overhead ? "Overhead" :
            p.Swing==Stroke::Drop ? "Drop shot" : p.Swing==Stroke::Lob ? "Lob" :
            p.Volley ? "Volley" : p.Swing==Stroke::Slice ? "Slice" :
            p.Swing==Stroke::Topspin ? "Topspin" : "Drive";
        Recorded={label,p.Swing,wing,p.HitWidth,p.HitHeight,p.HitDepth};
        const auto& ball=strike.Ball;
        Speed=3.6f*BallMotion::Length(ball.Vx,ball.Vy,ball.Vz);
        Rotation=BallMotion::Length(ball.Wx,ball.Wy,ball.Wz)/BallMotion::Rpm;
        Bounce=-1;
        PlayerFocus eyes;
        if (rig) Measures.reserve(Frames.size());
        for (int i=0;i<=End();++i)
        {
            auto& frame=Frames[i];
            if (offset.x || offset.z) Translate(frame,offset);
            if (i<Impact && frame.Response.Landing.Age==0 && frame.Response.Landing.Judged) Bounce=i;
            if (!rig) continue;
            const auto& player=frame.Players[Subject];
            Pose pose;
            pose.Sample(*rig,player);
            const auto& target=frame.Ball;
            eyes.Track(player,pose,{target.X,target.Y,target.Z},frame.Visible,Subject==1,false,i*Step,Step);
            Measures.push_back(Measurement::From(player,pose,Subject));
            Measures.back().Look=eyes;
        }
        Camera=0;
        Lens={};
        Trace=false;
        SpeedIndex=1;
        Contact();
    }
    const Moment& Reply() const {return Frames[Impact];}
    const Moment& Snapshot(int i) const {return Frames[i];}
    // A paused close-up compares the same instant on successive
    // strokes. Playback starts a fresh windup. A new camera seat needs
    // its own orbit, but both magnifications belong to the viewer.
    struct PlayerCut
    {
        bool Active,Hold;
        int Speed;
        float Offset;
        ReplayLens View;

        explicit PlayerCut(const StrokeStudio& from)
            : Active(from.Active() && from.PlayerCam),Hold(from.Paused),Speed(from.SpeedIndex),
              Offset(from.Position()-from.Impact),View(from.Lens) {}

        void Apply(StrokeStudio& to) const
        {
            if (!Active || !to.Measured()) return;
            to.PlayerCam=true;
            to.SpeedIndex=Speed;
            to.Lens={};
            to.Lens.Hands=View.Hands;
            to.Lens.Zoom=View.Zoom;
            to.Lens.OtherZoom=View.OtherZoom;
            if (Hold)
            {
                to.Paused=true;
                to.Clock=std::clamp(to.Impact+Offset,0.f,float(to.End()));
            }
        }
    };

    void TogglePlayer()
    {
        PlayerCam=!PlayerCam;
        Director.Enabled=false;
        Trace=false;
        Lens={};
    }

    void Prepare(int id,int other,int surface,int choice,const Rig* skeleton,int companion=-1)
    {
        Subject=0;
        Recorded={};
        ++Edition;
        if (companion>=0) PlayerCam=Director.Enabled=false;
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
        p.Steps.Surface=surface;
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
        const float mark=p.Z;
        if (!serve) stage.ball=Feed(p,Impact,surface,shot.Path);
        for (int i=0;i<=last;++i)
        {
            const float seconds=(i-Impact)*Step;
            p.SwingTime=seconds;
            p.MotionTime=std::clamp(seconds/(seconds<0?lead:p.FollowTime()),-1.f,1.f);
            p.ServingStance=serve && seconds<0;
            StudioRun::Move(p,shot.Path,surface,seconds,mark,Step);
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
        if (PlayerCam) PlayerCam=false;
        else if (Director.Enabled) Director.WholeSwing=!Director.WholeSwing;
        else Camera=(Camera+1)%4;
        Lens={};
    }
    void ToggleDirector()
    {
        PlayerCam=false;
        Director.Enabled=!Director.Enabled;
        if (Director.Enabled && !Paused) Clock=0;
        Lens={};
    }
    void Scrub(float fraction)
    {
        Paused=true;
        const float f=std::clamp(fraction,0.f,1.f);
        Clock=Director.Enabled ? AtScreenTime(ScreenTime(0)*(1-f)+ScreenTime(float(End()))*f) : f*End();
        Clock=Position();
    }
    void Contact() {Paused=true;Clock=float(Impact);}
    void StepBy(int ticks)
    {
        Paused=true;
        Clock=Director.Enabled ? AtScreenTime(ScreenTime(Position())+ticks/60.) : std::round(Position())+ticks;
        Clock=Position();
    }
    bool Advance(float dt)
    {
        if (Paused) return false;
        if (Director.Enabled)
        {
            const double next=ScreenTime(Clock)+std::clamp(dt,0.f,.124f)*Director.Playback();
            if (next>=ScreenTime(float(End()))+.346*Director.Playback()) {Clock=0; return true;}
            Clock=AtScreenTime(next);
            return false;
        }
        Clock+=std::clamp(dt,0.f,.124f)*Hz*Rate();
        if (Clock>=End()+Hz*Rate()*.346f) {Clock=0; return true;}
        return false;
    }

private:
    struct PairFrame {Vec Side{};float Scale=1.f;};
    PairFrame Lanes[4]{};
    std::vector<Moment> Frames;
    Exercise Recorded{};
    void Strike(Rally& g,Player& p,bool serve)
    {
        const Situation play{p,g.Players[1],{p.Swing,.27f},2,g.Surface,1,serve,false,false,false,false};
        MatchRandom tactics(27),scatter(19),angle(9);
        const BallStrike impact{play,1,false,false,1.f,0.f};
        auto& ball=g.ball;
        const BallMotion incident=ball;
        impact.Launch(ball,tactics,scatter,angle);
        g.Response.Strings.Strike(0,incident,ball,p.Preparation);
        p.Impact=ContactLoad::From(incident,ball,0,p.Hand);
        Speed=3.6f*BallMotion::Length(ball.Vx,ball.Vy,ball.Vz);
        Rotation=BallMotion::Length(ball.Wx,ball.Wy,ball.Wz)/BallMotion::Rpm;
        if (serve) g.ServeSpeed=Speed;
    }
};
}
