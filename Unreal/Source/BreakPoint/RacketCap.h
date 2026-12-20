#pragma once
#include "ClubAssets.h"

namespace Harbour
{
// The overgrip in Player.bin is an open tube. Close it with the flared
// end of the handle and a recessed badge. Reuse the two existing paints
// and the racket bone, including on the mirrored player.
struct RacketCap
{
    static constexpr int Sides=16;
    static void Fit(Athlete& model)
    {
        if (model.parts.size()<=8) return;
        auto& graphite=model.parts[8];
        auto& chalk=model.parts[4];
        const Vec origin=model.rig.bind[16]+Vec{0,RacketGeometry::Butt,0};
        const Vec out{0,-1,0};
        auto add=[&](Section& section,Vec p,Vec normal)
        {
            SkinVertex v;
            v.point=origin+p;
            v.normal=normal;
            v.primary=16;
            section.vertices.push_back(v);
        };

        // Match the sixteen sides of the white grip. The outside edge
        // rolls over into the flat lip and steps back down to the badge.
        int previous=-1;
        auto ring=[&](float radius,float depth,float slope)
        {
            const int first=int(graphite.vertices.size());
            for (int i=0;i<Sides;++i)
            {
                const float a=i*(2*Pi/Sides);
                const Vec radial{std::cos(a),0,std::sin(a)};
                add(graphite,radial*radius+out*depth,(out+radial*slope).Unit());
                if (previous<0) continue;
                const int j=(i+1)%Sides;
                graphite.indices.insert(graphite.indices.end(),
                    {previous+i,previous+j,first+i,first+i,previous+j,first+j});
            }
            previous=first;
        };
        ring(RacketGeometry::Radius,0,5.f);
        ring(.02155f,.00127f,.85f);
        ring(.02039f,.00176f,0);
        ring(.01848f,.00176f,0);
        ring(.01785f,.0011f,-.4f);
        ring(.01738f,.001f,0);
        const int hub=int(graphite.vertices.size());
        add(graphite,out*.001f,out);
        for (int i=0;i<Sides;++i)
            graphite.indices.insert(graphite.indices.end(),{hub,previous+i,previous+(i+1)%Sides});

        // The same three slashes as the cap and chest. The ink sits
        // above the insert but below the moulded lip.
        for (int i:{-1,0,1})
        {
            const Vec center=out*.0014f+Vec{.00635f*i,0,0};
            const Vec along{.0032f,0,.0093f},across{.0019f,0,0};
            const int a=int(chalk.vertices.size());
            for (Vec corner:{center-along-across,center-along+across,center+along+across,center+along-across})
                add(chalk,corner,out);
            chalk.indices.insert(chalk.indices.end(),{a,a+1,a+2,a,a+2,a+3});
        }
    }
};
}
