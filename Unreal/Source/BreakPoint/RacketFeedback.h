#pragma once
#include "Session.h"

namespace Harbour
{
// The slow motor carries the mass of a drive. The fast motor follows
// the brush of the strings. Each gets one short, finite pulse per hit.
struct RacketFeedback
{
    float Weight{},Duration{},Brush{},TextureTime{};

    static RacketFeedback Contact(const Session& play,const Cues& cue,bool pad)
    {
        const int level=play.Options[Preferences::Vibration];
        const Rally& g=play.Game;
        const auto& contact=g.Response.Strings;
        if (!pad || !level || !cue.ImpactPulse || cue.ReplayHit || contact.Hitter!=0 ||
            g.Computer(0) || g.Players[0].Feeding || play.Paused || play.Lobby ||
            play.Options.Shown || play.Studio.Active() || play.History.Active()) return {};
        const auto& p=g.Players[0];
        const float power=Ease(.19f,1.f,contact.Strength);
        const float spin=std::abs(contact.Brush);
        const float touch=p.Swing==Stroke::Drop ? .32f : p.Volley ? .69f : p.Slice ? .73f : 1.f;
        const float feel=(level==1 ? .54f : 1.f)*touch;
        const float weight=feel*(.24f+.67f*power);
        const float brush=feel*(.12f+.31f*power+.43f*spin);
        return {weight,.047f+.047f*power*touch,brush,.041f+.035f*spin};
    }
};
}
