#pragma once
#include "StrikeZone.h"

namespace Harbour
{
// The eyes can start to shift towards a prepared contact before the
// head turns. Blend directions separately from distance. A fast ball
// must not pull the gaze away faster just because it travelled farther.
struct ContactGaze
{
    Vec Target{};
    float Fixation{};

    static ContactGaze Aim(const Player& player,Vec head,Vec ball,float seconds)
    {
        const bool serve=player.Motion==0;
        const bool high=serve || player.Overhead;
        const bool block=player.Volley && !high;
        if (player.Feeding || player.Motion<0 || (serve && player.SwingTime<=-9.f))
            return {ball,0.f};
        const float read=std::clamp(player.Preparation,0.f,1.f);
        const float start=high ? -.084f : block ? -.081f : -.087f-.032f*read;
        const float settle=high ? -.021f : -.026f;
        const float release=high ? .031f : block ? .033f : .046f;
        const float clear=high ? .118f : block ? .13f : .165f;
        const float hold=Ease(start,settle,seconds)*(1-Ease(release,clear,seconds));
        if (hold<=0.f) return {ball,0.f};
        const Vec zone=StrikeZone::Center(player)-head;
        const float range=ball.Length(),strike=zone.Length();
        if (strike<.18f || range<.11f) return {ball,0.f};
        const Vec direction=Mix(ball*(1/range),zone*(1/strike),hold);
        if (direction.Dot(direction)<.08f) return {ball,0.f};
        const float focus=1.f/((1-hold)/range+hold/strike);
        return {direction.Unit()*focus,hold};
    }

    // The server opens the lids for the high toss a little before
    // fixation. Hold the opening through contact, even on the first
    // frame of a seek when there is no previous gaze to filter from.
    static float TossLids(float vertical,float swing)
    {
        const float ready=Ease(-.224f,-.092f,swing)*(1.f-Ease(.06f,.149f,swing));
        return vertical+.74f*ready*(.17f-vertical);
    }

    static float Narrow(float effort,float fixation,float pitch)
    {
        // The fitted cheek and orbital muscles already raise the lower
        // rim. A downcast gaze brings the upper lid nearer still.
        const float lookingDown=Ease(.012f,.223f,pitch);
        return effort*(1.f-.131f*lookingDown-fixation*(.313f+.064f*lookingDown));
    }
};
}
