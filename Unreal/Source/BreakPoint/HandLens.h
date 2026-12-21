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

        // A forearm beside the grip belongs in the shot. An arm in
        // front of it can cover the fingers for an entire backswing.
        // Score the exact centre separately from the surrounding frame.
        struct View
        {
            float Surround,Blocked,Strings;
        };

        View Obstruction(Vec ray) const
        {
            float blocked=0;
            const auto cover=[&](Vec a,Vec b,float outer,float inner)
            {
                const auto hit=CourtsideLens::ProjectSegment(a,b,ray);
                blocked+=Ease(.042f,.071f,hit.Depth)*(1-Ease(-.009f,.02f,hit.Distance-inner));
                return hit.Cover(outer);
            };
            float body=cover(Hip,Chest,.172f,.146f);
            body+=cover(NearShoulder,OtherShoulder,.119f,.092f);
            body+=cover(Chest,Head,.092f,.08f);
            body+=cover(Head,Head,.143f,.122f);
            const float trunk=blocked;
            blocked=0;
            float arm=cover(NearShoulder,Elbow,.081f,.062f);
            arm+=cover(Elbow,Mix(Elbow,Shaft*(-.024f),.56f),.056f,.044f);
            arm+=cover(OtherShoulder,OtherElbow,.081f,.062f);
            arm+=cover(OtherElbow,Mix(OtherElbow,OtherHand,.62f),.059f,.044f);
            const float along=Shaft.Dot(ray);
            const float endOn=std::abs(along);
            const float frame=Ease(.58f,.94f,endOn)+2.8f*Ease(.82f,1.f,endOn);
            const float straight=Ease(.72f,.992f,std::abs(Elbow.Unit().Dot(ray)));
            const float crossing=(Grip.z+ray.z*Throw)*Grip.z<=0 && std::abs(ray.z)>.001f ?
                1-Ease(1.05f,1.27f,Grip.y-Grip.z*ray.y/ray.z) : 0.f;
            const float surround=5.3f*body+2.24f*arm+frame+.9f*straight+9.f*crossing;
            return {surround,std::max(trunk,blocked),Ease(.915f,.97f,along)};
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
        for (float pitch:{-.217f,.041f,.292f,.527f,.824f,-.38f,-.128f,.162f,.406f,.661f})
        for (int j=-11;j<=16;++j)
        {
            const float angle=j*.125f;
            const auto axis=space.Direction({wing*std::sin(angle),pitch,std::cos(angle)}).Unit();
            const auto seat=home+axis*Throw;
            float cost=3.8f*std::abs(angle-(high ? .93f : .52f))+4.f*std::abs(pitch-.185f);
            // At each 60 Hz display sample check for an object in front
            // of the grip. Penalise both a long obstruction and a brief
            // severe one, including when the strings face the camera.
            float arm=0,hoop=0;
            for (int k=Strike%2;k<=last && cost<best;k+=2)
            {
                const auto& f=Frames[k];
                const auto view=f.Obstruction(Ray(axis,seat,f.Grip));
                arm=std::max(arm,view.Blocked);
                hoop=std::max(hoop,view.Strings);
                cost+=15.f*view.Blocked+22.f*view.Strings;
                if ((k-Strike)%4==0)
                {
                    const float age=float(std::abs(k-Strike));
                    cost+=(.22f+.78f*(1-Ease(11,56,age)))*view.Surround;
                }
            }
            cost+=30.f*arm+44.f*hoop;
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
            cost+=51.f*Ease(.79f,.995f,worst)+180.f*Ease(.922f,.963f,worst);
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
