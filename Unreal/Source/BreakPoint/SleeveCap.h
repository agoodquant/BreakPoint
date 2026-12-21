#pragma once
#include "TennisRig.h"

namespace Harbour
{
// The opening is cut from horizontal rows of the chest. The cuff is
// circular. Do not carry four corners down a flexing upper arm.
struct SleeveCap
{
    Vec Spread{};
    float Curve=1,Relief=1;

    template<class Kit>
    static SleeveCap Fit(const Kit& kit,int side,int i,Vec start,float span)
    {
        // Average offsets along the actual opening, across its wrap.
        // No shrinkage on either binding. Each strip uses the same
        // undisplaced shoulder ring, even when both arms run in parallel.
        constexpr int radius=Kit::Close?7:4;
        const auto offset=[&](int k)
        {
            const int j=(i+k+Kit::Loop)%Kit::Loop;
            return kit.Vertices[Kit::Opening(side,j)].Position-start;
        };
        Vec spread{};
        for (int k=1;k<=radius;++k)
            spread=spread+(offset(-k)+offset(k))*float(radius+1-k);
        const float reach=Ease(.063f,.183f,span);
        return {spread*(1.f/float((radius+1)*(radius+1))),.48f+.52f*reach,.11f+.89f*reach};
    }

    Vec Shape(Vec start,Vec end,Vec arch,Vec wrinkle,float t) const
    {
        // Short strips on the inside of a turn run out of room for
        // deep folds. Keep the shading of a tuck with less displacement.
        const float carry=Ease(0.f,.231f,t)*(1-t)*(1-t)*(1+2*t);
        return Mix(arch,Mix(start,end,t),1-Curve)+Spread*carry+wrinkle*Relief;
    }

    template<class Kit>
    static void Smooth(Kit& kit,int side)
    {
        // Separable bends along the knit and around each ring. Read
        // both neighbours from the same pass. Leave the cuff and all
        // its trim rows in the fitted plane of the moving arm.
        constexpr int rows=Kit::SleeveRows,count=Kit::Loop;
        const auto at=[&](int j,int i)->Vec&
        {
            return kit.Vertices[Kit::Sleeve(side,j,i)].Position;
        };
        constexpr int passes=Kit::Close ? 4 : 1;
        for (int i=0;i<count;++i)
        {
            const float under=1-Ease(-.92f,.52f,std::cos(2*Pi*i/count));
            const auto start=kit.Vertices[Kit::Opening(side,i)].Position;
            for (int step=0;step<passes;++step)
            {
                Vec prior=start;
                for (int j=0;j<rows-4;++j)
                {
                    Vec& v=at(j,i);
                    const Vec before=v;
                    const float weight=(.12f+.29f*under)*(1-Ease(.45f,.78f,(j+1.f)/rows));
                    v=v+((prior-v)+(at(j+1,i)-v))*weight;
                    prior=before;
                }
            }
        }
        for (int j=0;j<rows-4;++j)
        {
            const float weight=.285f*(1-Ease(.31f,.79f,(j+1.f)/rows));
            for (int step=0;step<passes;++step)
            {
                const Vec first=at(j,0);
                Vec prior=at(j,count-1);
                for (int i=0;i<count;++i)
                {
                    Vec& v=at(j,i);
                    const Vec before=v;
                    const Vec next=i+1<count ? at(j,i+1) : first;
                    v=v+((prior-v)+(next-v))*weight;
                    prior=before;
                }
            }
        }
    }
};
}
