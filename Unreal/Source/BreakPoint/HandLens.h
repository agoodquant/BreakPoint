#pragma once
#include "CourtsideLens.h"
#include "PlayerSpace.h"
#include "StrokePose.h"
#include <vector>

namespace Harbour
{
// Track the grip in court space. A hand can reverse direction faster
// than a camera can pan. Use both sides of the recorded moment and
// keep a single sightline for the whole stroke, including a serve toss.
class HandLens
{
    static constexpr float Throw=3.42f;
    struct Sample
    {
        Vec Grip,Aim,Shaft,Head,Chest,Hip;
        Vec NearShoulder,Elbow,OtherShoulder,OtherElbow,OtherHand;

        float Obstruction(Vec ray) const
        {
            const auto cover=[&](Vec a,Vec b,float r){return CourtsideLens::Cover(a,b,ray,r);};
            // Exclude the last part of each forearm: it belongs in
            // view when both hands come together on the tape.
            const float endOn=std::abs(Shaft.Dot(ray));
            const float frame=Ease(.58f,.94f,endOn)+2.8f*Ease(.82f,1.f,endOn);
            const float straight=Ease(.72f,.992f,std::abs(Elbow.Unit().Dot(ray)));
            // A forward-facing camera can look through the mesh of
            // the net on a low volley. Prefer a clear side seat.
            const float crossing=(Grip.z+ray.z*Throw)*Grip.z<=0 && std::abs(ray.z)>.001f ?
                1-Ease(1.05f,1.27f,Grip.y-Grip.z*ray.y/ray.z) : 0.f;
            const float body=cover(Hip,Chest,.172f)+cover(NearShoulder,OtherShoulder,.119f)+
                             cover(Chest,Head,.092f)+cover(Head,Head,.143f);
            const float arm=cover(NearShoulder,Elbow,.081f)+cover(Elbow,Elbow*.44f,.056f)+
                            cover(OtherShoulder,OtherElbow,.081f)+
                            cover(OtherElbow,Mix(OtherElbow,OtherHand,.63f),.059f);
            return 5.3f*body+2.24f*arm+frame+.9f*straight+9.f*crossing;
        }
    };
    std::vector<Sample> Frames;
    Vec Axis{},Station{};
    int Strike{};

    // A partly travelling mount reduces the pan on a wide run. The
    // height limit also applies when the wrist dips towards the clay.
    static Vec Ray(Vec axis,Vec station,Vec at)
    {
        Vec v=Mix(axis,(station-at).Unit(),.37f).Unit();
        v.y=std::max(v.y,(.46f-at.y)/Throw);
        return v.Unit();
    }

public:
    void Begin(int count)
    {
        Frames.clear();
        Frames.reserve(count);
    }
    void Add(const PlayerSpace& space,const Pose& pose)
    {
        const auto& j=pose.joint;
        const auto shaft=pose.bone[16].up;
        const auto grip=j[16]+shaft*.024f;
        const auto d=[&](int i){return space.Direction(j[i]-grip);};
        Frames.push_back({space.Point(grip),{},space.Direction(shaft),d(3),d(1),d(0),d(13),d(14),d(10),d(11),d(12)});
    }
    void Fit(int contact,const Player& p,int side)
    {
        Strike=contact;
        const auto home=Frames[Strike].Grip;
        const PlayerSpace space(p,side);
        const float wing=p.Motion==2 ? -1.f : 1.f;
        const bool high=p.Motion==0 || p.Overhead;
        const int last=int(Frames.size())-1;
        float best=1.e12f;
        // Judge the actual sightline in the backswing and through the
        // release. A seat looking straight down the shaft hides the grip.
        for (float pitch:{-.217f,.041f,.292f,.527f,.824f})
        for (int j=-7;j<=11;++j)
        {
            const float angle=j*.174f;
            const auto axis=space.Direction({wing*std::sin(angle),pitch,std::cos(angle)}).Unit();
            const auto seat=home+axis*Throw;
            float cost=3.8f*std::abs(angle-(high ? .93f : .52f))+4.f*std::abs(pitch-.185f);
            for (int k=Strike%4;k<=last && cost<best;k+=4)
            {
                const auto& f=Frames[k];
                const float age=float(std::abs(k-Strike));
                const float weight=.22f+.78f*(1-Ease(11,56,age));
                const auto dir=Ray(axis,seat,f.Grip);
                cost+=weight*f.Obstruction(dir);
            }
            if (cost>=best) continue;
            // The shaft can pass in front of the lens between samples
            // at full speed. Check every tick close to the ball.
            float worst=0;
            for (int k=std::max(0,Strike-22);k<=std::min(Strike+23,last);++k)
            {
                const auto& f=Frames[k];
                const auto dir=Ray(axis,seat,f.Grip);
                worst=std::max(worst,std::abs(f.Shaft.Dot(dir)));
            }
            cost+=51.f*Ease(.79f,.995f,worst);
            if (cost>=best) continue;
            best=cost;
            Axis=axis;
            Station=seat;
        }
        for (int i=0;i<=last;++i)
        {
            Vec mean{};
            for (int k=-6;k<=6;++k)
                mean=mean+Frames[std::clamp(i+k,0,last)].Grip*float(7-std::abs(k));
            auto& f=Frames[i];
            const auto lead=mean*(1.f/49.f)-f.Grip;
            // Smoothly bound look-ahead to 24 mm, even as the wrist
            // changes direction above the shoulder on a fast finish.
            f.Aim=f.Grip+lead*(.024f/std::sqrt(.024f*.024f+lead.Dot(lead)));
        }
    }
    Vec GripAt(float at) const
    {
        const int i=int(at);
        return Mix(Frames[i].Grip,Frames[std::min(i+1,int(Frames.size()-1))].Grip,at-i);
    }
    CourtsideLens Compose(float at,float scale,bool panels) const
    {
        const int i=int(at);
        const auto aim=Mix(Frames[i].Aim,Frames[std::min(i+1,int(Frames.size()-1))].Aim,at-i);
        const auto eye=aim+Ray(Axis,Station,aim)*Throw;
        const float room=Ease(9.f,59.f,std::abs(at-Strike));
        const float half=(.172f+.037f*room)*scale*(panels ? 1.28f : 1.f);
        return {eye,aim,360.f/Pi*std::atan((16.f/9.f)*half/Throw)};
    }
};
}
