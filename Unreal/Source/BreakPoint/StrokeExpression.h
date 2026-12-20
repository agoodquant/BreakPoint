#pragma once
#include "FacialPerformance.h"
#include "GripPose.h"
#include <array>

namespace Harbour
{
// Inhalation during the unit turn, a short brace and then a release of air.
// The rib cage, throat and face sample the same intervals on the shot tape.
// A swing can run in reverse in the viewer, so none of this is a timer.
struct StrokeBreath
{
    float Gather{},Brace{},Release{},Recover{};
    explicit StrokeBreath(const Player& p)
    {
        const StrokeTension stroke(p);
        const float t=stroke.Time;
        const float force=stroke.Effort;
        const bool quick=p.Volley && !p.Overhead;
        const float start=p.Motion==0 ? -.81f : quick ? -.24f : -.439f;
        Gather=force*Ease(start,start*.38f,t)*(1-Ease(-.105f,.051f,t));
        Brace=force*Ease(-.273f,-.091f,t)*(1-Ease(-.061f,.049f,t));
        Release=force*Ease(-.078f,.045f,t)*(1-Ease(quick?.082f:.128f,quick?.247f:.326f,t));
        Recover=force*Ease(.106f,.218f,t)*(1-Ease(.237f,quick?.346f:.481f,t));
    }
    float Expansion() const {return .64f*Gather+.21f*Brace-.78f*Release-.25f*Recover;}
};

struct StrokeExpression
{
    std::array<float,int(FaceAction::Count)> Weights{};
    float& operator[](FaceAction key) {return Weights[int(key)];}
    float operator[](FaceAction key) const {return Weights[int(key)];}

    static bool Fitted(int id) {return id==0 || id==7;}
    void Blend(const StrokeExpression& next,float t)
    {
        for (int i=0;i<int(FaceAction::Count);++i) Weights[i]+=(next.Weights[i]-Weights[i])*t;
    }

    // The server finishes a small pursed breath and lifts his gaze. The
    // receiver draws air through the nose, then sets the jaw for the toss.
    void Opening(bool server,float cue,float lift,float set)
    {
        Weights.fill(0.f);
        const float blow=Ease(.09f,.392f,cue)*(1-Ease(.628f,.942f,cue));
        (*this)[FaceAction::Open]=server ? .032f+.156f*blow : .16f+.109f*lift-.119f*set;
        (*this)[FaceAction::Blow]=server ? .28f*blow : .048f*lift;
        (*this)[FaceAction::Breath]=.26f*blow;
        (*this)[FaceAction::Flare]=.085f+.339f*lift+.15f*set;
        (*this)[FaceAction::Frown]=.14f+(server?.26f:.365f)*set;
        (*this)[FaceAction::Focus]=.14f+.19f*set;
        (*this)[FaceAction::Seal]=.214f*set;
        (*this)[FaceAction::Clench]=(server?.201f:.39f)*set;
        (*this)[FaceAction::Question]=.09f*lift;
        (*this)[FaceAction::Shift]=(server?-.09f:.12f)*set;
    }

    void Sample(const Player& p,const Pose& pose,const RecoveryPose& after,float time,
                bool portrait,float composure)
    {
        using Key=FaceAction;
        if (!Fitted(p.Identity)) return;
        const bool vale=p.Identity==0;
        const auto clamp=[](float x){return std::clamp(x,0.f,1.f);};
        const float cycle=time*2.54f+.37f*p.Identity;
        const float inhale=.5f+.5f*std::sin(cycle);
        const auto& chest=pose.bone[1];
        const float twist=pose.bone[3].front.Dot(chest.right);
        Weights.fill(0.f);
        if (portrait)
        {
            (*this)[Key::Delight]=.48f*composure;
            (*this)[Key::Question]=.174f*composure;
            (*this)[Key::Focus]=.14f;
            (*this)[Key::Flare]=.081f*inhale;
            (*this)[Key::Shift]=vale?-.053f:.045f;
            return;
        }

        const StrokeBreath air(p);
        const float prepare=air.Gather,braced=air.Brace,hit=air.Release;
        const float fatigue=clamp(.63f*p.Effort+.76f*p.Fatigue);
        const float effort=clamp(.21f*p.Run+.66f*fatigue+.126f*after.Rest);
        const float read=clamp(p.ReturnLoad+.34f*p.Alert)*(1-prepare);
        const float cheer=clamp(after.Win*.49f+after.Fist*.58f);
        const float loss=after.Loss;
        const float call=cheer*Ease(.62f,.843f,after.Time)*(1-Ease(1.03f,1.355f,after.Time));
        const float rue=loss*Ease(.56f,.81f,after.Time)*(1-Ease(1.03f,1.39f,after.Time));
        const float gasp=effort*(.37f+.37f*(1-inhale))+.369f*after.Exhale;
        const float breathe=clamp((vale?.028f:.047f)+.49f*gasp+.09f*read);
        const float focus=clamp(.16f+.218f*read+.36f*prepare+.31f*hit+.088f*effort);
        const float open=breathe*(1-.73f*prepare)*(1-.879f*rue);

        // Keep the upper teeth with the skull. The lips begin to part as
        // the grip closes, before the lower jaw drops into the follow.
        (*this)[Key::Open]=clamp(open*(1-hit)+(vale?.569f:.847f)*hit+.113f*air.Recover+
                                    (vale?.39f:.64f)*call);
        (*this)[Key::Blow]=clamp((vale?.527f:.15f)*hit+.091f*air.Recover+.137f*gasp);
        (*this)[Key::Stretch]=clamp((vale?.123f:.431f)*hit+.16f*call+.09f*loss);
        (*this)[Key::Lift]=clamp((vale?.127f:.374f)*hit+.316f*call+.068f*fatigue);
        (*this)[Key::Clench]=clamp(.175f*read+.628f*braced+.192f*hit+.334f*cheer+.307f*rue);
        (*this)[Key::Seal]=clamp((.232f*prepare+.152f*read+.32f*rue)*(1-hit)*(1-2*open));
        (*this)[Key::Flare]=clamp(.07f+.17f*inhale+.152f*effort+.21f*prepare+.39f*hit+.28f*call);
        (*this)[Key::Frown]=clamp((vale?.92f:1.094f)*focus+.127f*braced+.087f*loss-.18f*cheer);
        (*this)[Key::Focus]=clamp(.66f*focus+.245f*hit+.184f*cheer);
        (*this)[Key::Question]=clamp(.33f*loss+.126f*cheer+.065f*air.Recover);
        (*this)[Key::Delight]=clamp((vale?.53f:.654f)*cheer*(1-.43f*call));
        (*this)[Key::Dismay]=.56f*loss;
        (*this)[Key::Breath]=clamp(.28f*gasp+.392f*hit+.26f*air.Recover+.18f*call);
        (*this)[Key::Swallow]=after.Rest*Ease(1.149f,1.312f,after.Time)*(1-Ease(1.32f,1.587f,after.Time))*
            (.147f+.316f*fatigue+.338f*loss);
        // The sternomastoid opposite the turn stands out as the head
        // stays with the ball and the two shoulders pass underneath.
        const float brace=clamp(.083f*read+.28f*prepare+.27f*hit+.083f*effort+.167f*cheer);
        (*this)[Key::BraceL]=clamp(brace+.47f*std::max(0.f,twist));
        (*this)[Key::BraceR]=clamp(brace+.47f*std::max(0.f,-twist));
        (*this)[Key::Shift]=(vale?-.16f:.18f)*(.74f*hit+.54f*loss+.14f*read);
        (*this)[Key::Curl]=(vale?.127f:.201f)*hit+.119f*cheer+.093f*loss;
    }
};
}
