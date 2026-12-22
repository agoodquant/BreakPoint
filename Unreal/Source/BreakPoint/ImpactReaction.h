#pragma once
#include "GripPose.h"

namespace Harbour
{
// The swing can be fully prepared on either a drop or a put-away.
// Use the recorded launch to distinguish how the player finishes.
// All envelopes start after contact. A seek to contact cannot give
// the player advance knowledge of how the ball left the strings.
struct ImpactReaction
{
    float Forearm{},Turn{},Shoulder{};
    float Breath=1.f,Tighten{},Round{},Shift{},Strain{};

    explicit ImpactReaction(const Player& p,const StrokeTension& stroke)
    {
        const float t=stroke.Time;
        const auto& hit=p.Impact;
        if (t<=0 || t>=.5f || hit.Speed<=0 || p.Motion<0 || p.Feeding) return;
        const bool high=p.Motion==0 || p.Overhead;
        const float drive=high ? Ease(28.f,54.f,hit.Speed) : Ease(17.f,41.f,hit.Speed);
        const float spin=Ease(3.4f,13.6f,hit.SurfaceSpeed);
        const float pressure=Ease(.39f,1.f,hit.Push.Length());
        const float across=std::clamp(3.8f*hit.Push.x,-1.f,1.f);
        const float wide=high ? 0.f : Ease(.81f,1.267f,p.HitWidth);
        const float inside=high ? 0.f : 1-Ease(.31f,.726f,p.HitWidth);
        const float low=high ? 0.f : 1-Ease(.45f,1.096f,p.HitHeight);
        const float stretch=std::max({wide,.76f*inside,.63f*low});
        const float blocked=1-Ease(.19f,.96f,p.FollowPace);
        const float check=std::max(blocked,pressure*(1.f-stroke.Effort));
        const float stop=std::min(1.f,.62f*pressure+.48f*drive+.38f*check);
        const float sweep=spin*stroke.Effort;
        // The hand absorbs an incoming ball even on a checked reply.
        // The forearm then rolls with the spin and the upper arm brakes.
        Forearm=stop*Ease(.004f,.038f,t)*(1-Ease(.071f,.196f,t));
        Turn=sweep*Ease(.009f,.062f,t)*(1-Ease(.097f,.229f,t));
        Shoulder=(.74f*stop+.26f*sweep)*Ease(.023f,.108f,t)*(1-Ease(.15f,.33f,t));

        // A long drive releases air through a more open jaw. A heavy
        // brush shapes the lips and holds the cheek on the turning side.
        // Keep both efforts separate when a slow, spinning ball is caught
        // on the run. The same volume is used by the ribs and the face.
        const float out=Ease(.004f,.072f,t)*(1-Ease(.301f,.483f,t));
        const float reach=std::max(stretch,.59f*check);
        const float finish=.526f+.41f*drive+.101f*pressure+.132f*reach-.143f*spin;
        Breath=1+out*(std::clamp(finish,.48f,1.083f)-1);
        const float effort=out*(1-Ease(.143f,.279f,t));
        Round=sweep*effort;
        Tighten=(.59f*check+.41f*pressure*(1-drive))*effort;
        Strain=(.61f*stop+.39f*reach)*effort;
        Shift=across*Strain;
    }
};
}
