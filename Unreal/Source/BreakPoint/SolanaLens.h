#pragma once
#include "BaselineLens.h"

namespace Harbour
{
// A fixed long lens in the upper tier, measured in metres from the net.
// At 16:9 the doubles baselines span 62.6% and 34.2% of the picture.
// A pan head preserves the relationship between the alleys as play moves.
class SolanaLens
{
    CameraSpring<Vec> Head;
public:
    static constexpr float NearPlane=21.23f;
    static constexpr float SeatsZ=-17.76f;

    // A taller display opens up the grandstand above the camera's
    // 16:9 picture. Leave the lower edge on the same sight line so
    // the heads at the rail and the near baseline retain their spacing.
    static float Rise(int width,int height)
    {
        if (width<=0 || height<=0) return 0.f;
        return std::max(0.f,1.f-9.f*width/(16.f*height));
    }

    // Keep a core of yellow felt after FXAA when the scene drops a
    // resolution step. This is a minimum angular radius in radians.
    // The lowest step adds about half a pixel across at 1280 x 720.
    static float BallAngle(float sceneScale)
    {
        return .000996f*(1.f+.54f*(1.f-sceneScale));
    }

    // A winner can bounce right back to the boards behind the player.
    // Keep its visible sphere on the same sight line through the stand's
    // near plane. Only the mesh moves. Physics, line calls and the contact
    // print still use the ball's true court coordinates.
    static float RunoutScale(float depth)
    {
        return std::max(1.f,(NearPlane+.11f)/std::max(depth,1.f));
    }

    BaselineLens Update(const Player& player,Vec ball,float dt,bool cut)
    {
        constexpr Vec eye{0,9.784f,-37.923f};
        // Leave the camera parked through ordinary exchanges. Frame
        // the side of a chase, without whipping after every passing ball.
        const float lead=cut ? 0.f : std::clamp(player.VelocityX*.115f,-.74f,.74f);
        const float reach=player.X+lead;
        const float angle=Ease(2.84f,6.85f,std::abs(reach));
        const float pan=std::clamp(reach,-6.65f,6.65f)*angle*.14f;
        const float deep=Ease(13.05f,14.88f,-player.Z);
        const float lob=Ease(4.12f,6.94f,ball.y);
        // Pan, tilt and the small amount of extra headroom on high lobs
        // share one timebase. Cuts and seeks have no carried velocity.
        const float tilt=14.789f+.258f*deep-1.62f*lob;
        Head.Update({pan,tilt,35.153f+lob*(1.94f+1.48f*deep)},8.55f,dt,cut);
        const auto h=Head.Position;
        const float span=std::hypot(h.x,-eye.z);
        return {eye,{h.x,eye.y-span*std::tan(h.y*Pi/180.f),0},h.z};
    }
};
}
