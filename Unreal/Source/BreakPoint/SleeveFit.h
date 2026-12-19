#pragma once
#include "BodyPose.h"
#include "MuscleLoad.h"

namespace Harbour
{
// The ribbed edge runs around the arm like a tape measure. Support
// planes make a convex outline even as the biceps shortens, and still
// fit an arm whose centre is offset from the skeleton. All distances
// are in player space. They scale with the rest of the mesh.
struct SleeveFit
{
    struct Contour
    {
        static constexpr int Count=16;
        Vec Centre,Axis;
        float Length{};
        Vec Direction[Count];
        float Support[Count];

        void Begin(const LimbBasis& arm,float tension,float reach)
        {
            Axis=arm.Normal.up*-1.f;
            Length=.169f-.0106f*tension-.0051f*reach;
            Centre=arm.Origin+Axis*Length;
            for (int i=0;i<Count;++i)
            {
                const float a=2*Pi*i/Count;
                Direction[i]=arm.Normal.right*std::cos(a)+arm.Normal.front*std::sin(a);
                Support[i]=.046f;
            }
        }
        void Include(Vec point)
        {
            const Vec d=point-Centre;
            // Taper the influence of neighbouring rows. A hard bin at
            // the seam pops as the sleeve rides up on a high volley.
            const float axial=std::abs(d.Dot(Axis));
            if (axial>.039f) return;
            const float taper=.82f*std::max(0.f,axial-.006f);
            for (int i=0;i<Count;++i)
                Support[i]=std::max(Support[i],d.Dot(Direction[i])-taper);
        }
        float Radius(Vec radial,float lag,float force) const
        {
            float r=.078f;
            for (int i=0;i<Count;++i)
            {
                const float co=radial.Dot(Direction[i]);
                if (r*co>Support[i]) r=Support[i]/co;
            }
            // Gravity leaves more ease underneath. On a hard drive the
            // binding pulls slightly tighter against the moving skin.
            return r+.0037f-.00105f*radial.y-.00076f*force+
                   std::clamp(.14f*lag,-.00046f,.0013f);
        }
    };
    Contour Band[2]{};

    template<class Mesh,class Position>
    void Measure(const BodyPose& pose,const MuscleLoad& load,const Mesh& mesh,Position position)
    {
        for (int side:{0,1})
        {
            auto& band=Band[side];
            band.Begin(pose.Parts[10+3*side],load.Shoulder[side],load.Reach[side]);
            for (const auto edge:mesh.Cuff[side])
            {
                const Vec a=position(edge.From),b=position(edge.To);
                const float h=(a-band.Centre).Dot(band.Axis);
                const float k=(b-band.Centre).Dot(band.Axis);
                if (h>.039f || k<-.039f) continue;
                const float u=k-h>.00001f ? std::clamp(-h/(k-h),0.f,1.f) : .5f;
                band.Include(Mix(a,b,u));
            }
        }
    }
};
}
