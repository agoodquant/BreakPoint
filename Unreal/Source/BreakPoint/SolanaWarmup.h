#pragma once
#include "Apparel.h"
#include "PlayerFocus.h"

namespace Harbour
{
// Close-ups use the same fitted body and grip as the first live ball.
// Cue is time from the cut to this athlete, including the crane lead-in.
// Evaluate from the presentation clock so a skipped intro cannot change
// the serve routine, the returner's position or the opening draw.
struct SolanaWarmup
{
    bool Active{},Server{};
    float Cue{},Lift{},Set{},Rock{};

    SolanaWarmup()=default;
    SolanaWarmup(bool serving,float cue):Active(true),Server(serving),Cue(cue)
    {
        // Lift the ball, check the felt, then raise the eyes to the box.
        // The receiver turns the handle and settles onto the forefeet.
        if (Server)
        {
            Lift=Ease(-.48f,.22f,Cue)*(1-Ease(.39f,1.27f,Cue));
            Set=Ease(.31f,.94f,Cue)*(1-Ease(1.06f,2.31f,Cue));
            Rock=.042f*Lift-.036f*Set;
        }
        else
        {
            Lift=Ease(-.28f,.36f,Cue)*(1-Ease(.49f,1.09f,Cue));
            Set=Ease(.42f,.96f,Cue)*(1-Ease(1.06f,1.51f,Cue));
            Rock=-.063f*Lift+.071f*Set;
        }
    }

    // The visible ball and palm share one offset in grip space.
    Vec Palm() const { return Vec{-.086f,.171f,-.041f}*Lift+Vec{-.018f,.011f,.022f}*Set; }

    void Prepare(Pose& pose,const Player& p) const
    {
        Settle(pose,p,Cue+(Server?3.45f:4.22f),0);
        auto& j=pose.joint;
        auto& b=pose.bone;
        const float yaw=Server ? .092f*Lift-.096f*Set : .095f*Lift-.062f*Set;
        const Vec drift{Rock,-.038f*Set,.029f*Set};
        const Vec waist=j[0];
        const Frame hips=Frame::Torso(.37f*yaw);
        const Frame chest=Frame::Torso(yaw,Server ? .071f*Lift : .092f*Set);
        auto rotate=[](Frame prior,Frame turn)
        {
            return Frame{turn.Apply(prior.right),turn.Apply(prior.up),turn.Apply(prior.front)};
        };
        for (int k:{0,4,7}) j[k]=waist+drift+hips.Apply(j[k]-waist);
        for (int k:{1,2,3,10,13}) j[k]=waist+drift+chest.Apply(j[k]-waist);
        b[0]=rotate(b[0],hips);
        for (int k:{1,2}) b[k]=rotate(b[k],chest);
        pose.Limb(4,.44f,Server ? b[6].front : Vec{-.32f,-.1f,1});
        pose.Limb(7,.44f,Server ? b[9].front : Vec{.32f,-.1f,1});

        const Frame wrist=Server ? Frame::Torso(.22f*Lift,.21f*Lift-.13f*Set)
                                 : Frame::Torso(.36f*Lift+.21f*Set,-.30f*Lift+.082f*Set);
        const Vec grip=j[15];
        const Vec move=Server ? Vec{.061f,.019f,.018f}*Lift+Vec{-.014f,-.028f,.026f}*Set :
            drift+Vec{.014f,.065f,-.044f}*Lift+Vec{-.019f,.017f,.024f}*Set;
        j[15]=j[16]=grip+move;
        b[15]=b[16]=rotate(b[16],wrist);
        if (!Server)
        {
            // The receiving hand rolls the bevel through the palm. The
            // other hand follows the throat without changing its reach.
            const float roll=(.392f+.205f*Lift-.064f*Set)*Ease(-.69f,.14f,Cue)*(1-Ease(1.23f,1.74f,Cue));
            b[15]=b[16]=rotate(Frame::Torso(roll),b[16]);
        }
        // The guide hand stays at the throat throughout the turn.
        j[12]=Server ? j[12]+Palm() : j[15]+wrist.Apply(j[12]-grip);
        pose.Limb(13,.325f,b[1].Apply({.82f,-1,-.6f}),&p.Arms[1]);
        pose.Limb(10,.32f,b[1].Apply({-.82f,-1,-.6f}),&p.Arms[0]);
        if (!Server) b[12]=b[11];
    }

    void Look(PlayerFocus& face,Pose& pose) const
    {
        const float blink=Cue-(Server ? .361f : .184f);
        face.Blink=Ease(0,.063f,blink)*(1-Ease(.078f,.197f,blink));
        face.Breath=.38f+.35f*Lift-.24f*Set;
        face.Squint=.132f+.11f*Set;
        face.Roll=Server ? .048f*Lift-.017f*Set : Rock*.55f;
        if (Server)
        {
            // A saccade to the diagonally opposite box precedes the chin.
            const float glance=Ease(-.523f,-.352f,Cue)*(1-Ease(.409f,.536f,Cue));
            const float nod=Ease(-.38f,.184f,Cue)*(1-Ease(.464f,.948f,Cue));
            face.Yaw=.053f-.216f*nod-.098f*Set;
            face.Pitch=.056f+.519f*nod;
            face.EyesX=std::clamp(-.152f-.117f*glance-face.Yaw,-.285f,.2f);
            face.EyesY=std::clamp(.049f+.792f*glance-face.Pitch,-.272f,.31f);
            face.Vergence=.044f+2.12f*glance;
        }
        else
        {
            face.Yaw=-.099f-.036f*Lift;
            face.Pitch=.039f+.068f*Lift-.026f*Set;
            face.EyesX=-.141f-face.Yaw+.017f*Lift;
            face.EyesY=.024f-face.Pitch;
            face.Vergence=.043f;
        }
        face.Actions.Opening(Server,Cue,Lift,Set);
        face.LidFollow=std::clamp(-face.EyesY,-.28f,.17f);
        face.Actions.Lids(face.Blink,face.Squint,face.LidFollow);
        pose.bone[3]=face.Orientation();
    }
};
}
