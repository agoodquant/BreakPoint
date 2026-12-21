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
    // In Player.bin the contact solve is measured from the middle of
    // the gripping hand. Move only the unused tail, leaving the hoop,
    // the string pocket and both hands in precisely the same place.
    static void FitHandle(Athlete& model)
    {
        const Vec centre=model.rig.bind[16];
        constexpr float base=RacketGeometry::Butt;
        constexpr float neck=base+.0119f;
        constexpr float shaft=.017f;
        for (auto& v:model.parts[4].vertices)
        {
            if (v.primary!=16) continue;
            const auto p=v.point-centre;
            if (p.y>=0.f) continue;
            // The source cylinder has three bottom rings. The short lip
            // at the heel leads into a bevel and the full-width overgrip.
            const bool lip=p.y<-.101f;
            const bool shoulder=p.y<-.09f;
            const float r=shoulder ? RacketGeometry::Radius : shaft;
            const float y=lip ? base : shoulder ? base+.0042f : neck;
            const Vec radial=Vec{p.x,0,p.z}.Unit();
            v.point=centre+radial*r+Vec{0,y,0};
            v.normal=lip ? radial : (radial+Vec{0,.208f,0}).Unit();
        }
        if (model.parts.size()<=9) return;
        // The winding shares its grey paint with the tennis strings.
        // Compress the old overlap down to the new bevel at the heel.
        for (auto& v:model.parts[9].vertices)
        {
            if (v.primary!=16) continue;
            const float old=v.point.y-centre.y;
            if (old>=.18f) continue;
            constexpr float top=.117f,start=-.091f;
            constexpr float scale=(top-neck)/(top-start);
            v.point.y=centre.y+top+(old-top)*scale;
            v.normal.y/=scale;
            v.normal=v.normal.Unit();
        }
    }

    static void Fit(Athlete& model)
    {
        if (model.parts.size()<=8) return;
        FitHandle(model);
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
        ring(.02005f,.00127f,.85f);
        ring(.01889f,.00176f,0);
        ring(.01698f,.00176f,0);
        ring(.01635f,.0011f,-.4f);
        ring(.01588f,.001f,0);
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
