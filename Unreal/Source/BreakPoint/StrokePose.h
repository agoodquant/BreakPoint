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
#include "ClaySlide.h"
#include "ClayRecovery.h"
#include "DriveStep.h"
#include "GripClearance.h"
#include "LegClearance.h"
#include "GroundTurn.h"
#include "OverheadPose.h"
#include "WalkPose.h"

namespace Harbour
{
struct Pose
{
    Vec joint[18]{};
    Vec ElbowAxis[2]{};
    float HeadClearance{},HighReach{};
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
    void Limb(int root,float length,Vec pole,const ArmGuide* guide=nullptr,bool advance=false,float serviceTime=1.f,
              bool clearance=false)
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
            if (root==13 && serviceTime<0) bend=ServiceSwing::Elbow(dir,bend,serviceTime);
            const bool tuck=root==10 && serviceTime>-.21f && serviceTime<.25f;
            if (clearance || tuck)
            {
                const Vec middle=joint[root]+axis*.5f;
                const float radius=std::sqrt(std::max(0.f,length*length-.25f*axis.Dot(axis)));
                if (tuck)
                    bend=LegClearance(joint[4],joint[5],side).Tuck(middle,dir,bend,radius,serviceTime);
                else
                    bend=GripClearance::Elbow(joint[1],bone[1],middle,dir,bend,radius,side);
            }
            const Vec aim=dir.Cross(bend).Unit();
            const Vec pin=guide ? ArmPath::Elbow(*guide,dir,aim,advance) : aim;
            ElbowAxis[int(root==13)]=pin;
            bend=pin.Cross(dir);
        }
        // At full extension a raw square root has infinite slope. Ease
        // through the last few degrees of bend so a two-millimetre foot
        // movement cannot pop the knee in and out of a locked position.
        const float room=length*length-.25f*axis.Dot(axis);
        const float soft=root<10 ? .0076f : .0022f;
        const float residual=std::max(0.f,soft-std::abs(room));
        const float height=std::sqrt(std::max(0.f,room)+residual*residual/(4*soft));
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
        HeadClearance=HighReach=0.f;
        if (p.Gather>0)
        {
            TakePosition(rig,p,advance);
            return;
        }
        if (p.WalkYaw!=0) SampleAction(rig,WalkPose::Local(p),advance);
        else SampleAction(rig,p,advance);
    }

    void TakePosition(const Rig& rig,const Player& p,bool advance)
    {
        // The shot and the walk have finished. Solve the same idle poses
        // used by the point and serve so both ends match to the frame.
        Player idle=Player::Select(p.Identity);
        idle.X=p.X;
        idle.Z=p.Z;
        Player waiting=idle;
        waiting.RestTime=p.RestTime;
        waiting.Reaction=p.Reaction;
        waiting.Stride=p.Stride;
        idle.ServingStance=p.ToServe;
        idle.Alert=p.ToServe ? 0.f : 1.f;
        Pose a,b;
        a.SampleAction(rig,waiting,false);
        b.SampleAction(rig,idle,false);
        const float t=Ease(.05f,.962f,p.Gather);
        for (int i=0;i<18;++i) joint[i]=Mix(a.joint[i],b.joint[i],t);
        for (int i:{0,1,2,3,12,15,16}) bone[i]=WalkPose::Orient(a.bone[i],b.bone[i],t);
        for (int side:{-1,1})
        {
            const int leg=side<0 ? 4 : 7,foot=leg+2;
            joint[leg]=joint[0]+bone[0].right*(.095f*side);
            WalkPose::PositionShoe(p,side,advance,a.joint[foot],a.bone[foot],b.joint[foot],b.bone[foot],
                                   joint[foot],bone[foot]);
            StrikeZone::Support(joint[leg],joint[foot]);
            Limb(leg,.44f,joint[leg+1]-(joint[leg]+joint[foot])*.5f);
            const int arm=side<0 ? 10 : 13;
            const int which=int(side>0);
            joint[arm]=joint[1]+bone[1].Apply({side*.205f,.25f,0});
            const Vec pole=WalkPose::Pole(bone[1],side,joint[arm+2]-joint[arm],
                                           a.ElbowAxis[which],b.ElbowAxis[which],t);
            Limb(arm,side<0 ? .32f : .325f,pole);
        }
        joint[16]=joint[15];
    }

    void SampleAction(const Rig& rig,const Player& p,bool advance)
    {
        float t=std::clamp(p.MotionTime,-1.f,1.f);
        // Ease the entire skeleton out of running and back into it. Keep
        // both the foot placement and the ready grip continuous across
        // the first and last frames of every stroke.
        const CompactStroke compact(p,t);
        const DriveTiming timing(p);
        const ForehandDrive forehand(p,t,compact.Weight,timing);
        const float engage=p.Motion<0 ? 0.f : Ease(-1.f,-.706f+compact.Block*.41f,t)*(1-Ease(.66f,1.f,t));
        auto sample=[&rig](float f,int j)
        {
            int a=int(f);
            return Mix(rig.clips[1+a][j],rig.clips[std::min(226,2+a)][j],f-float(a));
        };
        for (int j=0;j<18;++j)
        {
            Vec run=sample(float(187+13*p.Footwork)+p.Stride*12,j);
            // The shuffle has its own foot path. Keep the upper body
            // side-on instead of importing the forward tilt of a sprint.
            Vec ready=p.ServingStance ? rig.clips[0][j] : Mix(rig.clips[0][j],run,p.Run);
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
        const BackhandDrive backhand(p,t,compact.Weight,timing);
        const float ground=1-p.HighPose;
        if (p.Motion>0 && ground>0)
        {
            GroundTurn::Apply(p,t,timing,forehand,backhand,hips,chest);
            forehand.Body(joint);
            backhand.Body(joint);
            compact.Step(joint,hips,chest);
        }
        const OverheadPose overhead(p,timing);
        overhead.Apply(joint,hips,chest);
        HeadClearance=overhead.Clearance();
        HighReach=overhead.Weight;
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
        const ClaySlide slide(p);
        slide.Apply(joint,hips,chest);
        const RunningStroke running(p);
        running.Apply(joint,hips,chest);
        const ClayRecovery recovery(p,running);
        recovery.Body(joint);
        const DriveStep driveStep(p);
        driveStep.Apply(joint,hips,chest);
        const RecoveryPose rest(p);
        rest.Stand(joint,hips,chest,p);
        Vec prior=joint[13];
        DeliveryPose delivery;
        const bool serve=p.Motion==0 || p.ServingStance;
        if (serve) delivery.Apply(p,p.Motion==0?t:-1.f,p.Motion==0 ? SwingArc::Seconds(p) :
                                  -ServePath::Duration(p.Delivery),joint,hips,chest);
        bone[0]=Frame::Torso(hips);
        bone[1]=Frame::Torso(chest,joint[17].y);
        // Align the shoulders with the lateral bend already present in
        // the spine, so that the neckline follows a reaching athlete.
        Vec neck=(joint[2]-joint[1]).Unit();
        Vec back=bone[1].right.Cross(neck).Unit();
        if (back.Length()>.9f)
            bone[1]={neck.Cross(back),neck,back};
        if (serve || overhead.Weight>0)
        {
            const float roll=serve ? delivery.ShoulderLift : overhead.ShoulderLift;
            Frame old=bone[1];
            float c=std::cos(roll),s=std::sin(roll);
            bone[1].right=old.right*c+old.up*s;
            bone[1].up=old.up*c-old.right*s;
            Vec tilt=(bone[1].up-old.up)*.26f;
            joint[2]=joint[2]+tilt;
            joint[3]=joint[3]+tilt;
        }
        timing.Roll(bone[1]);
        StrikeZone::SetBase(p,joint,bone[1]);
        const float seconds=p.Motion<0 ? (serve ? -1.f : 1.f) : SwingArc::Seconds(p);
        const PoseInertia mass(p.Motion<0 && !serve,serve,p.Feeding,seconds);
        PoseInertia balance=mass;
        // The feet can stop immediately at the end of a shuffle. Let
        // the ribs settle while the tossing hand still cradles the ball.
        // Release the torso before the ball leaves the fingers.
        if (p.ServingStance) balance.Pole=.64f*(1-Ease(.014f,.171f,p.Motion==0 ? t+1 : 0.f));
        if (p.Motion>0 || balance.Pole>0)
        {
            const float tick=(p.Z>0 ? -1.f : 1.f)/(120.f*p.Scale());
            const Vec step{tick*p.Hand*p.VelocityX,0,tick*p.VelocityZ};
            p.Trunk.Carry(joint,bone[0],bone[1],step,p.Scale(),seconds,balance,advance);
            if (advance) OverheadPose::Redirect(p,bone[0],bone[1]);
        }
        // TorsoGuide smooths the belt's lateral axis. Take the tilt
        // from the smoothed trunk on display as well as on a live step.
        if (p.Motion==0) DeliveryPose::Hinge(bone[0],joint,seconds);
        const Vec cervical=joint[1]+bone[1].up*.333f+bone[1].front*.014f;
        joint[2]=cervical;
        joint[3]=Mix(joint[3],cervical+Vec{0,.166f,.045f},.64f);
        bone[2]=Frame::Torso(.4f*chest);
        bone[3]=Frame::Torso(.13f*chest);
        running.Steps(joint);
        recovery.Steps(joint);
        for (int side : {-1,1})
        {
            int leg=side<0 ? 4 : 7;
            joint[leg]=joint[0]+bone[0].right*(.095f*side);
            FootPlant::Place(p,side,joint[leg+2],advance,running.Weight);
            const float toe=overhead.Toe(side,recovery.Toe(side,running.Toe(side,backhand.Toe(side,forehand.Toe(side,side*.24f)))));
            const float heel=std::max({side>0 ? forehand.Load : backhand.Load,running.Weight,compact.Net,overhead.Weight});
            const float pitch=heel*std::clamp((joint[leg+2].y-.087f)/.211f,0.f,.55f);
            const float settle=std::max({running.Weight,anticipation.Travel*.68f,compact.Net*compact.Press});
            bone[leg+2]=delivery.Shoe(side,slide.Shoe(side,runPose.Shoe(side,toe,pitch,settle)));
            FootPlant::Roll(p,side,joint[leg+2],bone[leg+2],advance,running.Weight,driveStep.Free,recovery.Hold(side));
            if (advance && FootPlant::Transition(p,side,joint[leg+2]))
            {
                const float angle=ShoeRoll::Pitch(bone[leg+2]);
                joint[leg+2].y=std::max(joint[leg+2].y,ShoeRoll(angle).Support(bone[leg+2]));
                FootPlant::Retract(p,joint[leg],joint[leg+2]);
            }
            if (advance)
            {
                slide.Ground(side,joint[leg+2],bone[leg+2]);
                recovery.Ground(side,joint[leg+2],bone[leg+2]);
            }
            StrikeZone::Support(joint[leg],joint[leg+2]);
            Vec knee=backhand.Knee(side,forehand.Knee(side,runPose.Knee(side)));
            if (serve)
            {
                const float face=side<0 ? delivery.LeftYaw : delivery.RightYaw;
                knee=Mix(knee,Frame::Torso(face*.85f).front,delivery.Strength*.86f);
            }
            if (overhead.Weight>0) knee=Mix(knee,Frame::Torso(toe).front,overhead.Weight);
            Limb(leg,.44f,running.Knee(side,slide.Knee(side,knee)));
            const Vec socket=Vec{side*.205f,.25f,0}+timing.Shoulder(side);
            joint[side<0?10:13]=joint[1]+bone[1].Apply(socket);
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
                joint[12]=forehand.Balance(p,joint[10],bone[1],joint[12]);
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
            // Gravity is in world units. Convert the actual toss back to
            // the rig instead of changing its acceleration with height.
            const float scale=p.Scale();
            const auto toss=ServePath::At(p.Delivery,std::min(wind,ServePath::Release),scale);
            Vec hand=Vec{toss.x,toss.y,toss.z}*(1.f/scale);
            if (p.Routine.Active())
            {
                hand.y=p.Routine.PalmHeight(scale);
                hand=hand+p.Routine.PalmOffset();
            }
            else hand.y-=ServePath::PalmDepth;
            // Continue the arm extension after release, then fold it toward
            // the body as the opposite shoulder rolls over the contact.
            Vec reach=joint[10]+Vec{-.12f,.59f,.17f};
            hand=Mix(hand,reach,Ease(ServePath::Release,.47f,wind));
            joint[12]=hand;
            ServiceSwing::Separate(p,wind,joint[15],axis);
            if (p.Routine.Active())
            {
                const float bounce=p.Routine.Load();
                joint[15]=joint[15]+Vec{.114f,-.087f,-.074f}*bounce;
                axis=Mix(axis,{.711f,.069f,.701f},bounce).Unit();
            }
        }
        if (p.Motion==0)
        {
            joint[12]=ServiceSwing::Balance(seconds,joint[10],bone[1],joint[12]);
            ServiceSwing::Shape(p,seconds,joint[13],joint[15],axis);
        }
        joint[12]=overhead.Guide(joint[10],bone[1],joint[12]);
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
            arc.Join(p,joint[15],axis);
            if (p.Motion>0 && !p.Feeding && mass.Pole<=0)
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
        const float cradle=BackhandDrive::Cradle(p);
        if (cradle>0) joint[12]=Mix(joint[12],joint[15]+axis*.08f,cradle);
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
        GripClearance::Apply(p,joint[1],bone[1],joint[15],joint[12]);
        overhead.Raise(p,seconds,joint[13],bone[1],joint[15]);
        if (p.Feeding)
        {
            const float grip=1-Ease(PracticeFeed::Release,.44f,t+1);
            joint[12]=Mix(joint[12],PracticeFeed::Start+Vec{0,-.041f,0},grip);
        }
        rest.Arms(joint,axis);
        const float released=p.Motion==0 ? Ease(-.086f,.054f,seconds) : (p.ServingStance ? 0.f : 1.f);
        if (!p.Feeding && released>0)
        {
            const LegClearance path(joint[4],joint[5],-1.f);
            joint[12]=joint[12]+path.FreeHand(joint[12],joint[15])*released;
        }
        if (mass.Pole>0 && p.Arms[1].Tracked())
        {
            // Grip and racket have different inertia. Let the hoop trail
            // the hand on recovery, with the free hand rejoining last.
            const auto& hand=p.Arms[1];
            const auto& freeHand=p.Arms[0];
            if (advance)
            {
                const Vec offset=joint[12]-joint[15];
                joint[15]=mass.Follow(hand.Grip,hand.Travel,joint[15],.157f,.96f);
                axis=ArmPath::Shaft(hand,mass.Turn(hand.Index,hand.Sweep,axis),seconds,true);
                const float pair=p.TwoHands() ? lock*ground*(1-p.VolleyPose) : 0.f;
                const float support=anticipation.Support*anticipation.Ready;
                const Vec steady=Mix(joint[15]+offset,joint[15]+axis*.08f,pair);
                const Vec guided=mass.Follow(freeHand.Grip,freeHand.Travel,joint[12],.164f);
                // After a one-handed finish the free arm can still be
                // well behind the shoulder. Close the gap under its own
                // momentum, then share the motion of the racket throat.
                const float nearby=1-Ease(.037f,.133f,(guided-steady).Length());
                joint[12]=Mix(guided,steady,std::max(pair,.57f*support*nearby));
                if (p.Motion<0)
                {
                    if (p.Backhand && !p.ServingStance && !p.Feeding)
                        joint[12]=ArmPath::CatchGrip(freeHand,hand,joint[15]+axis*.08f,joint[12],p.RestTime);
                    joint[12]=ArmPath::Move(freeHand,joint[12],.076f,1.f,true);
                }
            }
            else
            {
                joint[15]=hand.Grip;
                joint[12]=freeHand.Grip;
                axis=hand.Index;
            }
        }
        if (p.Motion>0 && !p.Feeding)
        {
            const Vec desired=joint[15];
            const float travel=SwingArc::Seconds(p);
            const float braking=Ease(.012f,travel<0 ? .068f : .122f,std::abs(travel));
            // On a jammed return the grip circle can change direction
            // abruptly as the shoulder crosses the ball. Bound only the
            // excess travel and preserve the exact solution on the ball.
            const float guard=Ease(.009f,.027f,std::abs(travel));
            const float room=Ease(.012f,.069f,std::abs(travel));
            const int leg=p.Motion==1 ? 7 : 4;
            const LegClearance path(joint[leg],joint[leg+1],p.Motion==1 ? 1.f : -1.f);
            const Vec target=desired+path.Racket(desired,axis,travel,p.Preparation);
            const Vec lead=ArmPath::Draw(p.Arms[1],joint[13],target,room);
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
                const Vec upper=BackhandDrive::Release(t,bone[1],joint[12],joint[15],axis);
                const Vec catchGrip=ArmPath::Draw(p.Arms[0],joint[10],upper,awayFromBall);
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
        if (!p.Feeding && (p.Motion>=0 || mass.Pole>0)) strings=ArmPath::Strings(p.Arms[1],strings,advance);
        bone[16]=bone[15]=strings;
        const Vec elbow=Mix({.82f,-1,-.6f},{1,.39f,-.29f},forehand.Wrap);
        const bool across=p.Motion>0 && !p.Overhead && !p.Volley && !p.Feeding && p.Preparation>.4f;
        const float service=p.Motion==0 ? SwingArc::Seconds(p) : 1.f;
        Limb(13,.325f,bone[1].Apply(elbow),&p.Arms[1],advance,service,across);
        Limb(10,.32f,bone[1].Apply({-.82f,-1,-.6f}),&p.Arms[0],advance,service,across && p.TwoHands());
        bone[12]=bone[11];
        if (p.ServingStance && (p.Motion<0 || t<-.84f))
            bone[12]=Frame::Along({0,-.28f,-1});
    }
};
}
