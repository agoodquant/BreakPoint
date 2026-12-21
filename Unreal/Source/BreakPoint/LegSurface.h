#pragma once
#include "CourtBody.h"
#include "ShortHem.h"

namespace Harbour
{
// A continuous skin coordinate from hip to ankle. It crosses the
// patella without jumping between the two bones in a bent knee.
class LegSurface
{
public:
    struct Site
    {
        int Index,Side;
        float Along,Across,Front;

        static Site Bind(int index,const BodyVertex& vertex)
        {
            const int side=int(vertex.Segment==7);
            const Vec a=vertex.PositionA,b=vertex.PositionB;
            const float t=vertex.Weight;
            const float along=-a.y+t*(1.f-b.y+a.y);
            Vec point=Mix(a,b,t);
            // The widest part of the calf sits behind the shin bone.
            point.z+=.026f*Ease(.956f,1.307f,along);
            const auto radial=Vec{point.x,0,point.z}.Unit();
            return {index,side,along,side ? radial.x : -radial.x,radial.z};
        }
    };

    struct Sample { float Clearance,Tension; };

private:
    struct Leg
    {
        Vec Origin,Up,Out,Front;
        float Lift,Press,Push;
    };
    Leg Legs[2];
    int Id;

public:
    LegSurface(const Pose& pose,const Player& player,const MuscleLoad& load) : Id(player.Identity)
    {
        for (int side:{0,1})
        {
            const int joint=4+side*3;
            const auto& axis=pose.bone[joint];
            const Vec up=axis.up.Unit();
            const Vec trail=player.Cloth.Offset(ClothMotion::LeftShort+side);
            const float push=load.Limb[joint+1].Flex;
            const Vec origin=pose.joint[joint]+trail*ShortHem::Drift+axis.front*ShortHem::Front;
            Legs[side]={origin,up,axis.right*(side ? 1.f : -1.f),axis.front,
                        (ShortHem::Slide-ShortHem::Drift)*trail.Dot(up),load.Limb[joint].Flex,push};
        }
    }

    Sample At(const Site& site,Vec position) const
    {
        const auto& leg=Legs[site.Side];
        const float pressure=leg.Press+(leg.Push-leg.Press)*Ease(.981f,1.22f,site.Along);
        if (site.Along>=.96f) return {.06f,pressure};
        // Measure each vertex below the moving edge, not a horizontal
        // plane in court space. The vent lets in a little more light.
        const Vec local=position-leg.Origin;
        const float x=local.Dot(leg.Out),z=local.Dot(leg.Front);
        const float inv=1.f/std::sqrt(std::max(.0001f,x*x+z*z));
        return {-local.Dot(leg.Up)-ShortHem::Depth(x*inv,z*inv,Id)+leg.Lift,pressure};
    }
};
}
