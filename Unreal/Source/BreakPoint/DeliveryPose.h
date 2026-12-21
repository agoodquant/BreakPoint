#pragma once
#include "Locomotion.h"
#include "ServePath.h"
#include "ServeAction.h"

namespace Harbour
{
// One service cycle in the hitting player's coordinates. Knee extension and
// landing use seconds from contact, independently of the length of the toss.
// The rear foot slides in on a pinpoint delivery and stays back on a platform.
struct DeliveryPose
{
    float LeftYaw{},RightYaw{},LeftPitch{},RightPitch{},Strength{},ShoulderLift{};

    void Apply(const Player& p,float t,float seconds,Vec (&j)[18],float& hips,float& chest)
    {
        const int style=p.Delivery;
        const float turn=Ease(-1,-.55f,t);
        const float drive=Ease(-.44f,.08f,t);
        const float recover=1-Ease(.27f,1,t);
        const float load=Ease(-.86f,-.425f,t)*(1-Ease(-.258f,-.043f,seconds));
        const float tuck=Ease(-.58f,-.238f,t)*(1-Ease(-.192f,.036f,seconds));
        const float spring=Ease(-.231f,-.005f,seconds);
        const float fall=Ease(.008f,.224f,seconds);
        const float cushion=Ease(.092f,.207f,seconds)*(1-Ease(.216f,.345f,seconds));
        const float follow=Ease(.014f,.172f,seconds)*(1-Ease(.259f,.515f,seconds));
        const float open=style==0 ? .89f : style==1 ? 1.f : .96f;
        const float pinpoint=style==0 ? .87f : style==1 ? 0.f : .53f;
        // Start side-on with the front foot already at the mark. Rock
        // toward the rear leg as the hands part. The longer platform
        // action starts more closed than the compact pinpoint action.
        const float setUp=1-turn;
        const float rock=4*turn*setUp;
        const float shuffle=p.Run*(1-Ease(-.985f,-.752f,t));
        Strength=(1-.93f*shuffle)*(1-Ease(.443f,.53f,seconds));
        // The length of the toss can vary. Unwind against the impact
        // clock so a long toss doesn't open the chest during the drop.
        // The hips get moving as the legs straighten, then the hitting
        // shoulder comes up and over the tossing shoulder into court.
        const float uncoil=Ease(-.331f,.024f,seconds);
        const float throughBall=Ease(-.281f,.066f,seconds);
        const float roll=Ease(-.244f,.024f,seconds);
        const float exit=Ease(.005f,.149f,seconds);
        const float belt=1.09f*open,coil=1.74f*open;
        hips=(.59f*open*setUp+belt*turn-(belt+.326f)*uncoil-.221f*exit)*recover;
        chest=((.93f-.27f*shuffle)*open*setUp+coil*turn-(coil+.738f)*throughBall-.163f*exit)*recover;
        ShoulderLift=(-.052f*setUp-.492f*turn*open+(.492f*open+.438f)*roll-.073f*exit)*recover;
        float y=.868f-.172f*load+.254f*spring*(1-fall)-.096f*cushion;
        float x=-.05f*drive*recover-.054f*follow;
        float z=.112f*drive*recover+.129f*follow;
        // Forward momentum carries the pelvis past the paint. The front
        // foot receives the body, then pushes it back into the next split.
        const float flight=Ease(-.048f,.21f,seconds)*(1-Ease(.234f,.516f,seconds));
        const float drift=style==0 ? .376f : style==1 ? .337f : .357f;
        z+=drift*flight;
        x-=.038f*flight;
        const float quiet=setUp*(1-p.Routine.Load())*(1-shuffle);
        const float breath=std::sin(3.07f*p.Steps.Tempo);
        y+=.008f*quiet*breath;
        x+=.015f*quiet*std::sin(1.884f*p.Steps.Tempo);
        x+=-.031f*setUp+.077f*rock;
        y+=.015f*setUp+.019f*rock;
        z+=.023f*setUp-.065f*rock;
        y-=.071f*p.Routine.Load();
        const ServeAction shot(p);
        const float set=Ease(-.54f,-.071f,seconds)*(1-Ease(.049f,.298f,seconds));
        const float lift=shot.Kick*set,carve=shot.Slice*set;
        chest+=.248f*lift-.077f*carve;
        hips+=.125f*lift-.033f*carve;
        ShoulderLift+=.082f*lift-.014f*carve;
        const Vec adjustment{.122f*lift-.034f*carve,0,.086f*lift+.033f*carve};
        x+=adjustment.x;
        z+=adjustment.z;
        Vec shift=(Vec{x,y,z}-j[0])*Strength;
        for (int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+shift;
        // Carry the chest into court on landing and let the back leg
        // counterbalance it. A forward tilt only in the shoulder frame
        // leaves the neck stacked vertically over the pelvis.
        const float lean=.413f*follow+.232f*flight+.063f*setUp+.159f*p.Routine.Load();
        const Vec rise{0,.29f*(std::cos(lean)-1),.29f*std::sin(lean)};
        for (int k:{1,10,12,13,15,16}) j[k]=j[k]+rise;
        for (int k:{2,3}) j[k]=j[k]+rise*2.f;
        j[17].y+=lean;
        // Roll through the ball of the leading foot before leaving the
        // ground. Toe clearance follows the pitch of the outsole.
        float launch=Ease(-.146f,-.006f,seconds);
        float touch=Ease(.014f,.156f,seconds);
        float through=Ease(-.074f,.148f,seconds);
        float push=Ease(-.191f,-.019f,seconds)*(1-Ease(.016f,.143f,seconds));
        float heel=Ease(.101f,.152f,seconds)*(1-Ease(.157f,.193f,seconds));
        float chase=Ease(.283f,.487f,seconds);
        float step=4*chase*(1-chase);
        LeftPitch=.541f*push-.119f*heel+.218f*step;
        LeftYaw=.546f-.58f*through-.19f*chase;
        Vec lead{-.213f+.072f*through-.107f*chase,
                 .085f+std::max(.167f*launch*(1-touch),.186f*LeftPitch)+.064f*step,
                 .083f+(.385f+drift)*through-(.34f+drift)*chase};
        lead.y+=.083f*heel*.119f;
        // An asymmetric scissor action counters the trunk moving over the
        // front leg. The back shoe comes through after the lead knee loads.
        float kick=Ease(-.066f,.151f,seconds)*(1-Ease(.183f,.349f,seconds));
        float catchUp=Ease(.159f,.346f,seconds);
        float reset=Ease(.351f,.52f,seconds);
        float gather=pinpoint*tuck;
        // Let the toe trail the shin once the leg clears the court.
        // The knee still needs a little bend when the heel is highest.
        const float trailing=Ease(.049f,.168f,seconds)*(1-Ease(.219f,.348f,seconds));
        RightPitch=.51f*push+.983f*kick+.212f*gather+.332f*trailing;
        RightYaw=(1.262f-.563f*gather)*(1-launch)-.125f*launch+.35f*catchUp;
        Vec trail{.208f-.198f*gather+.043f*catchUp+.067f*kick,
                  .085f+.184f*launch*(1-catchUp)+.322f*kick+.043f*gather,
                  -.225f+.272f*gather+.221f*flight-.093f*kick+.488f*catchUp-.351f*reset};
        // The hips move under a different toss on a spin serve.
        // Carry the airborne heel with them to keep the knee bent.
        trail=trail+adjustment*(.82f*trailing);
        trail.y=std::max(trail.y,.085f+.189f*RightPitch);
        trail.y+=.043f*4*reset*(1-reset);

        auto settle=[&](int foot,int side,Vec target)
        {
            // Limit length at maximum extension without sliding the plant.
            const Vec hip=j[0]+Frame::Torso(hips).right*(side*.095f);
            const Vec d=target-hip;
            float reach=std::sqrt(std::max(.021f,.873f*.873f-d.x*d.x-d.z*d.z));
            target.y=std::max(target.y,hip.y-reach);
            const float release=1-Ease(.368f,.53f,seconds);
            j[foot]=Mix(j[foot],target,std::min(Strength,release));
        };
        settle(6,-1,lead);
        settle(9,1,trail);
    }

    // Rotate the belt about the line through both hip sockets. On the
    // landing the pelvis shares the forward hinge with the lower spine.
    // Keep both leg roots, the reach and the planted foot unchanged.
    static void Hinge(Frame& belt,const Vec (&j)[18],float seconds)
    {
        const float land=Ease(0.f,.119f,seconds)*(1-Ease(.272f,.49f,seconds));
        if (land<=0) return;
        const Vec back=j[1]-j[0];
        const float bend=std::atan2(back.Dot(belt.front),std::max(.137f,back.y));
        const float pitch=.68f*land*std::clamp(bend,0.f,.836f);
        belt.up=belt.up*std::cos(pitch)+belt.front*std::sin(pitch);
        belt.front=belt.right.Cross(belt.up);
    }

    Frame Shoe(int side,const Frame& prior) const
    {
        if (Strength<=0) return prior;
        const float yaw=side<0 ? LeftYaw : RightYaw;
        const float pitch=side<0 ? LeftPitch : RightPitch;
        const float base=std::atan2(prior.front.x,prior.front.z);
        return Frame::Torso(base+(yaw-base)*Strength,pitch*Strength);
    }
};
}
