#pragma once
#include "Rally.h"
#include "DeliveryPose.h"
#include "ServiceSwing.h"
#include "RecoveryPose.h"
#include "CompactStroke.h"
#include "ReadyStep.h"
#include "PracticeFeed.h"
#include "ArmPath.h"
#include "FootPlant.h"
#include "RunningStroke.h"
#include "ForehandDrive.h"
#include "BackhandDrive.h"

namespace Harbour
{
struct Pose
{
    Vec joint[18]{};
    Vec ElbowAxis[2]{};
    Frame bone[17]{};
    Vec StringCentre() const
    {
        return joint[16]+bone[16].up*RacketGeometry::Centre;
    }
    static int Clip(const Player& p)
    {
        if (!p.Motion) return p.Delivery;
        if (p.Slice) return p.Motion==1 ? 8 : 9;
        return p.Motion==1 ? 3+p.Forehand : 6+p.Backhand;
    }

    // Two equal length segments with a preferred elbow or knee direction.
    void Limb(int root,float length,Vec pole,const ArmGuide* guide=nullptr,bool advance=false,float serviceTime=1.f)
    {
        Vec axis=joint[root+2]-joint[root];
        Vec dir=axis.Unit();
        Vec bend=(pole-dir*dir.Dot(pole)).Unit();
        if (root==10 || root==13)
        {
            const float side=root==13?1.f:-1.f;
            const Vec base=bone[1].Apply({side*.16f,.03f,1.f}).Unit();
            const Vec neutral=(pole-base*base.Dot(pole)).Unit();
            bend=SwingArc::Transport(base,dir,neutral);
            if (serviceTime<0) bend=ServiceSwing::Elbow(dir,bend,serviceTime);
            const Vec aim=dir.Cross(bend).Unit();
            const Vec pin=guide ? ArmPath::Elbow(*guide,dir,aim,advance) : aim;
            ElbowAxis[int(root==13)]=pin;
            bend=pin.Cross(dir);
        }
        float height=std::sqrt(std::max(0.f,length*length-.25f*axis.Dot(axis)));
        joint[root+1]=joint[root]+axis*.5f+bend*height;
        for (int i=root;i<root+2;++i)
        {
            Vec delta=joint[i]-joint[i+1];
            bone[i]=Frame::Segment(delta,length);
        }
    }

    // Avoid folding the forearm into the upper chest between the loading
    // and hitting poses. The string centre still has priority at impact.
    Vec Clearance(int root,Vec grip) const
    {
        const Vec delta=grip-joint[root];
        const float z=delta.Dot(bone[1].front);
        const float lateral=delta.Dot(delta)-z*z;
        const float zone=1-Ease(.006f,.145f,lateral);
        const float stop=.219f-.354f*lateral;
        return bone[1].front*(std::max(0.f,stop-z)*zone*(1-Ease(.225f,.617f,-z)));
    }

    void Sample(const Rig& rig,const Player& p,bool advance=false)
    {
        float t=std::clamp(p.MotionTime,-1.f,1.f);
        // Ease the entire skeleton out of running and back into it. Keep
        // both the foot placement and the ready grip continuous across
        // the first and last frames of every stroke.
        const CompactStroke compact(p,t);
        const ForehandDrive forehand(p,t,compact.Weight);
        const float engage=p.Motion<0 ? 0.f : Ease(-1.f,-.706f+compact.Block*.41f,t)*(1-Ease(.66f,1.f,t));
        auto sample=[&rig](float f,int j)
        {
            int a=int(f);
            return Mix(rig.clips[1+a][j],rig.clips[std::min(226,2+a)][j],f-float(a));
        };
        for (int j=0;j<18;++j)
        {
            Vec run=sample(float(187+13*p.Footwork)+p.Stride*12,j);
            Vec ready=Mix(rig.clips[0][j],run,p.Run);
            joint[j]=ready;
            if (p.Motion>=0)
            {
                Vec strike=sample(float(17*Clip(p))+8*(1+t),j);
                if (p.HighPose>0) strike=Mix(strike,sample(170.f+8*(1+t),j),p.HighPose);
                float blend=(j>=4 && j<=9 && p.Motion>0) ? p.Run*(1-Ease(-.65f,-.16f,t)) : 0;
                // A short block uses the running base and keeps the grip in front.
                // Suppress the full authored backswing before compact hand IK.
                float poseWeight=1-.89f*compact.Weight;
                joint[j]=Mix(ready,strike,engage*poseWeight*(1-blend));
            }
        }
        bool single=p.Motion==2 && !p.Backhand && !p.Slice;
        float chest=-joint[17].x, hips=chest*.48f;
        const BackhandDrive backhand(p,t,compact.Weight);
        const float ground=1-p.HighPose;
        if (p.Motion>0 && ground>0)
        {
            const float clipChest=chest,clipHips=hips;
            bool fore=p.Motion==1;
            float intensity=(p.Slice?.79f:1.f)*(.17f+.83f*p.Preparation);
            float factor=(fore?1.f:-1.f)*intensity*(1-Ease(.47f,1,t))*Pi/180;
            float load=Ease(-1,-.51f,t);
            float wind=fore?78.f:single?94.f:88.f;
            float finish=fore?73.f:single?30.f:65.f;
            chest=factor*(wind*load-(wind+finish)*Ease(-.32f,fore?.25f:single?.46f:.33f,t));
            hips=factor*((fore?36.f:45.f)*load-(fore?75.f:single?63.f:80.f)*Ease(-.55f,.17f,t));
            chest=clipChest+(chest-clipChest)*ground;
            hips=clipHips+(hips-clipHips)*ground;
            forehand.Body(joint,hips,chest);
            backhand.Body(joint,hips,chest);
            compact.Step(joint,hips,chest);
        }
        const ReadyStep anticipation(p,engage);
        anticipation.Body(joint);
        const Locomotion runPose(p,t);
        runPose.Apply(joint,hips,chest,p);
        anticipation.Landing(joint,hips,chest);
        if (p.Steps.Lean!=0)
        {
            const float reach=p.Steps.Lean*(p.Motion<0 ? 1.f : 1-Ease(-.791f,-.092f,t));
            const Vec load{reach*.137f,-.107f*std::abs(reach),0};
            for (int k:{0,1,2,3,10,12,13,15,16}) joint[k]=joint[k]+load;
        }
        const RunningStroke running(p);
        running.Apply(joint,hips,chest);
        const RecoveryPose rest(p);
        rest.Stand(joint,hips,chest,p);
        Vec prior=joint[13];
        DeliveryPose delivery;
        if (p.Motion==0) delivery.Apply(p,t,SwingArc::Seconds(p),joint,hips,chest);
        bone[0]=Frame::Torso(hips);
        bone[1]=Frame::Torso(chest,joint[17].y);
        // Align the shoulders with the lateral bend already present in
        // the spine, so that the neckline follows a reaching athlete.
        Vec neck=(joint[2]-joint[1]).Unit();
        Vec back=bone[1].right.Cross(neck).Unit();
        if (back.Length()>.9f)
            bone[1]={neck.Cross(back),neck,back};
        if (p.Motion==0)
        {
            Frame old=bone[1];
            float c=std::cos(delivery.ShoulderLift),s=std::sin(delivery.ShoulderLift);
            bone[1].right=old.right*c+old.up*s;
            bone[1].up=old.up*c-old.right*s;
            Vec tilt=(bone[1].up-old.up)*.26f;
            joint[2]=joint[2]+tilt;
            joint[3]=joint[3]+tilt;
        }
        StrikeZone::SetBase(p,joint,bone[1]);
        if (p.Motion>0)
        {
            const float tick=(p.Z>0 ? -1.f : 1.f)/(120.f*p.Scale());
            const Vec step{tick*p.Hand*p.VelocityX,0,tick*p.VelocityZ};
            p.Trunk.Carry(joint,bone[0],bone[1],step,p.Scale(),SwingArc::Seconds(p),advance);
        }
        const Vec cervical=joint[1]+bone[1].up*.333f+bone[1].front*.014f;
        joint[2]=cervical;
        joint[3]=Mix(joint[3],cervical+Vec{0,.166f,.045f},.64f);
        bone[2]=Frame::Torso(.4f*chest);
        bone[3]=Frame::Torso(.13f*chest);
        for (int side : {-1,1})
        {
            int leg=side<0 ? 4 : 7;
            joint[leg]=joint[0]+bone[0].right*(.095f*side);
            if (p.Motion>0)
            {
                FootPlant::Place(p,side,joint[leg+2],advance,running.Weight);
                StrikeZone::Support(joint[leg],joint[leg+2]);
                if (advance && FootPlant::Transition(p,side,joint[leg+2]))
                    StrikeZone::Support(joint[leg],joint[leg+2]);
            }
            const Vec knee=backhand.Knee(side,forehand.Knee(side,runPose.Knee(side)));
            Limb(leg,.44f,running.Knee(side,knee));
            const float toe=running.Toe(side,backhand.Toe(side,forehand.Toe(side,side*.24f)));
            const float heel=std::max({side>0 ? forehand.Load : backhand.Load,running.Weight,compact.Net});
            const float pitch=heel*std::clamp((joint[leg+2].y-.087f)/.211f,0.f,.55f);
            const float settle=std::max({running.Weight,anticipation.Travel*.68f,compact.Net*compact.Press});
            bone[leg+2]=delivery.Shoe(side,runPose.Shoe(side,toe,pitch,settle));
            joint[side<0?10:13]=joint[1]+bone[1].Apply({side*.205f,.25f,0});
        }
        if (p.Motion>0 && ground>0)
        {
            float load=ground*Ease(-1,-.51f,t)*(1-Ease(-.55f,.17f,t));
            float drive=ground*Ease(-.55f,.17f,t)*(1-Ease(.47f,1,t));
            load*=Ease(.16f,.62f,p.Preparation);
            Vec carry=(joint[13]-prior)*(.60f*Ease(-.06f,-.51f,t)*engage*ground*(1-compact.Weight));
            joint[15]=joint[15]+carry;
            joint[16]=joint[16]+carry;
            if (p.Motion==1)
            {
                joint[12]=Mix(joint[12],joint[10]+Vec{.48f,-.055f,.31f},load);
                joint[12]=Mix(joint[12],joint[10]+bone[1].Apply({-.14f,-.25f,.31f}),drive);
                joint[12]=forehand.Balance(joint[10],bone[1],joint[12]);
            }
            else if (single || p.Slice)
            {
                joint[12]=Mix(joint[12],Mix(joint[15],joint[16],.36f),load);
                joint[12]=Mix(joint[12],joint[10]+Vec{-.44f,-.085f,-.32f},drive*Ease(-.34f,.16f,t));
            }
        }
        Vec axis=(joint[16]-joint[15]).Unit();
        if (p.HighPose>0)
        {
            // On a smash the hoop drops behind the back and travels
            // outside the elbow before accelerating up to the ball.
            axis=SwingArc::Between(axis,SwingArc::OverheadAxis(t),p.HighPose*engage);
        }
        if (p.Motion==0)
        {
            // The racket is a rigid body. Interpolating both endpoints in a
            // straight line collapses the grip vector during a large turn.
            const float index=17.f*Clip(p)+8.f*(1+t);
            const int k=int(index);
            auto shaft=[&](int j)
            {
                return (rig.clips[j+1][16]-rig.clips[j+1][15]).Unit();
            };
            axis=SwingArc::Between(axis,SwingArc::Between(shaft(k),shaft(k+1),index-k),engage);
        }
        if (engage<1)
        {
            float ready=(1-p.Run)*(1-engage);
            axis=SwingArc::Between(axis,Vec{-.32f,.305f,.13f}.Unit(),ready);
            joint[12]=Mix(joint[12],joint[15]+axis*.228f+Vec{-.056f,.018f,.018f},ready);
        }
        if (p.ServingStance)
        {
            // Park the tossing hand underneath the ball until it leaves the hand.
            float wind=p.Motion<0 ? 0.f : t+1.f;
            float hold=1-Ease(.02f,.28f,wind);
            auto toss=ServePath::At(p.Delivery,std::min(wind,ServePath::Release));
            Vec hand{toss.x,toss.y-.049f,toss.z};
            // Continue the arm extension after release, then fold it toward
            // the body as the opposite shoulder rolls over the contact.
            Vec reach=joint[10]+Vec{-.12f,.59f,.17f};
            hand=Mix(hand,reach,Ease(ServePath::Release,.47f,wind));
            joint[12]=Mix(hand,joint[12],Ease(.59f,.89f,wind));
            joint[15]=Mix(joint[15],{.40f,.99f,.20f},hold);
            axis=SwingArc::Between(axis,Vec{.85f,.27f,.26f}.Unit(),hold);
        }
        if (p.Motion==0) ServiceSwing::Shape(p,SwingArc::Seconds(p),joint[13],joint[15],axis);
        anticipation.Hands(joint,axis);
        BackhandDrive::TakeBack(p,t,compact.Weight,joint[15],axis);
        forehand.Finish(joint[13],joint[15],axis);
        backhand.Extend(joint[13],joint[15],axis);
        compact.Hands(joint,axis,engage);
        // The second hand starts at the throat in the ready stance.
        // Slide it onto the handle early when blocking a fast serve
        // instead of trying to catch the racket in the last few ticks.
        float lock=0;
        if (p.TwoHands())
        {
            const float close=t<0 ? .3f+.37f*compact.Block : .3f;
            lock=1-Ease(close,1.f,std::abs(t));
        }
        SwingArc arc;
        if (p.Motion>=0)
        {
            arc=SwingArc::Evaluate(p,joint[13],joint[10]);
            axis=SwingArc::Connect(axis,arc.Shaft,arc.Blend,p);
            joint[15]=Mix(joint[15],arc.Wrist,arc.Blend);
            if (p.Motion>0 && !p.Feeding)
                axis=ArmPath::Shaft(p.Arms[1],axis,SwingArc::Seconds(p),advance);
            if (p.TwoHands())
            {
                const float grasp=ground*(1-p.VolleyPose)*lock;
                const Vec second=joint[15]+axis*.08f;
                const Vec extend=second-joint[10];
                const float shift=std::max(0.f,extend.Length()-.668f)*grasp;
                joint[15]=joint[15]-extend.Unit()*shift;
                joint[12]=Mix(joint[12],joint[15]+axis*.08f,grasp);
            }
        }
        const float awayFromBall=Ease(.047f,.212f,std::abs(SwingArc::Seconds(p)));
        if (p.Motion!=0 && !p.ServingStance && !p.Feeding)
        {
            const float folded=p.Motion<0 ? 1.f : awayFromBall;
            const Vec main=Clearance(13,joint[15]);
            const Vec free=Clearance(10,joint[12]);
            const Vec both=Mix(main,free,.5f)*folded;
            joint[15]=joint[15]+Mix(main*folded,both,lock);
            joint[12]=joint[12]+Mix(free,both,lock);
        }
        if (p.Feeding)
        {
            const float grip=1-Ease(PracticeFeed::Release,.44f,t+1);
            joint[12]=Mix(joint[12],PracticeFeed::Start+Vec{0,-.041f,0},grip);
        }
        rest.Arms(joint,axis);
        if (p.Motion>0 && !p.Feeding)
        {
            const Vec desired=joint[15];
            const float travel=SwingArc::Seconds(p);
            const float braking=Ease(.012f,travel<0 ? .068f : .122f,std::abs(travel));
            // On a jammed return the grip circle can change direction
            // abruptly as the shoulder crosses the ball. Bound only the
            // excess travel and preserve the exact solution on the ball.
            const float guard=Ease(.009f,.027f,std::abs(travel));
            const float room=Ease(.024f,.098f,std::abs(travel));
            const Vec lead=ArmPath::Draw(p.Arms[1],joint[13],desired,room);
            const float stride=.147f-.028f*braking;
            joint[15]=ArmPath::Move(p.Arms[1],lead,stride,guard,advance);
            const Vec priorAxis=axis;
            if (advance || !p.Arms[1].Tracked()) ArmPath::ClearCourt(joint[15],axis,travel);
            if (p.TwoHands())
            {
                joint[12]=joint[12]+(joint[15]-desired+(axis-priorAxis)*.08f)*lock;
                // Guide the upper hand onto the handle while opening
                // the shoulders. Keep both knuckles locked at contact.
                const float join=Ease(.002f,.029f,std::abs(travel));
                const Vec catchGrip=ArmPath::Draw(p.Arms[0],joint[10],joint[12],awayFromBall);
                joint[12]=ArmPath::Move(p.Arms[0],catchGrip,.112f,join,advance);
            }
            else
            {
                const Vec goal=backhand.Guide(p,joint[10],joint[12],joint[15],axis,compact.Weight);
                const Vec free=p.Motion==2 ?
                    ArmPath::Draw(p.Arms[0],joint[10],goal,awayFromBall) : goal;
                joint[12]=ArmPath::Move(p.Arms[0],free,.083f,1.f,advance);
            }
        }
        // Keep limb lengths anatomical even for a defensive reach.
        for (int wrist : {12,15})
        {
            Vec arm=joint[wrist]-joint[wrist-2];
            if (arm.Length()>.674f) joint[wrist]=joint[wrist-2]+arm.Unit()*.674f;
        }
        joint[16]=joint[15];
        Frame strings=SwingArc::GripFrame(axis,arc,p);
        if (p.Motion>=0 && !p.Feeding) strings=ArmPath::Strings(p.Arms[1],strings,advance);
        bone[16]=bone[15]=strings;
        const Vec elbow=Mix({.82f,-1,-.6f},{1,.39f,-.29f},forehand.Wrap);
        Limb(13,.325f,bone[1].Apply(elbow),&p.Arms[1],advance,
             p.Motion==0 ? SwingArc::Seconds(p) : 1.f);
        Limb(10,.32f,bone[1].Apply({-.82f,-1,-.6f}),&p.Arms[0],advance);
        bone[12]=bone[11];
        if (p.ServingStance && (p.Motion<0 || t<-.84f))
            bone[12]=Frame::Along({0,-.28f,-1});
    }
};
}
