#pragma once
#include "SwingArc.h"

namespace Harbour
{
// Reserve room in front of the shirt for the knuckles and both wrists.
// A shoulder-centred arc alone can run through the abdomen when the
// shoulders uncoil faster than the hands. Work in the turning rib frame,
// so the same path also works when the hitter bends down to a low ball.
struct GripClearance
{
    static float Front(Vec point,const Frame& spine)
    {
        const float x=point.Dot(spine.right);
        const float y=point.Dot(spine.up);
        const float z=point.Dot(spine.front);
        const float across=1-Ease(.208f,.409f,std::abs(x));
        const float above=1-Ease(.225f,.427f,y);
        const float below=1-Ease(.241f,.43f,-y);
        const float room=.312f-.083f*Ease(.122f,.368f,std::abs(x));
        // Start guiding the hands before touching the edge of the zone.
        const float gap=room-z;
        const float edge=std::max(0.f,.067f-std::abs(gap));
        return (std::max(0.f,gap)+edge*edge/.268f)*across*above*below;
    }

    static Vec AroundHip(Vec point,const Frame& spine,float side)
    {
        const float x=side*point.Dot(spine.right);
        const float z=point.Dot(spine.front);
        const float yaw=Ease(-.043f,.284f,x-.61f*z);
        const Vec normal=(spine.front*(1-yaw)+spine.right*(side*yaw)).Unit();
        const float y=point.Dot(spine.up);
        const float gate=(1-Ease(.22f,.38f,y))*(1-Ease(.307f,.455f,-y))*
            (1-Ease(.224f,.374f,std::abs(x)))*(1-Ease(.042f,.202f,-z));
        // A low pickup passes the waistband and the top of the thigh.
        const float belt=Ease(.142f,.257f,-y);
        const float space=.225f+.049f*yaw+.033f*belt-point.Dot(normal);
        const float edge=std::max(0.f,.072f-std::abs(space));
        const float extra=std::min(.219f+.037f*belt,std::max(0.f,space)+edge*edge/.288f);
        return normal*(gate*extra);
    }

    static void Apply(const Player& p,Vec centre,const Frame& spine,Vec& grip,Vec& support)
    {
        if (p.Motion<=0 || p.Feeding || p.Slice || p.SingleDrive()) return;
        const float t=SwingArc::Seconds(p);
        // A late ball can already be behind the player's hips. Sending
        // the wrist back to the front in this case would force it to
        // retrace the path just before the block.
        const float room=Ease(-.03f,.249f,p.HitDepth)*Ease(.32f,.664f,p.Preparation);
        const float amount=(1-p.VolleyPose)*(1-p.HighPose)*Ease(-.32f,-.167f,t)*
            (1-Ease(.158f,.298f,t))*Ease(.0005f,.026f,std::abs(t));
        if (amount<=0) return;
        const float pair=p.TwoHands()?1-Ease(.27f,.83f,std::abs(p.MotionTime)):0.f;
        float depth=Front(grip-centre,spine);
        if (pair>0) depth=std::max(depth,pair*Front(support-centre,spine));
        Vec route=spine.front*(depth*room);
        if (room<1)
        {
            // A jammed block can use the entire offset. Begin releasing
            // it before the last three ticks or the hand has to travel
            // the whole width of the hip just as the racket accelerates.
            const float arc=Ease(.003f,.062f,std::abs(t));
            route=route+AroundHip(grip-centre,spine,p.Motion==1 ? 1.f : -1.f)*((1-room)*arc);
        }
        // Both hands share the adjustment once they are on the handle.
        const Vec shift=route*amount;
        grip=grip+shift;
        support=support+shift*pair;
    }

    // Rotate around the shoulder-to-hand line. Changing the pole in
    // shoulder space instead would rotate *with* the forearm and can
    // still put the point of the elbow through the ribs.
    static Vec Elbow(Vec centre,const Frame& spine,Vec middle,Vec axis,Vec bend,float radius,float side)
    {
        const Vec current=middle+bend*radius-centre;
        const float extra=1-Ease(.107f,.248f,current.Dot(spine.front));
        const float sideRoom=1-Ease(.118f,.279f,std::abs(current.Dot(spine.right)));
        const float high=1-Ease(.248f,.39f,current.Dot(spine.up));
        const float weight=extra*sideRoom*high;
        if (weight<=0) return bend;
        const Vec out=spine.front+spine.right*(.62f*side);
        const Vec goal=out-axis*axis.Dot(out);
        const float amount=weight*Ease(.18f,.49f,goal.Length());
        return Mix(bend,goal.Unit(),.72f*amount).Unit();
    }
};
}
