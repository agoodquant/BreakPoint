#pragma once
#include "BackhandDrive.h"
#include "ForehandDrive.h"

namespace Harbour
{
// Local yaw, measured from square to the net. Both wings use positive
// angles for the backswing here. Mirror exactly once when applying it.
class GroundTurn
{
    // Cubic span with prescribed endpoint velocities per second. A
    // shared tangent at each knot keeps the turn moving through contact.
    static float Span(float t,float a,float b,float y0,float y1,float v0,float v1)
    {
        if (t<=a) return y0;
        if (t>=b) return y1;
        const float u=(t-a)/(b-a);
        return y0+(y1-y0)*u*u*(3-2*u)+(b-a)*u*(1-u)*((1-u)*v0-u*v1);
    }

    // Local angle in degrees, speed in degrees per second. Each axis
    // accelerates to a driving phase, crosses impact without stopping
    // and decelerates into the finish. Times are relative to impact.
    struct Axis
    {
        float Start,Peak,AtPeak,Speed,Contact,Carry,Stop;

        float At(float t,float wind,float finish) const
        {
            if (t<Peak) return Span(t,Start,Peak,wind,AtPeak,0,-Speed);
            if (t<0) return Span(t,Peak,0,AtPeak,Contact,-Speed,-Carry);
            return Span(t,0,Stop,Contact,-finish,-Carry,0);
        }
    };
    struct Angles {float Belt,Ribs;};
    struct Release
    {
        Axis Belt,Ribs;
        Angles At(float t,Angles wind,Angles finish) const
        {
            return {Belt.At(t,wind.Belt,finish.Belt),Ribs.At(t,wind.Ribs,finish.Ribs)};
        }
    };
    // A planted drive unwinds from the outside leg. Keep the lead
    // shoulder in front for longer when the other hand lets go.
    static constexpr Release Forehand{
        {-.254f,-.082f, 1,605,-33,241,.168f},
        {-.224f,-.057f,34,729, -2,563,.236f}};
    static constexpr Release TwoHand{
        {-.247f,-.079f,16,544,-19,285,.205f},
        {-.21f, -.046f,37,681,  7,610,.245f}};
    static constexpr Release OneHand{
        {-.224f,-.068f,43,396, 20,259,.281f},
        {-.201f,-.043f,74,492, 53,464,.339f}};

    static constexpr Release BackhandSlice{
        {-.282f,-.102f,48,261,25,176,.323f},
        {-.212f,-.038f,72,252,62,259,.321f}};

    static constexpr Release ForehandSlice{
        {-.273f,-.094f,16,279,-6,162,.241f},
        {-.227f,-.063f,31,383,8,322,.247f}};

    static Angles Prepared(const Player& p,float t,const ForehandDrive& fore,const BackhandDrive& back)
    {
        // A slice and a drop disguise each other on the way back.
        // Leave the shoulder over the front foot on the softer exit.
        const bool soft=p.Swing==Stroke::Drop;
        if (back.Cut) return BackhandSlice.At(t,{71,94},{8,soft?13.f:26.f});
        if (fore.Cut) return ForehandSlice.At(t,{49,76},{19,soft?21.f:42.f});
        if (back.Single) return OneHand.At(t,{81,110},{19,32});
        if (p.Motion==2)
        {
            const float c=back.Compact;
            return TwoHand.At(t,{69-5*c,94-7*c},{53-5*c,83-8*c});
        }
        const float c=fore.Compact,lift=fore.Lift;
        return Forehand.At(t,{69-5*lift-5*c,99+3*lift-9*c},{53-5*c,83-8*c-3*lift});
    }

public:
    static void Apply(const Player& p,float phase,const DriveTiming& timing,
                      const ForehandDrive& fore,const BackhandDrive& back,float& hips,float& chest)
    {
        const bool fh=p.Motion==1;
        const bool single=p.SingleDrive();
        const float sign=fh ? 1.f : -1.f;
        const float ground=1-p.HighPose;
        // Short preparation and transitions share a small, reversible
        // turn. A blocked return must not wind up like a full swing.
        const float effort=(p.Slice?.79f:1.f)*(.17f+.83f*p.Preparation)*(1-Ease(.47f,1.f,phase));
        const float load=Ease(-1,-.51f,phase);
        const float wind=fh?78.f:single?94.f:88.f;
        const float finish=fh?73.f:single?30.f:65.f;
        float ribs=effort*(wind*load-(wind+finish)*Ease(-.32f,fh?.25f:single?.46f:.33f,phase));
        float belt=effort*((fh?36.f:45.f)*load-(fh?75.f:single?63.f:80.f)*Ease(-.55f,.17f,phase));
        const float unit=fh ? fore.Load : back.Load;
        if (unit>0)
        {
            const auto full=Prepared(p,timing.Time,fore,back);
            belt+=(full.Belt-belt)*unit;
            ribs+=(full.Ribs-ribs)*unit;
        }
        const float radians=sign*Pi/180;
        chest+=(ribs*radians-chest)*ground;
        hips+=(belt*radians-hips)*ground;
    }
};
}
