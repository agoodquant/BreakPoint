#pragma once
#include "PlayingStyle.h"
#include "DriveRelease.h"
#include "StrikeZone.h"
#include "ServiceSwing.h"

namespace Harbour
{
// Wind-up and finish are articulated poses. Around impact the wrist and
// the racket rotate at different rates on the same continuous arc. This
// prevents the racket head slowing to a stop at a keyframe on the ball.
struct SwingArc
{
    Vec Wrist{},Shaft{},ImpactAxis{},Square{};
    float Blend{},Roll{};

    static Vec Rotate(Vec value,Vec axis,float radians)
    {
        float s=std::sin(radians),c=std::cos(radians);
        return value*c+axis.Cross(value)*s+axis*(axis.Dot(value)*(1-c));
    }

    static Vec Between(Vec a,Vec b,float w)
    {
        if (w<=0) return a;
        if (w>=1) return b;
        Vec n=a.Cross(b);
        const float l=n.Length();
        if (l<.001f) return Mix(a,b,w).Unit();
        return Rotate(a,n*(1.f/l),w*std::atan2(l,a.Dot(b))).Unit();
    }

    // An elbow-height guide determines the side of a large turn.
    // If the axes are almost antipodal, a shortest-path blend alone
    // can change its direction between two neighbouring samples.
    static Vec Connect(Vec base,Vec shaft,float weight,const Player& p,bool block=false)
    {
        if (weight<=0) return base;
        if (weight>=1) return shaft;
        const float split=1-(block ? Ease(-.98f,-.82f,base.Dot(shaft)) :
                                       Ease(-.83f,-.16f,base.Dot(shaft)));
        if (split<=0 || p.Motion==0) return Between(base,shaft,weight);
        const float side=p.Motion==1?1.f:-1.f;
        Vec guide=block ? Vec{side,.43f,0}.Unit() : Vec{side*.29f,.34f,.78f}.Unit();
        if (p.Overhead) guide={0,1,0};
        Vec mid=Mix((base+shaft)*.5f,guide,split).Unit();
        Vec early=Between(base,mid,weight);
        Vec late=Between(mid,shaft,weight);
        return Between(early,late,weight);
    }

    void Join(const Player& p,Vec& hand,Vec& shaft) const
    {
        hand=Mix(hand,Wrist,Blend);
        shaft=Connect(shaft,Shaft,Blend,p);
        if (p.Motion<=0 || p.MotionTime>=0 || p.BlockGrip.Set<=0 || p.Preparation>=.43f) return;
        const auto& start=p.BlockGrip;
        const float reflex=StrikeZone::LateBlock(p,StrikeZone::Center(p))*
            Ease(.38f,.94f,start.Set)*(1-Ease(.27f,.43f,p.Preparation));
        if (reflex<=0) return;
        // On a ball beside the hip the strings have further to travel
        // than the hand. Start turning them first and keep the wrist
        // in front until the open face is on its way around the body.
        const float palm=Blend-.265f*Blend*(1-Blend);
        hand=Mix(hand,Mix(start.Grip,Wrist,palm),reflex);
        shaft=Between(shaft,Connect(start.Shaft,Shaft,Blend,p,true),reflex);
    }

    static Vec OverheadAxis(float t)
    {
        struct Key { float Phase; Vec Axis; };
        // A raised racket waits beside the guide arm. Drop the hoop
        // behind the elbow only as the shoulder starts to come over.
        constexpr Key swing[]={
            {-1,{.72f,.61f,.38f}},{-.81f,{.66f,.72f,.17f}},{-.64f,{.306f,.91f,.18f}},
            {-.48f,{.24f,.94f,.17f}},{-.422f,{.427f,.81f,-.375f}},
            {-.337f,{.367f,.094f,-.91f}},{-.267f,{.23f,-.59f,-.78f}},
            {-.22f,{.49f,-.43f,-.73f}},{-.168f,{.77f,-.093f,-.63f}},{-.09f,{.58f,.67f,-.49f}},
            {0.f,{.13f,.96f,.24f}},{.22f,{-.16f,.16f,.91f}},
            {.41f,{-.62f,-.65f,.41f}},{.61f,{-.65f,-.71f,-.13f}},
            {.77f,{-.61f,.01f,.65f}},{.91f,{-.44f,.64f,.52f}},{1.f,{-.32f,.305f,.13f}}};
        for (int i=1;i<int(sizeof(swing)/sizeof(Key));++i)
        {
            const auto& from=swing[i-1];const auto& to=swing[i];
            if (t<=to.Phase)
                return Between(from.Axis.Unit(),to.Axis.Unit(),(t-from.Phase)/(to.Phase-from.Phase));
        }
        return swing[sizeof(swing)/sizeof(Key)-1].Axis.Unit();
    }

    static float Seconds(const Player& p)
    {
        if (p.SwingTime>-9.f) return p.SwingTime;
        const float scale=p.MotionTime<0 ? (p.Motion==0 ? ServePath::Duration(p.Delivery) : .56f)
            : p.FollowTime();
        return p.MotionTime*scale;
    }

    static SwingArc Evaluate(const Player& p,Vec shoulder,Vec support)
    {
        const float time=Seconds(p);
        const bool high=p.Motion==0 || p.Overhead, fore=p.Motion==1;
        const bool one=p.SingleDrive() && p.Preparation>.35f;
        const bool lift=p.Swing==Stroke::Topspin || p.Swing==Stroke::KickSlice;
        const bool drop=p.Swing==Stroke::Drop;
        float speed=high ? (p.Motion==0 ? 33.f : 27.f) : drop ? 8.1f : p.Slice ? 13.6f :
                     fore ? 22.f : one ? 20.3f : 18.4f;
        if (p.Volley) speed=drop ? 5.65f : lift ? 13.4f : p.Slice ? 8.62f : 10.7f;
        if (!high) speed*=.39f+.61f*p.Preparation;
        if (p.Motion==0) speed*=1.f-.087f*std::abs(p.ServeBias);
        speed*=1+(p.Power-95)*.005f;
        const float normalStart=p.CrossedHip ? -.177f : -.183f;
        const float normalEnd=p.CrossedHip ? -.062f : -.06f;
        float align=Ease(p.Motion==0?-.057f:high?-.143f:normalStart,p.Motion==0?-.013f:high?-.047f:normalEnd,time);
        if (p.Motion>0 && time<0)
        {
            // Place the hands from the ready stance during a reflex
            // block. The nominal arc can already be near full weight
            // on the frame a late key arrives.
            const float reflex=1-Ease(.25f,.67f,p.Preparation);
            const float early=StrikeZone::Approach(p.MotionTime,-1.f,-.016f);
            const float arrival=early+(Ease(-.99f,-.075f,p.MotionTime)-early)*Ease(.36f,.53f,p.Preparation);
            align=std::min(arrival,align+(arrival-align)*reflex);
        }
        float finish=p.Volley ? .191f : one ? .31f : p.Motion==0 ? .107f : high ? .206f : .242f;
        float through=one ? .131f : p.Motion==0 ? .014f : high ? .055f : .086f;
        const float full=p.Motion>0 && !high && !p.Volley && !drop && !p.Slice ? Ease(.38f,.86f,p.Preparation) : 0.f;
        if (time>0 && full>0)
        {
            through+=full*((one?.046f:.018f)-through);
            finish+=full*((one?.379f:.293f)-finish);
        }
        if (p.Motion==2 && p.Slice && !drop && !p.Volley)
        {
            const float carve=Ease(.38f,.86f,p.Preparation);
            through-=.05f*carve;
            finish+=.043f*carve;
        }
        float blend=align*(1-Ease(through,finish,time));
        if (blend<=0) return {};

        Vec target=StrikeZone::Center(p);
        Vec line=target-shoulder;
        Vec radial=line.Unit();
        float side=fore?1.f:-1.f;
        // With the ball trapped under the hitting shoulder the player
        // has room for a short punch, even with an early unit turn.
        const float jam=high || p.Volley ? 0.f : 1-Ease(.126f,.489f,side*target.x);
        speed*=1-.298f*jam;
        // The drive and the topspin forehand still accelerate forward.
        // Alter the swing plane while preserving the meeting point.
        float brush=lift?.749f:p.Slice?-.293f:fore?.239f:.314f;
        if (p.Swing==Stroke::Lob) brush=2.46f;
        else if (p.Volley) brush=lift?.48f:p.Slice?-.21f:-.108f;
        if (fore && !p.Slice)
        {
            const float style=p.Forehand==1?.198f:p.Forehand==2?-.138f:0.f;
            brush+=style*(p.Volley?1.f:lift?.89f:.62f)+full*(lift?.043f:.076f);
        }
        const auto& technique=PlayingStyle::Of(p);
        brush+=technique.Brush(p)*p.Preparation;
        if (!high) brush+=.17f*(1-Ease(.54f,1.32f,target.y));
        const ServeAction delivery(p);
        Vec drive=high ? Vec{lift?.214f:-.126f,.072f,1.f} : Vec{-.148f*side,brush,1.f};
        if (p.Motion==0) drive={delivery.Across,.099f,1.f};
        Vec natural=radial.Cross(drive);
        // A return at the hip may lie almost on the drive axis. Steer
        // the spin axis into the expected swing plane before it collapses.
        Vec plane=high ? Vec{1,0,0} : Vec{0,-side,side*brush}.Unit();
        float guide=1-Ease(.13f,.68f,natural.Length());
        Vec hinge=Mix(natural,plane,guide).Unit();
        if (hinge.Length()<.5f) hinge=plane;

        // Start the wrist on the exact two-link solution, then turn the
        // shaft faster than the upper arm through the last part of the swing.
        Vec wrist;
        if (high)
        {
            const Vec lead=p.Motion==0 ? Vec{.77f,.25f,delivery.Extension} : Vec{-.31f,.2f,.64f};
            wrist=StrikeZone::Grip(shoulder,target,lead,p.Motion==0?.644f:.648f);
        }
        else
        {
            // A late block reaches the racket behind the grasp. Holding
            // the normal drive angle would require the hand to pass
            // through the waist while the ball is beside the hip.
            const float block=StrikeZone::LateBlock(p,target);
            const float rear=Ease(.196f,-.297f,target.z);
            const Vec defence{side*(.812f-.306f*rear),-.424f+.168f*rear,-.564f-.297f*rear};
            // A two-handed drive swings the upper hand through the
            // contact. Leave space for the lower elbow to keep opening
            // after impact as the shoulders turn away from the ball.
            const float leadHand=p.TwoHands() ? .26f-.064f*full*Ease(.43f,.766f,-target.x) : .26f;
            Vec intended=Mix({side,p.Volley?.342f:-.12f,p.Volley?.11f:leadHand},defence,block).Unit();
            if (fore && !p.Slice && !p.Volley)
            {
                // For a low return straight at the body, drop the head
                // under the hand. A horizontal shaft here would send
                // the knuckles across the waist and out the far side.
                const float dip=jam*Ease(.116f,.368f,target.z)*(1-Ease(.925f,1.274f,target.y));
                intended=Mix(intended,{.405f,-.886f,-.221f},dip).Unit();
            }
            Vec ideal=target-intended*RacketGeometry::Centre;
            Vec prefer=ideal-shoulder;
            float length=prefer.Length();
            // Straight-arm extension belongs to a ball out in front.
            // Fold at the elbow if it is still under the hitting shoulder.
            float straight=one ? Ease(.18f,.53f,-line.x)*Ease(.31f,.72f,line.Length()) : 0.f;
            // A prepared forehand leads with the hand. Solve on the
            // fixed-length grip circle, letting the barrel trail. A
            // rushed ball or one trapped at the hip keeps a bent arm.
            float extension=0;
            if (fore && !p.Slice)
                extension=Ease(.43f,.95f,p.Preparation)*Ease(.245f,.624f,line.x)*
                    Ease(.058f,.375f,target.z)*(1-p.VolleyPose)*(1-p.HighPose);
            if (extension>0)
            {
                const Vec lead=prefer+Vec{0,.059f,.221f}*extension;
                const float reach=p.Forehand==0 ? .627f : p.Forehand==1 ? .602f : .568f;
                const float held=std::clamp(length,.268f,.643f);
                wrist=StrikeZone::Grip(shoulder,target,lead,held+std::max(0.f,reach-held)*extension);
            }
            else if (straight==0 && length<.643f && length>.268f) wrist=ideal;
            else
            {
                const Vec guideArm=Mix(prefer+Vec{0,0,.057f},{.18f,.12f,1.f},straight);
                const float bent=std::clamp(length,.268f,.643f);
                wrist=StrikeZone::Grip(shoulder,target,guideArm,bent+(.648f-bent)*straight);
            }
        }
        Vec shaft=(target-wrist).Unit();
        if (p.TwoHands())
        {
            const float lock=1-Ease(.003f,.091f,std::abs(time));
            if (lock>0) shaft=Between(shaft,StrikeZone::TwoHandGrip(shaft,target,shoulder,support),lock);
            wrist=target-shaft*RacketGeometry::Centre;
        }
        Vec arm=wrist-shoulder;
        float snap=high?1.47f:lift?1.29f:p.Slice?.99f:1.15f;
        float carry=high?.72f:one?.88f:p.Slice?.95f:.81f;
        float radius=std::max(.57f,hinge.Cross(arm*carry+shaft*(snap*RacketGeometry::Centre)).Length());
        float limit=high?1.42f:drop?.63f:p.Slice?.92f:one?1.16f:1.28f;
        if (!high)
            limit*=.24f+.76f*Ease(.19f,.77f,p.Preparation);
        if (p.Volley) limit=drop?.25f:lift?.79f:.439f;
        // Shorten the take-back on a compact counter. Changing angular
        // excursion still preserves the centre and speed at impact.
        const float takeBack=time<0 ? technique.TakeBack(p) : 1.f;
        if (time<0) limit*=takeBack;
        else if (full>0) limit+=full*((one?1.76f:fore?2.016f:1.798f)-limit);
        limit*=1-.39f*jam;
        // An early unit turn doesn't guarantee a lever to swing with.
        // At full reach the player is carrying the ball with the running
        // step. Quiet the wrist and cushion the return, keeping the same
        // contact, then let the arm finish across the body.
        const float stretch=p.Motion==0 ? 0.f : Ease(1.101f,1.412f,p.HitWidth);
        limit*=1-.64f*stretch;
        const float retained=time>0 ? p.FollowPace : 1.f;
        const float driveTime=time*(1-.918f*stretch)*retained;
        float angle=limit*std::tanh(driveTime*speed/(radius*limit));
        const Vec impactAxis=shaft;
        // The elbow extends through the strike as the strings rise.
        // Approach from below and use the last few centimetres of
        // reach past impact, while preserving the exact contact point.
        if (p.Motion==0)
        {
            const float range=time<0?.092f:.027f;
            const float up=4.22f+2.56f*delivery.Kick+.64f*delivery.Slice;
            arm=arm+arm.Unit()*(range*std::tanh(up*time/range));
        }
        const DriveRelease release(p,target,driveTime,full,takeBack,angle*carry,angle*snap,arm.Length());
        if (release.Reach!=0) arm=arm+arm.Unit()*release.Reach;
        wrist=shoulder+Rotate(arm,hinge,release.Arm);
        shaft=Rotate(shaft,hinge,release.Head).Unit();

        // An open face for underspin, a nearly vertical face on drives
        // and a closing wrist over the ball on a heavy forehand.
        float pitch=high?-.055f:p.Slice?.25f:lift?-.18f:-.046f;
        if (p.Volley && !lift) pitch=p.Slice?.272f:.157f;
        const Vec wanted=Vec{0,pitch,1}.Unit();
        Vec square=wanted-impactAxis*impactAxis.Dot(wanted);
        if (square.Length()<.017f) square=hinge.Cross(impactAxis);
        const float carve=p.Motion>0 && !high && !p.Volley && p.Slice && !drop ?
            Ease(.52f,.91f,p.Preparation) : 0.f;
        if (full+carve>0)
            InsideDrive(target,square.Unit(),full+carve,side,driveTime,carve>0,wrist,shaft);
        // On a last-second block the wrist already gives with the
        // incoming ball. Leave the shock in the forearm but avoid paying
        // for it again in the path of an almost stationary racket.
        if (time>0 && time<.18f)
        {
            const float braced=high ? 1.f : Ease(.29f,.82f,p.Preparation)*(1-.95f*stretch);
            ContactLoad{p.Impact.Push*(braced*retained)}.Deflect(time,p.TwoHands(),wrist,shaft);
        }
        // On a serve, the forearm rolls over a nearly vertical handle
        // while both shoulders tip. Move its reference through the same
        // arc before adding the turn about the shaft.
        if (p.Motion==0)
            return {wrist,shaft,impactAxis,square.Unit(),blend,0};
        if (high)
            return {wrist,shaft,shaft,Rotate(square.Unit(),hinge,angle*snap),blend,-.67f*angle};
        const float roll=high?.036f:lift?.56f:one?.15f:p.Slice?.035f:.27f;
        return {wrist,shaft,impactAxis,square.Unit(),blend,roll*angle*(high?-1.f:-side)};
    }

    // Close to the body, the arm and racket can be on opposite sides
    // of the shoulder. A turn around that shoulder then accelerates the
    // grip forwards but sends the strings backwards. Lead with the bent
    // elbow and roll through the face of a prepared inside return.
    static void InsideDrive(Vec target,Vec normal,float prepared,float side,float time,bool slice,Vec& wrist,Vec& shaft)
    {
        const float narrow=1-Ease(.38f,.646f,side*target.x);
        const float blend=narrow*prepared*Ease(.07f,.307f,target.z)*(1-Ease(.023f,.087f,std::abs(time)));
        if (blend<=0 || time==0) return;
        const float travel=(wrist+shaft*RacketGeometry::Centre-target).Dot(normal);
        const float wish=.214f*std::tanh((slice?7.92f:13.6f)*time/.214f);
        const float extra=time>0 ? std::max(0.f,wish-travel) : std::min(0.f,wish-travel);
        const float add=blend*.217f*std::tanh(extra/.217f);
        const Vec around=shaft.Cross(normal);
        if (around.Dot(around)<1.e-6f) return;
        wrist=wrist+normal*(add*.20f);
        shaft=Rotate(shaft,around.Unit(),add*(.80f/RacketGeometry::Centre)).Unit();
    }

    // Carry the cross strings around the shortest rotation between shafts.
    // Projecting a fixed forward vector onto the racket used to become
    // singular as the head pointed down the court or straight back.
    static Vec Transport(Vec start,Vec end,Vec v)
    {
        const float align=1+start.Dot(end);
        if (align<.0005f) return (v-end*end.Dot(v)).Unit();
        return (v-(start+end)*(v.Dot(end)/align)).Unit();
    }

    static Frame GripFrame(Vec shaft,const SwingArc& arc,const Player& p)
    {
        const float high=p.Motion==0 || p.ServingStance ? 1.f : p.HighPose;
        // The idle clock still reads the end of the previous swing.
        // Use the service grip throughout the set and the ball bounces,
        // so beginning the toss cannot flip the string bed in the hand.
        const float over=p.ServingStance ? 1.f : high*(1-Ease(.413f,.516f,Seconds(p)));
        // Start the service grip on the striking face of the strings.
        // Both the ready and trophy poses transport this same normal.
        Vec pole=Vec{over,1-.66f*over,.135f-.238f*over}.Unit();
        if (p.Motion>0)
        {
            const float wing=p.Motion==1 ? 1.f : -1.f;
            // The smash loads over the hitting shoulder even when the
            // approaching ball started on the backhand side.
            Vec normal{(.31f+.14f*over)*wing,1.f,.31f+.11f*over};
            Vec trained=Mix(normal,{.62f,.77f,.17f},over*(1-Ease(-.49f,-.04f,p.MotionTime)));
            const float locked=Ease(-1.f,-.61f,p.MotionTime)*(1-Ease(.52f,1.f,p.MotionTime));
            pole=Mix({0,1,.135f},trained,locked).Unit();
        }
        // A jammed slice starts with the shaft below the elbow. Tip the
        // reference towards the hitting hand so it never becomes antipodal
        // as the grip crosses the hip.
        if (p.Motion>0 && p.CrossedHip && p.Slice)
        {
            const float w=Ease(-.93f,-.49f,p.MotionTime)*(1-Ease(.485f,.93f,p.MotionTime));
            const float side=p.Motion==1?1.f:-1.f;
            pole=Mix(pole,Vec{side*0.77f,0.49f,.50f}.Unit(),w).Unit();
        }
        Vec base=Transport(pole,shaft,Frame::Along(pole).front);
        Vec z=base;
        if (p.Motion==0)
        {
            const float turn=ServiceSwing::Turn(p,Seconds(p),shaft,base,arc.ImpactAxis,arc.Square,arc.Blend);
            z=Rotate(base,shaft,turn);
        }
        else if (arc.Blend>0)
        {
            // Fix the angle at contact then apply unwrapped pronation. A
            // moving reference angle would cross -pi/pi between two frames
            // on high or stretched shots and turn the handle one full turn.
            Vec origin=Transport(pole,arc.ImpactAxis,Frame::Along(pole).front);
            float across=arc.ImpactAxis.Dot(origin.Cross(arc.Square));
            float forward=origin.Dot(arc.Square);
            const float twist=std::atan2(across,forward)+arc.Roll;
            z=Rotate(base,shaft,twist*arc.Blend);
            if (arc.Blend>.34f)
            {
                Vec strings=Transport(arc.ImpactAxis,shaft,arc.Square);
                Vec rigid=Rotate(strings,shaft,arc.Roll);
                // Keep the string bed square through impact. At the ends of
                // the swing the forearm leads and the wrist can release.
                const float hold=1-Ease(.062f,.128f,std::abs(Seconds(p)));
                const float w=hold*Ease(.34f,.895f,arc.Blend);
                float turn=std::atan2(shaft.Dot(z.Cross(rigid)),z.Dot(rigid));
                z=Rotate(z,shaft,turn*w);
            }
        }
        Vec x=shaft.Cross(z).Unit();
        return {x,shaft,x.Cross(shaft)};
    }
};
}
