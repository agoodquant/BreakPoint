#pragma once
#include "ClothMotion.h"

namespace Harbour
{
// Body-space cloth sections, in metres. The front and back of a tennis
// shirt have different ease, shoulder slope and neckline depth. Folds
// gather in the slack cloth and flatten across the stretched shoulder.
struct ShirtDrape
{
    float Breath,Twist,Effort;
    int Cut;
    float Width=1.f;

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

        const float shape=1+(Width-1.f)*(.37f+.62f*rib-.42f*top);
        const float width=(.172f+.033f*rib+.031f*waist-.032f*top)*shape;
        const float depth=(.117f+.018f*rib+.029f*waist-.044f*top+.0031f*Breath*rib)*(.6f+.4f*shape);
        // The fold below the pectoral changes direction with the trunk.
        const float turn=h+.026f*Twist*x+.018f*d;
        const float hem=.029f*std::sin(4*angle+6*h);
        const float arc=(turn-.389f-.013f*std::cos(5*angle))*67.f;
        const float edge=.0042f/(1+arc*arc);
        const float under=std::sin(83*turn+14*angle+.48f*std::sin(39*turn));
        const float tension=(.19f+.81f*pull)*arm;
        // Stretch smooths the fabric across a reaching shoulder blade.
        // Under the opposite arm, two slack folds feed into the side seam.
        const float back=std::max(0.f,-z);
        const float blade=back*Ease(.209f,.363f,h)*(1-Ease(.434f,.531f,h))
            *Ease(.113f,.49f,d)*(1-Ease(.69f,.952f,d));
        const float flex=h+.114f*d-.068f*Twist*x-.057f*pull;
        const float underarm=.007f*Ridge((flex-.359f)*44.f)-.0047f*Ridge((flex-.316f)*49.f);
        const float fold=crease*(.92f-.42f*pec)+.0036f*tension*under
            +underarm*Ease(.34f,.75f,d)*(1-.54f*pull)+blade*(.006f+.004f*pull);
        const float lift=(.005f+.028f*pull)*Ease(.08f,.43f,h)*side;
        const float slope=.041f*d*d*Ease(.357f,.549f,h)*(1.f-pull*.58f);
        const float chest=.008f*pec*(1-.56f*sternum)-edge*front;
        return {x*(width+fold-.004f*arm),
                h-slope-(Cut==2?.076f:.060f)*hollow+lift+.12f*hem,
                z*(depth+fold)+.006f*rib+chest-.009f*sternum*hollow+.006f*back*sternum*rib};
    }

    // An inhale lifts the sternum and flares the lower ribs. Keep the
    // tucked hem still and blend towards the clavicle at the top.
    static Vec Inflate(float h,float x,float z,float volume,float brace)
    {
        const float ribs=Ease(.072f,.276f,h)*(1-Ease(.32f,.498f,h));
        const float chest=Ease(.112f,.395f,h)*(1-.68f*Ease(.44f,.535f,h));
        const float front=std::max(0.f,z);
        const float side=.0038f*volume*ribs+.0013f*brace*chest;
        const float depth=volume*(.0025f*ribs+.0049f*chest*front);
        const float lift=chest*(.0039f*volume+.0022f*brace)*(.55f+.45f*front);
        return {x*side,lift,z*depth};
    }

    static float Ridge(float x) {return 1.f/(1.f+x*x);}

    // A fold has a narrow crest, with a broader, asymmetric shaded
    // trough below it. The line moves with the slack from the two hems.
    float Crease(float h,float x,float z,float lag) const
    {
        const float level=h+.062f*x*Twist-.44f*lag+.019f*x*z;
        const float gather=Ease(.12f,.86f,std::abs(x))*(1-Ease(.247f,.396f,h));
        float a=(level-.107f-.044f*z-.031f*x*x)*59.f;
        float b=(level-.031f+.025f*z+.064f*x*Twist)*64.f;
        const float first=.009f*Ridge(a)-.0053f*Ridge(a+1.67f);
        const float second=.006f*Ridge(b)-.0041f*Ridge(b+1.72f);
        return (first+second)*(.38f+.61f*gather)*(1-std::min(.55f,.5f*Twist*x));
    }

    static Vec FreePanel(float h,float x,float z,Vec lag,Vec back,Vec p,const Frame& ring)
    {
        const float loose=1-Ease(.014f,.34f,h);
        const float yoke=std::max(0.f,-z)*Ease(.076f,.226f,h)*(1-Ease(.292f,.453f,h));
        const Vec pull=lag*loose+back*yoke;
        const Vec normal=ring.right*x+ring.front*z;
        const float radial=normal.Dot(pull);
        // Air lifts the leeward panel away from the ribs. At the front
        // the body stops inward motion. Keep the binding over the belt.
        const float inward=std::min(.0043f,.0031f+.003f*loose);
        const float deflect=std::max(-inward,radial*.75f);
        return p+normal*deflect+(pull-normal*radial)*.56f;
    }

    static float Shade(float h,float x,float z,float crease,float sweat,float pull)
    {
        const float back=std::max(0.f,-z);
        const float side=Ease(.81f,.976f,std::abs(x));
        const float neck=Ease(.302f,.516f,h)*(1-Ease(.34f,.81f,std::abs(x)));
        const float armpit=side*Ease(.131f,.335f,h)*(1-Ease(.361f,.485f,h));
        const float spine=back*Ease(.034f,.316f,h)*Ridge(x*3.54f);
        const float wet=std::min(1.f,spine+.75f*armpit+.33f*neck);
        const float shadow=.116f*neck+.255f*armpit*(1.f-.62f*pull);
        return std::clamp(.995f+crease*13.6f-shadow-.29f*wet*sweat,.48f,1.08f);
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
        const float turn=.0013f*std::sin(Pi*rim);
        const float d=std::abs(x);
        const float lip=Ease(.67f,1.f,rim);
        const float rib=.0013f*std::sin(8*x+5*z+1.2f*Twist);
        return {x*(.074f-.014f*rim+turn-.004f*lip),
                -.006f+.010f*rim-.0045f*lip-Cutout(z,d)+.004f*(1-std::max(0.f,z))+rib,
                z*(.075f-.015f*rim+turn-.005f*lip)};
    }

    // Cloth spans the trapezius above the shoulder blade and falls into
    // the hollow of the collarbone. Loaded and free shoulders differ.
    Vec Yoke(float x,float z,float pull,float t) const
    {
        const float arch=t*(1-t)*4;
        const float front=std::max(0.f,z);
        const float side=std::abs(x);
        const float groove=Ridge((side-.533f-.079f*Twist*x)*7.f);
        const float ridge=.011f*side*(1-.49f*pull)+.0043f*(1-front);
        const float hollow=.0073f*groove*front;
        return Vec{x*.002f,ridge-hollow+.0021f*std::sin(19*x+7*t+Twist),
                   z*(.006f-hollow+.003f*pull)}*arch;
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
