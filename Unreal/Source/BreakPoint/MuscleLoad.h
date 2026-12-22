#pragma once
#include "StrokeBreath.h"

namespace Harbour
{
// Pose-dependent shape controls. Read the solved joints, never the
// renderer clock. This also works for a frozen string bed, a backwards
// seek, two players in the viewer and a mirrored left-handed stance.
struct MuscleLoad
{
    struct Pair
    {
        float Flex{},Extend{};
        Vec Travel{};
        float Roll{};
        float Shorten{},Grip{};
    };
    Pair Limb[16]{};
    float Shoulder[2]{},Reach[2]{};
    float Pull[2]{},Check[2]{};
    float Expansion{},Brace{},Flow{},Heat{};

    static MuscleLoad From(const Pose& pose,const Player& p)
    {
        MuscleLoad load;
        const auto& j=pose.joint;
        const StrokeTension pulse(p);
        const float t=pulse.Time,effort=pulse.Effort;
        const bool fitted=StrokeBreath::Fitted(p.Identity);
        const RecoveryPose rest(p);
        const StrokeBreath air(p,pulse);
        if (fitted)
        {
            const auto& recovery=rest.Air;
            const float active=recovery.Activity;
            load.Expansion=air.Expansion()*(1-active)+recovery.Expansion();
            load.Brace=air.Brace*(1-active)+.36f*recovery.Push+.18f*recovery.Catch;
            load.Flow=std::clamp(air.Gather+air.Release+air.Recover+active,0.f,1.f);
            load.Heat=std::clamp(.188f+p.Fatigue*1.32f+.42f*p.Effort,.188f,1.f);
        }
        const float set=effort*Ease(-.45f,-.201f,t)*(1-Ease(-.147f,.036f,t));
        const float push=effort*Ease(-.213f,-.09f,t)*(1-Ease(-.056f,.132f,t));
        const float drive=effort*Ease(-.168f,-.037f,t)*(1-Ease(.018f,.159f,t));
        const float brake=effort*Ease(.008f,.117f,t)*(1-Ease(.147f,.354f,t));
        const float run=std::clamp(p.Run,0.f,1.f);
        auto bend=[&](int k)
        {
            return (j[k+1]-j[k]).Unit().Dot((j[k+2]-j[k+1]).Unit());
        };
        for (int side:{0,1})
        {
            const bool hitting=side!=0;
            const bool support=!hitting && p.TwoHands();
            const float share=hitting ? 1.f : support ? .94f : .12f;
            const int arm=10+3*side,leg=4+3*side;
            const float flex=1-Ease(-.52f,.975f,bend(arm));
            const float guide=hitting || support ? 0.f :
                (p.ServingStance ? .68f : .72f*set+.4f*drive);
            const float tension=share*drive+.46f*guide;
            const float stop=share*brake;
            const float tight=share*pulse.Squeeze;
            const float reach=Ease(.18f,.955f,bend(arm));
            // The biceps shortens as the elbow folds, then checks the
            // returning hand. The opposite surface drives the extension.
            load.Limb[arm]={
                std::min(1.f,.59f*flex+.22f*share*set+.28f*flex*tension+.43f*stop),
                std::min(1.f,.09f*reach+tension*(.53f+.38f*reach)+.22f*stop)};
            load.Limb[arm+1]={
                std::min(1.f,.08f+.73f*tight+.16f*flex+.15f*stop),
                std::min(1.f,.13f*reach+.29f*share*set+.52f*tension+.32f*tight+.28f*stop)};
            load.Shoulder[side]=std::min(1.f,.17f*flex+.32f*share*set+.86f*tension+.45f*stop);
            load.Reach[side]=std::min(1.f,.88f*tension*reach+.55f*stop+.55f*guide);

            if (fitted)
            {
                // Recruitment travels out from the trunk. The pec draws
                // the arm in, the triceps drives the extension and the
                // posterior shoulder catches the moving arm on the finish.
                const float chop=effort*Ease(-.242f,-.112f,t)*(1-Ease(-.069f,.096f,t));
                const float catchArm=effort*Ease(.014f,.099f,t)*(1-Ease(.179f,.361f,t));
                const float pull=share*chop;
                const float stopArm=share*catchArm;
                load.Pull[side]=pull+.19f*guide;
                const auto& response=air.Reaction;
                // First the forearm takes the load. The outside of the
                // forearm works longer through a brushing motion. Then
                // the flexors and rear shoulder check the moving racket.
                const float portion=hitting ? (p.TwoHands() ? .72f : 1.f) : support ? .67f : 0.f;
                const float arrest=portion*response.Shoulder;
                const float squeeze=portion*response.Forearm;
                const float roll=portion*response.Turn;
                load.Check[side]=std::min(1.f,stopArm+.25f*guide+.18f*arrest);
                auto& upper=load.Limb[arm];
                auto& lower=load.Limb[arm+1];
                upper.Flex+=.218f*arrest;
                upper.Extend*=1-.146f*arrest;
                lower.Flex+=.238f*squeeze;
                lower.Extend=std::min(1.f,lower.Extend+.27f*roll);
                // Recruit the free arm on the pull, then release it
                // as the athlete catches breath and drops the fist.
                const float pump=hitting ? 0.f : rest.Fist*(.306f+.419f*rest.Air.Push+.275f*rest.Snap);
                upper.Flex=std::min(1.f,upper.Flex+(.21f+.28f*flex)*pump);
                lower.Flex=std::min(1.f,lower.Flex+.51f*pump);
                // Keep some co-contraction. Do not inflate both sides of
                // a straight arm. The relaxed belly lengthens towards the
                // elbow during extension, then rises as the arm folds.
                upper.Shorten=std::clamp(upper.Flex*(.38f+.62f*flex)-.81f*reach*upper.Extend,-1.f,1.f);
                upper.Flex*=1-.32f*reach*tension;
                upper.Extend*=1-.21f*flex*stopArm;
                lower.Grip=std::min(1.f,tight+.194f*stopArm+.13f*pull+.85f*pump+.21f*squeeze+.138f*roll);
                load.Shoulder[side]=std::min(1.f,load.Shoulder[side]+.291f*pull+.234f*stopArm+.32f*pump+.172f*arrest);
            }

            // A bent knee in the air is not a loaded leg. Follow the
            // supporting shoe and transfer the push from thigh to calf
            // as that heel rises and the ankle extends.
            const float crouch=1-Ease(.19f,.974f,bend(leg));
            const float stance=1-Ease(.103f,.216f,j[leg+2].y);
            const bool rear=p.Motion==2 ? !hitting : hitting;
            const float pressing=rear ? .81f*set+.51f*push : .26f*set+.37f*drive+.59f*brake;
            const float up=Ease(.082f,.21f,j[leg+2].y)*(1-Ease(.24f,.407f,j[leg+2].y));
            load.Limb[leg]={
                std::min(1.f,.15f*run+.32f*crouch+stance*(.39f*run+.72f*pressing)),
                std::min(1.f,.44f*crouch+.23f*run+.41f*stance*pressing)};
            load.Limb[leg+1]={
                std::min(1.f,.17f*stance+.56f*up+.57f*run*stance+
                                  (rear ? .68f*push : .51f*brake+.26f*drive)),
                std::min(1.f,.11f+.28f*crouch+.34f*run+.22f*stance*pressing)};
            for (int bone:{arm,arm+1,leg,leg+1})
            {
                auto& muscle=load.Limb[bone];
                const Vec axis=(j[bone]-j[bone+1]).Unit();
                muscle.Travel=p.Tissue.Offset(bone,axis,std::max(muscle.Flex,muscle.Extend));
                if (bone>=10 && (hitting || support))
                {
                    const float portion=p.TwoHands() ? (hitting ? .63f : .55f) : 1.f;
                    muscle.Travel=muscle.Travel+p.Impact.Ripple(t,axis,bone==arm,portion);
                }
            }
            // The elbow steers the ulna, the grip rolls the radius.
            // Use a signed projection instead of an angle with a wrap
            // discontinuity when the wrist turns over after a serve.
            if (p.Arms[side].Tracked())
            {
                const Vec along=(j[arm+1]-j[arm+2]).Unit();
                const float turn=along.Dot(pose.ElbowAxis[side].Cross(p.Arms[side].Knuckles));
                load.Limb[arm+1].Roll=.172f*turn;
            }
        }
        return load;
    }
};
}
