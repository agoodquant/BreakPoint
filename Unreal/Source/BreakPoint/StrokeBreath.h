#pragma once
#include "ImpactReaction.h"

namespace Harbour
{
// Inhalation during the unit turn, a short brace and then a release of air.
// The rib cage, throat and face sample the same intervals on the shot tape.
// A swing can run in reverse in the viewer, so none of this is a timer.
struct StrokeBreath
{
    static bool Fitted(int id) {return HasFinalistRig(id);}
    ImpactReaction Reaction;
    float Gather{},Brace{},Release{},Recover{},Volume=1.f;
    explicit StrokeBreath(const Player& p) : StrokeBreath(p,StrokeTension(p)) {}
    StrokeBreath(const Player& p,const StrokeTension& stroke)
        : Reaction(p,stroke)
    {
        const float t=stroke.Time;
        const float force=stroke.Effort;
        const bool quick=p.Volley && !p.Overhead;
        const float start=p.Motion==0 ? -.81f : quick ? -.24f : -.439f;
        Gather=force*Ease(start,start*.38f,t)*(1-Ease(-.105f,.051f,t));
        Brace=force*Ease(-.273f,-.091f,t)*(1-Ease(-.061f,.049f,t));
        if (force<=0.f) return;
        // Estimate the breath phase at contact from the recorded clock.
        // A high reach releases earlier. A low ball held through a slide
        // and a longer exchange both take more time to breathe out.
        const float rhythm=p.Cloth.Warm ? std::sin(2.54f*(p.Cloth.Clock-t)+.37f*p.Identity) : 0.f;
        const bool high=p.Motion==0 || p.Overhead;
        const float bend=high ? 0.f : 1-Ease(.485f,1.28f,p.HitHeight);
        const float tired=Ease(.057f,.79f,p.Fatigue);
        const float demand=std::clamp(.39f*bend+.38f*tired+.23f*p.Run,0.f,1.f);
        const float delay=.012f*rhythm+.03f*demand+(p.Motion==2?.006f:0.f);
        const float hold=(quick?.077f:high?.091f:p.Identity==0?.098f:.118f)+delay;
        const float end=(quick?.219f:.292f)+.055f*demand+.014f*rhythm;
        const float onset=(p.Identity==0?-.076f:-.088f)-.011f*rhythm;
        Volume=.926f+.102f*demand+.042f*rhythm+(high?.039f:0.f);
        // A brushing motion takes the hand past the ball before the
        // jaw reaches full travel. A block lets air escape sooner.
        const float lift=p.Swing==Stroke::Topspin || p.Swing==Stroke::KickSlice ? .029f : 0.f;
        const float peak=.039f+.27f*delay+lift;
        Release=force*Ease(onset,peak,t)*(1-Ease(hold,end,t));
        Volume*=Reaction.Breath;
        Recover=force*Ease(hold-.026f,hold+.082f,t)*(1-Ease(end-.046f,quick?.361f:.485f,t))*Reaction.Breath;
    }
    float Expansion() const {return .64f*Gather+.21f*Brace-.78f*Release*Reaction.Breath-.25f*Recover;}
};
}
