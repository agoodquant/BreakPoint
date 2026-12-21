#pragma once
#include "FingerArc.h"
#include "ServePath.h"
#include <array>
#include <vector>

namespace Harbour
{
// The serve trajectory owns the ball. Find its resting place in the
// throwing palm at load time so only the hand needs adjusting on court.
struct TossGrip
{
    static constexpr float Held=.348f,Open=.138f;
    static constexpr int Steps=4;
    std::array<Vec,Steps+1> Centres{};
    bool Fitted{};

    // At the ready position the elbow is out to the side. Let the
    // fingers follow the forearm, then reach forward during the lift.
    static Vec Under(float wind,float turn)
    {
        const float across=(.69f-.47f*turn)*(1-Ease(.072f,.201f,wind));
        return {.25f+across,.15f-.38f*turn,1.f};
    }

    static float Curl(float wind)
    {
        return Held+(Open-Held)*Ease(.156f,ServePath::Release,wind);
    }

    template<class Mesh>
    void Fit(const Mesh& vertices,float scale)
    {
        std::vector<Vec> pads;
        Fitted=false;
        for (int i=0;i<=Steps;++i)
        {
            const FingerArc arc(Open+(Held-Open)*i/Steps);
            pads.clear();
            for (const auto& v:vertices)
                if (v.Segment==11 && v.Weight>.98f) pads.push_back(arc.Point(v.PositionB,v.Fist));
            if (pads.empty()) return;
            // A regulation ball keeps its world radius on every athlete.
            // Seat it against the nearest pad with a sliver of felt left.
            const float radius=BallMotion::Radius/scale+.00012f;
            Vec centre{.079f,.021f,.056f};
            for (int pass=0;pass<10;++pass)
            {
                Vec nearest{};
                float best=100.f;
                for (Vec p:pads)
                {
                    const Vec delta=p-centre;
                    const float d=delta.Dot(delta);
                    if (d<best) { best=d; nearest=delta; }
                }
                const float shift=std::min(.007f,std::sqrt(best)-radius);
                if (std::abs(shift)<1.e-7f) break;
                centre=centre+nearest.Unit()*shift;
            }
            Centres[i]=centre;
        }
        Fitted=true;
    }

    Vec Centre(float curl) const
    {
        const float s=Steps*std::clamp((curl-Open)/(Held-Open),0.f,1.f);
        const int i=std::min(int(s),Steps-1);
        return Mix(Centres[i],Centres[i+1],s-i);
    }
};
}
