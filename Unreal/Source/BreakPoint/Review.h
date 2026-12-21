#pragma once
#include "Rally.h"
#include <vector>

namespace Harbour
{
// Each frame contains physical state only. Seeking or changing an angle
// never advances the match clock, the players or the random streams.
struct Moment
{
    Player Players[2];
    BallMotion Ball;
    CourtMotion Response;
    SolanaSun Afternoon;
    bool Visible;
    int Server,Hits;
    float ServeSpeed,Attention;
    struct Contact
    {
        int Hitter=-1;
        float Lead{},ReleaseOffset{};
        ServeTiming::Result Release{};
        bool Blocked{},OnRise{};
    };
    Contact Note{};
    explicit Moment(const Rally& g)
        : Players{g.Players[0],g.Players[1]},Ball(g.ball),Response(g.Response),Afternoon(g.Afternoon),
          Visible(g.BallVisible()),Server(g.Server),Hits(g.Hits),ServeSpeed(g.ServeSpeed),
          Attention(g.Pulse.Attention) {}

    // Fill the time between adjacent physics steps for high refresh monitors
    // and slow motion. Keep discontinuities such as a serve reset and a line
    // decision on their recorded frame. Never modify the simulation.
    static Moment Blend(const Moment& a,const Moment& b,float t)
    {
        if (t>=1 || a.Server!=b.Server || a.Hits>b.Hits) return b;
        // Start and end a ball routine without skipping the intervening
        // receiver pose. A point reset still cuts to the next server.
        if (a.Visible!=b.Visible && !(a.Players[a.Server].ServingStance &&
            b.Players[b.Server].ServingStance && !a.Hits && !b.Hits)) return b;
        if (t<=0) return a;
        auto mix=[t](float from,float to){return from+(to-from)*t;};
        Moment out=a;
        out.Attention=mix(a.Attention,b.Attention);
        for (int i=0;i<2;++i)
        {
            auto& p=out.Players[i];
            const auto& next=b.Players[i];
            if (p.Identity!=next.Identity || std::abs(p.X-next.X)>.4f || std::abs(p.Z-next.Z)>.4f) return b;
            for (int side:{0,1})
            {
                p.Arms[side]=ArmGuide::Blend(p.Arms[side],next.Arms[side],t);
                if (p.Sole[side].y>0 && next.Sole[side].y>0)
                    p.Sole[side]=Mix(p.Sole[side],next.Sole[side],t);
            }
            p.X=mix(p.X,next.X);
            p.Z=mix(p.Z,next.Z);
            p.VelocityX=mix(p.VelocityX,next.VelocityX);
            p.VelocityZ=mix(p.VelocityZ,next.VelocityZ);
            p.Run=mix(p.Run,next.Run);
            p.Alert=mix(p.Alert,next.Alert);
            p.Pivot=mix(p.Pivot,next.Pivot);
            p.Steps.Blend(next.Steps,t);
            p.Trunk=TorsoGuide::Blend(p.Trunk,next.Trunk,t);
            p.Cloth=ClothMotion::Blend(p.Cloth,next.Cloth,t);
            p.Tissue=MuscleMotion::Blend(p.Tissue,next.Tissue,t);
            if (p.Routine.Active() && next.Routine.Active())
                p.Routine.Clock=mix(p.Routine.Clock,next.Routine.Clock);
            if (p.SplitClock<next.SplitClock) p.SplitClock=mix(p.SplitClock,next.SplitClock);
            if (p.SplitAge<next.SplitAge) p.SplitAge=mix(p.SplitAge,next.SplitAge);
            p.HighPose=mix(p.HighPose,next.HighPose);
            p.VolleyPose=mix(p.VolleyPose,next.VolleyPose);
            p.Effort=mix(p.Effort,next.Effort);
            p.RestTime=mix(p.RestTime,next.RestTime);
            p.WalkYaw=mix(p.WalkYaw,next.WalkYaw);
            p.WalkHeading=next.WalkHeading;
            p.Gather=mix(p.Gather,next.Gather);
            p.ToServe=next.ToServe;
            p.Walking=next.Walking;
            p.Stride=std::fmod(mix(p.Stride,next.Stride+float(next.Stride+.5f<p.Stride)),1.f);
            if (p.Motion>=0 && p.Motion==next.Motion)
            {
                p.SwingTime=mix(p.SwingTime,next.SwingTime);
                p.ServeBias=mix(p.ServeBias,next.ServeBias);
                p.MotionTime=mix(p.MotionTime,next.MotionTime);
                p.HitHeight=mix(p.HitHeight,next.HitHeight);
                p.HitWidth=mix(p.HitWidth,next.HitWidth);
                p.Shortfall=mix(p.Shortfall,next.Shortfall);
                p.HitDepth=mix(p.HitDepth,next.HitDepth);
            }
        }
        auto& ball=out.Ball;
        ball.X=mix(ball.X,b.Ball.X);
        ball.Y=mix(ball.Y,b.Ball.Y);
        ball.Z=mix(ball.Z,b.Ball.Z);
        auto& response=out.Response;
        response.Strings=StringImpact::Blend(a.Response.Strings,b.Response.Strings,t,b.Hits==a.Hits+1);
        auto& q=response.Rotation;
        // Integrate a fractional turn, retaining the spin direction even
        // if the ball turns more than half a revolution per recorded frame.
        const auto& mark=b.Response.Landing;
        if (mark.Age==0 && a.Response.Landing.Age>0 && mark.Print.Dwell>0)
        {
            // A single straight segment from above the ground to above
            // the ground makes the ball float over a bounce. Preserve the
            // precise time and location solved inside the physics tick.
            const float u=mark.Fraction;
            const bool rising=t>=u;
            const float part=rising ? (t-u)/std::max(.000001f,1-u) : t/std::max(.000001f,u);
            auto flight=[&](float from,float hit,float to)
            {
                return rising ? hit+part*(to-hit) : from+part*(hit-from);
            };
            ball.X=flight(a.Ball.X,mark.X,b.Ball.X);
            ball.Y=flight(a.Ball.Y,BallMotion::Radius,b.Ball.Y);
            ball.Z=flight(a.Ball.Z,mark.Z,b.Ball.Z);
            q.Roll(a.Ball,std::min(t,u)/120.f);
            if (rising)
            {
                response.Landing=mark;
                if (a.Hits==b.Hits)
                {
                    ball.Vx=b.Ball.Vx;ball.Vy=b.Ball.Vy;ball.Vz=b.Ball.Vz;
                    ball.Wx=b.Ball.Wx;ball.Wy=b.Ball.Wy;ball.Wz=b.Ball.Wz;
                    ball.Rolling=b.Ball.Rolling;
                }
                q.Roll(b.Ball,(t-u)/120.f);
            }
        }
        else q.Roll(a.Ball,t/120.f);
        for (int i=0;i<2;++i)
            if (response.Shoes[i].Age<=b.Response.Shoes[i].Age)
            {
                auto& shoeMark=response.Shoes[i];
                const auto& next=b.Response.Shoes[i];
                shoeMark.Age=mix(shoeMark.Age,next.Age);
                shoeMark.TrailX=mix(shoeMark.TrailX,next.TrailX);
                shoeMark.TrailZ=mix(shoeMark.TrailZ,next.TrailZ);
                shoeMark.TravelTime=mix(shoeMark.TravelTime,next.TravelTime);
            }
        if (response.Net.Age<=b.Response.Net.Age)
            response.Net.Age=mix(response.Net.Age,b.Response.Net.Age);
        if (response.Landing.Age<=b.Response.Landing.Age)
            response.Landing.Age=mix(response.Landing.Age,b.Response.Landing.Age);
        return out;
    }
};

struct ReplayLens
{
    static constexpr float MinZoom=.54f;
    float Orbit{},Tilt{},Zoom=1;
    bool Hands=false;
    // Give the grip its own orbit and magnification. Revisiting either
    // view should restore the exact picture at the current replay time.
    float OtherOrbit{},OtherTilt{},OtherZoom=1;
    bool FramesRacket() const {return (Hands ? OtherZoom : Zoom)<.68f;}
    void SwitchHands()
    {
        Hands=!Hands;
        std::swap(Orbit,OtherOrbit);
        std::swap(Tilt,OtherTilt);
        std::swap(Zoom,OtherZoom);
    }
    void SwitchFraming()
    {
        if (Hands) SwitchHands();
        // The contact fit uses the original sideline view. Discard a
        // user orbit too, so switching angles always recovers the shot.
        Orbit=Tilt=0;
        Zoom=FramesRacket() ? 1.48f : MinZoom;
    }
    void Move(float drag,float rise,float zoom)
    {
        Orbit=std::remainder(Orbit+drag,2.f*Pi);
        Tilt=std::clamp(Tilt+rise,-.10f,.92f);
        Zoom=std::clamp(Zoom*std::exp(.122f*zoom),MinZoom,2.84f);
    }
};

class ReviewBuffer
{
public:
    static constexpr int MaxSeconds=36;
private:
    static constexpr int Capacity=MaxSeconds*120;
    std::vector<Moment> frames;
    int next=0;
    float cursor=-1;
    int rate=0;
    bool held=false,call=false;

    const Moment& Frame(int offset) const
    {
        const int start=frames.size()==Capacity ? next : 0;
        return frames[(start+offset)%Capacity];
    }

public:
    ReplayLens Lens;
    int Count() const {return int(frames.size());}
    int Tick() const {return std::clamp(int(cursor+.5f),0,std::max(0,Count()-1));}
    const Moment& Recorded(int tick) const {return Frame(tick);}
    bool Active() const {return cursor>=0;}
    bool Available() const {return Count()>10;}
    bool Frozen() const {return Active() && held;}
    bool LineView() const {return Active() && call;}
    float Fraction() const {return Active() ? std::min(1.f,cursor/std::max(1,Count()-1)) : 0.f;}
    float Position() const {return Active() ? cursor/120.f : 0.f;}
    float Duration() const {return std::max(0,Count()-1)/120.f;}
    float Rate() const
    {
        constexpr float values[]={.6f,.25f,.125f,1.f};
        return values[rate];
    }
    void ChangeRate() {rate=(rate+1)%4;}
    void Clear() {frames.clear();next=0;cursor=-1;held=call=false;Lens={};}
    void Record(const Rally& g)
    {
        // Allocate once when the first point begins. Geometric growth
        // copied several megabytes of poses during a long exchange.
        if (frames.capacity()<Capacity) frames.reserve(Capacity);
        const bool struck=Count()>0 && g.Hits>Frame(Count()-1).Hits &&
                          !(g.Hits==1 && g.FromPartner());
        if (Count()<Capacity) frames.emplace_back(g);
        else frames[next]=Moment(g);
        if (struck)
        {
            auto& note=frames[next].Note;
            note={1-g.Receiver,g.LastLead,g.Release.Offset,g.Release.Feedback,g.LateReturn,g.RisingDrive};
        }
        next=(next+1)%Capacity;
    }
    void Toggle()
    {
        cursor=Active() || !Available() ? -1.f : 0.f;
        held=call=false;
        Lens={};
    }
    bool ContactAt(int i) const
    {
        return i>0 && i<Count() && Frame(i).Hits>Frame(i-1).Hits;
    }
    bool CallAt(int i) const
    {
        if (i<0 || i>=Count()) return false;
        const auto& spot=Frame(i).Response.Landing;
        return spot.Judged && spot.Age==0;
    }
    int FinalContact() const
    {
        for (int i=Count()-1;i>0;--i) if (ContactAt(i)) return i;
        return -1;
    }
    int CloseLanding(int contact,float metres) const
    {
        for (int i=contact+1;i<Count();++i)
            if (CallAt(i)) return std::abs(Frame(i).Response.Landing.Margin)<=metres ? i : -1;
        return -1;
    }
    void Direct(float index,bool line)
    {
        if (!Available()) return;
        cursor=std::clamp(index,0.f,float(Count()-1));
        held=call=line;
        Lens={};
    }
    bool HasContact() const
    {
        return Active() && Frame(Count()-1).Hits>Frame(0).Hits;
    }
    // Use strike metadata recorded before the shot clock clears.
    // The partner's practice feed increments Hits but has no racket impact.
    int NearestStroke() const
    {
        if (!Active()) return -1;
        const int now=Tick();
        for (int step=0;step<Count();++step)
        {
            if (now-step>=0 && Frame(now-step).Note.Hitter>=0) return now-step;
            if (now+step<Count() && Frame(now+step).Note.Hitter>=0) return now+step;
        }
        return -1;
    }
    bool HasCall() const
    {
        if (Active()) for (int i=Count()-1;i>=0;--i) if (CallAt(i)) return true;
        return false;
    }
    bool SeekFrame(int i)
    {
        if (!Active()) return false;
        cursor=float(std::clamp(i,0,Count()-1));
        held=true;
        call=false;
        return true;
    }
    bool Seek(float fraction)
    {
        return SeekFrame(int(std::round(std::clamp(fraction,0.f,1.f)*(Count()-1))));
    }
    bool Step(int ticks) { return SeekFrame(int(cursor)+ticks); }
    bool NextContact(bool strikesOnly=false)
    {
        if (!HasContact()) return false;
        for (int n=1;n<=Count();++n)
        {
            const int i=(int(cursor)+n)%Count();
            if (ContactAt(i) && (!strikesOnly || Frame(i).Note.Hitter>=0)) return SeekFrame(i);
        }
        return false;
    }
    bool NextLanding()
    {
        if (!Active()) return false;
        for (int n=1;n<=Count();++n)
        {
            const int i=(int(cursor)+n)%Count();
            if (!CallAt(i)) continue;
            SeekFrame(i);
            call=true;
            Lens={};
            return true;
        }
        return false;
    }
    void ResetView() {call=false; Lens={};}
    void ToggleHold() {if (Active()) {held=!held;call=false;}}
    // Only forward playback can cross a recorded impact. The cursor can
    // skip several physics ticks at once, so return the launch frame.
    int Play(float dt)
    {
        if (!Active() || held) return -1;
        const int first=int(cursor)+1;
        cursor+=dt*(120.f*Rate());
        const int end=std::min(Count()-1,int(cursor));
        if (int(cursor)>=Count()) cursor=-1;
        for (int i=first;i<=end;++i)
            if (Frame(i).Note.Hitter>=0) return i;
        return -1;
    }
    Moment Read(const Rally& live) const
    {
        if (!Active()) return Moment(live);
        const int i=int(cursor);
        Moment result=i+1<Count() ? Moment::Blend(Frame(i),Frame(i+1),cursor-i) : Frame(i);
        if (call)
        {
            const auto& mark=result.Response.Landing;
            result.Ball.X=mark.CentreX();
            result.Ball.Z=mark.CentreZ();
            if (mark.Print.Dwell>0) result.Response.Rotation=mark.Seam;
            result.Ball.Y=BallMotion::Radius;
            result.Visible=true;
        }
        return result;
    }
    int CameraPlayer() const
    {
        if (!Active() || call) return -1;
        const auto& shot=Frame(std::max(0,int(cursor)-30));
        return shot.Server^(shot.Hits&1);
    }
};
}
