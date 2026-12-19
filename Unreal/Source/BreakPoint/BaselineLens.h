#pragma once
#include "Roster.h"
#include "TennisRig.h"
#include "CameraSpring.h"

namespace Harbour
{
// Broadcast cameras in court metres. Anticipate the receiver's retreat,
// but keep the near shoes above the front row and the far serve in frame.
struct BaselineLens
{
    Vec Eye,Focus;
    float Fov;
    static constexpr int Tracking=3,Count=4;

    // Move closer along the sight line as the player coils. A late
    // block or a touch at the net only gets a fraction of the move.
    // The dolly spring carries this through the last part of the drive.
    static float Commit(const Player& p)
    {
        if (p.Motion<0 || p.Feeding) return 0;
        const float load=Ease(-.964f,-.496f,p.MotionTime)*(1-Ease(-.105f,.194f,p.MotionTime));
        const float depth=1-Ease(12.4f,14.07f,-p.Z);
        const float stroke=p.Motion==0 ? .71f : p.Volley ? .14f : p.Overhead ? .28f :
                           p.Swing==Stroke::Drop ? .32f : p.Slice ? .59f : 1.f;
        return load*depth*stroke*(p.Motion==0 ? 1.f : Ease(.23f,.87f,p.Preparation));
    }

    // Only a real change of momentum opens the view down the court.
    // Start and end at rest. There is no oscillation or change of pace.
    static float Release(const Player& p)
    {
        const float t=p.SwingTime;
        if (t<=0 || t>=.306f || p.Motion<0 || p.Feeding) return 0;
        const float strength=Ease(.3f,.98f,p.Impact.Push.Length());
        const float touch=p.Swing==Stroke::Drop ? .09f : p.Volley ? .37f : p.Slice ? .57f : 1.f;
        return strength*touch*Ease(0,.109f,t)*(1-Ease(.109f,.306f,t));
    }

    // A cable camera just inside the back wall. Bias the view toward the
    // side of a committed stroke, never toward a predicted CPU target.
    // Release the offset through the finish, before the next split step.
    static Vec Rail(const Player& player)
    {
        const float x=player.X,z=player.Z;
        const float retreat=std::clamp(-z-12.1f,0.f,2.5f);
        const float approach=std::max(0.f,z+11.4f);
        const float arm=player.Motion==1 ? 1.f : player.Motion==2 ? -1.f : 0.f;
        // Ease onto the chosen side as the shoulders turn. A full metre
        // of sideways target change on the key-down frame makes even a
        // damped rail twitch in the opposite direction on a quick volley.
        const float takeBack=Ease(-1.f,-.744f,player.MotionTime);
        const float swing=arm*takeBack*(1.f-Ease(.065f,.916f,player.MotionTime));
        const float serve=player.ServingStance || player.Motion==0 ? .76f : 0.f;
        // Look over the shoulders on a dipping approach. Raise the
        // carriage rather than chasing the ball left and right.
        const float wing=player.Hand*(1.732f*swing+serve);
        const float advance=Commit(player);
        return {x*1.018f+wing,4.423f-.37f*retreat+.145f*approach-.82f*advance,
                -17.314f-.497f*retreat+.618f*approach+1.24f*advance};
    }

    static Vec Direction(Vec eye,const Player& player,float ballX,float ballHeight)
    {
        const float pan=-.032f*eye.x+.006f*std::clamp(ballX-player.X,-9.f,9.f);
        const float distance=(player.Z-eye.z+pan*(player.X-eye.x))/std::sqrt(1.f+pan*pan);
        const float rise=Ease(3.25f,5.74f,ballHeight);
        const float tilt=std::atan2(eye.y,distance)-.249f-.091f*rise;
        return {pan,-std::tan(tilt)*std::sqrt(1.f+pan*pan),1.f};
    }

    static BaselineLens Mounted(Vec eye,Vec direction)
    {
        return {eye,eye+direction*12.f,73.4f};
    }

    static BaselineLens Follow(int view,const Player& player,float ballX)
    {
        if (view==Tracking)
        {
            const Vec eye=Rail(player);
            return Mounted(eye,Direction(eye,player,ballX,0));
        }
        const float pan=player.X*.58f+ballX*.08f;
        const float lead=std::clamp(-player.VelocityZ*.19f,0.f,.92f);
        const float depth=std::clamp(-player.Z+lead-12.12f,0.f,2.48f);
        if (view==1)
        {
            // Pan and tilt from the aisle. Pulling a low lens back through
            // the next row puts a spectator directly in front of the ball.
            return {{pan,4.76f+.04f*depth,-21.f-.05f*depth},
                    {pan*.56f,.36f,-5.05f-1.62f*depth},71.f};
        }
        if (view==2)
        {
            // The near light bank starts 22.62 m behind the net. Keep
            // the entire rail under its lower edge, including on a lob.
            return {{pan*.3f,9.36f,-22.3f-.94f*depth},
                    {pan*.18f,.30f,-5.48f-.96f*depth},66.4f};
        }
        // The main camera rises over the seats on a deep return. The
        // focal length stays constant across the player's changes of pace.
        return {{pan,7.54f+.436f*depth,-23.6f-.47f*depth},
                {pan*.56f,.30f,-4.48f-1.12f*depth},60.6f};
    }
};

// Integrate the dolly and head separately. A ball travels 40+ metres a
// second and would whip a camera rigidly parented to the point of play.
// An analytic critically damped spring has no overshoot on a cut or seek.
class BaselineRig
{
    CameraSpring<Vec> Rail,Head;
    int Mount=-1;
public:
    // Use the same timebase for the eye and the pan head. If the eye
    // lags but the aim follows every correction in the player's velocity,
    // the entire net jumps when the player brakes or the ball rebounds.
    BaselineLens Broadcast(int view,const Player& player,Vec ball,float dt,bool cut)
    {
        cut|=view!=Mount;
        Mount=view;
        auto shot=BaselineLens::Follow(view,player,ball.x);
        // Begin to tip up well before the crest of a lob. Stay level on
        // flat exchanges, including a server's normal toss.
        const float loft=Ease(3.48f,5.31f,ball.y);
        const float deep=Ease(10.53f,13.03f,-player.Z);
        shot.Focus.y+=loft*(view==2 ? 1.19f : view==1 ? .57f : .972f-.714f*deep);
        // Lead a wide chase just enough to leave room along the line.
        // A cut or a frozen frame always uses the true court position.
        const float reach=(cut || dt<=0) ? 0.f : player.VelocityX*.072f;
        const float lead=reach*(view==2 ? .3f : 1.f);
        shot.Eye.x+=lead;
        shot.Focus.x+=lead*.56f;
        const float frequency=view==2 ? 7.8f : view==1 ? 11.2f : 9.6f;
        Rail.Update(shot.Eye,frequency,dt,cut);
        Head.Update(shot.Focus,frequency+1.4f,dt,cut);
        return {Rail.Position,Head.Position,shot.Fov};
    }

    BaselineLens Update(const Player& player,Vec ball,float dt,bool cut)
    {
        cut|=Mount!=BaselineLens::Tracking;
        Mount=BaselineLens::Tracking;
        Vec target=BaselineLens::Rail(player);
        // Pre-lead only a moving dolly. A paused seek always frames the
        // actual position. Limit drift when changing direction at speed.
        if (!cut && dt>0)
        {
            target.x+=.121f*player.VelocityX;
            target.z+=.044f*player.VelocityZ;
        }
        Rail.Update(target,12.06f,dt,cut);
        Vec eye=Rail.Position;
        const float opening=BaselineLens::Release(player);
        eye.y+=.09f*opening;
        eye.z-=.135f*opening;
        eye.z=std::max(-18.61f,std::min(eye.z,player.Z-3.86f));
        eye.x=std::clamp(eye.x,player.X-1.89f,player.X+1.89f);
        const auto aim=BaselineLens::Direction(eye,player,ball.x,ball.y);
        Head.Update(aim,10.5f,dt,cut);
        // Fit the actual elevation of a lob, not just its height. Leave
        // space for the closest trailing shoe as the receiver retreats.
        const Vec across=Vec{Head.Position.x,0,1}.Unit();
        const float depth=(Vec{player.X,0,player.Z}-eye).Dot(across);
        const float lower=std::atan2(eye.y,depth-.67f);
        // Soften the edges of the framing limits. A hard max at lens
        // height produces a sharp change of tilt as a lob rises past it.
        auto above=[](float value,float radius)
        {
            const float edge=std::max(0.f,radius-std::abs(value));
            return std::max(0.f,value)+edge*edge/(4*radius);
        };
        const float top=above(ball.y-eye.y,.94f);
        const float upper=std::atan2(top,std::max(3.8f,(ball-eye).Dot(across)));
        const float zoom=.046f*Ease(3.07f,5.67f,ball.y);
        constexpr float aspect=16.f/9.f;
        const float base=std::tan(73.4f*Pi/360.f)/aspect;
        const float normal=std::atan(base+zoom);
        const float half=std::min(.556f,normal+above((lower+upper)*.5f+.058f-normal,.042f));
        const float pitch=std::atan(-Head.Position.y*across.z);
        const float limited=pitch-above(pitch+upper+.043f-half,.055f);
        const float tilt=limited+above(lower-half+.039f-limited,.035f);
        return {eye,eye+(across-Vec{0,std::tan(tilt),0})*12.f,
                (360.f/Pi)*std::atan(aspect*std::tan(half))};
    }
};
}
