#pragma once
#include "NumericReport.h"
#include "../Source/BreakPoint/StrokePose.h"
#include <array>
#include "ArmProbe.h"
#include "PlantAudit.h"
#include <algorithm>
#include <cstdio>

namespace HarbourTest
{
using namespace Harbour;

// Scan motion boundaries too. Counting only frames with an active swing
// can hide jumps from a running stance into a late block, or from a
// finished serve back to the ready pose.
struct MotionQuality
{
    ArmProbe arms;
    PlantAudit plants;
    struct State
    {
        bool valid{};
        int motion=-1,side{},clip{};
        float tick{},phase{},running{},held{},width{},height{},depth{},preparation{},clock{};
        Vec sweet{},normal{},ankle[2]{},neck{},hand{},hip{},shaft{};
        float gap[2]{};

        static State Capture(const Rig& rig,const Player& p,int dir,ArmProbe& audit)
        {
            Pose pose;
            pose.Sample(rig,p);
            audit.Step(pose,p,dir>0?0:1);
            auto world=[&](Vec point){return point*p.Scale()+Vec{p.X*dir*p.Hand,0,p.Z*dir};};
            State out;
            out.valid=true;
            out.motion=p.Motion;
            out.clip=p.Motion==-1?-1:Pose::Clip(p);
            out.side=p.StrokeSide;
            out.tick=p.SwingTime;
            out.phase=p.MotionTime;
            out.running=std::hypot(p.VelocityX,p.VelocityZ);
            out.held=p.HeldTime;
            out.width=p.HitWidth*(p.CrossedHip?-1.f:1.f);
            out.height=p.HitHeight;
            out.depth=p.HitDepth;
            out.preparation=p.Preparation;
            out.sweet=world(pose.StringCentre());
            out.normal=pose.bone[16].front;
            out.shaft=pose.bone[16].up;
            out.ankle[0]=world(pose.joint[6]);
            out.ankle[1]=world(pose.joint[9]);
            for (int foot:{0,1}) out.gap[foot]=p.Steps.Shoe[foot].Gap*p.Scale();
            out.neck=world(pose.joint[2]);
            out.hand=world(pose.joint[15]);
            out.hip=world(pose.joint[0]);
            return out;
        }
        void Print() const
        {
            NumericReport::Write("c%2d s%2d t%+.3f p%+.2f run%.2f h%.3f prep%.2f %.2f,%.2f,%.2f",
                clip,side,tick,phase,running,held,preparation,width,height,depth);
            NumericReport::Write(" axis %.3f,%.3f,%.3f face %.3f,%.3f,%.3f",shaft.x,shaft.y,shaft.z,normal.x,normal.y,normal.z);
        }
    };
    struct Metric
    {
        int bursts=0;
        float maximum=0;
        State from{},to{};
        bool finite=true;
        void Add(float x,float threshold,const State& a,const State& b)
        {
            if (!std::isfinite(x)) {finite=false;return;}
            if (x>threshold) ++bursts;
            if (x>maximum)
            {
                maximum=x;from=a;to=b;
            }
        }
    };
    struct Stats
    {
        int samples{};
        Metric foot,tip,wrist,head,base,face;
        void Add(const State& a,const State& b)
        {
            ++samples;
            const auto speed=[](Vec d){return d.Length()*120;};
            const float ankle=std::max(speed(a.ankle[0]-b.ankle[0]),speed(a.ankle[1]-b.ankle[1]));
            foot.Add(ankle,21,a,b);
            tip.Add(speed(a.sweet-b.sweet),40,a,b);
            wrist.Add(speed(a.hand-b.hand),22,a,b);
            head.Add(speed(a.neck-b.neck),14,a,b);
            base.Add(speed(a.hip-b.hip),13,a,b);
            face.Add(180.f/Pi*std::acos(std::clamp(a.normal.Dot(b.normal),-1.f,1.f)),36,a,b);
        }
        void Report(const char* name,int index) const
        {
            if (!samples) return;
            NumericReport::Write("POSE %-11s %7d",name,samples);
            for(const Metric* m:{&foot,&tip,&wrist,&head,&base,&face})
                NumericReport::Write(" %5d/%5.1f",m->bursts,m->maximum);
            NumericReport::Line("");
            int k=0;
            for (const Metric* m:{&foot,&tip,&wrist,&head,&base,&face})
            {
                ++k;
                if (!m->bursts) continue;
                NumericReport::Write("PEAK %d.%d ",index,k);
                m->from.Print();
                NumericReport::Write(" => ");
                m->to.Print();
                NumericReport::Line("");
            }
        }
    };
    std::array<Stats,10> bins{};
    State past[2];
    void Reset() {arms.Reset();past[0]={};past[1]={};}
    void Append(const Rig& rig,const Rally& g,bool strike)
    {
        if (g.State!=Phase::InPlay && g.State!=Phase::Toss) {Reset();return;}
        for (int i=0;i<2;++i)
        {
            State& a=past[i];
            State b=State::Capture(rig,g.Players[i],i==0?1:-1,arms);
            if (a.valid)
            {
                int bucket=b.motion==-1 ? (a.motion<0?0:8) : a.motion==-1 ? 1 :
                    a.motion!=b.motion ? 2 : b.motion==0 ? 9 :
                    strike && i!=g.Receiver ? 3 : b.side!=0 && b.held==0 ? 4 :
                    b.tick>=0 ? 5 : b.tick<-.18f ? 6 : 7;
                bins[bucket].Add(a,b);
                plants.Append(a,b,g.Players[i]);
            }
            a=b;
        }
    }
    bool Stable() const
    {
        // At 120 Hz the fastest serve and late blocks still need a
        // continuous wrist path. Reject a branch cut in the angle of the
        // string bed even when the ball is hit dead centre.
        if (!bins[3].samples || !bins[5].samples || !bins[7].samples || !bins[9].samples) return false;
        for (const auto& b:bins)
        {
            for (const Metric* m:{&b.foot,&b.tip,&b.wrist,&b.head,&b.base,&b.face})
                if (!m->finite) return false;
            if (b.foot.maximum>21 || b.wrist.maximum>24 || b.face.maximum>45 || b.tip.maximum>48) return false;
        }
        return bins[9].face.maximum<32 && arms.Stable() && plants.Stable();
    }
    void Report() const
    {
        arms.Report();
        plants.Report();
        const char* labels[]={"running","start","change","contact","cancel","finish","loading","accelerate","reset","serve"};
        NumericReport::Line("POSE phase        frames    foot>21     tip>40   wrist>22    head>14     hip>13    face>36   (count/max)");
        for(int i=0;i<int(bins.size());++i) bins[i].Report(labels[i],i);
    }
};
}
