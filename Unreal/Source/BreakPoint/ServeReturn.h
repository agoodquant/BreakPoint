#pragma once
#include "PlayingStyle.h"
#include "Roster.h"
#include "ShotJournal.h"
#include "TennisRig.h"

namespace Harbour
{
// A split step and a set of adjustment steps buy time for a fuller
// backswing. A receiver in a dead sprint can still get strings on the
// serve but has to block its momentum with a shorter preparation.
struct ServeReturn
{
    static float Delivery(const Player& p,Stroke kind,float timing)
    {
        const float strength=Ease(87.f,100.f,float(p.Serve));
        const float commitment=Ease(.43f,.978f,timing);
        const float shape=kind==Stroke::Drive ? .136f : kind==Stroke::Slice ? .081f : .064f;
        return 1+strength*commitment*shape;
    }

    // A server who keeps finding the same corner makes the returner's
    // split step easier to place. Use observed landings on both sides,
    // never the pending shot, input direction or future random draws.
    static float Shade(const ShotJournal& history,bool second,int difficulty,int server=0)
    {
        const auto kind=second ? ContactType::SecondServe : ContactType::FirstServe;
        float weight=1.f,lean=0.f;
        for (int i=history.Count()-1; i>=0 && weight>.17f; --i)
        {
            const ShotMark& mark=history[i];
            if (mark.Contact!=kind || mark.Hitter!=server || mark.Result!=Placement::In) continue;
            const float lane=std::clamp((std::abs(mark.X)-207.f)/154.f,-1.f,1.f);
            lean+=weight*lane;
            weight*=.66f;
        }
        return lean*(.147f+.052f*difficulty);
    }

    static float ReadyX(float startX,int side,float shade)
    {
        return -side*(2.57f+.196f*std::abs(startX)+shade);
    }

    static float Load(const Player& receiver,float speed,float gap,float seconds)
    {
        const float moving=receiver.VelocityX*Sign(gap);
        const float steps=std::max(.0f,std::abs(gap)-.74f-.138f*moving);
        const float required=steps/std::max(.135f,seconds-.102f);
        const float dash=Ease(1.52f,5.43f,required);
        const float pace=Ease(131.f,192.f,speed);
        const float technique=std::clamp(.912f+.012f*(96-receiver.Control),.84f,1.06f);
        const float timing=1.f-.017f*(PlayingStyle::Of(receiver).Return-91);
        return std::min(.875f,technique*timing*dash*(.294f+.66f*pace));
    }

    static float Block(const Player& p)
    {
        // Stabilising the outside foot in time pays back part of the
        // preparation cost, even on a fast serve into a corner.
        const float moving=Ease(1.7f,4.85f,std::abs(p.VelocityX));
        const float reach=Ease(.84f,1.22f,p.HitWidth);
        const float unsettled=std::max(moving,reach);
        return p.ReturnLoad*(.39f+.61f*unsettled);
    }
};
}
