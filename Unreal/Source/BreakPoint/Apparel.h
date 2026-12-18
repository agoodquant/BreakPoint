#pragma once
#include "ClubAssets.h"

namespace Harbour
{
// The waistband and the portion of the upper leg covered by it need the
// same pelvis blend, otherwise splayed knees can expose the end of a thigh.
inline float HipBlend(float height) { return Ease(-.237f,-.114f,height); }

inline void FitUpperLegs(Section& skin)
{
    for (auto& v:skin.vertices)
    {
        if ((v.primary!=4 && v.primary!=7) || v.point.y<=-.245f) continue;
        v.secondary=0;
        v.mix=HipBlend(v.point.y);
        float taper=1.f-.13f*v.mix;
        v.point.x*=taper;
        v.point.z*=taper;
    }
}

// Cloth coordinates stay in bind space so folds and knitted details follow
// the same bone weights as the player. All measurements here are metres.
inline bool IsFabric(int part) {return part==4 || part==6 || part==11 || part==12;}

inline void Tailor(Section& section)
{
    for (auto& v:section.vertices)
    {
        float x=v.point.x,y=v.point.y,z=v.point.z;
        float side=x<0 ? -1.f : 1.f;
        float a=std::abs(x);
        // The top of each leg panel must stay tucked inside the waistband
        // even at full split step. Let the lower cuff track the thigh.
        if ((v.primary==4 || v.primary==7) && y>-.28f && y<-.09f)
        {
            v.secondary=0;
            v.mix=HipBlend(y);
            float tuck=Ease(-.194f,-.105f,y);
            v.point.x*=1.f-.18f*tuck;
            v.point.z*=1.f-.24f*tuck;
            continue;
        }
        bool shorts=y<0;
        if (y<-.32f || y>.56f || v.primary>=10 || a>.219f) continue;
        float hem=Ease(-.256f,-.19f,y)*(1-Ease(.42f,.55f,y));
        float mask=hem*(1-Ease(.178f,.22f,a))*Ease(.025f,.078f,std::abs(z));
        float seam=shorts? .25f : .02f;
        float slope=.53f*side*(shorts?-1.f:1.f);
        float w=(y+seam+slope*a*side+.016f*std::sin(17*x+5*y))*72;
        float q=109*y-19*x+.85f*std::sin(27*x);
        float weight=mask*(.15f+.48f*std::exp(-11.f*std::abs(y+seam-.10f)));
        float displacement=weight*(.0042f*std::sin(w)+.0023f*std::sin(q));
        v.point=v.point+v.normal*displacement;
        // Perturb normals using the two crease gradients, retaining smooth
        // rotation across the shoulder and hip joints.
        Vec delta{.26f*slope*std::cos(w)-.043f*std::cos(q),
                  .30f*std::cos(w)+.25f*std::cos(q),0};
        v.normal=(v.normal-(delta-v.normal*v.normal.Dot(delta))*weight).Unit();
    }
}

// An athlete in the lineup is not serving. Keep both arms relaxed and
// the racket clear of the portrait, independently of the match stance.
inline void Lineup(Pose& pose,const Player& p,float clock)
{
    const auto& chest=pose.bone[1];
    const float settle=std::sin(1.14f*clock+.54f*p.Identity);
    pose.joint[3].y-=.012f;
    pose.joint[3].z+=.006f;
    pose.joint[12]=pose.joint[10]+chest.Apply({-.052f,-.581f,.135f});
    pose.joint[15]=pose.joint[13]+chest.Apply({.138f,-.428f,.26f+.033f*settle});
    pose.joint[16]=pose.joint[15];
    pose.bone[15]=pose.bone[16]=Frame::Along({.819f,.521f+.047f*settle,.292f});
    pose.Limb(13,.325f,chest.Apply({.78f,-.92f,-.59f}));
    pose.Limb(10,.32f,chest.Apply({-.52f,-1.f,-.51f}));
    pose.bone[12]=pose.bone[11];
}

inline void Settle(Pose& pose,const Player& p,float clock,float look)
{
    // Slow breathing while waiting. Maintain the planted feet, the left
    // palm's ball position and both hands on the ready racket.
    float weight=(1-Ease(.05f,.42f,p.Run))*(p.Motion<0?1.f:0.f);
    if (weight==0) return;
    float breath=std::sin(3.05f*clock), shift=std::sin(1.78f*clock);
    float lift=(p.ServingStance?.007f:.012f)*breath;
    Vec drift{shift*.017f*weight,lift*weight,.008f*breath*weight};
    for (int j : {0,1,2,3,4,7,10,13}) pose.joint[j]=pose.joint[j]+drift;
    // Compress the neck as the shoulders rise, keeping the head and its
    // accessories rigid relative to one another.
    float tuck=weight*(.034f+.004f*breath);
    pose.joint[3].y-=tuck;
    pose.bone[2].up.y-=tuck/.19f;
    pose.Limb(4,.44f,p.ServingStance ? pose.bone[6].front : Vec{-.32f,-.1f,1});
    pose.Limb(7,.44f,p.ServingStance ? pose.bone[9].front : Vec{.32f,-.1f,1});
    pose.bone[3]=Frame::Torso(look*weight+.036f*shift,.042f*breath*weight);
    Vec hand=drift+Vec{.012f*breath,.013f*shift,.014f*shift}*weight;
    pose.joint[15]=pose.joint[15]+hand;
    pose.joint[16]=pose.joint[15];
    if (!p.ServingStance) pose.joint[12]=pose.joint[12]+hand;
    else
    {
        const Vec axis=pose.bone[16].up;
        pose.joint[15]=pose.joint[15]-hand*.81f;
        pose.joint[16]=pose.joint[15];
        pose.bone[15]=pose.bone[16]=SwingArc::GripFrame((axis-hand*.54f).Unit(),{},p);
    }
    pose.Limb(13,.325f,pose.bone[1].Apply({.82f,-1,-.6f}),&p.Arms[1]);
    pose.Limb(10,.32f,pose.bone[1].Apply({-.82f,-1,-.6f}),&p.Arms[0]);
    if (!p.ServingStance) pose.bone[12]=pose.bone[11];
}
}
