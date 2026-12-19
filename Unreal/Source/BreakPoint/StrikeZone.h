#pragma once
#include "Roster.h"
#include "TennisRig.h"
#include "ServePath.h"
#include "OverheadPose.h"

namespace Harbour
{
// Capture the point of contact in the right-handed model's local space.
// A shot crossing the body can still be blocked on the original wing.
struct StrikeZone
{
    static Vec Center(const Player& p)
    {
        if (p.Motion==0) return {.17f,ServePath::HitHeight,.255f};
        const float sign=(p.Motion==1?1.f:-1.f)*(p.CrossedHip?-1.f:1.f);
        const float width=std::clamp(p.HitWidth-p.Shortfall,0.f,1.67f);
        return Vec{sign*width,std::clamp(p.HitHeight,.22f,2.65f),p.HitDepth}*(1.f/p.Scale());
    }

    // Symmetric acceleration, a short interval at full speed, then
    // braking. A very late lunge cannot spend most of the available
    // time stationary and make up the distance in a single frame.
    static float Approach(float t,float start,float end)
    {
        constexpr float ramp=.19f, gain=1/(1-ramp);
        const float u=std::clamp((t-start)/(end-start),0.f,1.f);
        if (u<ramp) return .5f*gain*u*u/ramp;
        if (u>1-ramp) return 1-.5f*gain*(1-u)*(1-u)/ramp;
        return gain*(u-.5f*ramp);
    }

    static void SetBase(const Player& p,Vec (&j)[18],Frame& spine)
    {
        if (p.Motion<=0) return;
        const float t=p.MotionTime;
        const float lead=-.61f-.39f*(1-Ease(.22f,.57f,p.Preparation));
        const float reflex=1-Ease(.36f,.53f,p.Preparation);
        float weight=(reflex*Approach(t,-1.f,-.013f)+(1-reflex)*Ease(lead,-.034f,t))*
                     (1-Ease(.09f,.71f,t));
        // Start adjusting to a wide lob while the feet can still move.
        if (p.HighPose>0)
        {
            const float extend=Ease(-.512f,-.063f,t)*(1-Ease(.044f,.49f,t));
            weight+=p.HighPose*(extend-weight);
        }
        if (weight<.0001f) return;
        const Vec target=Center(p);
        const Vec socket{.205f,.25f,0};
        Vec line=target-(j[1]+spine.Apply(socket));
        // Load a knee on a low bounce, even on a ball close to the body.
        const float squat=.166f*(1-Ease(.21f,.94f,target.y));
        float stretch=Ease(.9f,1.7f,line.Length());
        Vec ground=Vec{line.x,0,line.z}.Unit();
        // Rotate the thorax about a horizontal hinge through the pelvis.
        // A lower ball takes more side bend than a high running forehand.
        const float full=stretch*(.544f-.306f*Ease(.68f,1.93f,target.y));
        const float bend=weight*full;
        Vec hinge{ground.z,0,-ground.x};
        const float c=std::cos(bend),s=std::sin(bend);
        auto tilt=[&](Vec v){return v*c+hinge.Cross(v)*s+hinge*(hinge.Dot(v)*(1-c));};
        // Work out the displacement for the *finished* lean. Evaluating
        // an unfinished lean makes the pelvis do the missing work again,
        // especially for a low two-handed pickup out on the sideline.
        auto reachFrom=[&](float side)
        {
            const Vec arm=j[1]+spine.Apply({side,.25f,0})-j[0];
            const Vec shoulder=j[0]+arm*std::cos(full)+hinge.Cross(arm)*std::sin(full)+
                hinge*(hinge.Dot(arm)*(1-std::cos(full)));
            return target-shoulder+Vec{0,squat,0};
        };
        line=reachFrom(.205f);
        if (p.HighPose>0)
        {
            // Plan from the shoulder at the top of the jump. Chasing
            // the ball from the low shoulder in the trophy pose pulls
            // the whole body up. Use the exact socket for contact.
            const Vec projected{.105f,1.39f+OverheadPose::Jump(target.y),.066f};
            const float reach=Ease(-.134f,-.006f,t)*(1-Ease(.012f,.168f,t));
            line=Mix(line,target-projected,p.HighPose*(1-reach));
        }
        // Move the supporting leg and pelvis for the remaining distance.
        // Never enlarge the racket or lengthen the forearm to reach a ball.
        const float limit=p.TwoHands() ? 1.018f : 1.076f;
        Vec offset=line.Unit()*std::max(0.f,line.Length()-limit);
        if (p.TwoHands())
        {
            // Give the support elbow room to unfold on a waist-high drive.
            // Estimate the second knuckle position on the natural shaft,
            // then settle the feet and hips a little behind a jammed ball.
            const Vec other=reachFrom(-.205f);
            const Vec upper=other-offset-Vec{-1.f,-.12f,.26f}.Unit()*.38f;
            const float crowd=1-Ease(.166f,.447f,upper.Length());
            offset.z-=.113f*crowd;

            // A ball crossing the hips may be nearer the dominant
            // shoulder. Both shoulders still have to reach the grip.
            // Allow for the upper hand sitting 8 cm higher on the
            // handle, then settle the body to fit both reach spheres.
            const Vec reach=other-offset;
            const float span=reach.Length();
            if (span>.992f)
            {
                const float excess=span-.992f;
                offset=offset+reach*(excess/span);
            }
        }
        // Make room for the grip on a ball that has come in at the
        // hip. Sink back out of the way before the emergency punch.
        offset.z-=.137f*LateBlock(p,target);
        offset=offset*weight;
        for (int i:{1,2,3,10,12,13,15,16})
            j[i]=j[0]+tilt(j[i]-j[0])-Vec{0,squat*weight,0};
        j[0].y-=squat*weight;
        spine={tilt(spine.right),tilt(spine.up),tilt(spine.front)};
        offset.y=std::max(offset.y,.462f-j[0].y);
        for (int i:{0,1,2,3,10,12,13,15,16}) j[i]=j[i]+offset;
        for (int side:{-1,1})
        {
            int foot=side<0?6:9;
            float fraction=side*offset.x>0 ? .87f : .26f;
            j[foot]=j[foot]+Vec{offset.x*fraction,std::max(0.f,offset.y),offset.z*.66f};
        }
    }

    static float LateBlock(const Player& p,Vec target)
    {
        if (p.Motion<=0 || p.Overhead || p.Volley || p.Feeding) return 0;
        const float side=p.Motion==1 ? 1.f : -1.f;
        const float room=Ease(.147f,.383f,side*target.x)*(1-Ease(.81f,1.112f,side*target.x));
        return room*(1-Ease(.383f,.765f,p.Preparation))*(1-Ease(.033f,.399f,target.z));
    }

    // Both hands must reach the same handle. Valid shaft directions for a
    // given shoulder form a spherical cap about the ball-to-shoulder line.
    // Project onto the free hand's cap, then the intersection circle if the
    // hitting arm is now stretched. Keep the string centre on the ball.
    static Vec TwoHandGrip(Vec shaft,Vec target,Vec mainHand,Vec support)
    {
        auto minimum=[](float reach,float handle,float length)
        {
            if (reach<.001f) return -1.f;
            return std::clamp((reach*reach+handle*handle-length*length)/(2*reach*handle),-1.f,1.f);
        };
        const Vec a=target-mainHand,b=target-support;
        const Vec u=a.Unit(),v=b.Unit();
        const float free=minimum(b.Length(),.38f,.641f);
        const float d=shaft.Dot(v);
        if (d>=free) return shaft;
        Vec side=shaft-v*d;
        if (side.Length()<.0001f) side=u-v*u.Dot(v);
        if (side.Length()<.0001f) side=Frame::Along(v).right;
        const Vec candidate=v*free+side.Unit()*std::sqrt(std::max(0.f,1-free*free));
        const float fixed=minimum(a.Length(),RacketGeometry::Centre,.645f);
        if (candidate.Dot(u)>=fixed) return candidate.Unit();

        const float c=u.Dot(v),square=1-c*c;
        if (square<.0001f) return shaft;
        const Vec pivot=(u*(fixed-c*free)+v*(free-c*fixed))*(1.f/square);
        const Vec line=u.Cross(v).Unit();
        const float radius=std::sqrt(std::max(0.f,1-pivot.Dot(pivot)));
        return (pivot+line*(shaft.Dot(line)>=0 ? radius : -radius)).Unit();
    }

    static void Support(Vec hip,Vec& foot)
    {
        const Vec delta=foot-hip;
        float horizontal=std::sqrt(delta.x*delta.x+delta.z*delta.z);
        float reach=std::sqrt(std::max(.009f,.881f*.881f-delta.y*delta.y));
        if (horizontal>reach)
        {
            foot.x=hip.x+delta.x*reach/horizontal;
            foot.z=hip.z+delta.z*reach/horizontal;
        }
    }

    // Find the nearest wrist on the circle where a racket of fixed length
    // can be held without the elbow exceeding its extension limit.
    static Vec Grip(Vec shoulder,Vec target,Vec prefer,float arm)
    {
        constexpr float racket=RacketGeometry::Centre;
        Vec delta=target-shoulder;
        float d=delta.Length();
        Vec dir=delta.Unit();
        arm=std::clamp(arm,std::max(.02f,racket-d),racket+d);
        if (d<.0001f) return shoulder+Vec{0,0,racket};
        float along=(arm*arm-racket*racket+d*d)/(2*d);
        float radius=std::sqrt(std::max(0.f,arm*arm-along*along));
        Vec bend=prefer-dir*prefer.Dot(dir);
        if (bend.Length()<.0001f) bend=dir.Cross(std::abs(dir.y)>.95f?Vec{1,0,0}:Vec{0,1,0});
        return shoulder+dir*along+bend.Unit()*radius;
    }
};
}
