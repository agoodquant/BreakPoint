#pragma once

// A clear court does not guarantee a clear ball. Check the tracking
// composition while the player actually turns, sprints and rushes the net.
struct TrackingAudit
{
    int samples=0,contacts=0,high=0,close=0,blocked=0;
    static bool Covered(Vec eye,Vec ball,const Player& p,const Rig& rig)
    {
        Pose pose;
        pose.Sample(rig,p);
        const Vec line=ball-eye;
        auto hit=[&](Vec center,float radius)
        {
            center=center*p.Scale();
            center.x=center.x*p.Hand+p.X;
            center.z+=p.Z;
            const float t=std::clamp((center-eye).Dot(line)/line.Dot(line),0.f,1.f);
            return (center-eye-line*t).Length()<radius*p.Scale();
        };
        auto limb=[&](int a,int b,float r,int n)
        {
            for (int i=0;i<n;++i)
                if (hit(Mix(pose.joint[a],pose.joint[b],float(i)/(n-1)),r)) return true;
            return false;
        };
        if (limb(0,2,.151f,7) || limb(10,13,.101f,5) || hit(pose.joint[3],.114f) || limb(2,3,.068f,3))
            return true;
        for (int arm : {10,13})
            if (limb(arm,arm+1,.057f,5) || limb(arm+1,arm+2,.045f,5)) return true;
        for (int leg : {4,7})
            if (limb(leg,leg+1,.089f,5) || limb(leg+1,leg+2,.058f,5)) return true;
        return false;
    }

    void Run(const Rig& rig)
    {
        Player drive;
        drive.Z=-11.9f;
        drive.Motion=1;
        drive.MotionTime=-.25f;
        const auto press=BaselineLens::Rail(drive);
        drive.Preparation=.2f;
        const auto block=BaselineLens::Rail(drive);
        Check(press.z-block.z>1.f && block.y-press.y>.67f,"move along the line of sight for a loaded drive");
        drive.SwingTime=.109f;
        Check(BaselineLens::Release(drive)==0,"no camera impulse on a missed stroke");
        drive.Impact.Push={0,0,-1};
        Check(BaselineLens::Release(drive)>.99f,"open the view on a strong impact");
        drive.Swing=Stroke::Drop;
        Check(BaselineLens::Release(drive)<.1f,"quiet camera for touch");
        drive.SwingTime=.31f;
        Check(BaselineLens::Release(drive)==0,"settled before the recovery step");
        HarbourTest::PanTrace monitor[BaselineLens::Count];
        for (const auto& point : {PressureCuts[0],PressureCuts[4],PressureCuts[7],FilmCuts[0],
                                  FilmCuts[1],FilmCuts[2],FilmCuts[12],MatchCut{0,19,false},
                                  MatchCut{2,130,false},MatchCut{1,88,false}})
        {
            Session game;
            game.MotionRig=&rig;
            game.Openings=false;
            MatchPilot::Select(game,point.Surface,point.Variation);
            Controls start;
            start.Accept=true;
            game.Update(start,0);
            BaselineRig lens[3];
            BaselineRig broadcast[3];
            for (int i=0;i<3800;++i)
            {
                const auto events=game.Update(MatchPilot::Play(game.Game,point.Variation),Dt);
                const Rally& match=game.Game;
                const auto& player=match.Players[0];
                const auto& b=match.ball;
                const Vec ball{b.X,b.Y,b.Z};
                for (int mode=0;mode<3;++mode)
                {
                    const int stride=1<<mode;
                    if (i%stride) continue;
                    const auto shot=lens[mode].Update(player,ball,Dt*stride,i==0);
                    const HarbourTest::CourtProjection frame(shot);
                    if (stride==2)
                    {
                        monitor[BaselineLens::Tracking].Measure(frame,i);
                        for (int angle=0;angle<3;++angle)
                        {
                            const auto camera=broadcast[angle].Broadcast(angle,player,ball,Dt*stride,i==0);
                            monitor[angle].Measure(HarbourTest::CourtProjection(camera),i);
                        }
                    }
                    ++samples;
                    const auto foot=frame({player.X,0,player.Z});
                    const auto far=frame({match.Players[1].X,2.85f,match.Players[1].Z});
                    Check(shot.Eye.z>=-18.62f && foot.z>3 && foot.x>.14f && foot.x<.86f &&
                          foot.y<.93f && far.y>.024f,"tracking view fits the runner and far strike");
                    if (match.State!=Phase::InPlay && match.State!=Phase::Toss) continue;
                    if (b.Z<player.Z-.3f && b.Vz<0) continue;
                    if (match.Receiver==0 && std::abs(b.X-player.X)>2 && !events.Contact) continue;
                    const auto spot=frame(ball);
                    Check(spot.z>0 && spot.x>.04f && spot.x<.96f && spot.y>.02f && spot.y<.94f,
                          "tracking view frames the incoming ball and lob");
                    if (events.Contact) ++contacts;
                    if (b.Y>3.6f) ++high;
                    if (match.State==Phase::InPlay && match.Receiver==0 && b.Y<=2 &&
                        b.Z-player.Z>.08f && b.Z-player.Z<2.f)
                    {
                        ++close;
                        if (Covered(shot.Eye,ball,player,rig)) ++blocked;
                    }
                    if (i%80==0)
                    {
                        const auto paused=lens[mode].Update(player,ball,0,false);
                        Check((paused.Focus-shot.Focus).Length()<.0001f && (paused.Eye-shot.Eye).Length()<.0001f,
                              "tracking camera holds while paused");
                    }
                }
                if (events.Point) break;
            }
        }
        Check(close>300 && contacts>50 && high>20 && blocked<close*.048f,
              "keep the final approach visible beside the moving player");
        std::printf("Camera peak change in net motion at 1080p60, main %.2f low %.2f high %.2f track %.2f px/frame\n",
            monitor[0].Peak,monitor[1].Peak,monitor[2].Peak,monitor[3].Peak);
        Check(monitor[0].Peak<1.f && monitor[1].Peak<1.3f && monitor[2].Peak<.86f &&
              monitor[3].Peak<4.2f,"avoid sharp pans on changes of direction");
        std::printf("Tracking lens %d views, %d contacts, %d high balls, %d / %d close samples obscured\n",
                    samples,contacts,high,blocked,close);
    }
};
