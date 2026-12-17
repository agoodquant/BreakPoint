#pragma once
#include "NumericReport.h"
#include <filesystem>
#include "../Source/BreakPoint/MatchMix.h"
#include "../Source/BreakPoint/TennisRig.h"
#include "../Source/BreakPoint/StrokePose.h"
#include <fstream>
#include "StrokeTrace.h"
#include "MotionQuality.h"
#include <cstdio>
#include <array>
#include <algorithm>
namespace HarbourTest
{
using namespace Harbour;

struct Sample
{
    int n{},miss{},far{};
    bool broken=false;
    float longest{},sum{}, worstWidth{},worstHeight{},worstDepth{};
    void Test(const Rig& rig,const Player& p,const BallMotion& ball,int end)
    {
        Pose model;
        model.Sample(rig,p);
        const Vec target={(ball.X-p.X)*end*p.Hand,ball.Y,(ball.Z-p.Z)*end};
        Vec actual=(model.joint[16]+model.bone[16].up*.46f)*p.Scale();
        float error=(actual-target).Length();
        if (!std::isfinite(error)) broken=true;
        ++n;
        miss+=error>.025f;
        far+=error>.138f;
        sum+=error;
        if(error>longest)
        {
            longest=error;
            worstWidth=target.x;worstHeight=target.y;worstDepth=target.z;
        }
    }
    void Report(const char* label) const
    {
        NumericReport::Write("%-10s %5d hits, %4d off centre, %3d misses, mean %.2f cm, max %.2f cm (%.2f %.2f %.2f)\n",
            label,n,miss,far,100*sum/std::max(n,1),longest*100,worstWidth,worstHeight,worstDepth);
    }
};

inline int CheckContacts(const std::filesystem::path& playerFile,int detail)
{
    HarbourTest::StrokeTrace trace;
    trace.Detailed=detail>=2;
    HarbourTest::MotionQuality quality;
    Rig rig{};
    std::ifstream data(playerFile,std::ios::binary);
    if(!data.seekg(4).read(reinterpret_cast<char*>(&rig),sizeof(rig))) return 2;
    std::array<Sample,6> strikes{};
    int winners=0,high=0,returns=0;
    constexpr int voices=int(Effect::Count);
    std::array<int,voices> triggered{};
    bool validCues=true;
    int seconds=0,delivered=0,points=0,contacts=0;
    for(int home=0;home<TourSize;++home)
    for(int surface=0;surface<3;++surface)
    for(int level=0;level<4;++level)
    {
        trace.Reset();
        quality.Reset();
        Session play;
        play.MotionRig=&rig;
        MatchMix mix;
        play.Setup.Options={home,(home+3+surface+level)%TourSize,surface,level,0,0};
        play.Load(391+home*1234+surface*233+level*379);
        Controls k; k.Accept=true;
        play.Update(k,Session::Step);
        const auto& game=play.Game;
        for(int step=0;step<120*420 && game.State!=Phase::Finished;++step)
        {
            k={};
            const int pattern=(game.Points[0]*2+game.Points[1]+home+game.Hits/2)%7;
            if(k.Serving(game))
            {
                if(game.State==Phase::Ready || game.Toss()<game.IdealRelease())
                {
                    k.Spin=pattern==1 || pattern==4 || game.SecondServe;
                    k.Lob=pattern==4;
                    k.Slice=pattern==3;
                    k.Flat=!k.Slice && !k.Spin;
                }
                k.Horizontal=pattern%3==0 ? 1.f : pattern%3==1 ? -1.f : 0.f;
            }
            if(game.State==Phase::InPlay && game.Receiver==0)
            {
                const auto& p=game.Players[0];
                const float difference=game.Incoming.X-p.X;
                k.Horizontal=std::abs(difference)>.49f ? float(Sign(difference)) : 0;
                k.Forward=game.Incoming.Short?1.f:0.f;
                if(game.Incoming.Time-game.age<.62f-pattern*.072f || p.StrokeSide)
                {
                    k.Horizontal=pattern%2==0 ? 1.f : -1.f;
                    k.Drop=pattern==2;
                    k.Slice=pattern==3;
                    k.Lob=pattern==4;
                    k.Spin=pattern==1 || pattern==5;
                    k.Flat=!k.Spin&&!k.Lob&&!k.Drop&&!k.Slice;
                }
            }
            const auto cues=play.Update(k,Session::Step);
            if (detail>=1) trace.Append(rig,game,cues.Contact);
            if (detail>=3) quality.Append(rig,game,cues.Contact);
            mix.Update(play,k,cues,Session::Step,[&](MatchMix::Cue cue)
            {
                ++triggered[int(cue.Type)];
                validCues=validCues && cue.Gain>0 && cue.Gain<=1 && cue.Pitch>.6f &&
                          cue.Pitch<1.45f && std::abs(cue.Balance)<.6f && cue.Take>=0 && cue.Take<=2;
            });
            if(cues.Contact)
            {
                int hitter=1-game.Receiver;
                const auto& p=game.Players[hitter];
                int which=game.Hits==1?0:p.Overhead?5:p.Slice?4:p.Motion==1?1:p.Backhand?3:2;
                strikes[which].Test(rig,p,game.ball,hitter==0?1:-1);
                ++contacts;
                if(game.Hits==1)
                {
                    ++delivered;
                    if(game.SecondServe) ++seconds;
                }
                if(game.Hits==2) ++returns;
            }
        }
        if(game.State!=Phase::Finished) return 3;
        points+=game.Points[0]+game.Points[1];
        winners+=game.LastWinner==0;
        high=std::max(high,game.Best);
    }
    NumericReport::Write("144 matches, %d points, %d simulated player wins, %d serves (%d second), %d returns, %d contacts, longest %d\n",
                points,winners,delivered,seconds,returns,contacts,high);
    const char* labels[]={"Serve","Forehand","Single BH","Double BH","Slice/drop","Smash"};
    bool pass=contacts>3000 && delivered>700 && returns>650 && seconds>=5;
    for(int i=0;i<6;++i)
    {
        const auto& group=strikes[i];
        group.Report(labels[i]);
        if (detail>=1)
        {
            auto& motion=trace.stats[i];
            motion.Report(labels[i]);
            if (trace.Detailed) trace.Report(i);
            if (motion.incoming.values.size()>=30)
            {
                float incoming=motion.incoming.P(.5f),outgoing=motion.outgoing.P(.5f);
                pass=pass && incoming>5.f && motion.direction.P(.5f)>.55f && motion.continuity.P(.5f)>.7f &&
                     outgoing>incoming*.66f && outgoing<incoming*1.34f;
            }
        }
        // The shortest string-bed radius is 13.8 cm. Restrict accepted hits
        // to well inside it while allowing legitimate off-centre contact.
        pass=pass && group.n>0 && group.longest<.080f && group.far==0 && !group.broken;
    }
    for (int i=0;i<voices;++i)
    {
        Effect voice=Effect(i);
        if (voice<=Effect::Net)
        {
            auto first=Synthesize(voice),second=Synthesize(voice,1);
            if (first==second || first.back()!=0 || second.back()!=0) validCues=false;
        }
        if ((voice<=Effect::Net || voice==Effect::Crowd || voice==Effect::Ovation ||
             voice==Effect::Stadium) && !triggered[i]) validCues=false;
    }
    Controls muted;
    muted.Row=1;
    MatchMix mix;
    Session silent;
    silent.Muted=true;
    mix.Update(silent,muted,{},Session::Step,[&](MatchMix::Cue){validCues=false;});
    NumericReport::Write("Audio %s, events by voice",validCues?"PASS":"FAIL");
    for (int n:triggered) NumericReport::Write(" %i",n);
    NumericReport::Write("\n");
    if (detail>=3)
    {
        quality.Report();
        if (!quality.Stable()) {NumericReport::Line("FAILED: swing continuity");pass=false;}
    }
    return pass && validCues ? 0 : 4;
}
}
