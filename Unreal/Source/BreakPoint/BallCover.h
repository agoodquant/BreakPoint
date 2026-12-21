#pragma once
#include "TennisRig.h"
#include <cstdint>
#include <vector>

namespace Harbour
{
// Close-up geometry in metres. The longitude grid follows the join between
// two panels. Its rings crowd together along the edge of the felt so the
// groove has constant width as it turns towards each pole.
class BallCover
{
    static constexpr int Columns=192,HalfRows=46,Shoulder=6;
    static constexpr int Rows=2*HalfRows+1;
    static constexpr float Radius=BallMotion::Radius;

    struct Path
    {
        float Middle,Slope;
        explicit Path(float t)
        {
            Middle=.87f*std::cos(2*t)-.066f*std::cos(6*t);
            const float dx=-1.74f*std::sin(2*t)+.396f*std::sin(6*t);
            Slope=std::hypot(1.f,dx/std::cos(Middle));
        }
        float Distance(float lat) const {return (lat-Middle)/Slope;}
        float Latitude(int y) const
        {
            constexpr float step[]={0,.021f,.029f,.035f,.041f,.052f,.069f};
            const int row=std::abs(y);
            const float direction=y<0 ? -1.f : 1.f;
            float lip=Middle+direction*step[std::min(row,Shoulder)]*Slope;
            if (row<=Shoulder) return lip;
            const float f=float(row-Shoulder)/(HalfRows-Shoulder);
            return lip+(direction*Pi*.5f-lip)*f;
        }
    };

    uint32_t state=2144896;
    float Random()
    {
        state=1664525u*state+1013904223u;
        return float(state>>8)/16777216.f;
    }
    static Vec Surface(float t,float lat)
    {
        const float r=std::cos(lat);
        return {std::cos(t)*r,std::sin(lat),std::sin(t)*r};
    }
    static int Grid(int x,int y) { return (y+HalfRows)*Columns+(x+Columns)%Columns; }
public:
    static bool Resolved(double rangeCm,float fov,bool showing)
    {
        // Preserve the near camera's real silhouette. A telephoto
        // replay resolves the same pile much farther down the court.
        // The overlap keeps a slow zoom from toggling the mesh.
        if (rangeCm<(showing ? 340. : 300.)) return true;
        const float angle=std::clamp(fov,1.f,175.f)*Pi/360.f;
        const double span=2.*rangeCm*std::tan(angle);
        return span<(showing ? 215. : 184.);
    }

    struct Sample
    {
        Vec Position,Normal;
        float U,V,Seam,Shade,Strand;
    };
    std::vector<Sample> Points;
    std::vector<int> Indices;
    static constexpr int Shell=Rows*Columns;

    explicit BallCover(int fibres=17400)
    {
        Points.reserve(Shell+fibres*3);
        Indices.reserve(Shell*6+fibres*3);
        for (int y=-HalfRows;y<=HalfRows;++y)
        for (int x=0;x<Columns;++x)
        {
            const float t=2*Pi*x/Columns;
            const Path edge(t);
            const float lat=edge.Latitude(y);
            const Vec radial=Surface(t,lat);
            const float d=std::abs(edge.Distance(lat));
            const float seam=1-Ease(.029f,.035f,d);
            const float groove=1-Ease(.031f,.052f,d);
            const float felt=1.f-groove;
            // Vertices converge at the poles. Fade surface noise there so
            // its slope cannot flip a normal across a narrow triangle.
            const float nap=felt*Ease(.014f,.28f,std::cos(lat));
            const float r=Radius-.00036f*groove+.000071f*seam+.000081f*(Random()-.5f)*nap;
            const float variation=.84f+.16f*Random()-.27f*(groove-seam);
            Points.push_back({radial*r,radial,radial.x,radial.z,seam,variation,0});
            if (y<HalfRows)
            {
                const int a=Grid(x,y),b=Grid(x+1,y),c=Grid(x+1,y+1),e=Grid(x,y+1);
                if (y>-HalfRows) Indices.insert(Indices.end(),{a,b,c});
                if (y+1<HalfRows) Indices.insert(Indices.end(),{a,c,e});
            }
        }
        // Normals see both walls of the channel. Keep the poles radial.
        for (int y=-HalfRows+1;y<HalfRows;++y)
        for (int x=0;x<Columns;++x)
        {
            const auto dx=Points[Grid(x+1,y)].Position-Points[Grid(x-1,y)].Position;
            const auto dy=Points[Grid(x,y+1)].Position-Points[Grid(x,y-1)].Position;
            Points[Grid(x,y)].Normal=(dy*1000).Cross(dx*1000).Unit();
        }
        // A sparse real silhouette above the dense undercoat. Each tuft
        // leans in the local direction of the brushed wool.
        for (int i=0;i<fibres;++i)
        {
            const float t=2*Pi*Random();
            const float lat=std::asin(2*Random()-1);
            const Vec n=Surface(t,lat);
            if (std::abs(Path(t).Distance(lat))<.043f) continue;
            const int start=int(Points.size());
            const float brightness=.68f+.32f*Random();
            const float width=.000047f+.000083f*Random();
            const float lift=.000195f+Random()*.000295f;
            const Vec tangent{-std::sin(t),0,std::cos(t)};
            const Vec cross=n.Cross(tangent);
            const float direction=2*Pi*Random();
            const Vec axis=(tangent*std::cos(direction)+cross*std::sin(direction))*width;
            const Vec tip=n*(Radius+lift)+tangent*(Random()*.000386f)+cross*((Random()-.5f)*.000526f);
            const Vec root=n*(Radius-.000081f);
            for (const Vec v:{root-axis,root+axis,tip})
                Points.push_back({v,n,n.x,n.z,0,brightness,1});
            Indices.insert(Indices.end(),{start,start+1,start+2});
        }
    }
};
}
