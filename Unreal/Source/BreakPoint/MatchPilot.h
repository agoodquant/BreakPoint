#pragma once
#include "Session.h"

namespace Harbour
{
// Playback driver. All shots enter through ordinary player controls. The
// director cannot set velocities, move the ball or manufacture a winner.
struct MatchPilot
{
    static void Select(Session& match,int surface,int index)
    {
        const int home=index%TourSize,other=(home+1+(index/TourSize+surface*3)%(TourSize-1))%TourSize;
        match.Setup.Options={home,other,surface,1+(index/16)%3,0,0};
        match.Load(55321+23*index+surface*441);
    }

    static Controls Play(const Rally& game,int variation)
    {
        Controls keys;
        const auto& p=game.Players[0];
        const auto& opponent=game.Players[1];
        const int point=game.Points[0]+game.Points[1];
        const int rally=game.Hits/2;
        const int scheme=(point*13+variation+7*rally)%23;
        if (keys.Serving(game))
        {
            const bool hold=game.State==Phase::Ready || game.Toss()<game.IdealRelease()-.008f;
            const int type=scheme%5;
            if (game.Clock<.27f && game.State==Phase::Ready) return keys;
            if (hold)
            {
                keys.Spin=game.SecondServe || type==2 || type==4;
                keys.Lob=type==4;
                keys.Slice=type==3;
                keys.Flat=!keys.Spin && !keys.Slice;
            }
            if (game.State==Phase::Toss && game.Toss()>.24f)
                keys.Horizontal=(variation%3==0 ? .95f : variation%3==1 ? -.77f : .05f)*game.side;
        }
        if (game.State!=Phase::InPlay) return keys;
        if (game.Receiver==1)
        {
            const float anticipation=.19f*game.TargetX;
            const float depth=(variation%11==0 && game.Hits>2)?-4.f:-ReceivingPosition::Home(p,game.Surface);
            if (game.age>.18f)
            {
                keys.Horizontal=std::clamp((anticipation-p.X-.135f*p.VelocityX)*2.f,-1.f,1.f);
                keys.Forward=std::clamp((depth-p.Z-.14f*p.VelocityZ)*1.5f,-1.f,1.f);
            }
            return keys;
        }
        const float difference=game.Incoming.X-p.X;
        keys.Horizontal=std::abs(difference)>.65f ? float(Sign(difference)) : 0.f;
        keys.Forward=game.Incoming.Short || game.drop ? 1.f : 0.f;
        const float time=game.Incoming.Time-game.age;
        const float wait=scheme==21?.15f:scheme%4==1?.46f:scheme%4==2?.55f:.39f;
        if (time<wait || p.StrokeSide)
        {
            float side=opponent.X>0 ? -1.f : 1.f;
            if (scheme%3==0) side*=-1;
            if (scheme%5==4) side*=.59f;
            keys.Horizontal=side*(scheme%2==0?.92f:.82f);
            if (opponent.Z<5.8f && !game.service && scheme%3) keys.Lob=true;
            else if (!game.service && scheme==6 && opponent.Z>8) keys.Drop=true;
            else if (scheme%7==3) keys.Slice=true;
            else if (!game.Incoming.Short && (scheme%3==1 || scheme%5==0)) keys.Spin=true;
            else keys.Flat=true;
        }
        return keys;
    }
};
}
