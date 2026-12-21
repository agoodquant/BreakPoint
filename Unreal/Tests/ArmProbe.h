#pragma once
#include "NumericReport.h"
#include "../Source/BreakPoint/CourtBody.h"
#include <cmath>

namespace HarbourTest
{
using namespace Harbour;
struct ArmProbe
{
    struct Stamp
    {
        bool valid{},pair{},crossed{};
        int clip{-1};
        float time{},phase{},drive{},setup{},width{},height{},depth{};
        Frame hand[2],forearm[2],biceps[2];
        Vec wrist[2],elbow[2],shaft{},approach{},upper{};
        float separation{},free{},arm{},guideArm{},extension{};
        float bend[2]{},reach[2]{}; Vec local[2];
        static Stamp Read(const Pose& pose,const Player& p)
        {
            Stamp sample;
            sample.valid=true;
            BodyPose body(pose,p);
            sample.time=p.SwingTime;
            sample.phase=p.MotionTime;
            sample.clip=p.Motion==-1?-1:Pose::Clip(p);
            sample.pair=p.TwoHands();
            sample.crossed=p.CrossedHip;
            sample.drive=p.Run;
            sample.setup=p.Preparation;
            sample.width=p.HitWidth;
            sample.height=p.HitHeight;
            sample.depth=p.HitDepth;
            sample.shaft=pose.bone[16].up;
            for(int i=0;i<2;++i)
            {
                const int root=i?10:13;
                sample.hand[i]=body.Parts[root+2].Normal;
                sample.forearm[i]=body.Parts[root+1].Normal;
                sample.biceps[i]=body.Parts[root].Normal;
                sample.wrist[i]=body.Parts[root+2].Origin;
                sample.elbow[i]=body.Parts[root+1].Origin;
                sample.bend[i]=std::acos(std::clamp(sample.hand[i].right.Dot((sample.wrist[i]-sample.elbow[i]).Unit()),-1.f,1.f))*180.f/Pi;
                Vec line=pose.joint[root+2]-pose.joint[root];
                sample.reach[i]=line.Length();
                const auto& chest=pose.bone[1];
                sample.local[i]={line.Dot(chest.right),line.Dot(chest.up),line.Dot(chest.front)};
            }
            sample.approach=(pose.joint[15]-pose.joint[14]).Unit();
            sample.upper=(pose.joint[14]-pose.joint[13]).Unit();
            sample.separation=(sample.wrist[1]-sample.wrist[0]).Length();
            sample.free=(pose.joint[12]-pose.joint[15]-sample.shaft*.08f).Length();
            sample.arm=(sample.wrist[0]-sample.elbow[0]).Length();
            sample.guideArm=(sample.wrist[1]-sample.elbow[1]).Length();
            sample.extension=(pose.joint[12]-pose.joint[10]).Length();
            return sample;
        }
        void Dump() const
        {
            NumericReport::Write(" c%d t%+.3f p%+.2f run%.2f prep%.2f touch(%.2f %.2f %.2f) reach%.2f align%.2f up%.3f arm%.3f",clip,time,phase,drive,setup,width*(crossed?-1.f:1.f),height,depth,extension,approach.Dot(shaft),approach.Dot(upper),arm);
            NumericReport::Write(" flex %.1f %.1f D(%+.2f %+.2f %+.2f) F(%+.2f %+.2f %+.2f)",bend[0],bend[1],local[0].x,local[0].y,local[0].z,local[1].x,local[1].y,local[1].z);
        }
    };
    struct Peak
    {
        float high=0;
        int bad=0,seen=0;
        bool finite=true;
        Stamp from{},to{};
        void Add(float value,float limit,const Stamp& a,const Stamp& b)
        {
            ++seen;
            if (!std::isfinite(value)) {finite=false;return;}
            if (value>limit) ++bad;
            if (value>high) {high=value;from=a;to=b;}
        }
    };
    Stamp previous[2];
    float CourtMargin=100.f;
    Peak result[22];
    float low=.5f,longArm{};
    int hits{},off{},deviant{};
    void Reset() {previous[0]={};previous[1]={};}
    static float Angle(const Frame& a,const Frame& b)
    {
        const float trace=a.front.Dot(b.front)+a.right.Dot(b.right)+a.up.Dot(b.up);
        return std::acos(std::clamp((trace-1.f)*.5f,-1.f,1.f))*180.f/Pi;
    }
    void Step(const Pose& pose,const Player& p,int index)
    {
        const Stamp b=Stamp::Read(pose,p);
        // The minimum y of the tilted ellipse includes the thickness of the rim.
        const auto& frame=pose.bone[16];
        const float rim=pose.StringCentre().y-std::hypot(frame.right.y*RacketGeometry::HalfWidth,
                        frame.up.y*RacketGeometry::HalfLength)-RacketGeometry::Rim;
        const float handle=pose.joint[15].y+RacketGeometry::Butt*frame.up.y-RacketGeometry::Radius;
        CourtMargin=std::min(CourtMargin,std::min(rim,handle)*p.Scale());
        Stamp& a=previous[index];
        if (a.valid)
        {
            for (int i=0;i<2;++i)
            {
                const int k=i*5;
                result[k].Add(Angle(a.hand[i],b.hand[i]),38,a,b);
                result[k+1].Add(Angle(a.forearm[i],b.forearm[i]),45,a,b);
                result[k+2].Add(Angle(a.biceps[i],b.biceps[i]),45,a,b);
                result[k+3].Add((a.wrist[i]-b.wrist[i]).Length()*120,24,a,b);
                result[k+4].Add((a.elbow[i]-b.elbow[i]).Length()*120,24,a,b);
            }
            if (b.pair && std::abs(b.time)<.001f)
            {
                result[10].Add(b.free*100,2.f,a,b);
                result[11].Add(b.separation*100,22.f,a,b);
                ++hits;if (b.free>.035f) ++off;
            }
            result[12].Add(b.arm*100,35,a,b);
            result[13].Add(std::abs(b.arm-a.arm)*100,4.8f,a,b);
            result[14].Add(b.bend[0],88,a,b);
            result[15].Add(b.bend[1],88,a,b);
            result[16].Add(100-100*b.reach[0],81,a,b);
            result[17].Add(100-100*b.reach[1],81,a,b);
            if (b.clip>=0 && std::abs(b.time)<.001f)
            {
                result[18].Add(b.bend[0],88,a,b);
                if (b.pair) result[19].Add(b.bend[1],88,a,b);
            }
            result[20].Add(b.guideArm*100,35.f,a,b);
            result[21].Add(std::abs(b.guideArm-a.guideArm)*100,4.8f,a,b);
            low=std::min({low,b.arm,b.guideArm});
            longArm=std::max({longArm,b.arm,b.guideArm});
            if (std::min(b.arm,b.guideArm)<.189f || std::max(b.arm,b.guideArm)>.355f) ++deviant;
        }
        a=b;
    }
    // At the native 120 Hz tick, the racket hand must not reverse or
    // detach from the handle. In particular, test the free-hand side too.
    // The minimum shoulder-to-fist distances are reported independently
    // because a tucked elbow is legitimate during a running recovery.
    bool Stable() const
    {
        if (CourtMargin<-.001f) return false;
        if (deviant || off || hits<100 || result[0].seen<100000) return false;
        for (int i=0;i<int(std::size(result));++i)
        {
            const Peak& peak=result[i];
            if (!peak.finite || peak.seen==0) return false;
            if (i!=16 && i!=17 && peak.bad) return false;
        }
        return true;
    }
    void Report() const
    {
        NumericReport::Write("RIM lowest clearance %.2f cm\n",CourtMargin*100);
        const char* names[]={"hand","forearm","upper","wrist m/s","elbow m/s","free hand","free arm","free upper","free wrist","free elbow","grip cm","wrists cm","arm cm","step cm","drive flex","free flex","drive fold","free fold","impact main","impact free","guide cm","guide step"};
        static_assert(std::size(names)==std::size(result));
        NumericReport::Write("GRIPTEST %d shots, %d gap, odd length %d, length %.2f..%.2f\n",hits,off,deviant,low,longArm);
        int i=0;
        for(auto& meas:result)
        {
            NumericReport::Write("ARM %02d %-11s %7d/%d %6.2f\n",i,names[i],meas.bad,meas.seen,meas.high);
            NumericReport::Write("DETAIL %02d",i);
            meas.from.Dump();NumericReport::Write(" =>");meas.to.Dump();NumericReport::Line("");
            ++i;
        }
    }
};
}
