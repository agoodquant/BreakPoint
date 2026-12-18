#pragma once

// Same athlete and wing, changing only height, depth or preparation.
// A short-ball attack should have a push, a flight and a landing.
// A player late to the same ball still needs a stable base.
void CheckDriveStep(const Rig& rig)
{
    int drives=0,grounded=0;
    float low=1,high=0,miss=0,peakStride=0;
    for (int id=0;id<TourSize;++id)
    for (int wing:{1,2})
    for (int end:{-1,1})
    for (int court=0;court<3;++court)
    for (int feed=0;feed<5;++feed)
    {
        auto p=Player::Select(id);
        p.Motion=wing;
        p.Swing=feed==1 ? Stroke::Topspin : Stroke::Drive;
        p.HitWidth=wing==1 ? .862f : .79f;
        p.HitDepth=.422f;
        p.Steps.Surface=court;
        p.HitHeight=(feed==1 ? 1.37f : feed==0 ? .837f : .94f)*p.Scale();
        p.Z=-end*(feed<2 ? 12.f : 7.62f);
        p.Preparation=feed==3 ? .46f : 1.f;
        if (feed==4) p.Steps.Load=1;
        const bool leap=!p.SingleDrive() && (feed==1 || feed==2);
        const int front=wing-1;
        Vec prev{};
        float waist=0;
        for (int i=-68;i<=39;++i)
        {
            p.SwingTime=i*Session::Step;
            p.MotionTime=std::max(-1.f,p.SwingTime/(i<0 ? .56f : p.FollowTime()));
            Pose pose;
            BodyPose::Record(rig,p,pose);
            const auto& lead=p.Steps.Shoe[front];
            const auto& trail=p.Steps.Shoe[1-front];
            if (i==-15) waist=pose.joint[0].y;
            if (i==0)
            {
                if (!leap)
                {
                    Check(p.Steps.Spring<.01f,"keep a low ball, chase, block and single-hander grounded");
                    ++grounded;
                    continue;
                }
                ++drives;
                Check(pose.joint[0].y-waist>.122f,"extend out of the loaded leg");
                low=std::min({low,lead.Gap,trail.Gap});
                high=std::max({high,lead.Gap,trail.Gap});
                miss=std::max(miss,(pose.StringCentre()-StrikeZone::Center(p)).Length()*p.Scale());
                Pose replay;
                replay.Sample(rig,p);
                Check((pose.joint[6]-replay.joint[6]).Length()<.0001f &&
                      (pose.joint[9]-replay.joint[9]).Length()<.0001f,"same airborne feet on replay");
            }
            if (!leap) continue;
            if (i>-29 && i<33) peakStride=std::max(peakStride,(p.Sole[front]-prev).Length());
            if (i==21) Check(lead.Gap<.013f && trail.Gap>.072f,"receive the landing on the opposite leg");
            if (i==25) Check(lead.Gap<.0035f,"planted after the drive");
            prev=p.Sole[front];
        }
    }
    Check(drives>200 && grounded>300 && low>.028f && high<.123f,"drive footwork on both wings and all surfaces");
    Check(peakStride<.041f && miss<.002f,"continuous airborne stride through a centred contact");
    std::printf("Drive step %d airborne, %d grounded, clearance %.1f..%.1f cm, miss %.2f mm, longest step %.1f mm\n",
        drives,grounded,low*100,high*100,miss*1000,peakStride*1000);
}
