#pragma once
#include "MuscleLoad.h"
#include "BodyPose.h"

namespace Harbour
{
// Precompute signed changes in the local basis of the
// fitted limb. Only vertices between the cuffs and joints have a binding.
// The shoulder, elbow, patella, wristband, socks and hand grips stay put.
struct MuscleShape
{
    int Vertex{},Bone{};
    struct Target
    {
        Vec Offset{},Slope{};
        void Add(Vec radial,Vec normal,float u,float length,float radius,
                 Vec facing,float middle,float span,float size)
        {
            const float along=(u-middle)/span;
            if (std::abs(along)>=1) return;
            const Vec around{radial.z,0,-radial.x};
            const float cross=radial.Dot(facing);
            const float cosine=.5f+.5f*cross;
            const float profile=1.f-along*along;
            const float roll=cosine*cosine-.236f;
            // Redistribute fullness around the circumference. Remove
            // some bulk at the flanks with no discontinuity at either
            // end of the muscle. Local up is opposite increasing u.
            const float h=size*profile*profile;
            Offset=Offset+radial*(roll*h);
            const float side=h*cosine*around.Dot(facing)/radius;
            const float axial=4*size*profile*along*roll/(length*span);
            const Vec gradient=around*side+Vec{0,axial,0};
            Slope=Slope+normal*gradient.Dot(normal)-gradient;
        }
    };
    Target Flex,Extend,Shorten,Tendons;
    float Yield{},Gradient{};

    // Fitted vertices can carry two bones around a knee or elbow. Taper
    // the correction out before that blend switches to the other basis.
    template<typename VertexType>
    bool Bind(int index,const VertexType& v)
    {
        const bool next=v.Weight>.5f;
        const int bone=int(v.Segment)+int(next);
        if (bone==12 || bone==15) return false;
        const Vec q=next ? v.PositionB : v.PositionA;
        const float u=-q.y;
        if (u<0 || u>1) return false;
        const float weight=Ease(.5f,.952f,next ? v.Weight : 1-v.Weight);
        const Vec normal=(next ? v.NormalB : v.NormalA).Unit();
        const Vec radial=Vec{normal.x,0,normal.z}.Unit();
        if (radial.Dot(radial)<.99f) return false;
        const float side=bone==10 || bone==11 || bone==4 || bone==5 ? -1.f : 1.f;
        // Ease displacement to zero at the two tendons. Local y runs
        // towards the proximal joint, opposite the direction of u.
        const auto belly=[&](float middle,float span,float length)
        {
            const float along=(u-middle)/span;
            const float profile=std::max(0.f,1-along*along);
            Yield=weight*profile*profile;
            Gradient=-4*weight*along*profile/(length*span);
        };
        const auto add=[&](Target& group,float x,float z,float middle,float span,
                           float millimetres,float length,float radius)
        {
            group.Add(radial,normal,u,length,radius,Vec{x,0,z}.Unit(),middle,span,
                      .001f*weight*millimetres);
        };
        switch (bone)
        {
        case 10: case 13:
            belly(.629f,.268f,.325f);
            // Local front points into the bend of the elbow. The long
            // head of the triceps lies further back under the sleeve.
            add(Flex,-.18f,1,.645f,.252f,12.4f,.325f,.052f);
            add(Flex,.92f,.32f,.764f,.156f,3.5f,.325f,.049f);
            add(Extend,.19f,-1,.626f,.283f,10.9f,.325f,.052f);
            add(Extend,-.75f,-.59f,.741f,.151f,3.8f,.325f,.047f);
            // Shift the peak up the arm as the biceps shortens. A
            // matched negative lobe takes volume out of the distal half.
            add(Shorten,-.19f,1,.534f,.153f,2.63f,.325f,.053f);
            add(Shorten,-.19f,1,.743f,.153f,-2.63f,.325f,.048f);
            add(Shorten,.18f,-1,.562f,.161f,-2.31f,.325f,.053f);
            add(Shorten,.18f,-1,.746f,.161f,2.31f,.325f,.048f);
            break;
        case 11: case 14:
            belly(.452f,.389f,.278f);
            // Forearm ridges pass obliquely from elbow toward the grip.
            add(Flex,.96f-u,1,.334f,.318f,7.9f,.278f,.042f);
            add(Extend,-1,.58f-u,.274f,.274f,8.7f,.278f,.043f);
            add(Extend,-.71f+u,-1,.449f,.352f,4.9f,.278f,.039f);
            // The radial side crosses the wrist obliquely. These low
            // ridges vanish at the wristband, leaving the hand solve free.
            add(Tendons,.88f-u*.64f,1,.62f,.233f,2.3f,.278f,.034f);
            add(Tendons,-.78f+u*.37f,-1,.61f,.222f,1.91f,.278f,.035f);
            add(Tendons,-1,.26f,.656f,.19f,-1.69f,.278f,.033f);
            break;
        case 4: case 7:
            belly(.692f,.228f,.44f);
            add(Flex,.58f*side,1,.667f,.216f,8.7f,.44f,.072f);
            add(Flex,-.64f*side,1,.794f,.134f,5.2f,.44f,.065f);
            add(Extend,.22f*side,-1,.629f,.201f,6.5f,.44f,.07f);
            break;
        case 5: case 8:
            belly(.311f,.267f,.44f);
            add(Flex,-.53f*side,-1,.284f,.243f,9.75f,.44f,.054f);
            add(Flex,.76f*side,-1,.237f,.166f,5.4f,.44f,.056f);
            add(Extend,.411f*side,1,.361f,.247f,4.4f,.44f,.054f);
            break;
        default: return false;
        }
        Vertex=index;
        Bone=bone;
        return Yield>0 || Flex.Offset.Dot(Flex.Offset)+Extend.Offset.Dot(Extend.Offset)+
            Shorten.Offset.Dot(Shorten.Offset)+Tendons.Offset.Dot(Tendons.Offset)>1.e-15f;
    }

    void Apply(const BodyPose& body,const MuscleLoad& load,Vec& point,Vec& normal) const
    {
        const auto& pulse=load.Limb[Bone];
        const auto& axis=body.Parts[Bone].Normal;
        point=point+axis.Apply(Flex.Offset*pulse.Flex+Extend.Offset*pulse.Extend);
        normal=normal+axis.Apply(Flex.Slope*pulse.Flex+Extend.Slope*pulse.Extend);
        if (pulse.Shorten!=0 || pulse.Grip!=0)
        {
            point=point+axis.Apply(Shorten.Offset*pulse.Shorten+Tendons.Offset*pulse.Grip);
            normal=normal+axis.Apply(Shorten.Slope*pulse.Shorten+Tendons.Slope*pulse.Grip);
        }
        if (Yield<=0) return;
        Vec travel=pulse.Travel;
        if (pulse.Roll!=0)
        {
            // Small-angle rotation about the solved forearm. The second
            // order term preserves the radius as the muscles roll.
            const float theta=Yield*pulse.Roll;
            const Vec turn=axis.up.Cross(point-body.Parts[Bone].Origin);
            const Vec slope=axis.up.Cross(normal);
            travel=travel+(turn+axis.up.Cross(turn)*(.5f*theta))*pulse.Roll;
            normal=normal+(slope+axis.up.Cross(slope)*(.5f*theta))*theta;
        }
        point=point+travel*Yield;
        normal=normal+axis.up*(Gradient*travel.Dot(normal));
    }
};
}
