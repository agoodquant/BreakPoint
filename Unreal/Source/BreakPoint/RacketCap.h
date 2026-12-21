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
    // The seam runs once around a unit circle. Keep the spoke as a pair
    // through interpolation so a triangle spanning -pi and pi never jumps.
    // Height here is 185 mm from butt to trim, including the flared heel.
    static Vec Wrap(Vec p)
    {
        const auto axis=Vec{p.x,0,p.z}.Unit();
        return {axis.x,axis.z,(p.y-RacketGeometry::Butt)/(RacketGeometry::TrimTop-RacketGeometry::Butt)};
    }

    static bool OnTape(Vec p)
    {
        return p.y>=RacketGeometry::Butt-.0001f && p.y<=RacketGeometry::TrimTop;
    }

    // The old grip spans the entire hand with two rows. Interpolate
    // the middle of that cylinder at finger-pad spacing. The flared heel
    // and the trim at the top keep their original material boundaries.
    static void DivideGrip(Section& chalk,Vec centre,float bottom,float radius)
    {
        constexpr float top=.122f;
        size_t write=0;
        for (size_t i=0;i<chalk.indices.size();i+=3)
        {
            const auto& a=chalk.vertices[chalk.indices[i]];
            const auto& b=chalk.vertices[chalk.indices[i+1]];
            const auto& c=chalk.vertices[chalk.indices[i+2]];
            const float low=std::min({a.point.y,b.point.y,c.point.y});
            const float high=std::max({a.point.y,b.point.y,c.point.y});
            if (a.primary==16 && low<centre.y && high>centre.y) continue;
            for (int k=0;k<3;++k) chalk.indices[write++]=chalk.indices[i+k];
        }
        if (write==chalk.indices.size()) return;
        chalk.indices.resize(write);
        constexpr int rows=28;
        const int base=int(chalk.vertices.size());
        for (int j=0;j<=rows;++j)
        for (int i=0;i<Sides;++i)
        {
            const float a=i*(2.f*Pi/Sides);
            const Vec radial{std::cos(a),0,std::sin(a)};
            SkinVertex vertex;
            vertex.point=centre+radial*radius+Vec{0,bottom+(top-bottom)*j/rows,0};
            vertex.normal=j==0 ? (radial+Vec{0,.208f,0}).Unit() : radial;
            vertex.primary=16;
            chalk.vertices.push_back(vertex);
            if (j==0) continue;
            const int prior=base+(j-1)*Sides+i;
            const int next=base+(j-1)*Sides+(i+1)%Sides;
            chalk.indices.insert(chalk.indices.end(),
                {prior,prior+Sides,next,next,prior+Sides,next+Sides});
        }
    }

    // In Player.bin the contact solve is measured from the middle of
    // the gripping hand. Move only the unused tail, leaving the hoop,
    // the string pocket and both hands in precisely the same place.
    static void FitHandle(Athlete& model)
    {
        const Vec centre=model.rig.bind[16];
        constexpr float base=RacketGeometry::Butt;
        constexpr float neck=RacketGeometry::Bevel;
        constexpr float shaft=RacketGeometry::Shaft;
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
            const float y=lip ? base : shoulder ? RacketGeometry::Heel : neck;
            const Vec radial=Vec{p.x,0,p.z}.Unit();
            v.point=centre+radial*r+Vec{0,y,0};
            v.normal=lip ? radial : (radial+Vec{0,.208f,0}).Unit();
        }
        DivideGrip(model.parts[4],centre,neck,shaft);
        if (model.parts.size()<=9) return;
        // The original seam is a grey cord sharing the string section.
        // Disconnect only that cord. The tape now carries its own overlap.
        auto& grey=model.parts[9];
        size_t write=0;
        for (size_t i=0;i<grey.indices.size();i+=3)
        {
            const auto& a=grey.vertices[grey.indices[i]];
            if (a.primary==16 && a.point.y-centre.y<.18f) continue;
            for (int j=0;j<3;++j) grey.indices[write++]=grey.indices[i+j];
        }
        grey.indices.resize(write);
    }

    // The black finishing tape has an 18-sided rim at a different
    // angle from the overgrip. Roll its lower edge onto the white
    // wrap, then close the top where both branches of the throat enter.
    static constexpr int TrimSides=18;
    static void SealTrim(Section& trim,Vec grip)
    {
        const Vec up{0,1,0};
        const auto ring=[&](float radius,float height,float lean,float slope)
        {
            const int start=int(trim.vertices.size());
            for (int i=0;i<TrimSides;++i)
            {
                const float a=Pi*.25f+i*(2*Pi/TrimSides);
                const Vec radial{std::cos(a),0,std::sin(a)};
                SkinVertex v;
                v.primary=16;
                v.point=grip+up*height+radial*radius;
                v.normal=(radial*lean+up*slope).Unit();
                trim.vertices.push_back(v);
            }
            return start;
        };
        const auto join=[&](int low,int high)
        {
            for (int i=0;i<TrimSides;++i)
            {
                const int j=(i+1)%TrimSides;
                trim.indices.insert(trim.indices.end(),{low+i,high+i,low+j,low+j,high+i,high+j});
            }
        };
        constexpr float base=RacketGeometry::TrimBase,TrimTop=RacketGeometry::TrimTop;
        const int bevel=ring(.01638f,base-.00071f,.16f,-1.f);
        const int lip=ring(RacketGeometry::TrimRadius,base,1.f,-.18f);
        join(bevel,lip);
        const int bottom=ring(RacketGeometry::TrimRadius,TrimTop,1.f,.23f);
        const int middle=ring(.01748f,TrimTop+.00086f,.86f,1.f);
        const int top=ring(.01531f,TrimTop+.00147f,0.f,1.f);
        join(bottom,middle);
        join(middle,top);
        const int hub=int(trim.vertices.size());
        SkinVertex center;
        center.primary=16;
        center.point=grip+up*(TrimTop+.00147f);
        center.normal=up;
        trim.vertices.push_back(center);
        for (int i=0;i<TrimSides;++i)
            trim.indices.insert(trim.indices.end(),{hub,top+(i+1)%TrimSides,top+i});
    }

    static void Fit(Athlete& model)
    {
        if (model.parts.size()<=8) return;
        FitHandle(model);
        auto& graphite=model.parts[8];
        auto& chalk=model.parts[4];
        SealTrim(graphite,model.rig.bind[16]);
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
