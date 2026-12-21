#pragma once
#include "BodyPose.h"
#include "PlayerFocus.h"
#include "PlayerSpace.h"
#include <vector>

namespace Harbour
{
// The same measurement model serves a programmed feed and a recorded
// point. Positions are in world metres. The far baseline is rotated by
// half a turn, independent of which hand holds the racket.
class RacketTrack
{
public:
    static constexpr float Hz=120.f;
    static constexpr float Step=1.f/Hz;
    // Both tracks come from the same solved pose as the held racket.
    // Include the root and handedness here so projected paths also work
    // after a camera cut, on left-handed contacts and during a serve.
    struct Measurement
    {
        Vec Handle,Strings;
        float Shoulder,Hip;
        PlayerFocus Look{};
        static Measurement From(const Player& player,const Pose& pose,int side=0)
        {
            const PlayerSpace space(player,side);
            // Measure what the viewer sees. A reaching shoulder blade
            // can lead the rib cage, even when the trunk is side-on.
            const auto angle=[](Vec axis)
            {
                return std::atan2(-axis.z,axis.x)*180.f/Pi;
            };
            return {space.Point(pose.joint[15]),space.Point(pose.StringCentre()),
                    angle(pose.joint[13]-pose.joint[10]),angle(pose.joint[7]-pose.joint[4])};
        }
        float Separation() const
        {
            return std::abs(std::remainder(Shoulder-Hip,360.f));
        }
    };
    int LastSample() const {return std::max(0,int(Measures.size())-1);}
    const Measurement& Measure(int i) const {return Measures[std::clamp(i,0,LastSample())];}
    Vec RacketVelocity(int i) const {return Velocity(i,&Measurement::Strings);}
    float HandleSpeed(int i) const {return Velocity(i,&Measurement::Handle).Length()*3.6f;}
    float RacketSpeed(int i) const {return RacketVelocity(i).Length()*3.6f;}
    float PathAngle(int i) const
    {
        const auto v=RacketVelocity(i);
        return std::atan2(v.y,std::hypot(v.x,v.z))*180.f/Pi;
    }

protected:
    std::vector<Measurement> Measures;
private:
    Vec Velocity(int i,Vec Measurement::*point) const
    {
        if (Measures.empty()) return {};
        const int frame=std::clamp(i,0,LastSample());
        const int a=std::max(frame-1,0),b=std::min(frame+1,LastSample());
        return (Measure(b).*point-Measure(a).*point)*(Hz/std::max(1,b-a));
    }
};
}
