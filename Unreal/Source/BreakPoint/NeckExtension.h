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

    // The most widely spaced rings sit on the side of the throat,
    // just below the ear. Allow the intervening skin to settle while
    // retaining both attachments and the ridge beneath the chin.
    static double Relaxation(double depth,double neck,double forward)
    {
        const float free=Ease(.016f,.182f,float(neck))*(1-Ease(13.18f,16.49f,float(depth)));
        return free*(.714-.427*Ease(.04f,.81f,float(forward)));
    }

    // The throat moves up with the swallow and returns to rest on
    // the next intake. This field goes to zero before the jaw/collar.
    static double Swallow(double depth,double angle)
    {
        const float centre=1-Ease(.043f,.83f,float(std::abs(angle)));
        return .678*centre*Ease(9.34f,12.09f,float(depth))*(1-Ease(13.74f,16.37f,float(depth)));
    }

    // The collar holds the low ring open. Above it, the throat is
    // narrowest below the angle of the jaw. Use the height above the
    // sloping collar instead of head height, which changes on a toss.
    static double Taper(double front,double side,double up,double neck,double brace)
    {
        const double h=up+std::clamp(.556*front,-.36,3.4);
        if (h<=.3 || h>=9.47 || neck<=.02) return 0.;
        const float rise=Ease(.30f,4.21f,float(h))*(1-Ease(4.22f,9.47f,float(h)));
        const float nape=Ease(-.08f,3.8f,float(-front));
        const float flank=Ease(1.77f,5.46f,float(std::abs(side)));
        const float amount=(.03f+.009f*nape+.022f*flank)*rise*Ease(.02f,.54f,float(neck));
        return amount*(1.-.31*std::clamp(brace,0.,1.));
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
