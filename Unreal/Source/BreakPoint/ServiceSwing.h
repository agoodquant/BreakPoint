#pragma once
#include "ServeAction.h"
#include "ServePath.h"

namespace Harbour
{
// The tossing rhythm belongs to the athlete. The short interval from
// racket drop to impact uses real seconds so it stays explosive even with
// a slow toss. Offsets are relative to the moving, rolling shoulder.
struct ServiceSwing
{
    struct Key
    {
        float Time;
        Vec Hand;
        Vec Axis;
    };

    // In the set position the off hand cradles the ball just clear of
    // the yoke. The two hands separate on opposing paths. A high toss
    // buys time for a deeper pendulum and a later fold of the elbow.
    static void Separate(const Player& p,float u,Vec& grip,Vec& axis)
    {
        const float arc=p.Delivery==1 ? 1.f : p.Delivery==2 ? .58f : .18f;
        const float drop=Ease(.002f,.188f,u);
        const float open=Ease(.095f,.347f,u);
        const float rise=Ease(.193f,.459f,u);
        const float gather=1-Ease(.328f,.502f,u);
        // Keep the yoke out of the palm while the ball is cradled.
        // Rejoin the pendulum at the bottom of the same drop.
        const Vec start{.257f,1.007f,.245f};
        const Vec wrist=start+Vec{.077f,-.108f-.097f*arc,-.162f}*drop
            +Vec{.157f,.031f,-.294f}*open+Vec{-.105f,.665f,.206f}*rise;
        Vec shaft=Mix({-.444f,.028f,.895f},{.332f,-.16f-.45f*arc,.818f},drop);
        shaft=Mix(shaft,{.947f,.131f-.42f*arc,-.209f},open);
        shaft=Mix(shaft,{.151f,.977f,.081f},rise);
        grip=Mix(grip,wrist,gather);
        axis=Mix(axis,shaft.Unit(),gather).Unit();
    }

    static Key Sample(float time)
    {
        constexpr Key cycle[]={
            {-.50f,{ .22f, .32f, .12f},{ .21f, .96f, .08f}},
            {-.36f,{ .24f, .35f, .08f},{ .11f, .98f,-.17f}},
            {-.28f,{ .25f, .37f,-.04f},{-.25f, .87f,-.43f}},
            {-.21f,{ .24f, .32f,-.17f},{-.58f, .23f,-.78f}},
            {-.155f,{.20f, .20f,-.29f},{-.55f,-.62f,-.56f}},
            {-.118f,{.18f, .11f,-.34f},{-.31f,-.88f,-.34f}},
            {-.088f,{.19f, .135f,-.36f},{-.10f,-.92f,-.37f}},
            {-.057f,{.24f, .263f,-.35f},{-.04f,-.57f,-.82f}},
            {-.031f,{.26f, .42f,-.26f},{-.32f, .17f,-.93f}},
            {0.f,   {.28f, .55f, .02f},{-.36f, .90f, .04f}},
            {.032f, {.29f, .365f,.44f},{-.42f, .09f, .91f}},
            {.061f, {.22f, .206f,.56f},{-.39f,-.52f, .76f}},
            {.108f, {-.02f,-.02f,.56f},{-.46f,-.78f, .42f}},
            {.16f,  {-.26f,-.26f,.42f},{-.62f,-.78f, .12f}},
            {.215f, {-.38f,-.415f,.238f},{-.62f,-.78f,-.04f}},
            {.273f, {-.39f,-.45f,.183f},{-.54f,-.80f,-.21f}},
            {.334f, {-.31f,-.41f,.26f},{-.49f,-.83f, .25f}},
            {.408f, {-.124f,-.368f,.346f},{-.36f,-.12f, .87f}},
            {.475f, {-.039f,-.295f,.368f},{-.43f,.71f, .56f}},
            {.53f,  {-.023f,-.28f,.36f},{-.64f, .71f, .31f}}
        };
        constexpr int last=int(sizeof(cycle)/sizeof(Key))-1;
        int i=0;
        while (i<last-1 && cycle[i+1].Time<time) ++i;
        const Key& a=cycle[i];
        const Key& b=cycle[i+1];
        const Key& left=cycle[std::max(i-1,0)];
        const Key& right=cycle[std::min(i+2,last)];
        const float duration=b.Time-a.Time;
        const float u=std::clamp((time-a.Time)/duration,0.f,1.f);
        // Nonuniform Hermite tangents keep the hand velocity continuous.
        auto at=[&](Vec Key::* member)
        {
            const Vec start=a.*member, end=b.*member;
            const Vec v=(end-left.*member)*(duration/(b.Time-left.Time));
            const Vec w=(right.*member-start)*(duration/(right.Time-a.Time));
            return Mix(start,end,u*u*(3-2*u))+v*(u*(1-u)*(1-u))+w*(u*u*(u-1));
        };
        return {time,at(&Key::Hand),at(&Key::Axis).Unit()};
    }

    // The tossing elbow folds down first. As the racket passes across
    // the chest, the free arm opens behind the turning trunk to balance
    // the landing. Rejoin the ready grip only after the hoop passes.
    static Vec Balance(float time,Vec shoulder,Frame spine,Vec hand)
    {
        // Follow a curved path around the shoulder as the torso turns.
        // A straight blend from the high toss to the low tuck can bring
        // the wrist almost into the joint and flip the elbow in one tick.
        const float gather=Ease(-.321f,-.083f,time);
        const Vec arc=spine.front*(.291f*4*gather*(1-gather));
        const float follow=Ease(.012f,.185f,time);
        const float ready=Ease(.212f,.417f,time);
        const Vec tuck=spine.Apply({.183f,-.256f,.206f});
        const Vec sweep=spine.Apply({-.126f,-.411f,-.232f});
        const Vec release=Mix(tuck,sweep,follow)+spine.right*(-.18f*4*follow*(1-follow));
        const Vec recover=Mix(release,spine.Apply({-.037f,-.357f,.318f}),ready);
        return Mix(hand,shoulder+recover,gather*(1-Ease(.379f,.508f,time)))+arc;
    }

    // The sideways component of a kick changes the swing plane.
    // Project the transverse direction into that plane, so the forearm
    // rolls around the handle even as the hoop passes over the head.
    static float Turn(const Player& p,float time,Vec shaft,Vec base,Vec impact,Vec square,float blend)
    {
        const float weight=Ease(-.193f,-.104f,time)*(1-Ease(.104f,.253f,time));
        if (weight<=0) return 0;
        const ServeAction delivery(p);
        const Vec side=Vec{1,0,-delivery.Across}.Unit();
        const Vec right=(side-shaft*shaft.Dot(side)).Unit();
        const Vec edge=right.Cross(shaft);
        float adjust=0;
        if (blend>0)
        {
            const Vec across=(side-impact*impact.Dot(side)).Unit();
            adjust=std::atan2(square.Dot(across),square.Dot(across.Cross(impact)));
        }
        const float angle=adjust*blend-(.87f+delivery.Roll*.63f)*std::tanh(14.6f*time);
        const Vec normal=edge*std::cos(angle)+right*std::sin(angle);
        return weight*std::atan2(shaft.Dot(base.Cross(normal)),base.Dot(normal));
    }

    // At maximum shoulder rotation the upper arm points out and up.
    // Project a leading elbow onto the two-link solution, then return
    // control to the normal pole as the arm extends through contact.
    static Vec Elbow(Vec gripDirection,Vec rest,float time)
    {
        const float weight=Ease(-.333f,-.182f,time)*(1-Ease(-.074f,-.021f,time));
        if (weight<=0) return rest;
        const Vec pole{.305f,.075f+.126f*Ease(-.235f,-.071f,time),.012f};
        const Vec target=(pole-gripDirection*pole.Dot(gripDirection)).Unit();
        return Mix(rest,target,weight).Unit();
    }

    static void Shape(const Player& p,float time,Vec shoulder,Vec& grip,Vec& axis)
    {
        const float weight=Ease(-.605f,-.428f,p.MotionTime)*(1-Ease(.448f,.514f,time));
        if (weight<=0) return;
        const float pause=p.Delivery==1 ? .048f : p.Delivery==2 ? .023f : 0.f;
        const float clock=time+pause*(1-Ease(-.42f,-.158f,time));
        auto point=Sample(clock);
        const ServeAction action(p);
        const float brush=action.Kick+.48f*action.Slice;
        const float across=brush*Ease(-.12f,-.047f,time)*(1-Ease(.05f,.193f,time));
        point.Hand.x+=across*(.16f*Ease(-.038f,.065f,time)-.089f);
        point.Axis.x+=across*(.58f*Ease(-.042f,.061f,time)-.27f);
        grip=Mix(grip,shoulder+point.Hand,weight);
        axis=Mix(axis,point.Axis.Unit(),weight).Unit();
    }
};
}
