#pragma once
#include "ArmGuide.h"
#include "SwingArc.h"

namespace Harbour
{
// Retain the previous axes across fast changes of posture. None of
// these corrections alter shot quality or the time of contact.
struct ArmPath
{
    // The last fraction of a second on either side of the ball belongs to
    // the impact arc. Further out, arrest improbable hand travel caused by
    // changing quickly between a running base and a tightly folded pose.
    static Vec Move(const ArmGuide& prior,Vec target,float distance,float weight,bool advance)
    {
        if (!prior.Tracked()) return target;
        if (!advance) return prior.Grip;
        const Vec delta=target-prior.Grip;
        const float length=delta.Length();
        if (length<=distance) return target;
        return target-delta*((length-distance)/length*weight);
    }

    // Match the moving racket before settling the second hand. Limit
    // closing speed in the grip's frame so the arm can still swing
    // freely on a retreat or carry both hands together into a split step.
    static Vec CatchGrip(const ArmGuide& freeHand,const ArmGuide& hand,Vec upper,Vec target,float restTime)
    {
        if (!freeHand.Tracked() || !hand.Tracked()) return target;
        const Vec prior=freeHand.Grip-hand.Grip-hand.Index*.08f;
        const Vec next=target-upper;
        const float gap=prior.Length();
        const Vec delta=next-prior;
        const float travel=delta.Length();
        const float step=.029f+.021f*Ease(.14f,.25f,gap);
        if (travel<=step) return target;
        const float closing=Ease(-.015f,.015f,gap-next.Length());
        const float live=1-Ease(.017f,.23f,restTime);
        const float nearGrip=1-Ease(.21f,.41f,gap);
        return target-delta*(closing*live*nearGrip*(1.f-step/travel));
    }

    // When preparing a high return the grip can brush past the
    // shoulder. A small linear wrist movement would then require a
    // disproportionately large change in elbow direction. Regulate
    // this arc in shoulder space, leaving the impact solution intact.
    static Vec Draw(const ArmGuide& guide,Vec shoulder,Vec target,float weight)
    {
        if (weight<=0 || !guide.Tracked()) return target;
        const Vec line=target-shoulder;
        const float radius=line.Length();
        if (radius>.518f || radius<.0001f) return target;
        Vec unit=line*(1.f/radius);
        constexpr float step=.248f;
        if (guide.Reach.Dot(unit)<std::cos(step))
        {
            const float theta=std::acos(std::clamp(guide.Reach.Dot(unit),-1.f,1.f));
            unit=SwingArc::Between(guide.Reach,unit,1-weight*(1-step/theta));
        }
        const float room=std::max(.216f-radius,0.f);
        return shoulder+unit*(radius+room*weight);
    }

    // A wide, low ball can put the hoop below the court on the way
    // down. Round off that part of the arc, sharing the lift between
    // hand and shaft. Leave the contact solution unchanged.
    static void ClearCourt(Vec& grip,Vec& shaft,float seconds)
    {
        const float y=grip.y+RacketGeometry::Centre*shaft.y;
        constexpr float floor=RacketGeometry::HalfLength+RacketGeometry::Rim+.014f;
        const float softness=.008f+std::min(.072f,2.3f*std::abs(seconds));
        if (y>=floor+softness || std::abs(seconds)<.00001f) return;
        const float gap=floor-y;
        const float rise=gap>=softness ? gap : (gap+softness)*(gap+softness)/(4*softness);
        // At the bottom of a low pickup the shaft can be vertical.
        // Raise the hand there. Tilting a vertical racket towards an
        // ill-defined azimuth flips the hoop between adjacent frames.
        Vec level{shaft.x,0,shaft.z};
        const float palm=(1-.63f*Ease(.035f,.60f,level.Length()))*rise;
        grip.y+=palm;
        const float tilt=std::clamp(shaft.y+(rise-palm)/RacketGeometry::Centre,-1.f,1.f);
        if (level.Dot(level)<1.e-7f) level={0,0,1};
        shaft=level.Unit()*std::sqrt(1-tilt*tilt)+Vec{0,tilt,0};
    }

    // A wrist cannot change the direction of a 68 cm implement
    // instantaneously. Use the tracked handle as a frame of reference
    // through transitions. The measured impact always takes priority.
    static Vec Shaft(const ArmGuide& guide,Vec desired,float time,bool advance)
    {
        if (!guide.Tracked()) return desired;
        if (!advance) return guide.Index;
        const float weight=Ease(.003f,.052f,std::abs(time));
        const float limit=.31f;
        if (weight<=0 || desired.Dot(guide.Index)>=std::cos(limit)) return desired;
        const float angle=std::acos(std::clamp(desired.Dot(guide.Index),-1.f,1.f));
        return SwingArc::Between(guide.Index,desired,1-weight*(1-limit/angle));
    }

    // Let the palm tilt towards the forearm before it can fold back on
    // itself. Keep the knuckle point fixed on the grip and carry both
    // perpendicular axes together so the fingers cannot shear.
    static void Support(Vec forearm,Vec& palm,Vec& index)
    {
        const float alignment=palm.Dot(forearm);
        if (alignment>=.651f) return;
        const float turn=std::acos(std::clamp(alignment,-1.f,1.f));
        constexpr float low=.862f,range=.242f;
        const float beyond=std::max(0.f,turn-low);
        const float supported=low+range*std::tanh(beyond/range);
        const Vec target=SwingArc::Between(forearm,palm,supported/turn);
        index=SwingArc::Transport(palm,target,index);
        palm=target;
    }

    // Sliding a hand around the throat changes the wrist contact point.
    // Let the elbow follow it in the plane of the two arm segments.
    // The input anchors are the original shoulder and unshifted wrist.
    static void FollowGrip(Vec shoulder,Vec anchor,Vec& elbow,Vec& wrist)
    {
        // Near full reach the guide cannot pull the whole arm farther
        // than the authored reach. Keep a little slack in the fingers.
        const Vec span=wrist-shoulder;
        const float reach=span.Length();
        const float limit=std::max(.555f,(anchor-shoulder).Length())+.005f;
        if (reach>limit)
        {
            const float extra=reach-limit;
            wrist=wrist-span*((extra-.017f*std::tanh(extra/.017f))/reach);
        }

        // Correct the change in forearm length while resisting motion
        // along the upper arm. Damping keeps a straight elbow stable.
        const Vec upper=(elbow-shoulder).Unit();
        const Vec lower=(wrist-elbow).Unit();
        const float error=(wrist-elbow).Length()-(anchor-elbow).Length();
        const float alignment=lower.Dot(upper);
        constexpr float resistance=.72f;
        const Vec tangent=lower-upper*(resistance*alignment);
        Vec shift=tangent*(.82f*error/(1-resistance*alignment*alignment));
        const float distance=shift.Length();
        constexpr float free=.010f,range=.056f;
        if (distance>free)
            shift=shift*((free+range*std::tanh((distance-free)/range))/distance);
        elbow=elbow+shift;
    }

    static Vec Roll(Vec axis, Vec last, Vec wanted, float limit)
    {
        const float c=last.Dot(wanted);
        if (c>=std::cos(limit)) return wanted;
        return SwingArc::Rotate(last,axis,last.Cross(wanted).Dot(axis)<0 ? -limit : limit);
    }

    // The shaft may swing across the reference plane of the grip.
    // Carry last tick's strings around the shaft first, then bound
    // pronation independently. Scrubbing reads the recorded orientation.
    static Frame Strings(const ArmGuide& guide,const Frame& desired,bool advance)
    {
        if (!guide.Tracked() || guide.Face.Length()<.9f) return desired;
        const Vec axis=desired.up;
        Vec before=SwingArc::Transport(guide.Index,axis,guide.Face);
        before=(before-axis*axis.Dot(before)).Unit();
        if (before.Length()<.9f) return desired;
        const float sweep=std::max(0.f,2.f-2.f*axis.Dot(guide.Index));
        const float limit=std::sqrt(std::clamp(.437f-sweep,.03f,.386f));
        const Vec face=advance?Roll(axis,before,desired.front,limit):before;
        return {axis.Cross(face).Unit(),axis,face};
    }

    static Vec Elbow(const ArmGuide& guide,Vec direction,Vec target,bool advance)
    {
        if (!guide.Tracked()) return target;
        const Vec last=SwingArc::Transport(guide.Reach,direction,guide.Hinge);
        return advance ? Roll(direction,last,target,.156f) : last;
    }

    // Limit the combined roll and flexion of the hand, after the
    // anatomical bend is applied. This preserves the point of grasp
    // even when turning a late ball behind the hip.
    static void Flex(const ArmGuide& guide,Vec& palm,Vec& index,bool advance)
    {
        if (!guide.Tracked() || guide.Knuckles.Dot(guide.Knuckles)<.99f) return;
        const Vec x=guide.Knuckles,y=guide.Thumb;
        if (!advance) {palm=x;index=y;return;}
        const Vec a=x.Cross(y),b=palm.Cross(index);
        const float trace=x.Dot(palm)+y.Dot(index)+a.Dot(b);
        constexpr float maxAngle=.615f;
        if (trace>=1.f+2.f*std::cos(maxAngle)) return;
        Vec axis=x.Cross(palm)+y.Cross(index)+a.Cross(b);
        if (axis.Dot(axis)<.000001f) axis=x.Dot(palm)>y.Dot(index)?x+palm:y+index;
        if (axis.Dot(axis)<.000001f) axis=a;
        axis=axis.Unit();
        palm=SwingArc::Rotate(x,axis,maxAngle).Unit();
        index=SwingArc::Rotate(y,axis,maxAngle).Unit();
    }

    static void Wrist(const ArmGuide& guide,Vec& palm,Vec& index,bool grasp,bool advance)
    {
        if (!guide.Tracked()) return;
        if (grasp)
        {
            // Stable even where the forearm points along the handle and
            // its projection is too short to define a reliable grip angle.
            const Vec along=SwingArc::Transport(guide.Index,index,guide.Palm);
            const float sweep=2.f-2.f*guide.Index.Dot(index);
            const float limit=std::sqrt(std::clamp(.213f-sweep,.015f,.207f));
            palm=advance ? Roll(index,along,palm,limit) : along;
        }
        else if (advance)
        {
            // A free hand can also open and turn independently of the
            // racket, e.g. to toss or counterbalance a one-handed swing.
            const Vec swing=guide.Palm.Cross(palm);
            const float dot=guide.Palm.Dot(palm);
            const Vec wanted=index,aim=palm;
            if (dot<std::cos(.31f))
            {
                const Vec axis=swing.Dot(swing)>.000001f ? swing.Unit() : guide.Index;
                palm=SwingArc::Rotate(guide.Palm,axis,.31f);
            }
            const Vec along=SwingArc::Transport(guide.Palm,palm,guide.Index);
            const Vec target=SwingArc::Transport(aim,palm,wanted);
            index=Roll(palm,along,target,.244f);
        }
        else
        {
            palm=guide.Palm;
            index=guide.Index;
        }
    }
};
}
