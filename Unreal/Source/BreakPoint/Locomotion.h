#pragma once
#include "TennisRig.h"
#include "Roster.h"

namespace Harbour
{
// The phase is measured in strides, not seconds. During stance an ankle
// travels backwards in local space as fast as the athlete moves forwards.
// An open stance at low speed becomes a crossover run on a full sprint.
struct Locomotion
{
    struct Step
    {
        Vec Ankle{};
        float Angle{},Pitch{};
    };
    Step Left,Right;
    float Weight{},Heading{},Run{},Speed{},Sprint{},HipYaw{},ChestYaw{},Support{};
    Vec Direction{},Lateral{};

    Locomotion(const Player& p,float motion)
    {
        float end=p.Z>0 ? -1.f : 1.f;
        Vec velocity{p.VelocityX*end*p.Hand,0,p.VelocityZ*end};
        // Turn the shoes and knees along the mean course of the step.
        // At shuffle speed tiny alternating corrections can otherwise
        // switch the knee from crossover to backpedal every 8 ms.
        if (p.Steps.HasStep) velocity=Mix(p.Steps.BeforeStep,velocity,.5f);
        Speed=velocity.Length();
        if (Speed<.02f) return;
        Direction=velocity.Unit();
        Sprint=Ease(2.5f,7.25f,Speed);
        Run=Ease(.03f,1.83f,Speed);
        if (p.ServingStance) Sprint=0;
        Weight=Run;
        if (p.Motion>=0)
        {
            if (p.Motion==0) Weight*=1-Ease(-1.f,-.78f,motion)+Ease(.62f,1.f,motion);
            else
            {
                float block=1-Ease(.23f,.7f,p.Preparation);
                Weight*=1-Ease(-.79f-.2f*block,-.22f+.174f*block,motion)+Ease(.34f,.91f,motion);
            }
        }
        if (Weight<.0001f) return;
        float runYaw=std::atan2(Direction.x,std::max(.33f,std::abs(Direction.z)));
        // Turn through neutral when a crossover becomes a backpedal.
        // An instantaneous sign change sends both feet through each other.
        runYaw*=1.f-2.f*Ease(.148f,.708f,-Direction.z);
        // On the walk back the entire athlete already faces the path.
        // Applying the running crossover here turns the knee twice.
        Heading=p.Walking ? 0.f : runYaw*(.31f+.77f*Sprint);
        if (p.Pivot!=0)
        {
            // A long retreat uses crossover steps, with the hips leading
            // the chest and the head still reading over the shoulder.
            const float turn=Sign(p.Pivot)*(2.56f-.66f*std::abs(Direction.x));
            Heading+=(turn-Heading)*Ease(0,1,std::abs(p.Pivot));
        }
        const float swing=std::sin(2*Pi*(p.Stride-.07f));
        HipYaw=Heading+.17f*swing;
        ChestYaw=Heading*.78f-.215f*swing;
        if (p.Walking)
        {
            HipYaw=.129f*swing;
            ChestYaw=-.116f*swing;
        }
        if (p.ServingStance) HipYaw=ChestYaw=Heading=0;
        Lateral=Frame::Torso(Heading).right;
        // Vary step length with the athlete and keep both phases half a
        // stride apart. Higher speed shortens the fraction spent planted.
        const float stride=p.StrideLength(Speed)/p.Scale();
        // In the transition between a side shuffle and a crossover run,
        // lift the trailing foot earlier. A full plant plus the wide ready
        // stance would pull the pelvis down between two straight knees.
        const float lateralStep=p.ServingStance ? .69f :
            std::abs(Direction.x)*Ease(.65f,2.9f,Speed)*(1-Ease(4.f,7.25f,Speed));
        const float stance=.56f-Sprint*.312f-.034f*Ease(.6f,2.5f,Speed)-.105f*lateralStep;
        // Weight transfer begins before the other shoe touches down.
        // Taking the difference of the two contact flags drives the hip
        // sideways and back up in a single tick on a crossover.
        Support=std::cos(2*Pi*(p.Stride-stance*.5f+.023f));
        const float separation=p.Walking ? .111f+.046f*lateralStep : .244f-.134f*Sprint-.05f*lateralStep;
        auto foot=[&](int side)
        {
            const float phi=std::fmod(p.Stride+(side<0?.5f:0.f),1.f);
            const float reach=stride*.5f*stance;
            float along=reach-phi*stride;
            float pitch=0,lift=0;
            if (phi>stance)
            {
                float u=(phi-stance)/(1-stance);
                const float air=std::sin(Pi*u);
                // Cubic Hermite interpolation. Match the derivative of the
                // planted segment at lift-off and touchdown to prevent skating.
                float drive=u*u*(3-2*u);
                float slope=u*(1-u)*(1-2*u);
                along=reach*(2*drive-1)-stride*(1-stance)*slope;
                float height=air*air*(1.13f-u*.71f);
                lift=(.12f+.253f*Sprint)*height;
                pitch=air*air*(1-u)*(.18f+.77f*Sprint)-.21f*Ease(.49f,.77f,u)*(1-Ease(.8f,1,u));
            }
            float stanceDepth=p.Walking ? .015f : .067f*(1-Sprint);
            Vec centre=Lateral*(side*separation)+Direction*along;
            centre.z-=side*stanceDepth;
            // The toe rolls over the metatarsal on departure. Keep the
            // outsole clear of the surface, including a slightly raised toe.
            centre.y=.085f+std::max(lift,std::max(.198f*pitch,-.074f*pitch));
            float toe=Heading+side*(p.Walking ? .138f : .221f-.165f*Sprint);
            return Step{centre,toe,pitch};
        };
        Left=foot(-1);
        Right=foot(1);
    }

    void Apply(Vec (&joint)[18],float& hip,float& chest,const Player& p) const
    {
        if (Weight<.0001f) return;
        joint[6]=Mix(joint[6],Left.Ankle,Weight);
        joint[9]=Mix(joint[9],Right.Ankle,Weight);
        const float swing=std::sin(2*Pi*(p.Stride-.09f));
        Vec hips=Lateral*(Support*(.038f-.012f*Sprint));
        hips.y=.867f+.033f*Sprint-(.034f+.021f*Sprint)*Support*Support-.021f*float(p.Footwork==1);
        // Lower the pelvis until the longer of the two planted legs fits.
        for (int side:{-1,1})
        {
            Vec d=(side<0?Left:Right).Ankle-Frame::Torso(HipYaw).right*(side*.095f)-hips;
            float dy=std::sqrt(std::max(.22f,.865f*.865f-d.x*d.x-d.z*d.z));
            const float cap=(side<0?Left:Right).Ankle.y+dy;
            const float corner=std::max(0.f,.051f-std::abs(hips.y-cap));
            hips.y=std::min(hips.y,cap)-corner*corner/(4*.051f);
        }
        float upper=p.Motion<0 ? Weight : Weight*(1-Ease(-.95f,-.54f+.39f*(1-Ease(.25f,.73f,p.Preparation)),p.MotionTime));
        if (p.Motion>=0 && p.MotionTime>0) upper=Weight*Ease(.43f,.92f,p.MotionTime);
        // Let the player keep running while loading a groundstroke.
        // The feet still follow the stride, but the pelvis joins the
        // shoulder turn before the last step comes to rest. Keeping
        // the entire running yaw here twists the waist on a crossover.
        const float turn=p.Motion>0 && !p.Feeding && !p.Volley && !p.Overhead ?
            .82f*Ease(.28f,.82f,p.Preparation)*(1-p.HighPose)*(1-p.VolleyPose) : 0.f;
        const float lower=Weight+(upper-Weight)*turn;
        hip+=(HipYaw-hip)*lower;
        chest+=(ChestYaw-chest)*upper;
        Vec travel=Direction*(p.ServingStance ? .009f : .035f+.084f*Sprint);
        Vec delta=(hips-joint[0])*Weight;
        for (int j:{0,1,2,3,10,12,13,15,16}) joint[j]=joint[j]+delta;
        joint[1]=joint[1]+travel*(upper*.69f);
        joint[2]=joint[2]+travel*upper;
        joint[3]=joint[3]+travel*(upper*1.42f)+Lateral*(upper*swing*.018f);
        joint[17].y+=upper*(.14f+.142f*Sprint-joint[17].y);
        if (p.ServingStance) return;
        float counter=upper*(.56f+.44f*Sprint);
        // Independent hand paths keep the racket head clear of the torso.
        Vec lead=Frame::Torso(ChestYaw).front;
        Vec palm=joint[1]+Lateral*.281f+lead*.308f+Direction*(swing*.174f)+Vec{0,-.077f+.093f*swing,0};
        joint[15]=Mix(joint[15],palm,counter);
        joint[16]=Mix(joint[16],palm+Lateral*.059f+lead*.401f+Vec{0,.134f+.141f*swing,0},counter);
        joint[12]=Mix(joint[12],joint[1]-Lateral*.273f+lead*.254f-Direction*(swing*.236f)+
                      Vec{0,-.056f-.139f*swing,0},counter);
    }

    Frame Shoe(int side,float angle,float pitch=0,float settle=0) const
    {
        const Step& foot=side<0?Left:Right;
        const float stride=Weight*(1-settle);
        return Frame::Torso(angle+(foot.Angle-angle)*stride,pitch+(foot.Pitch-pitch)*stride);
    }
    Vec Knee(int side) const
    {
        return Frame::Torso(Heading*Weight).Apply({side*.32f,-.1f,1.f});
    }
};
}
