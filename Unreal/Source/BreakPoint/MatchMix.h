#pragma once

#include "Session.h"
#include "CourtAcoustics.h"
#include "StrokeSound.h"
#include <optional>

namespace Harbour
{
// A pure cue sheet shared between the live renderer and the audio tests.
// Positions use court coordinates. The two players face opposite directions.
struct MatchMix
{
    unsigned accent{},reaction{};
    float roomTime{};

    struct Cue
    {
        Effect Type;
        float Gain, Pitch, Balance;
        int Take;
        float Falling=0;
        std::optional<CourtAcoustics> Source{};
        StrokeSound Stroke{};
    };

    static Effect Strike(const Rally& g,float speed)
    {
        if (g.Hits==1 && !g.FromPartner()) return Effect::Serve;
        if (g.LastStroke==Stroke::Drop || speed<62) return Effect::Touch;
        if (g.LastStroke==Stroke::Slice) return Effect::Cut;
        return g.LastStroke==Stroke::Topspin ? Effect::Spin : Effect::Drive;
    }
    static Effect Ground(const Rally& g)
    {
        constexpr Effect ground[]={Effect::Bounce,Effect::ClayBounce,Effect::GrassBounce};
        return ground[std::clamp(g.Surface,0,2)];
    }

    template<class Emit>
    void Update(const Session& play,const Controls& keys,const Cues& events,float dt,Emit emit)
    {
        if (play.Muted) {roomTime=0;return;}
        auto add=[&](Effect sound,float gain,float pitch=1.f,std::optional<CourtAcoustics> source={},
                     StrokeSound tone={})
        {
            int variant=sound<=Effect::Net ? int((++accent+unsigned(sound)*7u)%3u) : 0;
            if (sound==Effect::Crowd || sound==Effect::Ovation) variant=int((++reaction)%3u);
            const bool crowd=sound>=Effect::Crowd && sound<=Effect::Stadium;
            const int volume=play.Options[crowd?Preferences::Crowd:Preferences::Effects];
            if (volume>0)
                emit(Cue{sound,gain*volume*.1f,pitch,source ? source->Balance() : 0.f,
                         variant,events.BounceForce,source,tone});
        };
        const bool navigating=play.Lobby || play.Paused || play.Options.Shown || play.Stats ||
            (play.Viewing.Active() && !play.Viewing.Trying()) || play.History.Active();
        if (keys.Accept || keys.Restart) add(Effect::Start,.17f);
        else if ((navigating && (keys.Row || keys.Adjust)) || keys.Camera || keys.Sound || keys.Lighting ||
                 keys.Configure || keys.Defaults || keys.Help || keys.Review || keys.NextHit || keys.Pause || keys.Back || keys.Stats)
            add(Effect::Choose,.13f);
        roomTime-=dt;
        if (roomTime<=0)
        {
            add(Effect::Stadium,.033f);
            roomTime+=5.29f;
            if (roomTime<=0) roomTime=5.29f;
        }
        // Drive the slow-motion sound from the playback clock. UI seeks
        // never emit an impact and the original point is never re-scored.
        auto impact=[&](int side,Effect effect,const StrokeSound& tone,float rate)
        {
            const float load=tone.Load;
            if (events.Sweep[side])
                add(Effect::Air,(tone.Close?.21f:.137f)*load,.73f+.14f*load,{},tone);
            if (events.ReplayHit)
                add(effect,(tone.Close?.48f:.39f)+.255f*load,.72f+.28f*rate,{},tone);
        };
        if (play.Studio.Active())
        {
            const auto& view=play.Studio;
            const auto& shot=view.Shot();
            const auto effect=shot.Wing==0 ? Effect::Serve : shot.Kind==Stroke::Drop ? Effect::Touch :
                shot.Kind==Stroke::Slice ? Effect::Cut : shot.Kind==Stroke::Topspin ? Effect::Spin : Effect::Drive;
            const float load=view.Reply().Response.Strings.Strength;
            const bool close=view.Director.Enabled;
            impact(view.Subject,effect,{load,view.Wing(),close},view.Rate());
            if (events.ReplayBounce) add(Ground(play.Game),.22f,.84f);
            return;
        }
        if (play.Highlight.Feature())
        {
            const auto& clip=play.Highlight;
            const auto& frame=clip.Strike(play.History);
            const auto& p=frame.Players[clip.Subject];
            const float wing=p.Hand*(p.Motion==2 ? -1.f : 1.f);
            impact(clip.Subject,Strike(play.Game,play.Game.LastSpeed),
                {frame.Response.Strings.Strength,wing,true},clip.Rate());
            return;
        }
        if (events.ReplayHit || events.ReplayBounce)
        {
            const auto& match=play.Game;
            if (events.ReplayHit) add(Strike(match,match.LastSpeed),.39f,.76f);
            if (events.ReplayBounce) add(Ground(match),.24f,.82f);
            return;
        }
        if (play.Lobby || play.Options.Shown || play.Paused || play.History.Active() || play.ConfirmExit || play.Help || play.Stats) return;
        const auto& g=play.Game;
        auto court=[&](Effect sound,float gain,float pitch,float x,float z,StrokeSound tone={})
        {
            const CourtAcoustics place{x,z};
            const bool foot=sound>=Effect::Brake && sound<=Effect::GrassStep;
            const float level=foot ? .79f-.425f*place.Depth() : 1.f-.281f*place.Depth();
            add(sound,gain*level,pitch,place,tone);
        };
        if (events.Contact)
        {
            const auto& p=g.Players[1-g.Receiver];
            float strength=std::clamp(events.Speed/164.f,.14f,1.f);
            const float load=g.Response.Strings.Strength;
            court(Strike(g,events.Speed),.458f+.444f*strength+.071f*load,.927f+.082f*strength,p.X,p.Z,
                  {load,0,false});
            if (events.Surprise>0 && !events.Point && !g.InPractice())
                add(Effect::Hush,.034f+.045f*events.Surprise,1.14f-.078f*events.Surprise);
        }
        constexpr Effect move[]={Effect::Step,Effect::ClayStep,Effect::GrassStep};
        constexpr Effect stop[]={Effect::Brake,Effect::ClaySlide,Effect::GrassSlide};
        int surface=std::clamp(g.Surface,0,2);
        if (events.Rebound)
        {
            float strength=std::clamp(events.BounceForce*.117f,.065f,1.f);
            court(Ground(g),.486f*strength,.916f+.116f*strength,events.BounceX,events.BounceZ);
        }
        if (events.CaughtNet || events.Net)
            court(events.Net ? Effect::Tape : Effect::Net,.46f,1.f,g.ball.X,g.ball.Z);
        for (int i=0;i<2;++i)
        {
            const auto& p=g.Players[i];
            float speed=std::sqrt(p.VelocityX*p.VelocityX+p.VelocityZ*p.VelocityZ);
            if (events.Sweep[i])
            {
                const float reach=p.Motion==0 ? 1.08f : (.48f+.52f*p.Preparation);
                const float effort=p.Swing==Stroke::Drop ? .33f : p.Slice ? .71f : 1.f;
                const float sweep=(i ? -1.f : 1.f)*p.Hand*(p.Motion==2 ? -1.f : 1.f);
                const float attack=std::clamp(reach*(.991f+.009f*(p.Power-92.f))*effort,0.f,1.f);
                court(Effect::Air,(.086f+.064f*attack+.022f*p.Steps.Load)*reach*effort,
                      .981f+.121f*attack,p.X,p.Z,{attack,sweep,false});
            }
            if (events.Slide[i])
            {
                float load=std::clamp((speed-3.8f)*.28f,0.f,1.f);
                court(stop[surface],(surface?.14f:.066f)+.068f*load,(.92f+.115f*load)/p.Scale(),p.X,p.Z);
            }
            else if (events.Split[i])
                court(move[surface],.056f+.012f*g.Pulse.Attention,1.114f/p.Scale(),p.X,p.Z);
            else if (events.StepOn[i])
                court(move[surface],.044f+speed*.0085f,(p.Stride>.5f?.97f:1.04f)/p.Scale(),p.X,p.Z);
        }
        if (events.Point)
        {
            if (g.State==Phase::Finished) add(Effect::Ovation,.51f);
            else if (g.InPractice()) add(g.LastWinner==0 ? Effect::Start : Effect::Choose,.145f);
            else if (g.DoubleFault || (g.Fault && g.Hits<4)) add(Effect::Hush,.18f);
            else if (g.Pulse.Response>.641f) add(Effect::Ovation,.24f+.226f*g.Pulse.Response);
            else add(Effect::Crowd,.196f+.224f*g.Pulse.Response);
        }
        else if (events.Fault) add(Effect::Hush,.106f);
    }
};
}
