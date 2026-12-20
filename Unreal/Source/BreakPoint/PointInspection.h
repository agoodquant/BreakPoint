#pragma once
#include "StrokeStudio.h"

namespace Harbour
{
// A short window over a recorded point. Do not move either playback head
// while the close-up is running. Keep even the studio preferences separate
// so that G can always take the viewer back to the same picture.
class PointInspection
{
    StrokeStudio Saved;
    std::vector<int> Hits;
    int Choice=-1;

public:
    bool Active() const {return Choice>=0;}
    int Count() const {return int(Hits.size());}
    int Number() const {return Choice+1;}

    void Close(StrokeStudio& studio)
    {
        if (!Active()) return;
        studio.Close();
        std::swap(Saved,studio);
        Hits.clear();
        Choice=-1;
    }

    template<class Read>
    void Choose(StrokeStudio& studio,const Rig& rig,int number,int end,Read read)
    {
        Choice=(number%Count()+Count())%Count();
        const int hit=Hits[Choice];
        const auto& strike=read(hit);
        const int who=strike.Response.Strings.Hitter;
        const auto& p=strike.Players[who];
        const bool service=p.Motion==0;
        const int lead=service ? int(std::ceil(ServePath::Duration(p.Delivery)*studio.Hz)) : 68;
        const int first=std::max(Choice>0 ? Hits[Choice-1]+1 : 0,hit-lead);
        const int last=std::min(Choice+1<Count() ? Hits[Choice+1]-1 : end,hit+74);
        std::vector<Moment> window;
        window.reserve(last-first+1);
        for (int i=first;i<=last;++i) window.emplace_back(read(i));
        const auto director=studio.Director;
        const float zoom=studio.Lens.Zoom;
        const bool trace=studio.Trace,hidden=studio.Hidden,player=studio.PlayerCam;
        studio.LoadReply(std::move(window),hit-first,{},&rig,who);
        studio.Director=director;
        studio.PlayerCam=player;
        // Start at the new hitter's chosen angle, keeping the viewer's
        // framing across a return and reply.
        if (player) studio.Lens.Zoom=zoom;
        studio.Director.Enabled=!player;
        studio.Trace=trace;
        studio.Hidden=hidden;
        studio.Clock=0;
        studio.Paused=false;
    }

    template<class Read>
    bool Open(StrokeStudio& studio,const Rig* rig,std::vector<int> contacts,int tick,int end,Read read)
    {
        if (!rig || Active() || studio.Active() || contacts.empty()) return false;
        contacts.erase(std::remove_if(contacts.begin(),contacts.end(),[&](int i){
            const auto event=read(i).Response.Strings;
            return event.Age!=0 || event.Hitter<0 || event.Hitter>1;
        }),contacts.end());
        auto selected=std::find(contacts.begin(),contacts.end(),tick);
        if (selected==contacts.end()) return false;
        const int number=int(selected-contacts.begin());
        Hits=std::move(contacts);
        std::swap(Saved,studio);
        studio.Trace=false;
        Choose(studio,*rig,number,end,read);
        return true;
    }
};
}
