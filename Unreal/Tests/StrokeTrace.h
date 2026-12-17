#pragma once
#include "NumericReport.h"
#include "../Source/BreakPoint/StrokePose.h"
#include <algorithm>
#include <cstdio>
#include <vector>

namespace HarbourTest
{
using namespace Harbour;
struct Distribution
{
    std::vector<float> values;
    void Put(float v) {values.push_back(v);}
    float P(float q)
    {
        if (values.empty()) return 0;
        std::sort(values.begin(),values.end());
        return values[size_t(q*(values.size()-1))];
    }
};

struct StrokeTrace
{
    struct Metrics
    {
        Distribution incoming,outgoing,direction,continuity,rotation;
        Distribution ankle,chest,racket;
        void Report(const char* label)
        {
            NumericReport::Write("%-11s %4zu strokes | before med %5.1f, p95 %5.1f max %5.1f | after med %5.1f p95 %5.1f | forward %.2f dot %.2f | rotation p99 %.0f | ankle/chest/racket p99.9 %.1f/%.1f/%.1f\n",
                label,incoming.values.size(),incoming.P(.5f),incoming.P(.95f),incoming.P(1),
                outgoing.P(.5f),outgoing.P(.95f),direction.P(.5f),continuity.P(.5f),
                rotation.P(.99f),ankle.P(.999f),chest.P(.999f),racket.P(.999f));
        }
    };
    Metrics stats[6]{};
    int bursts[6][6]{},flips[6][6]{};
    bool Detailed=false;
    void Report(int index)
    {
        auto& b=bursts[index];
        auto& f=flips[index];
        NumericReport::Write("  ankle > 12m/s  %d %d %d %d %d %d | face > 36 deg %d %d %d %d %d %d\n",
            b[0],b[1],b[2],b[3],b[4],b[5],f[0],f[1],f[2],f[3],f[4],f[5]);
    }
    struct Sample
    {
        Vec ball,wrist,front,ankle[2],chest;
        float t{},phase{},speed{};
        int motion{};
        static Sample At(const Rig& rig,const Player& p,int dir)
        {
            Pose pose;
            pose.Sample(rig,p);
            auto world=[&](Vec point){return point*p.Scale()+Vec{p.X*dir*p.Hand,0,p.Z*dir};};
            return {world(pose.StringCentre()),world(pose.joint[15]),pose.bone[16].front,
                    {world(pose.joint[6]),world(pose.joint[9])},world(pose.joint[1]),p.SwingTime,p.MotionTime,
                    std::sqrt(p.VelocityX*p.VelocityX+p.VelocityZ*p.VelocityZ),p.Motion};
        }
    };
    struct Track
    {
        bool ready{};
        Sample last{};
        Vec velocity{};
        int hit=-1;
    } players[2];

    void Reset() {players[0]={};players[1]={};}
    void Append(const Rig& rig,const Rally& g,bool strike)
    {
        for (int i=0;i<2;++i)
        {
            auto& prev=players[i];
            const Player& p=g.Players[i];
            bool hitting=strike && i!=g.Receiver;
            if (p.Motion<0 || (g.State!=Phase::InPlay && g.State!=Phase::Toss))
            {
                prev.ready=false; prev.hit=-1;
                continue;
            }
            const auto now=Sample::At(rig,p,i==0?1:-1);
            int shot=p.Motion==0?0:p.Overhead?5:p.Slice?4:p.Motion==1?1:p.Backhand?3:2;
            if (prev.ready)
            {
                auto& s=stats[shot];
                const Vec v=(now.ball-prev.last.ball)*120.f;
                if (prev.hit>=0)
                {
                    stats[prev.hit].outgoing.Put(v.Length());
                    stats[prev.hit].continuity.Put(v.Unit().Dot(prev.velocity.Unit()));
                    prev.hit=-1;
                }
                if (hitting)
                {
                    s.incoming.Put(v.Length());
                    s.direction.Put(v.Unit().z);
                    prev.hit=shot;
                }
                for (int j=0;j<2;++j) s.ankle.Put((now.ankle[j]-prev.last.ankle[j]).Length()*120.f);
                s.chest.Put((now.chest-prev.last.chest).Length()*120.f);
                s.racket.Put(v.Length());
                s.rotation.Put(std::acos(std::clamp(prev.last.front.Dot(now.front),-1.f,1.f))*180.f/Pi);
                if (Detailed)
                {
                    const float speed=std::max((now.ankle[0]-prev.last.ankle[0]).Length(),
                                               (now.ankle[1]-prev.last.ankle[1]).Length())*120.f;
                    int idx=prev.last.motion!=now.motion?0:p.SwingTime<-.24f?1:p.SwingTime<-.067f?2:
                        p.SwingTime<.05f?3:p.SwingTime<.32f?4:5;
                    if (s.rotation.values.back()>36) ++flips[shot][idx];
                    if (speed>12)
                    {
                        int n=bursts[shot][idx]++;
                        if (n==0 && shot<=2 && idx<5)
                            NumericReport::Write("%d.%d %2.1f m/s  t%+.3f->%+.3f phase %.2f->%.2f pace %.2f->%.2f\n",shot,idx,speed,
                                prev.last.t,now.t,prev.last.phase,now.phase,prev.last.speed,now.speed);
                    }
                }
                prev.velocity=v;
            }
            prev.last=now;
            prev.ready=true;
        }
    }
};
}
