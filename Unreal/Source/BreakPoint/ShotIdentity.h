#pragma once
#include "PlayingStyle.h"
#include "Tactics.h"

namespace Harbour
{
// Adapt an impulse, never a result. Spin, net clearance, lateral break
// and initial speed are still resolved by the shared ball-flight solver.
struct ShotIdentity
{
    const Situation& Read;
    const PlayingStyle& Style;
    const float Set;

    ShotIdentity(const Situation& play,float loss) :
        Read(play),Style(PlayingStyle::Of(play.Self)),Set(Style.FrontFoot(play.Self,loss)) {}

    void Shape(ShotPhysics& shot) const
    {
        const auto& p=Read.Self;
        const Stroke button=Read.Input.Shot;
        if (Read.Serving)
        {
            // A kick's vertical and lateral components come from the
            // same racket action. Do not turn up a flat first serve.
            if (button==Stroke::Topspin || button==Stroke::KickSlice)
            {
                shot.Top*=1.f+.009f*(Style.Spin-90);
                shot.Side*=1.f+.005f*(Style.Spin-90);
            }
            else if (button==Stroke::Slice && Style.Plan==Pattern::OpenCourt)
                shot.Side*=1.074f;
            return;
        }
        if (button==Stroke::Drop)
        {
            shot.Top*=1.f+.016f*(Style.Touch-90)*Set;
            shot.NetHeight-=.0046f*(Style.Touch-90)*Set;
            return;
        }
        if (button==Stroke::Slice && !p.Overhead)
        {
            const bool oneHand=p.Motion==2 && p.Backhand==0;
            const float bite=Style.Plan==Pattern::OpenCourt && oneHand ? .176f :
                Style.Plan==Pattern::ShortAngle && p.Volley ? .158f : 0.f;
            shot.Top*=1.f+Set*(bite+.003f*(Style.Touch-92));
            shot.NetHeight-=.263f*bite*Set;
            return;
        }
        if (p.Overhead || p.Volley || button==Stroke::Lob) return;
        const bool lift=button==Stroke::Topspin;
        const float bonus=.012f*(Style.Spin-90);
        const bool forehand=p.Motion==1;
        const float loop=Style.Plan==Pattern::HeavySpin && forehand ? 1.f :
            Style.Plan==Pattern::Endurance ? .54f : 0.f;
        if (lift)
        {
            shot.Top*=1.f+Set*(bonus+.156f*loop);
            shot.NetHeight+=Set*(.205f*loop+.5f*bonus);
            // A left-handed forehand reverses the hook in BallStrike.
            shot.Side+=Set*loop*443.f;
            shot.Pace*=1.f-.034f*loop*Set;
        }
        else
        {
            shot.Top*=1.f+Set*(.86f*bonus+.379f*loop);
            if (Style.Plan==Pattern::FlatAttack || Style.Plan==Pattern::EarlyDrive)
            {
                shot.Top*=1.f-.13f*Set;
                shot.NetHeight-=.061f*Set;
            }
        }
    }

    void Flight(float& depth,float& speed,int direction,const BallMotion& incoming) const
    {
        const auto& p=Read.Self;
        const auto kind=Read.Input.Shot;
        if (kind==Stroke::Drop)
        {
            depth-=direction*Set*.043f*(Style.Touch-90);
            return;
        }
        if (kind==Stroke::Slice)
        {
            if (Style.Plan==Pattern::OpenCourt && p.Motion==2 && !p.Volley) depth+=direction*.63f*Set;
            return;
        }
        if (p.Overhead || p.Volley || kind==Stroke::Lob) return;
        float carry=0,gain=0;
        if (Read.ReceivingServe)
        {
            const float pace=Ease(12.f,30.f,std::abs(incoming.Vz));
            // A stable return uses incoming speed. A stretched defensive
            // pickup still floats short through the normal block solver.
            const float redirect=std::max(0.f,(Style.Return-91)*.125f);
            carry+=redirect*(.43f+.28f*pace);
            gain+=.047f*redirect*pace;
        }
        switch (Style.Plan)
        {
            case Pattern::OpenCourt:
                if (p.Motion==2 && kind==Stroke::Drive && p.HitHeight<1.28f) gain+=.057f;
                break;
            case Pattern::HeavySpin:
                if (p.Motion==1 && kind==Stroke::Topspin) carry+=.314f;
                break;
            case Pattern::Redirect:
                if (p.Motion==2) gain+=.024f;
                if (!Read.ReceivingServe && p.HitWidth>1.f) carry+=.451f;
                break;
            case Pattern::EarlyDrive:
            {
                const float rise=Ease(-.067f,1.65f,incoming.Vy);
                gain+=(kind==Stroke::Drive?.093f:.042f)*rise;
                carry+=.27f*rise;
                break;
            }
            case Pattern::Endurance: carry+=.45f;break;
            case Pattern::ServePlusOne:
                if (kind==Stroke::Drive && p.Motion==1) gain+=.049f;
                break;
            case Pattern::FlatAttack:
                if (kind==Stroke::Drive && p.Motion==1) gain+=.068f;
                break;
            case Pattern::ChangePace:
                if (p.Motion==1 && p.HitHeight>=.88f) gain+=.077f;
                break;
            default: break;
        }
        speed*=1+gain*Set;
        depth+=direction*Set*carry;
    }
};
}
