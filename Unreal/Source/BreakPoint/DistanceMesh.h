#pragma once
#include "StrokePose.h"
#include <cstdint>
#include <vector>
#include <unordered_map>

namespace Harbour
{
// Merge only points with the same attachment in the reference pose.
// Keep an actual authored vertex (including UVs and weights) near each cell
// centre. This binding is built once, never from a deformed frame.
struct DistanceMesh
{
    struct Cell
    {
        int32_t index;
        float distance;
    };
    std::vector<int32_t> Source,Triangles;
    std::vector<int32_t> Map;

    template<class Point,class List>
    void Build(int count,const List& faces,Point describe)
    {
        std::unordered_map<uint64_t,Cell> cells;
        cells.reserve(count/3);
        Source.clear();
        Triangles.clear();
        Map.resize(count);
        auto coord=[](float x) { return uint64_t(int(std::floor(x))&65535); };
        for (int i=0;i<count;++i)
        {
            Vec p{};
            int joint=describe(i,p);
            uint64_t key=(uint64_t(joint)<<48)|(coord(p.x)<<32)|(coord(p.y)<<16)|coord(p.z);
            Vec offset{p.x-std::floor(p.x)-.5f,p.y-std::floor(p.y)-.5f,p.z-std::floor(p.z)-.5f};
            float d=offset.Dot(offset);
            auto entry=cells.emplace(key,Cell{int32_t(Source.size()),d});
            auto& cell=entry.first->second;
            if (entry.second) Source.push_back(i);
            else if (d<cell.distance) { Source[cell.index]=i; cell.distance=d; }
            Map[i]=cell.index;
        }
        for (size_t i=0;i<faces.size();i+=3)
        {
            int32_t a=Map[faces[i]],b=Map[faces[i+1]],c=Map[faces[i+2]];
            if (a==b || b==c || a==c) continue;
            Triangles.insert(Triangles.end(),{a,b,c});
        }
    }
    template<class Mesh,class Describe>
    static void Reduce(const Mesh& input, Mesh& output,Describe describe)
    {
        DistanceMesh binding;
        binding.Build(int(input.Vertices.size()),input.Indices,[&](int i,Vec& p)
        {
            return describe(input.Vertices[i],p);
        });
        output.Vertices.clear();
        output.Vertices.reserve(binding.Source.size());
        for (int32_t j:binding.Source) output.Vertices.push_back(input.Vertices[j]);
        output.Indices=std::move(binding.Triangles);
    }
};
}
