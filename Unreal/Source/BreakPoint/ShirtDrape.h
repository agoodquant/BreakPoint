#pragma once
#include "TennisRig.h"

namespace Harbour
{
// Body-space cloth sections, in metres. The front and back of a tennis
// shirt have different ease, shoulder slope and neckline depth. Folds
// gather in the slack cloth and flatten across the stretched shoulder.
struct ShirtDrape
{
    float Breath,Twist,Effort;
    int Cut;

    Vec Section(float h,float x,float z,float angle,float pull,float crease) const
    {
        const float rib=Ease(.102f,.399f,h);
        const float waist=1-Ease(.005f,.15f,h);
        const float top=Ease(.415f,.562f,h);
        const float d=std::abs(x);
        const float front=std::max(0.f,z);
        const float pec=Ease(.289f,.413f,h)*(1-Ease(.449f,.514f,h))*front;
        const float sternum=1-Ease(.016f,.342f,d);
        const float hollow=Ease(.392f,.53f,h)*front*front;
        const float side=Ease(.49f,.98f,d);
        const float arm=Ease(.176f,.372f,h)*(1-Ease(.393f,.489f,h))*side;

        const float width=.165f+.034f*rib+.035f*waist-.036f*top;
        const float depth=.113f+.018f*rib+.032f*waist-.044f*top+.0031f*Breath*rib;
        // The fold below the pectoral changes direction with the trunk.
        const float turn=h+.026f*Twist*x+.018f*d;
        const float hem=.029f*std::sin(4*angle+6*h);
        const float arc=(turn-.389f-.013f*std::cos(5*angle))*67.f;
        const float edge=.0042f/(1+arc*arc);
        const float under=std::sin(83*turn+14*angle+.48f*std::sin(39*turn));
        const float tension=(.19f+.81f*pull)*arm;
        const float fold=crease*(.92f-.42f*pec)+.0044f*tension*under;
        const float lift=(.005f+.028f*pull)*Ease(.08f,.43f,h)*side;
        const float slope=.048f*d*d*Ease(.357f,.549f,h)*(1.f-pull*.58f);
        const float chest=.008f*pec*(1-.56f*sternum)-edge*front;
        return {x*(width+fold-.004f*arm),
                h-slope-(Cut==2?.076f:.060f)*hollow+lift+.12f*hem,
                z*(depth+fold)+.006f*rib+chest-.009f*sternum*hollow};
    }

    float Cutout(float z,float d) const
    {
        const float front=std::max(0.f,z);
        const float depth=Cut==2?.045f:Cut==1?.039f:.034f;
        const float vee=Cut==2?.011f*(1-Ease(.02f,.63f,d)) : 0.f;
        return (depth+vee)*front;
    }

    Vec Binding(float x,float z,float rim) const
    {
        const float turn=.0024f*std::sin(Pi*rim);
        const float d=std::abs(x);
        return {x*(.077f-.018f*rim+turn),
                -.003f+.016f*rim-Cutout(z,d)+.006f*(1-std::max(0.f,z)),
                z*(.076f-.019f*rim+turn)};
    }

    Vec Deltoid(Vec start,Vec end,Vec axis,Vec outward,Vec up,Vec radial,
                float t,float co,float angle,bool trim) const
    {
        // A cubic cap rounds over the shoulder then meets the sleeve
        // parallel to the upper arm, avoiding a horizontal ledge.
        const float outer=.5f+.5f*co;
        const float amount=std::min(.091f,(end-start).Length()*.46f);
        const Vec a=start+outward*(.019f+outer*(.019f+amount*.19f))+
                        up*(.005f-.017f*outer);
        const Vec b=end-axis*std::min(.103f,amount+.036f*outer)+radial*(.013f+.008f*outer);
        const float r=1-t;
        Vec result=start*(r*r*r)+a*(3*r*r*t)+b*(3*r*t*t)+end*(t*t*t);
        const float bend=std::sin(Pi*t);
        const float gathering=.0021f*std::sin(7*angle+4*t)+.0012f*std::sin(2*angle+26*t+Twist);
        const float flex=.002f*Effort*std::sin(4*angle+14*t);
        return result+radial*(bend*(gathering+flex)+(trim?.00115f:0.f));
    }
};
}
