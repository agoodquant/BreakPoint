#pragma once
#include "ClubAssets.h"

namespace Harbour
{
// A replacement for the straight, end-to-end tubes in the player asset.
// Each crossing is a real over/under pair. Rings also provide vertices for
// a moving contact patch. Build once, then share both players' bind data.
struct StringBed
{
    static constexpr int Part=9,Mains=16,Crosses=19,Sides=5;
    static constexpr float Gauge=.00131f;
    using Hoop=RacketGeometry;

    static float Offset(int i,bool main)
    {
        const float fraction=2.f*i/((main?Mains:Crosses)-1)-1;
        const float edge=main ? .862f*Hoop::HalfWidth : .90f*Hoop::HalfLength;
        // Denser at the sweet spot, with room to fan out at the frame.
        return edge*fraction*(.832f+.168f*fraction*fraction);
    }

    // A flared nylon eyelet sits where each cord enters the graphite.
    // The axis follows the string, including the oblique outer mains.
    static void Eyelet(Section& rim,Vec anchor,Vec direction,Vec radial)
    {
        constexpr int around=7;
        const Vec side=direction.Cross(radial);
        int prior=-1;
        for (int ring=0;ring<4;++ring)
        {
            constexpr float along[]={-.0061f,-.00047f,.00039f,.00054f};
            constexpr float radius[]={.00218f,.00238f,.00212f,.00089f};
            constexpr float lip[]={0,.18f,.82f,1.f};
            const int first=int(rim.vertices.size());
            for (int k=0;k<around;++k)
            {
                const float theta=k*(2*Pi/around);
                const Vec face=radial*std::cos(theta)+side*std::sin(theta);
                SkinVertex v;
                v.primary=16;
                v.point=anchor+direction*along[ring]+face*radius[ring];
                v.normal=Mix(face,direction,lip[ring]).Unit();
                rim.vertices.push_back(v);
                if (prior<0) continue;
                const int next=(k+1)%around;
                rim.indices.insert(rim.indices.end(),{prior+k,prior+next,first+k,first+k,prior+next,first+next});
            }
            prior=first;
        }
    }

    static void Add(Section& section,Section& rim,Vec origin,bool main,int index)
    {
        const float x=Offset(index,main);
        const float width=main ? Hoop::HalfWidth : Hoop::HalfLength;
        const float length=main ? Hoop::HalfLength : Hoop::HalfWidth;
        const float end=length*std::sqrt(1-x*x/(width*width));
        const Vec direction=main ? Vec{0,1,0} : Vec{1,0,0};
        const Vec radial=main ? Vec{1,0,0} : Vec{0,1,0};
        const Vec side=direction.Cross(radial);
        const float bore=x/(width-.0121f);
        const float lengthInside=(length-.0121f)*std::sqrt(1-bore*bore);
        for (float endSide:{-1.f,1.f})
            Eyelet(rim,origin+radial*x+direction*(endSide*lengthInside),direction*(-endSide),radial);
        int previous=-1;
        auto ring=[&](float y,float z)
        {
            const Vec centre=origin+radial*x+direction*y+Vec{0,0,z};
            const int first=int(section.vertices.size());
            for (int k=0;k<Sides;++k)
            {
                const float phi=k*(2*Pi/Sides);
                const Vec normal=radial*std::cos(phi)+side*std::sin(phi);
                SkinVertex vertex;
                vertex.point=centre+normal*(Gauge*.5f);
                vertex.normal=normal;
                vertex.primary=16;
                vertex.u=float(k)/Sides;
                vertex.v=y;
                section.vertices.push_back(vertex);
                if (previous<0) continue;
                const int next=(k+1)%Sides;
                section.indices.insert(section.indices.end(),{
                    previous+k,previous+next,first+k,first+k,previous+next,first+next});
            }
            previous=first;
        };
        ring(-end,0);
        for (int j=0;j<(main?Crosses:Mains);++j)
        {
            const float along=Offset(j,!main);
            if (std::abs(along)>end-Hoop::Rim*.64f) continue;
            const bool above=((index+j)%2==0)==main;
            ring(along,Gauge*(above ? .503f : -.503f));
        }
        ring(end,0);
    }

    static bool Fit(Athlete& athlete)
    {
        if (int(athlete.parts.size())<=Part) return false;
        auto& section=athlete.parts[Part];
        const Vec grip=athlete.rig.bind[16];
        const Vec centre=grip+Vec{0,Hoop::Centre,0};
        // The same paint section also contains the grip and some small
        // apparel details. Remove only the old cords, keeping their paint.
        size_t write=0;
        for (size_t i=0;i<section.indices.size();i+=3)
        {
            const auto& a=section.vertices[section.indices[i]];
            if (a.primary==16 && a.point.y-grip.y>.245f) continue;
            for (int j=0;j<3;++j) section.indices[write++]=section.indices[i+j];
        }
        if (write==section.indices.size()) return false;
        section.indices.resize(write);
        section.vertices.reserve(section.vertices.size()+3600);
        section.indices.reserve(section.indices.size()+21000);
        auto& rim=athlete.parts[8];
        rim.vertices.reserve(rim.vertices.size()+1960);
        rim.indices.reserve(rim.indices.size()+8820);
        for (int i=0;i<Mains;++i) Add(section,rim,centre,true,i);
        for (int i=0;i<Crosses;++i) Add(section,rim,centre,false,i);
        return true;
    }
};
}
