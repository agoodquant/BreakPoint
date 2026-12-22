#pragma once
#include "StrokeExpression.h"
#include "ContactGaze.h"
#include "JawClearance.h"

namespace Harbour
{
// Rates are in radians per second. The gaze target and the torso are independent
// so a quick glance leads the slower turn of the head, including on a high toss.
struct PlayerFocus
{
    float Yaw{},Pitch{},EyesX{},EyesY{},Blink{},Exertion{},Perspiration{};
    float Vergence{},Squint{},LidFollow{},Breath{},Reaction{};
    float Roll{},Brow{},Composure{},Brace{};
    float SurfaceTime=-1.f;
    bool Initialized=false;
    StrokeExpression Actions{};
    Vec CheekLag{};
    bool operator==(const PlayerFocus&) const=default;

    Frame Orientation() const
    {
        Frame look=Frame::Torso(Yaw,Pitch);
        const float s=std::sin(Roll),c=std::cos(Roll);
        return {look.right*c+look.up*s,look.up*c-look.right*s,look.front};
    }

    // The skull rotates around the upper cervical joint, below and
    // behind the gaze origin. During a serve the shoulders tilt under
    // that joint. A head fixed in court space stretches the throat.
    static Vec Socket(const Frame& head)
    {
        return head.up*.057f+head.front*.018f;
    }

    static Vec EyeOrigin(const Pose& pose,const Frame& head,float brace)
    {
        const auto& chest=pose.bone[1];
        const Vec base=JawClearance::Base(pose);
        const Vec pivot=Socket(head);
        const Vec animated=pose.joint[3]-pivot-base;
        // Looking up rolls the skull back about the ears. Keep the
        // visible nape short while the tossing shoulder is raised.
        const float up=Ease(.135f,.664f,head.front.y);
        const Vec support=chest.up*.043f+Vec{0,.042f,0}+head.front*(.014f-.038f*up);
        const float stretch=Ease(.085f,.145f,animated.Length());
        Vec neck=Mix(animated,support,.24f+.69f*std::max(stretch,up));
        // As the hitting shoulder comes up under the ear, the head
        // tips toward the free shoulder. Keep the eyes on the lob and
        // keep the pivot on the same bounded neck as every other pose.
        neck=neck-(chest.right*.049f+chest.front*.027f)*pose.HeadClearance;
        const float reach=neck.Length(),limit=.099f-.035f*up;
        if (reach>limit) neck=neck*(limit/reach);
        // Settle between the shoulders on a low strike. Keep the
        // service reach and the independent gaze on the toss.
        const Vec forward=Vec{head.front.x,0,head.front.z}.Unit();
        // Leave space under the jaw and bring the skull into the
        // shoulder girdle. Keep the service tilt, where the nape is
        // already compressed. The collar stays on the torso.
        const float seat=Ease(.049f,.084f,neck.y)*(1-up);
        const float lower=std::min(.0198f*seat,std::max(0.f,neck.y-.0501f));
        neck=neck+forward*(.0097f*seat)-Vec{0,lower,0};
        neck=neck+(forward*.011f-Vec{0,.011f,0})*(brace*(1-up));
        return base+JawClearance::Seat(pose,head,neck,brace)+pivot;
    }

    static void SeatHead(Pose& pose,float brace=0)
    {
        pose.joint[3]=EyeOrigin(pose,pose.bone[3],brace);
    }

    // Use the original time on the stroke timeline even after a seek,
    // pause or camera change. A sub-frame seek interpolates the gaze.
    static PlayerFocus Blend(const PlayerFocus& a,const PlayerFocus& b,float t)
    {
        PlayerFocus view=a;
        view.Actions.Blend(b.Actions,t);
        view.CheekLag=Mix(a.CheekLag,b.CheekLag,t);
        for (auto channel : {&PlayerFocus::Yaw,&PlayerFocus::Pitch,&PlayerFocus::EyesX,&PlayerFocus::EyesY,
             &PlayerFocus::Blink,&PlayerFocus::Exertion,&PlayerFocus::Perspiration,&PlayerFocus::Vergence,
             &PlayerFocus::Squint,&PlayerFocus::LidFollow,&PlayerFocus::Breath,&PlayerFocus::Reaction,
             &PlayerFocus::Roll,&PlayerFocus::Brow,&PlayerFocus::Composure,&PlayerFocus::Brace,
             &PlayerFocus::SurfaceTime})
            view.*channel+=(b.*channel-a.*channel)*t;
        return view;
    }

    static float Clock(float seconds,int id,bool away)
    {
        return seconds+(away?2.73f:0.f)+.31f*id;
    }

    static float BlinkAt(float seconds)
    {
        const float phase=std::fmod(seconds,8.25f);
        auto blink=[&](float start)
        {
            const float t=phase-start;
            return Ease(0,.074f,t)*(1-Ease(.098f,.216f,t));
        };
        return blink(1.57f)+blink(5.08f)+.7f*blink(5.40f);
    }

    void Track(const Player& player,Pose& pose,Vec ball,bool visible,bool away,bool portrait,float time,float dt)
    {
        // Use the same recorded breathing phase as the shirt. Pausing,
        // scrubbing or looping a shot cannot advance a blink on its own.
        const bool fitted=StrokeExpression::Fitted(player.Identity);
        const float phase=fitted && !portrait && player.Cloth.Warm ? player.Cloth.Clock : time;
        const float clock=Clock(phase,player.Identity,away);
        const float previousTime=SurfaceTime;
        SurfaceTime=fitted && !portrait ? clock : -1.f;
        const float sign=away?-1.f:1.f;
        Vec delta{(ball.x-player.X)*sign*player.Hand,ball.y,(ball.z-player.Z)*sign};
        delta=delta*(1.f/player.Scale());
        delta=delta-pose.joint[3];
        // The ball is already several metres away while the shoulders
        // finish rotating. Keep the gaze near the strike for a short
        // dwell, then pick up the flight again without a head snap.
        float fixation=0;
        if (fitted && !portrait && visible && player.Motion>=0)
        {
            const auto aim=ContactGaze::Aim(player,pose.joint[3],delta,SwingArc::Seconds(player));
            fixation=aim.Fixation;
            delta=aim.Target;
        }
        else if (player.Motion>0 && !portrait && visible && !player.Feeding)
        {
            const float strikeTime=SwingArc::Seconds(player);
            const float hold=Ease(-.047f,.011f,strikeTime)*(1-Ease(.071f,.207f,strikeTime));
            const float fix=hold*(1-player.VolleyPose)*(1-player.HighPose);
            delta=Mix(delta,StrikeZone::Center(player)-pose.joint[3],fix);
        }
        const float depth=std::max(.24f,delta.z);
        float yaw=0,pitch=0;
        if (portrait)
        {
            // A glance settles on a new target before the head catches up.
            // Keep the individual fixation still between changes.
            const float glance=Ease(-.072f,.066f,std::sin(clock*1.12f-.6f));
            const float settle=Ease(.24f,.315f,std::sin(clock*2.86f));
            yaw=(-.492f+.242f*glance+.018f*settle+.023f*std::cos(player.Identity*2.2f))*player.Hand;
            pitch=-.039f+.047f*glance+.009f*std::sin(clock*1.61f)+.013f*settle;
            if (fitted)
            {
                // The lineup camera is just above the eyes, on the
                // player's left. Return to its lens between glances.
                yaw=(-.518f+.142f*glance+.013f*settle)*player.Hand;
                pitch=-.058f+.018f*glance+.011f*std::sin(clock*1.61f);
            }
        }
        else if (visible && delta.z>-.25f)
        {
            const float dist=std::sqrt(delta.x*delta.x+depth*depth);
            yaw=std::clamp(std::atan2(delta.x,depth),-1.06f,1.06f);
            pitch=std::clamp(std::atan2(-delta.y,dist),-1.20f,.76f);
            if (player.Motion==0 && delta.y>0) yaw*=.52f;
        }
        const RecoveryPose after(player);
        if (after.Rest>0 && !portrait)
        {
            yaw+=(.18f*std::sin(2.3f*after.Time)-yaw)*after.Rest;
            yaw-=.564f*after.Carry;
            if (fitted && player.Walking && player.Reaction>0)
            {
                // Glance towards the sideline before stepping around.
                // The eyes lead the turn, then stay with that section
                // of the crowd as the shoulders pass underneath.
                const float bend=std::abs(player.WalkHeading);
                const float cheer=Ease(.46f,.84f,player.Reaction);
                const float look=after.Rest*Ease(.59f,.846f,after.Time)*(1-Ease(1.89f,2.81f,after.Time))*
                    Ease(.39f,1.64f,bend)*(.54f+.46f*cheer);
                const float stand=std::copysign(std::min(1.49f,.38f+.424f*bend),player.WalkHeading);
                const float glance=std::clamp(stand-player.WalkYaw,-1.036f,1.036f);
                yaw+=(glance-yaw)*look;
                pitch-=.137f*look*(1-.66f*after.Nod);
            }
            pitch+=(.051f-pitch)*after.Rest+.32f*after.Loss-.094f*after.Win+.309f*after.Nod+
                   .103f*after.Exhale+.134f*after.Snap;
            // Use the posed racket so the eyes follow it down as the
            // wrist rolls away. Pitch is positive below the horizon.
            if (after.Strings>0)
            {
                const Vec target=pose.StringCentre()-pose.joint[3];
                yaw+=(std::atan2(target.x,std::max(.24f,target.z))-yaw)*after.Strings;
                const float down=std::atan2(-target.y,std::max(.24f,std::hypot(target.x,target.z)));
                pitch+=(std::min(.91f,down)-pitch)*after.Strings;
            }
        }
        const float drive=player.Motion>=0?1-Ease(.07f,.48f,std::abs(player.MotionTime)):0;
        const float coil=std::atan2(pose.bone[1].front.x,pose.bone[1].front.z);
        const float headX=portrait ? yaw*.68f :
            std::clamp(.13f*coil+(.69f+.071f*fixation)*yaw,coil-1.24f,coil+1.24f);
        const float swing=player.Motion>=0 ? SwingArc::Seconds(player) : 1.f;
        const float load=Ease(-.454f,-.18f,swing)*(1-Ease(.062f,.275f,swing));
        const float low=1-Ease(1.17f,1.97f,player.HitHeight);
        const float chin=!portrait && player.Motion>0 && !player.Feeding ?
            load*(1-player.HighPose)*(.33f+.67f*low) : 0.f;
        const bool trackingBall=fitted && !portrait && visible;
        const float targetPitch=trackingBall ? ContactGaze::TossPitch(player,pose.joint[3],pitch) : pitch;
        // Tip the visor up on high balls. The eyes counter-rotate in
        // the actual sockets below, keeping the same fixation point.
        const float clearance=trackingBall && player.Description().Hair==Haircut::Cap ?
            .182f*Ease(.15f,.67f,-targetPitch)*(1.f-after.Rest) : 0.f;
        const float headY=portrait ? .034f+pitch*.38f+.028f*std::sin(clock*1.33f) :
            targetPitch*(.69f+.06f*fixation*Ease(.32f,.71f,-targetPitch))+
            chin*(.106f-.045f*Ease(.31f,.67f,pitch))-clearance;
        const float step=std::clamp(dt,0.f,.12f);
        auto move=[&](float from,float to,float rate)
        {
            return Initialized ? from+(to-from)*(1-std::exp(-rate*step)) : to;
        };
        const float followThrough=trackingBall ? Ease(.032f,.115f,swing)*(1-Ease(.191f,.331f,swing)) : 0.f;
        const float settle=12.f+3.f*followThrough;
        const float nextYaw=move(Yaw,headX,portrait?3.8f:settle+4.f*fixation);
        const float nextPitch=move(Pitch,headY,portrait?3.2f:settle+2.f*fixation);
        const float turn=trackingBall && Initialized ?
            ContactGaze::TurnFraction(nextYaw-Yaw,nextPitch-Pitch,step,swing) : 1.f;
        Yaw=turn<1 ? Yaw+(nextYaw-Yaw)*turn : nextYaw;
        Pitch=turn<1 ? Pitch+(nextPitch-Pitch)*turn : nextPitch;
        Brace=move(Brace,chin,14.f);
        // Bank slightly on wide balls. Opposite rotation in the sockets
        // keeps the gaze directed at the ball as the head inclines.
        const float habit=std::cos(.6f+player.Identity*1.92f);
        const float bank=portrait ? .047f*habit+.023f*std::sin(.91f*clock) :
            std::clamp(.286f*pose.bone[1].right.y+.037f*coil*(1-drive)-.059f*yaw,-.149f,.149f);
        Roll=move(Roll,bank,portrait?3.3f:9.1f);
        const float dx=yaw-Yaw,dy=pitch-Pitch;
        const float pursuit=33.f+12.f*(fixation+followThrough);
        float horizontal=dx-Roll*dy,vertical=dy+Roll*dx;
        const auto head=Orientation();
        if (fitted && !portrait && visible && delta.z>-.25f)
        {
            // Measure both angles in the tilted socket frame. Subtracting
            // yaw and pitch is only accurate when looking near the horizon.
            const Vec ray=delta+pose.joint[3]-EyeOrigin(pose,head,Brace);
            const float side=head.right.Dot(ray),ahead=head.front.Dot(ray);
            const float follow=1-after.Rest;
            horizontal+=follow*(std::atan2(side,ahead)-horizontal);
            vertical+=follow*(std::atan2(-head.up.Dot(ray),std::hypot(side,ahead))-vertical);
        }
        EyesX=move(EyesX,std::clamp(horizontal,-.36f,.36f),pursuit);
        EyesY=move(EyesY,std::clamp(vertical,fitted?-.387f:-.31f,.31f),pursuit);
        const float tracking=fitted && !portrait && visible ? std::max(drive,.9f*player.ReturnLoad) : drive;
        Blink=BlinkAt(clock)*(1-std::clamp(tracking,0.f,1.f));
        if (fitted && !portrait)
        {
            // Suppress a reflex as the ball arrives. A long point
            // releases that tension at the nod or the downward glance.
            const float protect=load*(1-after.Rest);
            Blink*=1-protect;
            const float rest=after.Time-(player.Reaction<0 ? 1.204f : 1.626f);
            const float release=Ease(0,.064f,rest)*(1-Ease(.082f,.192f,rest));
            const float pause=Ease(.59f,.802f,std::abs(player.Reaction))*after.Rest;
            Blink=std::max(Blink,pause*release);
        }
        const bool watching=!portrait && visible && delta.z>-.1f;
        // Record inverse viewing distance in metres. Each eye uses its
        // own measured offset from the midline when aiming at the ball.
        float close=watching ? (1-after.Rest)/std::max(.32f,delta.Length()) : .0833f;
        if (after.Strings>0 && !portrait)
        {
            const float distance=(pose.StringCentre()-pose.joint[3]).Length()*player.Scale();
            close+=(1/std::max(.32f,distance)-close)*after.Strings;
        }
        Vergence=move(Vergence,close,20.f);
        const float tension=portrait?.079f+.027f*habit+.032f*std::sin(1.42f*clock):
            .077f+.087f*player.ReturnLoad+.088f*drive+.054f*after.Win+.047f*player.Effort+.052f*Brace;
        const auto lids=ContactGaze::Aperture(player,EyesX,EyesY,swing,trackingBall);
        const float narrow=fitted && !portrait ? ContactGaze::Narrow(tension,fixation,EyesY) : tension;
        Squint=move(Squint,lids.Squint(narrow),lids.Rate(fixation));
        LidFollow=move(LidFollow,lids.Follow,lids.Speed);
        const float inhale=.5f+.5f*std::sin(clock*2.31f+.17f*std::sin(.78f*clock));
        const float effort=portrait ? 0.f : player.Effort;
        const float exhale=player.Motion>=0 && !portrait && !player.Feeding ?
            Ease(-.032f,.054f,swing)*(1-Ease(.112f,.297f,swing)) : 0;
        Breath=move(Breath,std::min(1.f,(.34f+.34f*inhale+.32f*after.Rest+.22f*effort)*(1-.72f*drive)+
                            .63f*exhale),6.f+7.f*exhale);
        Reaction=move(Reaction,after.Win-after.Loss,9.5f);
        const float lift=Ease(.48f,.94f,std::sin(clock*1.13f+.72f));
        Brow=move(Brow,portrait ? habit*(.39f+.51f*lift) : .25f*habit*after.Rest,5.3f);
        Composure=move(Composure,portrait ? .39f+.21f*habit+.21f*lift : 0.f,4.3f);
        Exertion=move(Exertion,std::max({drive,after.Win*.63f,.54f*effort}),11.f);
        Perspiration=std::clamp(.14f+player.Fatigue*1.64f,.14f,1.f);
        if (fitted && !portrait)
            Perspiration=std::clamp(.188f+player.Fatigue*1.32f+.42f*effort,.188f,1.f);
        pose.bone[3]=head;
        const auto prior=Actions;
        Actions.Sample(player,pose,after,phase,portrait,Composure);
        if (Initialized && previousTime>=0 && SurfaceTime>=0)
            Actions.Follow(prior,SurfaceTime-previousTime);
        if (fitted) Actions.Lids(Blink,Squint,LidFollow);
        CheekLag=fitted && !portrait ? player.Tissue.CheekLag(Actions[FaceAction::Clench]) : Vec{};
        Initialized=true;
    }
};
}
