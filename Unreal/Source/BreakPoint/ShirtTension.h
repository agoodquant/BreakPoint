#pragma once
#include "ShoulderDrape.h"

namespace Harbour
{
// Carry the same two landmarks into the fine knit as the large folds.
// The sleeve runs from armhole to cuff. The chest and back are cut on
// opposite diagonals. Neither coordinate uses the animation clock.
struct ShirtTension
{
    float Gather{},Fold{};

    static ShirtTension Chest(const ShoulderDrape& shoulder,float x,float z,float twist,float slack)
    {
        const float front=std::max(0.f,z),back=std::max(0.f,-z);
        const float out=Ease(.02f,.83f,std::abs(x));
        const float squeeze=front*shoulder.Chest+back*shoulder.Blade;
        const float draw=front*shoulder.Blade+back*shoulder.Reach;
        const float gather=.31f+.26f*out+.42f*squeeze-.29f*draw-.16f*shoulder.Raise*out;
        const float shift=out*(.082f*shoulder.Raise+.076f*draw-.044f*squeeze);
        return {std::clamp(gather,.13f,1.f),shift-.072f*x*twist+std::clamp(slack,-.042f,.042f)};
    }

    static ShirtTension Sleeve(const ShoulderDrape::SleeveStrip& strip)
    {
        return {std::min(1.f,strip.Slack),strip.Roll};
    }

    // Release the horizontal crease where the chest rows turn onto
    // the clavicle. Follow one column at a time, keeping both its ends
    // and the armhole still. Each pass reads the previous row positions
    // symmetrically so reversing the pose does not leave a cloth history.
    template<bool Close,class Point>
    static void RoundYoke(float z,int shoulder,const Point& point)
    {
        const float weight=Ease(.66f,.895f,std::abs(z));
        if (weight<=0.f) return;
        constexpr int below=Close?8:5,above=8;
        const int begin=shoulder-below,end=shoulder+above;
        for (int pass=0;pass<(Close?16:8);++pass)
        {
            Vec previous=point(begin);
            for (int j=begin+1;j<end;++j)
            {
                Vec& p=point(j);
                const Vec old=p;
                const float t=float(j-begin)/float(above+below);
                p=p+((previous-p)+(point(j+1)-p))*(weight*1.72f*t*(1-t));
                previous=old;
            }
        }
    }

    // Distribute the upper trapezius into the yoke towards the neck,
    // leaving a groove above the clavicle. The sleeve already carries
    // the deltoid, so its height is not added to the shoulder again.
    static Vec Yoke(const ShoulderDrape& shoulder,float x,float z,float t)
    {
        const float side=std::abs(x);
        const float front=std::max(0.f,z),back=std::max(0.f,-z);
        const float lateral=Ease(.18f,.94f,side);
        const float arch=4.f*t*(1.f-t);
        const float trap=side*(.35f+.65f*t)*(.0036f*shoulder.Raise+.0048f*shoulder.Braking);
        const float line=side-.53f-.26f*(1-t)+.082f*shoulder.Chest;
        const float groove=ShoulderDrape::Peak(line/.278f);
        const float rise=ShoulderDrape::Peak((line-.21f)/.27f);
        const float depth=front*(.0056f*rise-.0051f*groove);
        const float peak=.0031f*shoulder.Force+.0039f*shoulder.Leading+.0031f*shoulder.Braking;
        const float shoulderLine=lateral*(peak-.0085f+.0018f*back);
        return Vec{-.0018f*x,trap+shoulderLine+depth,
                   depth+.0039f*shoulder.Leading*front-.0027f*back*shoulder.Blade}*arch;
    }
};
}
