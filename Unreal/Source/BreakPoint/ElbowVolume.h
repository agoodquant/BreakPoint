#pragma once
#include "ArmSections.h"

namespace Harbour
{
// Linear blending folds the skin on the inside of a bent elbow, but
// also pulls the point of the ulna in towards the hinge. Preserve the
// back of the joint in the bisecting frame and leave the crease free.
struct ElbowVolume
{
    Frame Hinge;
    float Depth{};

    void Set(const Frame& upper,const Frame& lower)
    {
        const float cosine=.5f*(upper.front+lower.front).Length();
        Depth=.0117f*(1-Ease(.31f,.91f,cosine));
        if (Depth<=0.f) return;
        Hinge.up=(upper.up+lower.up).Unit();
        Hinge.front=(upper.front+lower.front).Unit();
        Hinge.right=Hinge.up.Cross(Hinge.front).Unit();
    }

    struct Binding
    {
        float Height{},Axial{},Turn{};

        void Fit(const ArmSections::SectionPoint& site)
        {
            const float x=site.Radial.x,z=site.Radial.z;
            constexpr float span=.184f;
            const float u=(site.Along-1.006f)/span;
            if (std::abs(u)>=1 || z>=0) return;
            const float band=1-u*u;
            Height=band*band*z*z;
            // Signed derivatives along the limb and around the hinge.
            Axial=4.f*band*u*z*z/(span*.303f);
            Turn=-2.f*x*z*band*band/.044f;
        }

        void Apply(const ElbowVolume& joint,Vec& point,Vec& normal) const
        {
            if (joint.Depth<=0 || Height<=0) return;
            const auto& f=joint.Hinge;
            point=point-f.front*(Height*joint.Depth);
            const Vec tangent=f.up.Cross(normal);
            const Vec slope=f.up*Axial+tangent*Turn;
            normal=normal+(slope-normal*slope.Dot(normal))*(normal.Dot(f.front)*joint.Depth);
        }
    };
};
}
