#pragma once
#include <algorithm>
#include <initializer_list>

// Sternocleidomastoid relief in the fitted neck's cylindrical chart.
// Distances are in centimetres. Angle and turn are in radians.
namespace Harbour
{
class NeckMuscle
{
    struct Curve {double Height,Derivative;};

    static Curve Ridge(double offset,double width)
    {
        const double x=offset/width;
        if (x<=-1. || x>=1.) return {};
        const double r=1.-x*x;
        return {r*r*r,-6.*x*r*r/width};
    }

    static Curve Rise(double lo,double hi,double d)
    {
        const double t=std::clamp((d-lo)/(hi-lo),0.,1.);
        return {t*t*(3.-2.*t),6.*t*(1.-t)/(hi-lo)};
    }

    // The upper attachment follows the mastoid. The two lower ends
    // travel under the skin towards the sternum and collarbone.
    double Angle,Path;
    Curve Travel,Split;

public:
    NeckMuscle(double angle,double depth)
        : Angle(angle),Path(1.78-.120*(depth-5.5)),
          Travel(Rise(5.9,17.95,depth)),Split(Rise(7.5,13.2,depth)) {}

    struct Relief { double Height,Across,Up,Recess; };

    Relief Sample(double residual,double extension,double left,double right) const
    {
        const double drift=std::clamp(residual,-1.24,1.24);
        const double azimuth=Angle-drift*Travel.Height;
        Relief result{};
        // Evaluate both heads near the sternum. Selecting the braced
        // side from the rest position gives a pop across the midline.
        for (int side:{-1,1})
        {
            const double u=side*azimuth-Path;
            if (u<=-.662 || u>=1.134) continue;
            const double brace=side<0 ? left : right;
            const auto inner=Ridge(u,.39);
            const auto outer=Ridge(u-.321,.49);
            const auto trough=Ridge(u-.674,.46);
            const auto edge=Ridge(u+.332,.33);
            const double a=.146+brace*(.38+.07*extension)+.056*extension;
            const double b=.076+.204*brace;
            const double c=.052+.103*brace,e=.033+.068*brace;
            const double slope=a*inner.Derivative+b*Split.Height*outer.Derivative-
                               c*trough.Derivative-e*edge.Derivative;
            result.Height+=a*inner.Height+b*Split.Height*outer.Height-c*trough.Height-e*edge.Height;
            result.Across+=side*slope;
            result.Up+=slope*(side*drift*Travel.Derivative-.120)-b*Split.Derivative*outer.Height;
            result.Recess+=(.242+.206*brace)*(trough.Height+.72*edge.Height);
        }
        return result;
    }
};
}
