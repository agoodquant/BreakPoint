#pragma once
#include "TennisRig.h"
#include <array>
#include <vector>

namespace Harbour
{
// The torso patch and sleeve have different parameterisations. Match
// the tangents on both sides of that shared edge after the deltoid
// moves. Build the quad stencil once and leave the cuffs and neck alone.
class SleeveSeam
{
    struct Stitch
    {
        std::array<int,6> Neighbours{};
        int Index{},Count{};
        float Weight{};
        Vec Offset{};
        void Join(int i)
        {
            for (int k=0;k<Count;++k) if (Neighbours[k]==i) return;
            if (Count<int(Neighbours.size())) Neighbours[Count++]=i;
        }
    };
    std::vector<Stitch> Stitches;
public:
    template<class Kit>
    void Bind(const Kit& kit)
    {
        if constexpr (!Kit::Close && !Kit::Track) return;
        std::vector<Stitch> graph(Kit::ShirtCount);
        const auto edge=[&](int a,int b)
        {
            graph[a].Join(b);
            graph[b].Join(a);
        };
        // The diagonal is a tessellation edge. Only use warp and weft.
        for (size_t j=0;j<kit.Triangles.size();j+=6)
        {
            const auto* v=kit.Triangles.data()+j;
            if (v[0]>=Kit::ShirtCount) break;
            edge(v[0],v[1]);
            edge(v[0],v[2]);
            edge(v[1],v[5]);
            edge(v[2],v[5]);
        }
        std::vector<int> front;
        for (int side:{-1,1})
        for (int i=0;i<Kit::Loop;++i)
        {
            const int v=Kit::Opening(side,i);
            front.push_back(v);
            graph[v].Weight=.64f;
        }
        size_t start=0;
        for (float weight:{.51f,.327f,.137f})
        {
            const size_t end=front.size();
            for (size_t n=start;n<end;++n)
            {
                const auto& node=graph[front[n]];
                for (int k=0;k<node.Count;++k)
                {
                    const int id=node.Neighbours[k];
                    if (graph[id].Weight>0.f) continue;
                    graph[id].Weight=weight;
                    front.push_back(id);
                }
            }
            start=end;
        }
        Stitches.clear();
        Stitches.reserve(front.size());
        for (int i:front)
        {
            graph[i].Index=i;
            Stitches.push_back(graph[i]);
        }
    }

    template<class Vertices>
    void Relax(Vertices& points,int passes)
    {
        for (int n=0;n<passes;++n)
        {
            // Distance weighting keeps a flat area undisturbed if a
            // strongly stretched sleeve meets a small shoulder panel.
            for (auto& stitch:Stitches)
            {
                const auto p=points[stitch.Index].Position;
                Vec sum{};
                float total=0.f;
                for (int j=0;j<stitch.Count;++j)
                {
                    const auto d=points[stitch.Neighbours[j]].Position-p;
                    const float w=1.f/std::max(.0027f,d.Length());
                    sum=sum+d*w;
                    total+=w;
                }
                const Vec step=sum*(stitch.Weight/std::max(1.f,total));
                stitch.Offset=step*std::min(1.f,.0034f/std::max(1.e-6f,step.Length()));
            }
            for (const auto& stitch:Stitches)
            {
                auto& p=points[stitch.Index].Position;
                p=p+stitch.Offset;
            }
        }
    }
};
}
