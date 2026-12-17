// Verify serve landings, plant order, wrist angle and follow-through continuity
// at the actual 120 Hz simulation rate, including poses between the authored keys.
#include "StrokeTrace.h"
#include <fstream>
#include <cstdio>

using namespace Harbour;
constexpr float Delta=1.f/120;

namespace
{
struct Peak
{
    float value{},time{};
    int actor{},failures{};
    HarbourTest::Distribution range;
    void add(float now,float t,int who,float limit)
    {
        range.Put(now);
        if (now>limit) ++failures;
        if (now<=value) return;
        value=now; time=t; actor=who;
    }
    void report(const char* name)
    {
        std::printf("%s p99 %4.1f max %5.1f at %+.3f %02d (%d) ",
            name,range.P(.99f),value,time,actor,failures);
    }
};
float arc(Vec from,Vec to)
{
    return std::acos(std::clamp(from.Unit().Dot(to.Unit()),-1.f,1.f))*180.f/Pi;
}
}

int main(int argc,char** args)
{
    Rig rig{};
    std::ifstream data("Unreal/Content/Match/Player.bin",std::ios::binary);
    if(!data.seekg(4).read(reinterpret_cast<char*>(&rig),sizeof(rig))) return 2;
    bool valid=true;
    int count=0;
    const int log=argc>1 ? std::atoi(args[1]) : -1;
    const int actor=argc>2 ? std::atoi(args[2]) : -1;
    for (int shot=0;shot<=5;++shot)
    {
        if (log!=-1 && shot!=log) continue;
        Peak rotation,shaft,ankle,racket,chest,wrist;
        for (int who=0;who<TourSize;++who)
        {
            if (actor!=-1 && who!=actor) continue;
            Player p=Player::Select(who);
            p.Z=-12.21f;
            p.Motion=shot==0 ? 0 : shot==2 || shot==3 || shot==5 ? 2 : 1;
            p.Swing=shot==4 ? Stroke::Topspin : shot==5 ? Stroke::Slice : Stroke::Drive;
            p.Slice=shot==5;
            p.Backhand=shot==3 ? 1 : 0;
            p.Preparation=1;
            p.HitDepth=shot==2?.56f:.39f;
            p.HitHeight=shot==5?.61f:1.11f;
            p.HitWidth=shot==5?1.23f:.81f;
            float before=shot==0 ? ServePath::Duration(p.Delivery) : .56f;
            Pose prev;
            bool prior=false;
            for (int i=-int(before/Delta);i<=(shot==2?86:63);++i)
            {
                float t=Delta*i;
                p.MotionTime=t/(t<0 ? before : shot==2?.72f:.53f);
                p.SwingTime=t;
                p.ServingStance=shot==0 && t<0;
                Pose pose;
                pose.Sample(rig,p);
                ++count;
                const auto& z=pose.bone[16];
                if (shot==0)
                {
                    const auto& lead=pose.joint[6];
                    const auto& rear=pose.joint[9];
                    if (i==21 && (lead.y>.108f || rear.y<.28f || lead.z-rear.z<.48f)) valid=false;
                    if (i==-31 && (lead.y>.100f || lead.z<.07f)) valid=false;
                    if (i==0 && (lead.y<.17f || lead.y>.30f || rear.y<.135f)) valid=false;
                    for (int leg:{4,7})
                        if ((pose.joint[leg]-pose.joint[leg+2]).Length()>.919f) valid=false;
                }
                if (shot==2 && i==0 && pose.joint[9].z<pose.joint[6].z+.28f) valid=false;
                if (prior)
                {
                    const auto& last=prev.bone[16];
                    float angle=arc(z.front,last.front);
                    float tilt=arc(z.up,last.up);
                    const auto head=[](const Pose& v){return v.joint[16]+v.bone[16].up*.46f;};
                    const auto speed=[&](int k){return (pose.joint[k]-prev.joint[k]).Length()/Delta;};
                    rotation.add(angle,t,who,40);
                    shaft.add(tilt,t,who,40);
                    ankle.add(std::max(speed(6),speed(9)),t,who,11);
                    racket.add((head(pose)-head(prev)).Length()/Delta,t,who,50);
                    chest.add(speed(1),t,who,10);
                    wrist.add(speed(15),t,who,20);
                    if (actor>=0 && (argc>3 || angle>20 || tilt>20 || speed(6)>8 || speed(9)>8))
                        std::printf("%+.3f %4.0f /%4.0f    axis %+.2f %+.2f %+.2f   face %+.2f %+.2f %+.2f    feet %4.2f %4.2f    L %.2f %+.2f R %.2f %+.2f\n",
                             t,angle,tilt,z.up.x,z.up.y,z.up.z,z.front.x,z.front.y,z.front.z,
                             speed(6),speed(9),pose.joint[6].y,pose.joint[6].z,pose.joint[9].y,pose.joint[9].z);
                }
                prev=pose;
                prior=true;
            }
        }
        valid=valid && !rotation.failures && !shaft.failures && !ankle.failures &&
              !racket.failures && !chest.failures && !wrist.failures;
        std::printf("%d  ",shot);
        rotation.report("face");shaft.report("shaft");ankle.report("ankle");racket.report("head");wrist.report("hand");chest.report("chest");
        std::puts("");
    }
    std::printf("%d frames: %s\n",count,valid?"PASS":"FAILED");
    return valid?0:1;
}
