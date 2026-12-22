#pragma once
#include "StrokePose.h"
#include <cstdint>

namespace Harbour
{
// Fitted to the joints of the guide hand. Any weight left over belongs
// to the palm. The same values travel with each vertex at court distance.
struct FingerWeights
{
    uint8_t Digit[4]{};
    int Total() const { return Digit[0]+Digit[1]+Digit[2]+Digit[3]; }
};

// The loose hand reaches for balance, gathers in front of the ribs,
// then opens from index to little finger as the arm swings through.
// The base curl still controls the palm, thumb and wrist attachment.
class FreeFingers
{
    struct Hinge
    {
        float Cosine{},Sine{};
        void Set(float angle)
        {
            Cosine=(std::cos(angle)-1.f)/255.f;
            Sine=std::sin(angle)/255.f;
        }
    };
    Hinge Joint[4]{};
    bool Active{};

public:
    void Follow(const Player& player,float clasp,float spread)
    {
        Active=false;
        const float t=player.MotionTime;
        if (t<=-.69f || t>=.74f || player.Motion<=0 || player.Feeding ||
            player.ServingStance || (player.Motion==2 && player.Backhand && !player.Slice)) return;
        const float free=(1-Ease(0.f,.32f,clasp))*(1-Ease(0.f,.16f,spread))*
            (1-player.VolleyPose)*(1-player.HighPose)*(1-Ease(0.f,.19f,player.RestTime));
        if (free<=0.f) return;
        Active=true;
        const float ready=.35f+.65f*player.Preparation;
        if (player.Motion==2)
        {
            // Wait until the guide has actually left the throat. A
            // slice fans the fingers out earlier to balance the reach.
            const float trailing=free*ready*Ease(-.21f,player.Slice ? .026f : .119f,t)*
                (1-Ease(.294f,.71f,t));
            Joint[0].Set(.314f*trailing);
            Joint[1].Set(.278f*trailing);
            Joint[2].Set(.21f*trailing);
            Joint[3].Set(.149f*trailing);
            return;
        }
        const float reach=free*Ease(-.69f,-.36f,t)*(1-Ease(-.22f,.027f,t));
        const float brace=free*ready*Ease(-.236f,.061f,t)*(1-Ease(.17f,.73f,t));
        // Speed is known after contact. Stagger the release at the
        // knuckles so even a full drive keeps a little bend on the outside.
        const float load=free*ready*(.63f+.37f*Ease(15.f,38.f,player.Impact.Speed));
        auto release=[&](float begin,float peak,float hold,float end)
        {
            return load*Ease(begin,peak,t)*(1-Ease(hold,end,t));
        };
        Joint[0].Set(.176f*reach+.313f*brace+.249f*release(.013f,.214f,.282f,.615f));
        Joint[1].Set(.150f*reach+.143f*brace+.179f*release(.097f,.286f,.349f,.699f));
        Joint[2].Set(.110f*reach+.035f*brace+.120f*release(.176f,.32f,.384f,.702f));
        Joint[3].Set(.053f*reach-.042f*brace+.060f*release(.251f,.465f,.466f,.74f));
    }

    void Apply(const FingerWeights& skin,Vec& point,Vec& normal) const
    {
        if (!Active || !skin.Total()) return;
        float c=1.f,s=0.f;
        for (int i=0;i<4;++i)
        {
            c+=skin.Digit[i]*Joint[i].Cosine;
            s+=skin.Digit[i]*Joint[i].Sine;
        }
        // Normalize the blended rotation at the web. A linear blend
        // of positions would shorten the finger at half extension.
        const float scale=1.f/std::sqrt(c*c+s*s);
        auto turn=[&](Vec v)
        {
            return Vec{(c*v.x+s*v.z)*scale,v.y,(c*v.z-s*v.x)*scale};
        };
        constexpr Vec knuckles{.096f,0.f,.024f};
        point=knuckles+turn(point-knuckles);
        normal=turn(normal);
    }
};
}
