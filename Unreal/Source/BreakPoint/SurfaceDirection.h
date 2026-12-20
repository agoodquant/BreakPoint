#pragma once
#include "CourtBody.h"

namespace Harbour
{
// A deformed limb cannot use a constant object-space axis for a tangent
// normal map. Pick a well-conditioned incident triangle in the UV atlas
// once. Its two coefficients stay valid as the wrist turns over, including
// mirrored UV islands and the elbow's two-bone blend.
struct SurfaceDirection
{
    int A{},B{};
    float U{},V{};
    bool Flip{};

    template<class Read>
    Vec Tangent(int i,Vec n,const Read& read) const
    {
        const Vec point=read(i);
        const Vec u=(read(A)-point)*U+(read(B)-point)*V;
        const Vec projected=u-n*u.Dot(n);
        if (projected.Dot(projected)>1.e-15f) return projected.Unit();
        const Vec basis=std::abs(n.x)<.75f ? Vec{1,0,0} : Vec{0,1,0};
        return (basis-n*basis.Dot(n)).Unit();
    }

    template<class Read>
    static void Bind(std::vector<SurfaceDirection>& out,const BodyMesh& skin,const Read& read)
    {
        const auto& vertices=skin.Vertices;
        out.assign(vertices.size(),{});
        std::vector<float> scores(vertices.size());
        for (size_t j=0;j<skin.Indices.size();j+=3)
        {
            for (int k=0;k<3;++k)
            {
                const int i=skin.Indices[j+k];
                const int a=skin.Indices[j+(k+1)%3],b=skin.Indices[j+(k+2)%3];
                const auto& vertex=vertices[i];
                const float ax=vertices[a].U-vertex.U,ay=vertices[a].V-vertex.V;
                const float bx=vertices[b].U-vertex.U,by=vertices[b].V-vertex.V;
                const float det=ax*by-ay*bx;
                const float area=std::abs(det);
                const float score=area*area/std::max(1.e-12f,ax*ax+ay*ay+bx*bx+by*by);
                if (score<=scores[i] || area<1.e-13f) continue;
                const float sign=det<0 ? -1.f : 1.f;
                const float magnitude=sign/std::max(1.e-12f,std::sqrt(ay*ay+by*by));
                const auto p=read(i,false);
                const auto face=(read(a,false)-p).Cross(read(b,false)-p);
                scores[i]=score;
                out[i]={a,b,by*magnitude,-ay*magnitude,sign*face.Dot(read(i,true))<0};
            }
        }
    }
};
}
