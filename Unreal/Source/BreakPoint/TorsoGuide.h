#pragma once
#include "PoseInertia.h"

namespace Harbour
{
// A late change of shot can replace a slice with a drive, or start a
// volley before the previous follow-through ends. Carry only the trunk
// through these transitions. The arm and shoe guides have their own paths.
struct TorsoGuide
{
    Vec Hip{},Ribs{},Up{},Right{},Belt{};
    Vec HipStep{},RibStep{},UpStep{},Turn{},Pivot{};
    bool Reversing{};
    bool Active() const {return Hip.y>.1f;}

    void Record(Vec base,Vec centre,const Frame& chest,const Frame& waist)
    {
        if (Active())
        {
            HipStep=base-Hip;
            RibStep=centre-Ribs;
            UpStep=chest.up-Up;
            Turn=chest.right-Right;
            Pivot=waist.right-Belt;
        }
        Hip=base;Ribs=centre;
        Up=chest.up;Right=chest.right;Belt=waist.right;
    }

    static TorsoGuide Blend(const TorsoGuide& a,const TorsoGuide& b,float u)
    {
        if (!a.Active() || !b.Active()) return a;
        return {Mix(a.Hip,b.Hip,u),Mix(a.Ribs,b.Ribs,u),Mix(a.Up,b.Up,u).Unit(),
                Mix(a.Right,b.Right,u).Unit(),Mix(a.Belt,b.Belt,u).Unit()};
    }

    static Vec Approach(Vec from,Vec to,float limit,float weight)
    {
        const Vec change=to-from;
        const float amount=change.Length();
        return amount<=limit ? to : to-change*(weight*(1-limit/amount));
    }

    void Carry(Vec (&j)[18],Frame& belt,Frame& chest,Vec step,float scale,float time,
               const PoseInertia& mass,bool advance) const
    {
        if (!Active()) return;
        Vec base=Hip,torso=Ribs,up=Up,right=Right,waist=Belt;
        if (advance)
        {
            // Differences are measured in court space, including the
            // distance already covered by a full-speed crossover step.
            const float w=Ease(.009f,.038f,std::abs(time));
            if (w<=0) return;
            base=Approach(Hip-step,j[0],.102f/scale,w);
            up=Approach(Up,chest.up,.116f,w).Unit();
            right=Approach(Right,chest.right,.193f,w).Unit();
            waist=Approach(Belt,belt.right,.171f,w).Unit();
            const Vec neck=Approach(Ribs+Up*.333f-step,j[1]+up*.333f,.112f/scale,w);
            torso=neck-up*.333f;
            const float span=(j[1]-j[0]).Length();
            torso=base+(torso-base).Unit()*span;
            // Dampen the stride in player space. The entire runner still
            // covers the requested distance on the same physics step.
            base=mass.Follow(Hip,HipStep,base,.067f);
            torso=mass.Follow(Ribs,RibStep,torso,.072f);
            up=mass.Follow(Up,UpStep,up,.115f,.84f).Unit();
            right=mass.Follow(Right,Turn,right,.185f,.78f).Unit();
            waist=mass.Follow(Belt,Pivot,waist,.148f,.86f).Unit();
            // Keep the waist attached when sprinting out of a low pickup.
            const Vec link=torso-base;
            const float bounded=std::clamp(link.Length(),span-.017f,span+.017f);
            torso=base+link.Unit()*bounded;
        }
        const Vec forward=right.Cross(up).Unit();
        chest={up.Cross(forward),up,forward};
        belt={waist,{0,1,0},waist.Cross({0,1,0})};
        const Vec shift=torso-j[1];
        j[0]=base;
        for (int k:{1,2,3,10,12,13,15,16}) j[k]=j[k]+shift;
    }
};
}
