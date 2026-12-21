#pragma once
#include "Review.h"
#include "ImpactClock.h"

namespace Harbour
{
// A highlight directs the same immutable 120 Hz tape used by manual replay.
// The live clock, score and random streams remain parked at the end of the
// point. Sampling this short sequence never replaces the rest of the rally.
class PointHighlight
{
    enum class Shot { None, Ready, Reply, Strike, Landing };
    Shot shot=Shot::None;
    int impact=-1,landing=-1,previousPoint=-10;
    int reply=-1;
    static constexpr int ReplyLead=24,ReplyTail=31;
    float position{},hold{};
    ImpactClock director;
    double screen{};
    static constexpr float Freeze=1.26f;
    static constexpr int Lead=52,Tail=42;

public:
    int Subject{};
    bool Pending() const {return shot==Shot::Ready;}
    bool AtPlayer() const {return shot==Shot::Reply;}
    bool Active() const {return AtPlayer() || shot==Shot::Strike || shot==Shot::Landing;}
    bool Feature() const {return director.Enabled && shot==Shot::Strike;}
    const ImpactClock& Director() const {return director;}
    int ContactTick() const {return AtPlayer() ? reply : impact;}
    const Moment& Strike(const ReviewBuffer& tape) const {return tape.Recorded(ContactTick());}
    float Seconds() const {return (position-ContactTick())/120.f;}
    bool AtStrings() const {return Feature() && director.Cut(Seconds())==0;}
    float Rate() const
    {
        if (AtPlayer()) return .344f;
        if (Feature()) return director.Rate(Seconds());
        const float gap=std::abs(position-impact);
        return .16f+.43f*Ease(3.f,29.f,gap);
    }
    void Dismiss() {shot=Shot::None;}
    void Schedule(const Rally& g,const ReviewBuffer& tape,int preference)
    {
        Dismiss();
        if (!preference || g.InPractice() || g.DoubleFault || !g.Hits || !tape.Available()) return;
        // Faults hit into the net have no winning stroke or line to show.
        impact=tape.FinalContact();
        if (impact<16) return;
        landing=tape.CloseLanding(impact,.048f);
        if (g.Fault && landing<0) return;
        const int point=g.Points[0]+g.Points[1];
        const bool decider=g.State==Phase::Finished;
        const bool close=landing>=0;
        const bool great=g.Hits>=7 || g.LastSmash || g.LastVolley ||
            g.LastStroke==Stroke::Drop || g.LastStroke==Stroke::Lob ||
            g.RisingDrive || g.Hits==1;
        if (preference==1 && !decider)
        {
            // Save the interruption for a standout play. A tight decision
            // can still warrant an immediate look at the mark on the line.
            if (point-previousPoint<(close?2:5)) return;
            if (!great && !close) return;
        }
        Subject=1-g.Receiver;
        director.Enabled=preference==3 && !g.Fault;
        director.Speed=2;
        shot=Shot::Ready;
    }
    bool Begin(const Rally& g,ReviewBuffer& tape)
    {
        if (!Pending()) return false;
        // The live clock parks for the replay. On a clear Solana winner
        // leave time for the close-up as the winner calls out and relaxes.
        // This includes the return of serve. For an ace or a mark
        // on the line, stay with the bounce and decision.
        const bool clearWinner=g.ClayFinal && g.AutoNear && g.State==Phase::Point &&
            !g.Fault && landing<0 && g.Hits>=2 && g.LastWinner==Subject;
        if (g.Clock<(clearWinner?.79f:1.39f)) return false;
        if ((g.State!=Phase::Point && g.State!=Phase::Finished) || !tape.Available())
        {
            Dismiss();
            return false;
        }
        // Extra frames may have entered a full circular tape during the
        // reaction. Reacquire both marks at the final write position.
        impact=tape.FinalContact();
        if (impact<16) {Dismiss();return false;}
        landing=tape.CloseLanding(impact,.048f);
        previousPoint=g.Points[0]+g.Points[1];
        // On long Solana exchanges, show the effort behind the shot that
        // set up the finish. Use its own recorded strike and sound. Only
        // cut forward in time, leaving the entire winning stroke intact.
        reply=-1;
        if (g.ClayFinal && g.AutoNear && !g.Fault && g.Hits>=4 && landing<0)
        {
            for (int i=impact-1;i>=ReplyLead;--i)
            {
                if (tape.Recorded(i).Note.Hitter<0) continue;
                // A fast volley can follow in less than the sum of
                // the two ideal windows. Share the gap without going
                // backwards or removing the release of the racket.
                if (i+61<=impact) reply=i;
                break;
            }
        }
        if (reply>=0)
        {
            shot=Shot::Reply;
            Subject=tape.Recorded(reply).Note.Hitter;
            position=float(reply-ReplyLead);
            tape.Direct(position,false);
            return true;
        }
        StartStrike(tape);
        return true;
    }
private:
    void StartStrike(ReviewBuffer& tape)
    {
        shot=Shot::Strike;
        const auto& frame=tape.Recorded(impact);
        if (frame.Note.Hitter>=0) Subject=frame.Note.Hitter;
        position=float(std::max(reply<0 ? 0 : reply+ReplyTail,impact-Lead));
        if (director.Enabled)
        {
            const auto& event=Strike(tape).Response.Strings;
            director.Enabled=event.Hitter>=0 && event.Hitter<2 && event.Active(event.Hitter);
            if (director.Enabled) Subject=event.Hitter;
            screen=director.Screen(Seconds());
        }
        tape.Direct(position,false);
    }
public:
    // Transfer to the existing tools at this exact instant. Lens changes,
    // speed preferences and future manual scrubbing remain independent.
    void Inspect(ReviewBuffer& tape)
    {
        if (!Active()) return;
        if (!tape.Frozen()) tape.ToggleHold();
        Dismiss();
    }
    void End(ReviewBuffer& tape)
    {
        if (Active() && tape.Active()) tape.Toggle();
        Dismiss();
    }
    struct Cue { bool Impact{},Bounce{},Cut{},Sweep{}; };
    Cue Advance(float seconds,ReviewBuffer& tape)
    {
        Cue cue;
        if (!Active()) return cue;
        float left=std::clamp(seconds,0.f,.125f);
        if (shot==Shot::Landing)
        {
            hold+=left;
            if (hold>=Freeze) {End(tape);cue.Cut=true;}
            return cue;
        }
        if (AtPlayer())
        {
            const float prior=position;
            position+=left*120.f*Rate();
            const auto& p=Strike(tape).Players[Subject];
            if (prior<reply-9 && position>=reply-9 && !p.Volley && p.Swing!=Stroke::Drop)
                cue.Sweep=true;
            if (prior<reply && position>=reply)
            {
                position=float(reply);
                cue.Impact=true;
            }
            if (position>=reply+ReplyTail)
            {
                StartStrike(tape);
                cue.Cut=true;
            }
            else tape.Direct(position,false);
            return cue;
        }
        const float last=position;
        const float end=float(std::min(tape.Count()-1,impact+Tail));
        if (Feature())
        {
            // Advance on screen time. Adding tiny increments to a tick
            // at the tail of a long rally would quantise the string shot.
            const double before=screen;
            screen+=left*director.Playback();
            const double lead=-.161*director.Playback();
            const auto& player=Strike(tape).Players[Subject];
            cue.Sweep=before<lead && screen>=lead && !player.Volley && player.Swing!=Stroke::Drop;
            const int angle=director.Cut(Seconds());
            position=std::min(end,float(impact+120.*director.Court(screen)));
            cue.Cut=angle!=director.Cut(Seconds());
        }
        else
        {
            // Substeps keep the standard ramp consistent between 30 and 144 fps.
            while (left>0 && position<end)
            {
                const float dt=std::min(1.f/240,left);
                position+=Rate()*(120.f*dt);
                left-=dt;
            }
        }
        if (last<impact && position>=impact)
        {
            screen=0;
            position=float(impact);
            cue.Impact=true;
        }
        tape.Direct(position,false);
        if (position<end) return cue;
        if (landing>=0 && tape.CallAt(landing))
        {
            hold=0;
            shot=Shot::Landing;
            tape.Direct(float(landing),true);
            cue.Bounce=true;
        }
        else End(tape);
        cue.Cut=true;
        return cue;
    }
};
}
