#pragma once
#include "../Source/BreakPoint/NetGame.h"

// The court, ball and strike use the same units as a match. A direct
// contact grid isolates the flight from the approach and key timing.
// Then a live feed checks the step, hand spacing and replay at the net.
void CheckVolleys(const Rig& rig)
{
    int n=0,coherent=0,air=0;
    float worst=0,hardest=0;
    for (int home=0;home<TourSize;++home)
    for (int wing:{-1,1})
    for (float contact:{.58f,1.16f,1.75f,2.23f})
    {
        float pace[5]{},place[5]{},rpm[5]{};
        int index=0;
        for (Stroke shot:{Stroke::Drive,Stroke::Topspin,Stroke::Slice,Stroke::Drop,Stroke::Lob})
        {
            Rally g;
            g.Hits=4;
            g.Local=true;
            g.State=Phase::InPlay;
            g.service=false;
            g.Receiver=0;
            g.Surface=home%3;
            auto& p=g.Players[0];
            p=Player::Select(home);
            p.X=.6f;
            p.Z=-4.51f;
            p.Preparation=1;
            p.HeldTime=.395f;
            p.StrokeSide=wing;
            p.Motion=wing==1?1:2;
            float across=contact>2?.63f:.77f;
            g.ball={p.X+across*p.Hand*wing,contact,p.Z+.48f,.31f,-1.5f,-19.f};
            g.Hit(0,-.67f,shot,false);
            Check(p.Overhead==(contact>1.89f) && p.Volley!=p.Overhead,"choose net motion by contact height");
            Check(!p.TwoHands() && !g.LateReturn && !g.RisingDrive,"one-handed net finish");
            Pose pose;
            pose.Sample(rig,p);
            const Vec gap=pose.joint[16]+pose.bone[16].up*.46f-StrikeZone::Center(p);
            worst=std::max(worst,gap.Length());
            if (contact<1.85f)
            {
                const int lead=wing>0?6:9;
                Check(pose.joint[lead].z>pose.joint[15-lead].z,"contralateral lead step");
            }
            pace[index]=g.LastSpeed;
            rpm[index]=g.ball.Wx;
            hardest=std::max(hardest,g.LastSpeed);
            for (int i=0;i<475 && g.State==Phase::InPlay && !g.bounces;++i)
                g.AdvanceBall(Dt);
            const auto& map=g.Journal;
            Check(map.Count()==1,"record net attempt");
            coherent+=map[0].Result==Placement::In;
            place[index++]=map[0].Depth*.01f;
            Check(map[0].Matches(ShotFilter::Volleys)==p.Volley,"map distinguishes smash from volley");
            if (p.Volley)
                Check(map[0].Matches(wing>0?ShotFilter::Forehand:ShotFilter::Backhand),"net wing filter");
            ++n;
        }
        if (contact<1.89f)
        {
            Check(rpm[2]<rpm[0] && rpm[0]<0 && rpm[1]>0,"punch, roll and sliced volleys have distinct rotations");
            Check(place[3]<4.f && place[0]>6.f && pace[3]<pace[0],"absorb pace on a short volley");
        }
    }
    for (int home=0;home<TourSize;++home)
    for (int wing:{-1,1})
    for (Stroke shot:{Stroke::Drive,Stroke::Topspin,Stroke::Slice,Stroke::Drop,Stroke::Lob})
    {
        Rally g;
        g.State=Phase::InPlay;
        g.Hits=4;
        g.Receiver=0;
        g.Local=true;
        g.Surface=home%3;
        g.service=false;
        auto& p=g.Players[0];
        p=Player::Select(home);
        p.X=0;
        p.Z=-3.98f;
        float line=float(p.Hand*wing)*.78f;
        g.depth=g.TargetZ=-9.3f;
        g.ball={line,1.2f,9.f,0,0,0};
        g.ball.Launch(line,g.depth,.96f,1.35f,-970,0);
        g.PredictReturn();
        for (int j=0;j<181 && g.State==Phase::InPlay && g.Hits==4;++j)
            g.Step(Dt,.4f,0,true,shot);
        if (g.Hits==5 && g.LastVolley && !g.LastSmash && p.Motion==(wing<0?2:1)) ++air;
    }
    std::printf("Net game %d/%d in, %d live interceptions, peak %.1f km/h, worst %.3f cm\n",coherent,n,air,hardest,worst*100.f);
    Check(coherent>.95f*n && air==TourSize*10 && worst<.026f,"net game contacts and playable variation");
}
