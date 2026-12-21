#pragma once
#include "SwingRoomTest.h"

// Project the racket butt, top of the tape and the second hand
// independently of the sightline solver. All distances here are metres.
void CheckHandView(const CloseUpLens& lens,const Rig& rig,const Moment& m,int side,int tick,int hit)
{
    const auto& p=m.Players[side];
    Pose pose;
    pose.Sample(rig,p);
    if (p.Motion>0 && !p.Feeding)
    {
        const SwingRoomTest room(pose,p);
        Check(room.Grip>0 && room.Hoop>0 && room.Wrist>0,
              "both wrists and the racket clear the shorts in the stroke close-up");
    }
    const auto world=[&](Vec v)
    {
        const float end=side ? -1.f : 1.f;
        const auto q=Frame::Torso(p.WalkYaw).Apply(v)*p.Scale();
        return Vec{p.X+end*p.Hand*q.x,q.y,p.Z+end*q.z};
    };
    const auto& hand=pose.joint[16];
    const auto shaft=pose.bone[16].up;
    const auto grip=world(hand+shaft*.024f);
    const auto shot=lens.HandsAt(float(tick),p.Scale());
    const auto panel=lens.HandsAt(float(tick),p.Scale(),true);
    const auto axis=(shot.Focus-shot.Eye).Unit();
    const auto across=Vec{0,1,0}.Cross(axis).Unit();
    const auto up=axis.Cross(across);
    const float half=std::tan(shot.Fov*Pi/360.f);
    const float safe=std::tan(panel.Fov*Pi/360.f)*9.f/16.f;
    const auto fits=[&](Vec point,float radius)
    {
        const auto ray=world(point)-shot.Eye;
        const float depth=ray.Dot(axis)-radius;
        return depth>0 && std::abs(ray.Dot(across))+radius<.96f*half*depth &&
               std::abs(ray.Dot(up))+radius < std::min(.96f*half*9.f/16.f,.68f*safe)*depth;
    };
    Check((grip-lens.GripAt(float(tick))).Length()<.0001f && (grip-shot.Focus).Length()<=.0241f,
          "focus stays on the moving grip through the wrist change");
    Check(shot.Eye==panel.Eye && shot.Focus==panel.Focus && shot.Fov>8.f && shot.Fov<16.f &&
          safe>1.25f*half*9.f/16.f && shot.Eye.y>.4f,"keep the same seat when hiding the controls");
    Check(fits(hand,.071f) && fits(hand+shaft*RacketGeometry::Butt,.021f) &&
          fits(hand+shaft*RacketGeometry::TrimTop,.021f),"see the hand and the whole wrap above the timeline");
    if (p.TwoHands() && std::abs(tick-hit)<9)
        Check(fits(pose.joint[12],.05f),"see both hands throughout a two-handed contact");
    if (shot.Eye.z*grip.z<0)
    {
        const float t=grip.z/(grip.z-shot.Eye.z);
        Check(Mix(grip,shot.Eye,t).y>1.05f,"low volleys stay clear of the net");
    }
    const auto halfFrame=lens.HandsAt(tick+.5f,p.Scale());
    Check((halfFrame.Eye-shot.Eye).Length()<.073f &&
          axis.Dot((halfFrame.Focus-halfFrame.Eye).Unit())>std::cos(.015f),
          "no angle jump on a moving hand");
    const auto direction=(world(hand+shaft)-world(hand)).Unit();
    Check(direction.Dot((shot.Eye-grip).Unit())<.964f,"keep the hoop off the moving hand during preparation");
    if (std::abs(tick-hit)<=12)
    {
        const float aligned=std::abs(axis.Dot(direction));
        Check(aligned<.96f,"the camera sees across the shaft through contact");
    }
}

void CheckHandButtons(Session& match)
{
    for (auto size:{std::pair{1024,768},std::pair{1280,720},std::pair{1920,1080},std::pair{3440,1440}})
    {
        MenuLayout layout(match,float(size.first),float(size.second));
        for (const auto action:{MenuAction::HandCam,MenuAction::Framing,MenuAction::NextHit,MenuAction::Camera})
        {
            const auto b=layout[action];
            Check(b.W>95 && b.H>=42 && b.X>0 && b.X+b.W<layout.W,"framing buttons in bounds");
            for (const auto inset:{.03f,.5f,.97f})
            {
                const auto res=layout.HitTest((b.X+b.W*inset)*layout.Scale,(b.Y+b.H*inset)*layout.Scale);
                Check(res.Action==action,"reachable camera controls across window shapes");
            }
        }
    }
}
