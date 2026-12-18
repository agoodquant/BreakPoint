#pragma once
#include "NumericReport.h"
#include "../Source/BreakPoint/Roster.h"

namespace HarbourTest
{
using namespace Harbour;

// Foot speed is measured on the court. The same ankle can travel
// backwards in the athlete's local frame while planted in world space.
struct PlantAudit
{
    struct Sample
    {
        int count{},steady{},over{};
        float total{},peak{};
        void Observe(float speed)
        {
            ++count;
            total+=speed;
            peak=std::max(peak,speed);
            steady+=speed<.05f;
            over+=speed>1.2f;
        }
        void Print(const char* name) const
        {
            NumericReport::Write("PLANT %s samples %d mean %.3f still %d drift %d max %.2f\n",
                name,count,total/std::max(1,count),steady,over,peak);
        }
    };
    Sample slow,braking,moving,flight;
    template<class Moment> void Append(const Moment& a,const Moment& b,const Player& p)
    {
        if (b.motion<1 || b.motion!=a.motion || a.preparation<.71f || b.preparation<.71f ||
            p.VolleyPose>.05f || p.HighPose>.05f || p.Slice || p.Feeding ||
            std::abs(b.tick)>.075f || std::abs(a.tick)>.075f) return;
        const int index=b.motion-1;
        const Vec delta=b.ankle[index]-a.ankle[index];
        const float speed=120.f*std::hypot(delta.x,delta.z);
        // Count an airborne drive separately, and only while the tread
        // is actually off the ground. Keep every planted sample during
        // the push and the landing, and all ordinary strokes.
        if (p.Steps.Spring>.03f && std::max(a.gap[index],b.gap[index])>.0035f) flight.Observe(speed);
        else if (b.running<.6f) slow.Observe(speed);
        else if (b.running<1.6f) braking.Observe(speed);
        else moving.Observe(speed);
    }
    bool Stable() const
    {
        return slow.count>10000 && braking.count>7000 && moving.count>7000 &&
               flight.count>100 && flight.peak<14.f &&
               slow.total<slow.count*.08f && braking.total<braking.count*.24f &&
               braking.steady*5>braking.count*4;
    }
    void Report() const
    {
        slow.Print("settled");
        braking.Print("braking");
        moving.Print("running");
        flight.Print("airborne");
    }
};
}
