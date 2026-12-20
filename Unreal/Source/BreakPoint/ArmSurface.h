#pragma once
#include "CourtBody.h"
#include "LightCapsule.h"
#include "SleeveFit.h"
#include "WristFit.h"

namespace Harbour
{
// Material coordinates for the fitted arm. The skin UVs are cut into
// islands. This second coordinate system runs from shoulder (0) through
// elbow (1) to wrist (2), including the blended vertices at the hinge.
class ArmSurface
{
public:
    struct Site
    {
        int Index,Side;
        float Along,Across,Front;

        static Site Bind(int index,const BodyVertex& v)
        {
            const bool forearm=v.Segment==11 || v.Segment==14;
            const Vec p=forearm ? v.PositionA : Mix(v.PositionA,v.PositionB,v.Weight);
            const Vec n=forearm ? v.NormalA : Mix(v.NormalA,v.NormalB,v.Weight);
            const float u=(forearm ? 1.f : v.Weight)-p.y;
            // Project the two sides instead of unwrapping an angle.
            // A triangle crossing the inner arm has no polar seam.
            const Vec radial=Vec{p.x+.036f*n.x,0,p.z+.036f*n.z}.Unit();
            return {index,int(v.Segment>=13),std::clamp(u,0.f,2.2f),radial.x,radial.z};
        }
    };

    struct Sample
    {
        float Shadow,Tension,Clearance;
    };

private:
    struct Arm
    {
        Vec Wrist,Up;
        LightCapsule Biceps,Forearm;
        float Flex,Extension,Grip;
        Arm(const BodyPose& body,const MuscleLoad& load,int i)
            : Wrist(body.Parts[i+2].Origin),Up(body.Parts[i+1].Normal.up),
              Biceps(Mix(body.Parts[i].Origin,body.Parts[i+1].Origin,.27f),
                     Mix(body.Parts[i].Origin,body.Parts[i+1].Origin,.85f),.058f),
              Forearm(Mix(body.Parts[i+1].Origin,Wrist,.18f),Wrist,.044f),
              Flex(load.Limb[i].Flex),Extension(load.Limb[i].Extend),
              Grip(std::min(1.f,load.Limb[i+1].Grip*.79f+.21f*load.Limb[i+1].Extend)) {}
    };
    Arm Arms[2];
    LightCapsule Head,Handle;
    const SleeveFit& Sleeves;

public:
    ArmSurface(const Pose& pose,const BodyPose& body,const MuscleLoad& load,const SleeveFit& sleeves)
        : Arms{Arm(body,load,10),Arm(body,load,13)},
          Head(pose.joint[3]-pose.bone[3].up*.057f,pose.joint[3]+pose.bone[3].up*.046f,.095f),
          Handle(pose.joint[16]+pose.bone[16].up*RacketGeometry::Butt,
                 pose.joint[16]+pose.bone[16].up*.161f,RacketGeometry::Radius),
          Sleeves(sleeves) {}

    Sample At(const Site& site,Vec p,Vec n) const
    {
        const auto& nearArm=Arms[site.Side];
        const auto& other=Arms[1-site.Side];
        const auto& edge=Sleeves.Band[site.Side];
        const float u=site.Along;
        const float wrist=(p-nearArm.Wrist).Dot(nearArm.Up)-WristFit::Start;
        const float band=std::max(-wrist,wrist-WristFit::Width);
        const float sleeve=(p-edge.Centre).Dot(edge.Axis);
        // Interpolate signed distances, then soften the shadow in the
        // pixel shader. Even a sparse ring can carry a millimetre hem.
        float clearance=u<1.09f ? sleeve : band;
        if (u>2.04f) clearance+=.055f*Ease(2.04f,2.16f,u);
        float blocked=0.f;
        if (u<1.84f)
        {
            const float opposite=std::max(other.Biceps.Cover(p,n),other.Forearm.Cover(p,n));
            const float folded=u<1 ? nearArm.Forearm.Cover(p,n) : nearArm.Biceps.Cover(p,n);
            blocked=.65f*opposite+.67f*Head.Cover(p,n)+.54f*folded*Ease(.024f,.159f,std::abs(u-1));
        }
        if (u>1.56f) blocked+=.78f*Handle.Cover(p,n);
        blocked+=.158f*Ease(.24f,.97f,-n.y);
        const float flexor=.5f+.5f*site.Front;
        const float upper=nearArm.Flex*flexor+nearArm.Extension*(1.f-flexor);
        const float lower=Ease(.95f,1.27f,u);
        return {std::min(.9f,blocked),upper+(nearArm.Grip-upper)*lower,clearance};
    }
};
}
