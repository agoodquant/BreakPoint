#pragma once
#include "MuscleLoad.h"
#include "BodyPose.h"
#include "ArmSections.h"

namespace Harbour
{
// Precompute signed changes in the local basis of the
// fitted limb. Only vertices between the cuffs and joints have a binding.
// The correction works around the solved joints and ends before the hands.
struct MuscleShape
{
    int Vertex{},Bone{};
    struct Target
    {
        Vec Offset{},Slope{};
        // Narrow muscle heads need their own angular derivative. The
        // subtracted circular mean moves tissue from the sides of the
        // arm instead of inflating the entire limb under load.
        void Add(Vec radial,Vec normal,float u,float length,float radius,Vec facing,
                 float middle,float span,float size,int power=2,float mean=.236f)
        {
            const float t=(u-middle)/span;
            if (std::abs(t)>=1.f) return;
            const Vec around{radial.z,0,-radial.x};
            const float c=.5f+.5f*radial.Dot(facing);
            float base=1;
            for (int i=1;i<power;++i) base*=c;
            const float angular=c*base-mean;
            const float width=1.f-t*t;
            const float h=size*width*width;
            Offset=Offset+radial*(h*angular);
            const float side=h*.5f*power*base*around.Dot(facing)/radius;
            const float axial=4*size*width*t*angular/(length*span);
            const Vec gradient=around*side+Vec{0,axial,0};
            Slope=Slope+normal*gradient.Dot(normal)-gradient;
        }
    };
    Target Flex,Extend,Shorten,Tendons;
    float Yield{},Gradient{};
    ElbowVolume::Binding Elbow;

    // Fitted vertices can carry two bones around a knee or elbow. Taper
    // the correction out before that blend switches to the other basis.
    template<typename VertexType>
    bool Bind(int index,const VertexType& v,const ArmSections& arms)
    {
        const bool next=v.Weight>.5f;
        const int bone=int(v.Segment)+int(next);
        if (bone==12 || bone==15) return false;
        Vertex=index;
        Bone=bone;
        ArmSections::SectionPoint site{};
        if (bone>=10)
        {
            site=arms.Locate(v);
            Elbow.Fit(site);
        }
        const Vec q=next ? v.PositionB : v.PositionA;
        const float u=-q.y;
        if (u<0 || u>1) return Elbow.Height>0;
        const float weight=Ease(.5f,.952f,next ? v.Weight : 1-v.Weight);
        const Vec normal=(next ? v.NormalB : v.NormalA).Unit();
        const Vec radial=bone>=10 ? site.Radial : Vec{normal.x,0,normal.z}.Unit();
        if (radial.Dot(radial)<.99f) return Elbow.Height>0;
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
        // The two elbow pins share an orientation in character space.
        // Reflect the local axes for the opposite arm before calculating
        // the slopes. Legs retain the broader angular profile of the base mesh.
        const auto head=[&](Target& group,float x,float z,float middle,float span,
                            float mm,int power)
        {
            const bool forearm=bone==11 || bone==14;
            const float radius=forearm ? .046f-.0155f*u : .054f-.013f*Ease(.651f,.93f,u);
            // Mean of ((1+cos(theta))/2)^power over a full turn.
            const float mean=power==4 ? .2734375f : power==8 ? .19638062f : .16118026f;
            group.Add(radial,normal,u,forearm ? .278f : .325f,radius,Vec{side*x,0,z}.Unit(),
                       middle,span,.001f*weight*mm,power,mean);
        };
        switch (bone)
        {
        case 10: case 13:
            belly(.629f,.268f,.325f);
            // The short head is medial. The brachialis sits further
            // down towards the elbow, visible past the biceps on a curl.
            head(Flex,-.28f,1,.622f,.263f,10.46f,4);
            head(Flex,.27f,1,.633f,.217f,3.77f,8);
            head(Flex,1,.34f,.766f,.167f,5.95f,8);
            head(Flex,-.91f,.52f,.771f,.151f,3.3f,8);
            // The two visible heads of the triceps run into a flatter
            // common tendon. Separate them in extension, then let the
            // lateral one hold its shape as the elbow starts to fold.
            head(Extend,-.45f,-1,.589f,.292f,9.7f,4);
            head(Extend,.62f,-1,.662f,.219f,8.21f,8);
            head(Extend,.02f,-1,.713f,.15f,-2.62f,12);
            head(Extend,-.91f,-.38f,.757f,.158f,4.39f,8);
            // Transfer fullness proximally during flexion and back down
            // the arm during extension without moving either joint.
            head(Shorten,-.19f,1,.528f,.15f,3.29f,4);
            head(Shorten,-.19f,1,.757f,.15f,-3.29f,4);
            head(Shorten,.23f,-1,.56f,.155f,-2.45f,4);
            head(Shorten,.23f,-1,.739f,.155f,2.45f,4);
            break;
        case 11: case 14:
            belly(.452f,.389f,.278f);
            // The brachioradialis and radial extensors form the outer
            // bank. The inner flexors cross obliquely toward the grip.
            head(Flex,.92f,.15f+u,.318f,.302f,7.36f,4);
            head(Flex,-.85f+.98f*u,1,.337f,.295f,6.75f,8);
            head(Flex,.18f-u,1,.225f,.168f,-1.6f,12);
            head(Extend,1,-.35f-u*.72f,.281f,.266f,7.68f,4);
            head(Extend,-.85f+.79f*u,-1,.403f,.346f,6.22f,8);
            head(Extend,.29f,-1,.347f,.214f,-1.56f,8);
            head(Tendons,.88f-u*.64f,1,.62f,.233f,2.92f,12);
            head(Tendons,-.78f+u*.37f,-1,.61f,.222f,2.31f,12);
            head(Tendons,-1,.26f,.656f,.19f,-1.14f,8);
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
        return Elbow.Height>0 || Yield>0 || Flex.Offset.Dot(Flex.Offset)+Extend.Offset.Dot(Extend.Offset)+
            Shorten.Offset.Dot(Shorten.Offset)+Tendons.Offset.Dot(Tendons.Offset)>1.e-15f;
    }

    void Apply(const BodyPose& body,const MuscleLoad& load,Vec& point,Vec& normal) const
    {
        if (Elbow.Height>0) Elbow.Apply(body.Elbows[Bone>=13],point,normal);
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
