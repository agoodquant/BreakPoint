#pragma once
#include "TennisRig.h"

namespace Harbour
{
// A bead hangs near the hairline, starts to run, then breaks up on
// the cheek. The path is a function of point time, not renderer time.
// It can be evaluated at any sub-frame, including in reverse.
struct SkinMoisture
{
    float U{},V{},Radius{},Trail{};

    static SkinMoisture At(float time,int side,float moisture,float tilt,float slip)
    {
        if (time<0 || moisture<=0) return {};
        const bool left=side>0;
        const float period=left ? 7.186f : 8.73f;
        const float phase=time/period+(left ? .17f : .684f);
        const float turn=std::floor(phase);
        const float t=phase-turn;
        const float variety=.5f+.5f*std::sin(12.73f*side+4.527f*turn);
        const float heat=Ease(.158f,.862f,moisture);
        const float form=Ease(.042f,.211f,t)*(1.f-Ease(.673f,.801f,t));
        const float moving=Ease(.256f,.731f,t);
        const float run=(.041f+.061f*variety)*moving*moving*(.74f+.39f*heat);
        // Image U increases towards the athlete's left. Inertia is
        // measured in metres and limited to a fraction of the radius.
        const float drift=.0017f*std::clamp(tilt,-.54f,.54f)+std::clamp(slip,-.0006f,.0006f);
        const float x=.5f+side*(.177f+.0201f*variety-.028f*run)+drift;
        const float y=.314f+.022f*variety+.009f*side+run;
        const float radius=(.00148f+.00068f*variety+.00109f*heat)*form;
        return {x,y,radius,std::min(.031f,run*.81f)*form};
    }
};
}
