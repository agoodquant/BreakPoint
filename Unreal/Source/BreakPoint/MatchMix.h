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

    static Effect Strike(const Rally& g)
    {
        if (g.Hits==1 && g.FromPartner()) return Effect::Touch;
        return StrokeSound::Voice(g.LastStroke,g.Hits==1);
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
            if (tone.Take>=0) variant=tone.Take;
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
        auto replay=[&](const Moment& frame,int side,bool close,float rate)
        {
            if (!events.Sweep[side] && !events.ReplayHit) return;
            const auto& player=frame.Players[side];
            const auto& strings=frame.Response.Strings;
            const bool recorded=strings.Hitter==side;
            const auto effect=recorded ? StrokeSound::Voice(player.Swing,player.Motion==0) : Strike(play.Game);
            const float speed=recorded ? 3.6f*strings.Outgoing.Length() : play.Game.LastSpeed;
            auto tone=StrokeSound::Contact(effect,strings,speed);
            tone.Close=close;
            tone.Direction=player.Hand*(player.Motion==2 ? -1.f : 1.f);
            if (events.Sweep[side]) add(Effect::Air,(close?.111f:.076f)*tone.Load,.73f+.14f*tone.Load,{},tone);
            if (events.ReplayHit)
                add(effect,(close?.94f:.77f)*tone.Gain(effect),(.76f+.24f*rate)*tone.Pitch(),{},tone);
        };
        if (play.Studio.Active())
        {
            const auto& view=play.Studio;
            replay(view.Reply(),view.Subject,view.Director.Enabled,view.Rate());
            if (events.ReplayBounce) add(Ground(play.Game),.22f,.84f);
            return;
        }
        if (play.Highlight.Active() || events.ReplayHit || events.ReplayBounce)
        {
            const auto& clip=play.Highlight;
            if (clip.Active()) replay(clip.Strike(play.History),clip.Subject,clip.Feature() || clip.AtPlayer(),clip.Rate());
            else if (events.ReplayFrame>=0 && events.ReplayFrame<play.History.Count())
            {
                const auto& frame=play.History.Recorded(events.ReplayFrame);
                if (frame.Note.Hitter>=0)
                    replay(frame,frame.Note.Hitter,play.Courtside,play.History.Rate());
            }
            if (events.ReplayBounce) add(Ground(play.Game),.24f,.82f);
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
            const auto& mark=g.Response.Strings;
            const auto effect=Strike(g);
            const auto tone=StrokeSound::Contact(effect,mark,events.Speed);
            court(effect,tone.Gain(effect),tone.Pitch(),mark.Hitter<0 ? p.X : mark.Origin.x,
                  mark.Hitter<0 ? p.Z : mark.Origin.z,tone);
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
                const float effort=p.Swing==Stroke::Drop ? .33f : p.Slice ? .71f :
                                   p.Swing==Stroke::Lob ? .78f : 1.f;
                const float sweep=(i ? -1.f : 1.f)*p.Hand*(p.Motion==2 ? -1.f : 1.f);
                const float attack=std::clamp(reach*(.991f+.009f*(p.Power-92.f))*effort,0.f,1.f);
                court(Effect::Air,(.037f+.044f*attack+.012f*p.Steps.Load)*reach*effort,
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
