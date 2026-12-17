#pragma once
#include "Roster.h"

namespace Harbour
{
// Right-handed rig space. The renderer mirrors the complete delivery for
// a left-hander. Keep the toss ballistic. Moving the athlete under it
// changes the strike relative to the serving shoulder.
struct ServeAction
{
    float Kick{},Slice{},Across{},Extension{},Roll{};
    explicit ServeAction(const Player& p)
    {
        if (p.Motion!=0) return;
        const bool mixed=p.Swing==Stroke::KickSlice;
        Kick=p.Swing==Stroke::Topspin ? 1.f : mixed ? .69f : 0.f;
        Slice=p.Swing==Stroke::Slice ? 1.f : mixed ? .59f : 0.f;
        Across=.071f+.595f*Kick+.311f*Slice-.113f*Kick*Slice;
        // A wrist farther out in front leaves the racket head behind.
        // The grip solver revolves the wrist around the shoulder-to-ball
        // line, preserving reach and the centre of the strings.
        const float delay=p.ServeBias*(1.f-.57f*Kick-.29f*Slice);
        Extension=.044f-.05f*Kick-.019f*Slice+.044f*delay;
        Roll=.65f-.26f*Slice-.092f*Kick;
    }
};
}
