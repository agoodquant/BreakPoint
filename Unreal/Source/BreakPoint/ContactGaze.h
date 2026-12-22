#pragma once
#include "StrikeZone.h"
#include "ServePath.h"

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
        // The overhead is already moving away from the contact zone
        // while the head is extended. Start the return just after
        // impact and let the neck lag behind the eyes.
        const float release=high ? .009f : block ? .033f : .046f;
        const float clear=high ? .096f : block ? .13f : .165f;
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

    // A server knows the path of the tossing hand. Start turning the
    // head about one neck response time ahead of the rising ball. The
    // eyes still aim at its current position, including at the apex.
    static float TossPitch(const Player& player,Vec head,float pitch)
    {
        if (player.Motion!=0 || player.Feeding || player.SwingTime<=-9.f || player.MotionTime>=0)
            return pitch;
        const float phase=1.f+player.MotionTime;
        const float lead=Ease(0.f,.118f,phase)*(1.f-Ease(.30f,.48f,phase));
        if (lead<=0) return pitch;
        const float scale=player.Scale();
        const auto next=ServePath::At(player.Delivery,phase+.071f/ServePath::Duration(player.Delivery),scale);
        const Vec target=Vec{next.x,next.y,next.z}*(1.f/scale)-head;
        const float predicted=std::atan2(-target.y,std::hypot(target.x,std::max(.24f,target.z)));
        return pitch+(std::clamp(predicted,-1.20f,.76f)-pitch)*lead;
    }

    // Returning from the contact zone can take both yaw and pitch at
    // once. Round off the peak speed of the combined turn. The eyes
    // lead the remaining distance, without limiting ordinary pursuit.
    static float TurnFraction(float dx,float dy,float dt,float seconds)
    {
        if (seconds<=.012f || seconds>=.35f || dt<=0.f) return 1.f;
        const float angle=std::hypot(dx,dy);
        const float travel=6.2f*dt;
        const float knee=.746f*travel;
        if (angle<=knee) return 1.f;
        const float room=travel-knee,extra=angle-knee;
        const float arc=knee+room*extra/std::sqrt(room*room+extra*extra);
        const float weight=Ease(.012f,.064f,seconds)*(1-Ease(.24f,.35f,seconds));
        return 1.f-weight*(1.f-arc/angle);
    }

    // The server opens the lids for the high toss a little before
    // fixation. Hold the opening through contact, even on the first
    // frame of a seek when there is no previous gaze to filter from.
    static float TossLids(float vertical,float swing)
    {
        const float ready=Ease(-.224f,-.092f,swing)*(1.f-Ease(.06f,.149f,swing));
        return vertical+.74f*ready*(.17f-vertical);
    }

    struct LidAim
    {
        float Follow,Speed,Relax;
        float Rise{};
        float Squint(float effort) const {return effort*Relax*(1-.34f*Rise);}
        float Rate(float fixation) const {return 10.f+12.f*fixation+54.f*Rise;}
    };

    // As the gaze leaves the strings it can rise through the entire
    // aperture in a tenth of a second. Let the lid travel with the iris
    // and ease the lower rim during pursuit. The blink remains independent.
    static LidAim Aperture(const Player& p,float yaw,float pitch,float seconds,bool tracking)
    {
        const bool serve=tracking && !p.Feeding && p.Motion==0;
        const float stay=std::clamp(-pitch,-.28f,.17f);
        const float rest=serve ? TossLids(stay,seconds) : stay;
        if (!tracking || p.Feeding || p.Motion<0) return {rest,19.f,1.f};
        // Let the high toss settle before switching to pursuit. Both eyes
        // can pass the horizon in a single frame on an isolated serve seek.
        const float pickUp=serve ? Ease(.016f,.102f,seconds) : Ease(-.50f,-.184f,seconds);
        const float live=pickUp*(1-Ease(.263f,.483f,seconds));
        // The two fitted eyes have different neutral lid heights.
        const float lifted=p.Identity==7 ? .092f : .051f;
        const float wide=.031f*Ease(.04f,.31f,std::abs(yaw));
        const float release=.02f*Ease(.03f,.115f,seconds)*(1-Ease(.186f,.29f,seconds));
        // On a serve the skull is still tipped back while the eyes
        // turn steeply down. Let the lower lid descend with the globe.
        // When the gaze rises instead, ease out of the effort squint
        // faster. Neither action can hold an eye open through a blink.
        const float drop=serve ? .129f*Ease(-.18f,.128f,pitch)*(1-Ease(.105f,.274f,seconds)) : 0.f;
        // At the top of a toss the margin is already lifted. Hold that
        // limit until the eyes have started to descend. Otherwise the
        // first pursuit sample can kick the lid up before it drops.
        const float limit=serve ? .17f+.156f*Ease(.076f,.156f,seconds) : .326f;
        const float follow=std::clamp(lifted+wide+release-pitch*(pitch>0 ? .91f : 1.f)-drop,-.28f,limit);
        const float ease=.238f+.10f*Ease(-.239f,.135f,-pitch);
        const float rise=live*Ease(.073f,.288f,-pitch);
        // With the neck still extended the descent spans nearly the
        // entire lid range. Round that turn over a few extra frames.
        const float speed=19.f+(serve ? 70.f : 103.f)*live;
        return {rest+live*(follow-rest),speed,1.f-ease*live,rise};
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
