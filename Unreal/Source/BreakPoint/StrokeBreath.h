#pragma once
#include "GripPose.h"

namespace Harbour
{
// Inhalation during the unit turn, a short brace and then a release of air.
// The rib cage, throat and face sample the same intervals on the shot tape.
// A swing can run in reverse in the viewer, so none of this is a timer.
struct StrokeBreath
{
    static bool Fitted(int id) {return id==0 || id==7;}
    float Gather{},Brace{},Release{},Recover{};
    explicit StrokeBreath(const Player& p) : StrokeBreath(p,StrokeTension(p)) {}
    StrokeBreath(const Player& p,const StrokeTension& stroke)
    {
        const float t=stroke.Time;
        const float force=stroke.Effort;
        const bool quick=p.Volley && !p.Overhead;
        const float start=p.Motion==0 ? -.81f : quick ? -.24f : -.439f;
        Gather=force*Ease(start,start*.38f,t)*(1-Ease(-.105f,.051f,t));
        Brace=force*Ease(-.273f,-.091f,t)*(1-Ease(-.061f,.049f,t));
        Release=force*Ease(-.078f,.045f,t)*(1-Ease(quick?.082f:.128f,quick?.247f:.326f,t));
        Recover=force*Ease(.106f,.218f,t)*(1-Ease(.237f,quick?.346f:.481f,t));
    }
    float Expansion() const {return .64f*Gather+.21f*Brace-.78f*Release-.25f*Recover;}
};
}
