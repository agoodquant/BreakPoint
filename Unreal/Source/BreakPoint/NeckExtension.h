#pragma once
#include "TennisRig.h"

namespace Harbour
{
// A taut throat runs from the lower jaw to the clavicles. Rotating
// each neck ring without allowing the skin to slide bows it out as
// the shoulders tilt under a high ball. Mesh distances are in cm.
struct NeckExtension
{
    static double Tension(const Frame& chest,const Frame& head)
    {
        // The eyes can follow a toss before the chest tips underneath.
        // Looking up together with the chest does not stretch the throat.
        return Ease(.08f,.55f,head.front.Dot(chest.up))*(.4+.6*Ease(.08f,.64f,head.front.y));
    }

    static double Travel(double front,double neck)
    {
        // Both attachment rings stay fixed. Fade around the sides
        // to preserve the nape and the line of the jaw.
        return 9.*neck*(1.-neck)*Ease(-3.5f,3.75f,float(front));
    }

    static double RadialFraction(double radius,double travel)
    {
        // Keep enough skin to fill the fitted collar. The largest
        // travel is 2.25 cm, below the 2.65 cm falloff, so the mapping
        // stays monotone even at the inside edge of the binding.
        constexpr double Opening=5.68,Falloff=2.65;
        if (radius<=Opening) return 0.;
        const double room=radius-Opening;
        return travel*room/(radius*std::sqrt(room*room+Falloff*Falloff));
    }
};
}
