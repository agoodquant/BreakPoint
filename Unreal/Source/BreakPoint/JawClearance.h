#pragma once
#include "StrokePose.h"

namespace Harbour
{
// The skull follows the ball while the collarbones turn underneath it.
// Work in body metres, from the base of the neck to the upper joint.
// Re-evaluate from the uncorrected pose on every sample, including seeks.
struct JawClearance
{
    static Vec Base(const Pose& pose)
    {
        const auto& chest=pose.bone[1];
        return pose.joint[1]+chest.up*.331f+chest.front*.026f;
    }

    // Rounded positive part. Pick up the load over the width of the
    // contact patch instead of catching on its edge in a single frame.
    static float Support(float depth,float width)
    {
        const float shoulder=std::max(0.f,width-std::abs(depth));
        return std::max(0.f,depth)+shoulder*shoulder/(4*width);
    }

    // The soft binding gives slightly when the jaw presses into it.
    // Apply this at its root so the shirt, skin and shadow share a seam.
    static float Compression(const Pose& pose,Vec collar)
    {
        const auto& chest=pose.bone[1];
        const auto& head=pose.bone[3];
        const Vec edge=pose.joint[3]+head.front*.092f-head.up*.1185f-collar;
        const float side=Ease(.018f,.068f,std::abs(edge.Dot(chest.right)));
        const float proximity=1-Ease(.025f,.087f,std::abs(edge.Dot(chest.front)));
        return .0066f*side*proximity*(1-Ease(0.f,.023f,edge.Dot(chest.up)));
    }

    static Vec Seat(const Pose& pose,const Frame& head,Vec neck,float brace)
    {
        const auto& chest=pose.bone[1];
        // Working from the joint lets the chin describe an arc as the
        // player looks down. The front of the binding drops below the
        // clavicles. Keep room for the jaw to open under load.
        const Vec chin=neck+head.front*.1012f-head.up*.0609f;
        const float front=Ease(.02f,.16f,chin.Dot(chest.front));
        // A sleeve passing under the jaw stays high even as the
        // shoulders unwind. Keep the lift through the crossing, then
        // let it go over the full arc of the upper arm. At straight
        // ahead the correction vanishes on both sides of the switch.
        const float side=head.front.Dot(chest.right);
        const int arm=side<0 ? 10 : 13;
        const Vec span=pose.joint[arm+1]-pose.joint[arm];
        const float across=Ease(0,.16f,-side*span.Dot(chest.right));
        const float high=Ease(-.18f,.11f,span.Dot(chest.up));
        const float height=.009f-.0135f*front+.0056f*brace+.015f*side*side+.021f*across*high;
        const float low=(1-Ease(-.013f,.594f,head.front.y))*(1-pose.HighReach);
        const float lift=Support(height-chin.Dot(chest.up),.044f)*low;
        const Vec lean=neck-chest.up*neck.Dot(chest.up);
        const float load=Ease(0,.059f,lift);
        const Vec seat=neck+chest.up*lift-(lean*.44f+chest.right*(.0086f*side))*load;
        const float length=std::max(.001f,seat.Length());
        return seat*(1.f-Support(length-.1067f,.0165f)/length);
    }
};
}
