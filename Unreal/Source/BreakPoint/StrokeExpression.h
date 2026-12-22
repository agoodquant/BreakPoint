#pragma once
#include "FacialPerformance.h"
#include "StrokeBreath.h"
#include <array>

namespace Harbour
{
struct StrokeExpression
{
    std::array<float,int(FaceAction::Count)> Weights{};
    bool operator==(const StrokeExpression&) const=default;
    float& operator[](FaceAction key) {return Weights[int(key)];}
    float operator[](FaceAction key) const {return Weights[int(key)];}

    static bool Fitted(int id) {return StrokeBreath::Fitted(id);}
    void Blend(const StrokeExpression& next,float t)
    {
        for (int i=0;i<int(FaceAction::Count);++i) Weights[i]+=(next.Weights[i]-Weights[i])*t;
    }

    // The lip leads the jaw. Softer tissue in the cheeks takes longer
    // to settle. Use elapsed time on the same tape as the swing so the
    // return to ready does not switch off the whole face in one tick.
    void Follow(const StrokeExpression& previous,float elapsed)
    {
        if (elapsed<0 || elapsed>=.1f) return;
        using Key=FaceAction;
        const float lip=std::exp(-76.f*elapsed);
        const float jaw=std::exp(-47.f*elapsed);
        const float cheek=std::exp(-34.f*elapsed);
        const auto retain=[&](Key key,float amount)
        {
            auto& value=(*this)[key];
            value=elapsed==0 ? previous[key] : value+(previous[key]-value)*amount;
        };
        for (auto key:{Key::Blow,Key::Stretch,Key::Lift,Key::Seal,Key::Shift,Key::Curl}) retain(key,lip);
        for (auto key:{Key::Open,Key::Clench,Key::Flare,Key::Breath,Key::Swallow}) retain(key,jaw);
        for (auto key:{Key::Frown,Key::Focus,Key::Question,Key::Delight,Key::Dismay,
                      Key::TightenL,Key::TightenR}) retain(key,cheek);
        // Neck tendons follow the current pose. Lid contact and the
        // independent eye movements are sampled after the muscle pass.
    }

    // Interpolate the two solutions of the facial rig. The half blink
    // keeps the sheet over the curvature of the eye. Looking down already
    // brings the upper lid down, so release that shape as a blink takes over.
    void Lids(float blink,float squint,float follow)
    {
        using Key=FaceAction;
        const float shut=std::clamp(blink+(1.f-blink)*squint,0.f,1.f);
        (*this)[Key::HalfBlink]=2.f*std::min(shut,1.f-shut);
        (*this)[Key::CloseEyes]=std::max(0.f,2.f*shut-1.f);
        (*this)[Key::LookUp]=std::clamp(1.42f*follow,0.f,.48f)*(1.f-shut);
        (*this)[Key::LookDown]=std::clamp(-1.11f*follow,0.f,.35f)*(1.f-shut);
    }

    // A raised shoulder compresses the cheek before the stroke and
    // the other side takes the strain on the way through. Use the actual
    // spacing of cheek and deltoid, even on a stretched defensive swing.
    void Cheeks(const Pose& pose,float effort,float bias)
    {
        using Key=FaceAction;
        const auto& head=pose.bone[3];
        const Vec chin=pose.joint[3]+head.front*.071f-head.up*.04f;
        const auto pressure=[&](int arm,float side)
        {
            const Vec cheek=chin+head.right*(side*.058f);
            const float gap=(pose.joint[arm]-cheek).Length();
            const float crowd=1-Ease(.129f,.327f,gap);
            return std::clamp(effort*(.58f+.60f*crowd+bias*side),0.f,.78f);
        };
        (*this)[Key::TightenL]=pressure(10,-1.f);
        (*this)[Key::TightenR]=pressure(13, 1.f);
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
        const auto& response=air.Reaction;
        const float prepare=air.Gather,braced=air.Brace,hit=air.Release;
        const float fatigue=clamp(.63f*p.Effort+.76f*p.Fatigue);
        const float effort=clamp(.21f*p.Run+.66f*fatigue+.126f*after.Rest);
        const float read=clamp(p.ReturnLoad+.34f*p.Alert)*(1-prepare);
        const float cheer=clamp(after.Win*.49f+after.Fist*.58f);
        const float loss=after.Loss;
        const auto& breath=after.Air;
        const float call=breath.Call;
        const float close=breath.Catch;
        const float draw=breath.Draw;
        const float out=breath.Out;
        const float pride=cheer*Ease(.75f,1.23f,after.Time)*(1-Ease(1.61f,2.03f,after.Time));
        const float rue=loss*Ease(.56f,.81f,after.Time)*(1-Ease(1.03f,1.39f,after.Time));
        const float gasp=(effort*(.37f+.37f*(1-inhale))+.369f*after.Exhale)*(1-.73f*breath.Activity)
            +.36f*breath.Push+.397f*draw+.36f*out;
        const float breathe=clamp((vale?.028f:.047f)+.49f*gasp+.09f*read);
        const float focus=clamp(.16f+.218f*read+.36f*prepare+.31f*hit+.088f*effort);
        const float open=breathe*(1-.73f*prepare)*(1-.89f*rue)*(1-close);
        // Vale blows out through pursed lips, Rios lets the jaw fall
        // earlier and keeps the cheeks loaded into the finish. The
        // upper lip leads the jaw on a forceful serve.
        const float edge=hit*(1-.51f*air.Recover);
        const float mouth=clamp(hit+.09f*braced*(vale?.12f:1.f));
        const float high=p.Motion==0 || p.Overhead ? 1.f : 0.f;
        const float flare=vale ? .023f*braced : .164f*braced;
        const float release=(vale?.068f:.211f)*air.Recover;

        // Keep the upper teeth with the skull. The lips begin to part as
        // the grip closes, before the lower jaw drops into the follow.
        (*this)[Key::Open]=clamp(open*(1-mouth)+((vale?.544f:.866f)+.084f*high)*air.Volume*mouth+release+
                                  (vale?.502f:.738f)*call+(vale?.049f:.159f)*draw);
        // Keep Vale's pursed release and Rios's wider mouth. The same
        // player can drive through the ball or roll across it on a
        // shorter breath, with the jaw still resisting a fast return.
        const float rounded=response.Round;
        const float pull=(vale?.081f:.598f)*edge;
        const float purse=(vale?.729f:.081f)*edge;
        (*this)[Key::Blow]=clamp(purse+(vale?.119f:.246f)*rounded+(vale?.271f:.064f)*air.Recover+
                                  .143f*gasp+(vale?.365f:.198f)*out+.083f*breath.Push);
        (*this)[Key::Stretch]=clamp(pull*(1-.51f*rounded)+.083f*response.Strain+
                                     (vale?.184f:.396f)*call+.11f*loss+.078f*draw);
        (*this)[Key::Lift]=clamp((vale?.088f:.476f)*hit*(1-.286f*rounded)+.387f*call+.073f*fatigue+
                                  flare+.082f*high*edge+.094f*response.Strain);
        (*this)[Key::Clench]=clamp(.175f*read+.628f*braced+.186f*edge+.29f*response.Tighten+
                                    (.18f+.18f*breath.Push)*cheer+.307f*rue+.19f*close);
        (*this)[Key::Seal]=clamp((.232f*prepare+.152f*read+.49f*rue+.392f*close)*(1-hit)*(1-2*open));
        (*this)[Key::Flare]=clamp(.07f+.17f*inhale+.152f*effort+.21f*prepare+.398f*edge+.28f*call+flare+.316f*draw);
        (*this)[Key::Frown]=clamp((vale?.92f:1.094f)*focus+.127f*braced+.087f*loss-.18f*cheer+
                                   .159f*response.Tighten+.092f*response.Strain);
        (*this)[Key::Focus]=clamp(.61f*focus+.201f*hit+.266f*cheer+.113f*rue);
        (*this)[Key::Question]=clamp(.33f*loss+.126f*cheer+.065f*air.Recover+.153f*draw);
        (*this)[Key::Delight]=clamp((vale?.728f:.78f)*cheer*(1-.41f*call)+.137f*pride-.213f*close*cheer);
        (*this)[Key::Dismay]=clamp(.59f*loss+.129f*rue);
        (*this)[Key::Breath]=clamp(.28f*gasp+.392f*hit+.26f*air.Recover+.18f*call+.372f*out+.193f*draw);
        (*this)[Key::Swallow]=clamp((.23f+.44f*fatigue+.33f*loss)*close);
        // The sternomastoid opposite the turn stands out as the head
        // stays with the ball and the two shoulders pass underneath.
        const float brace=clamp(.083f*read+.28f*prepare+.27f*hit+.083f*effort+.113f*cheer+.282f*breath.Push+.132f*draw);
        const float support=brace+.158f*response.Shoulder;
        (*this)[Key::BraceL]=clamp(support+.47f*std::max(0.f,twist)+.082f*response.Shift);
        (*this)[Key::BraceR]=clamp(support+.47f*std::max(0.f,-twist)-.082f*response.Shift);
        // A cross-body drive pulls more at one corner than an open
        // finish. Follow the actual shoulder turn without random noise.
        (*this)[Key::Shift]=(vale?-.21f:.24f)*(.74f*edge+.66f*loss+.14f*read-.51f*air.Recover+.34f*call-.24f*close)
                           -.083f*twist*edge+.182f*response.Shift;
        (*this)[Key::Curl]=(vale?.081f:.259f)*hit+.197f*cheer+.166f*loss;

        // Pressure builds from below the eyes, peaks after the jaw
        // releases and persists briefly as the mouth begins to close.
        // The same breath envelope keeps drop shots and blocks quiet.
        const float pressure=.051f*read+.126f*prepare+.229f*braced+
            (vale?.514f:.631f)*hit+.221f*air.Recover+.61f*call+.317f*rue+.194f*close+.24f*out;
        Cheeks(pose,pressure+.16f*response.Strain+.119f*response.Tighten,
               (vale?-.092f:.075f)+.146f*response.Shift);
    }
};
}
