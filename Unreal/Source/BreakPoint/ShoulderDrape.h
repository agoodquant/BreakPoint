#pragma once
#include "MuscleLoad.h"

namespace Harbour
{
// The chest panel does not expand as a unit. The upper arm slides the
// collarbone forward or back, shortening one side of the armpit while
// the cloth runs taut from the opposite shoulder blade to the belt.
// Compute this once per shoulder from the same pose as the sleeve.
struct ShoulderDrape
{
    float Chest{},Blade{},Reach{},Raise{},Force{};
    float Leading{},Braking{};

    static ShoulderDrape Fit(const Pose& pose,const MuscleLoad& load,int side)
    {
        const int arm=side ? 13 : 10;
        const Vec outward=pose.bone[1].right*(side ? 1.f : -1.f);
        const Vec upper=(pose.joint[arm+1]-pose.joint[arm]).Unit();
        const Vec forward=pose.bone[1].front;
        const float travel=forward.Dot(pose.joint[arm]-pose.joint[1]);
        const float stretch=load.Reach[side];
        const float high=Ease(-.73f,.64f,upper.Dot(pose.bone[1].up));
        const float forwardArm=Ease(-.41f,.89f,upper.Dot(forward));
        const float across=1-Ease(-.48f,.74f,upper.Dot(outward));
        const float forwardBlade=Ease(-.026f,.033f,travel);
        const float force=load.Shoulder[side];
        // A closed arm loads the front fold. A retracted blade shapes
        // the rear panel even while the hand is still out in front.
        const float chest=force*(.45f*forwardArm+.18f*across+.37f*forwardBlade);
        const float back=force*(.21f*(1-forwardArm)+.58f*(1-forwardBlade)+.21f*high);
        return {chest,back,stretch*(.44f+.56f*forwardBlade),high*force,force,load.Pull[side],load.Check[side]};
    }

    struct Fold
    {
        Vec Offset{};
        float Shade=1;
    };
    static float Peak(float u)
    {
        const float w=std::max(0.f,1-u*u);
        return w*w;
    }

    Fold Panel(float h,float x,float z) const
    {
        if (h<.123f || h>.534f || Force+Reach<=.001f) return {};
        const float d=std::abs(x);
        const float rib=Ease(.123f,.293f,h)*(1-Ease(.438f,.534f,h));
        const float mask=Ease(.028f,.393f,d)*(1-Ease(.702f,.99f,d));
        const bool front=z>0;
        const float load=front ? Chest : Blade;
        const float centre=front ? .383f+.041f*d+.014f*Raise : .341f+.042f*d+.025f*Raise;
        const float width=front ? .101f : .132f;
        const float body=Peak((h-centre)/width);
        // Fullness moves up and out with the arm. Keep the hollow at
        // the spine and the narrow valley under the chest.
        const float along=front ? .481f+.073f*Reach : .457f+.154f*Reach;
        const float relief=.0119f*load*body*Peak((d-along)/.482f);
        const float valley=.0039f*load*Peak((h-centre+.085f)/.049f);
        // The far panel draws one long diagonal. On the shortened side
        // it bunches into a shorter, higher crease below the armpit.
        const float draw=front ? Blade : Reach;
        const float seam=h-.126f*d-.172f-.048f*Raise-.037f*draw;
        const float ridge=draw*(.0058f*Peak(seam/.041f)-.0033f*Peak((seam+.036f)/.034f));
        const float slack=.0043f*load*Peak((seam-.075f)/.031f)*d;
        const float wave=rib*mask*(ridge+slack-valley);
        // Progressively load the fold from the sternum toward the
        // insertion on the upper arm. On deceleration the opposite
        // blade carries the strain diagonally back towards the spine.
        const float alongArm=front ? Leading : Braking;
        const float diagonal=front ? h-.37f-.092f*d : h-.29f-.171f*d;
        const float ridgeLine=Peak(diagonal/.081f)-.44f*Peak((diagonal+.064f)/.048f);
        const float push=rib*mask*(relief+.0062f*alongArm*ridgeLine);
        const float lift=rib*mask*(.0086f*Raise+.0064f*load*body);
        return {{x*(wave+.46f*push),lift,z*(wave+push)},1+wave*11.f};
    }

    float Yoke(float x,float z) const
    {
        const float side=std::abs(x);
        const float front=std::max(0.f,z);
        // The clavicle lifts under load and relaxes independently
        // from the trapezius as the arm crosses the body.
        const float trap=.0076f*(Braking+.38f*Leading)*side*(1-front);
        const float clavicle=Leading*front*(.0058f*Peak((side-.62f)/.33f)-.0026f*Peak((side-.34f)/.22f));
        return trap+clavicle;
    }

    // Measure the current distance from the shoulder seam to the cuff,
    // once per strip of cloth. Compression moves a pair of diagonal
    // folds towards the armhole. A reaching shoulder pulls them flat.
    struct SleeveFold
    {
        float Height=0,Shade=1;
    };

    struct SleeveStrip
    {
        float Slack=0,Roll=0,Pitch=0;

        SleeveFold Gather(float t) const
        {
            if (Slack<=0 || t<=0 || t>=.917f) return {};
            const float amount=Slack*Ease(0.f,.21f,t)*(1-Ease(.763f,.917f,t));
            const float primary=t-Roll,secondary=t-Pitch;
            const float lip=Peak(primary/.116f)+.71f*Peak(secondary/.101f);
            const float tuck=Peak((primary+.095f)/.115f)+.65f*Peak((secondary+.089f)/.087f);
            return {amount*(.0062f*lip-.00127f*tuck),
                    1+amount*(.159f*lip-.381f*tuck)};
        }
    };

    SleeveStrip Strip(float span,float co,float si) const
    {
        const float shortSide=1-Ease(.067f,.29f,span);
        const float squeeze=.5f*(Chest+Blade+(Chest-Blade)*si);
        const float under=.5f-.5f*co;
        const float slack=(.29f+.71f*shortSide)*(.55f+.38f*under+.32f*squeeze);
        const float turn=si*(.133f+.087f*Leading-.072f*Braking);
        const float roll=.623f-.182f*under+turn+.103f*co*si-.089f*shortSide;
        const float pitch=roll-.237f-.126f*si+.063f*Raise;
        return {slack,roll,pitch};
    }

    // The leading and trailing halves of the deltoid tighten in turn.
    // Fade to zero at both bindings. The cuff stays attached to the arm.
    float Sleeve(float t,float cosine,float sine) const
    {
        const float lead=.5f+.5f*sine;
        const float pull=Blade+(Chest-Blade)*lead;
        const float rise=Raise*(.5f+.5f*cosine);
        const float body=Peak((t-.46f+.081f*rise)/.54f);
        const float groove=Peak((t-.714f-.063f*cosine)/.114f);
        const float shorten=Leading*lead+Braking*(1-lead);
        const float cap=Peak((t-.372f-.166f*lead)/.423f);
        const float hollow=Peak((t-.66f-.122f*lead)/.207f);
        return (.008f*pull+.0054f*rise)*body-.0028f*groove*Force+
               shorten*(.0047f*cap-.0029f*hollow)*Ease(0.f,.13f,t)*(1-Ease(.784f,1.f,t));
    }
};
}
