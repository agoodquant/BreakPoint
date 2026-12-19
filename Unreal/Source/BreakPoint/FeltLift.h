#pragma once
#include "StringImpact.h"
#include <array>
#include <cstdint>

namespace Harbour
{
// A macro photograph can resolve very small tufts at the edge of the
// contact patch. Each filament is a trajectory, not an emitter to tick.
// The same shot at the same age always has the same flecks, even in reverse.
struct FeltLift
{
    static constexpr int Count=38;
    struct Fleck
    {
        Vec Position{},Tangent{};
        float Long{},Wide{},Opacity{};
        bool Soil{};
    };

    static bool Visible(const StringImpact& hit)
    {
        return hit.Hitter>=0 && hit.Age>.00013f && hit.Age<.031f && hit.Strength>.43f;
    }

    static auto Sample(const StringImpact& hit,bool clay)
    {
        std::array<Fleck,Count> spray{};
        if (!Visible(hit)) return spray;
        const Vec z=hit.Normal;
        const Vec x=std::abs(z.y)<.98f ? Vec{z.z,0,-z.x}.Unit() : Vec{1,0,0};
        const Vec y=z.Cross(x).Unit();
        const float energy=Ease(.43f,.79f,hit.Strength);
        const float spin=hit.Brush;
        uint32_t stream=0x434F5552u;
        auto next=[&]()
        {
            stream=1664525u*stream+1013904223u;
            return float(stream>>8)*(1.f/16777216.f);
        };
        int i=0;
        for (auto& bit:spray)
        {
            const bool grit=clay && i%3==1;
            const float birth=.00013f+next()*.00244f;
            const float angle=2.39996f*i+.82f*next()+spin*1.26f;
            const float r=.021f+.011f*next();
            const float drag=grit?27.f:53.f+58.f*next();
            const Vec radial=x*std::cos(angle)+y*std::sin(angle);
            const Vec along=z.Cross(radial);
            const float t=std::max(0.f,hit.Age-birth);
            const float travel=(1-std::exp(-drag*t))/drag;
            const float escape=(.25f+.82f*next())*(5.1f+7.3f*energy);
            // Wool still on the ball as it rebounds starts near exit
            // speed. Heavier grains stay closer to the string bed.
            const float inherit=(grit?.64f:.79f)+.48f*next();
            const Vec velocity=hit.Outgoing*inherit+radial*escape+y*(spin*6.88f)+along*(4.7f*(next()-.5f));
            const float size=.49f+.51f*next();
            const float life=.014f+.017f*next();
            const float fade=Ease(0.f,.0015f,t)*(1-Ease(.0028f,life,t));
            const float bias=Ease(.22f,.96f,.74f+spin*radial.y*.53f);
            bit.Position=hit.Origin+radial*r+hit.Outgoing*(birth*inherit)+velocity*travel-Vec{0,4.905f*t*t,0};
            bit.Tangent=(radial*(.79f+next())+along*(.82f*next()-.41f)+z*(next()-.5f)).Unit();
            bit.Long=(grit?.00102f:.00161f)*size;
            bit.Wide=(grit?.00078f:.00051f)*size;
            bit.Opacity=fade*bias*energy*(.55f+.44f*next());
            bit.Soil=grit;
            ++i;
        }
        return spray;
    }
};
}
