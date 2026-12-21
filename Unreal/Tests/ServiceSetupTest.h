#pragma once

void CheckServiceShuffle(const Rig& rig)
{
    float head=0,hips=0;
    int starts=0;
    for (int id=0;id<TourSize;++id)
    for (int side:{-1,1})
    for (int press:{1,8,18,34,126})
    for (int next:{-1,0,1})
    {
        Session play;
        play.MotionRig=&rig;
        play.Setup.Options={id,(id+4)%TourSize,0,0,0,0};
        play.Load(100);
        Controls start;
        start.Accept=true;
        play.Update(start,Dt);
        Vec neck{},waist{};
        for (int tick=0;tick<=press+24;++tick)
        {
            // Accelerate, reach the centre mark or sideline, then stop,
            // reverse or keep moving as the service motion starts.
            Controls keys;
            keys.Horizontal=tick==0 ? 0.f : float(tick<press ? side : side*next);
            keys.Flat=tick>=press;
            play.Update(keys,Dt);
            const auto& server=play.Game.Players[0];
            Pose frame;
            frame.Sample(rig,server);
            const Vec origin{server.X*server.Hand,0,server.Z};
            const Vec high=frame.joint[2]*server.Scale()+origin;
            const Vec low=frame.joint[0]*server.Scale()+origin;
            if (tick)
            {
                head=std::max(head,(high-neck).Length());
                hips=std::max(hips,(low-waist).Length());
            }
            if (tick==press)
            {
                Check(play.Game.State==Phase::Toss,"uninterrupted serve from a running start");
                ++starts;
            }
            waist=low;
            neck=high;
        }
    }
    Check(head<.04f && hips<.04f,"no torso snap while changing direction into the toss");
    std::printf("Serve shuffle %d starts, largest head and hip step %.2f / %.2f cm\n",starts,100*head,100*hips);
}

void CheckServiceSetup(const Rig& rig)
{
    int catches=0,contacts=0;
    float lowest=1,highest=0,worst=0;
    for (int court=0;court<3;++court)
    for (int end:{0,1})
    for (int id=0;id<TourSize;++id)
    {
        Session play;
        play.Lobby=play.Openings=false;
        play.MotionRig=&rig;
        auto& g=play.Game;
        g.Surface=court;
        g.Local=true;
        g.FirstServer=end;
        auto& player=g.Players[end];
        player=Player::Select(id);
        g.ResetPoint();

        const MenuLayout layout(play,1280,720);
        auto bounds=layout[MenuAction::Bounce];
        const auto button=layout.HitTest((bounds.X+bounds.W*.5f)*layout.Scale,
                                         (bounds.Y+bounds.H*.5f)*layout.Scale);
        Check(button.Action==MenuAction::Bounce,"a player can bounce the ball by mouse before serving");
        Controls bounce;
        button.Apply(bounce,play.Setup,true);
        auto start=ServePath::At(player.Delivery,0,player.Scale());
        float previous=start.y;
        int sounds=0;
        for (int tick=0;tick<122;++tick)
        {
            const Cues cues=play.Update(tick==0 || tick==27 ? bounce : Controls{},Dt);
            const auto& routine=player.Routine;
            if (tick==0)
                Check(routine.Active() && MenuLayout(play,1280,720)[MenuAction::Bounce].W==0,
                      "one ball routine at a time");
            Check(!g.bounces && !g.Hits && !g.Fault && !g.FirstAttempts[end] && !g.Score[0] && !g.Score[1] &&
                  g.State==Phase::Ready && !cues.Contact && !cues.Point,"pre-serve bounce is outside the point");
            if (cues.Rebound)
            {
                ++sounds;
                Check(cues.BounceForce>2 && routine.Flying() && g.ball.Vy>0 &&
                      std::abs(cues.BounceZ-g.ball.Z)<.001f,"pre-serve sound on the physical bounce");
            }
            if (!routine.Active())
            {
                Check(tick>=98 && tick<=100 && sounds==1 && std::abs(g.ball.Y-start.y)<.00001f,
                      "ball returns to the hand after one bounce");
                ++catches;
                break;
            }
            Check(g.BallVisible() && g.ball.Y>.030f && std::abs(g.ball.Y-previous)<.062f,
                  "service ball stays above ground and cannot jump to the hand");
            if (routine.Clock>=ServeBounce::Catch && routine.Clock<ServeBounce::Catch+Dt)
                worst=std::max(worst,std::abs(g.ball.Y-previous-g.ball.Vy*Dt));
            previous=g.ball.Y;
            lowest=std::min(lowest,g.ball.Y);
            highest=std::max(highest,g.ball.Y);
            if (routine.Clock>=ServeBounce::Catch)
            {
                Pose pose;
                pose.Sample(rig,player);
                const Vec palm=pose.joint[12]-routine.PalmOffset();
                const BodyPose body(pose,player);
                const float facing=body.Parts[12].Normal.front.y;
                if (routine.Clock<ServeBounce::Catch+.022f)
                    Check(facing<-.53f,"receive the rebound from above before turning the wrist");
                if (routine.Clock>ServeBounce::End-.018f)
                    Check(facing>.85f,"present the ball on the open palm for the toss");
                Vec hold{(g.ball.X-player.X)*player.Hand,g.ball.Y,g.ball.Z-player.Z};
                if (end) {hold.x=-hold.x;hold.z=-hold.z;}
                Check((palm*player.Scale()-hold).Length()<.001f,"catch aligns with the serving hand");
            }
        }
        Check(!player.Routine.Active(),"repeated bounce input does not interrupt the ball");
        play.Update(bounce,Dt);
        for (int tick=0;tick<280 && !g.Hits;++tick)
        {
            Controls hold;
            auto& input=end ? hold.Second : static_cast<ShotButtons&>(hold);
            if (g.State==Phase::Ready || g.Toss()<g.IdealRelease())
            {
                input.Spin=true;
                if (end) input.Lob=true;
                else input.Slice=true;
            }
            play.Update(hold,Dt);
        }
        Check(!player.Routine.Active() && g.Hits==1 && g.ServeChoice==Stroke::KickSlice &&
              g.Release.Feedback==ServeTiming::Result::Clean,"held serve after the catch uses normal timing");
        ++contacts;
        g.ResetPoint();
        g.SettleServe();
        g.ResetPoint();
        Check(!player.Routine.Active(),"reset clears a ball in flight before a serve");
    }
    Rally cpu;
    cpu.FirstServer=1;
    cpu.ResetPoint();
    int ticks=0,bounces=0;
    while (cpu.State==Phase::Ready && ++ticks<130)
    {
        cpu.Step(Dt,0,0,false,Stroke::Drive);
        bounces+=cpu.Players[1].Routine.Impact>0;
    }
    Check(bounces==1 && ticks>=102 && ticks<=103 && cpu.State==Phase::Toss,"CPU bounces inside normal setup time");
    Session immediate;
    immediate.Lobby=immediate.Openings=false;
    Controls serve;
    serve.NextBounce=serve.Flat=true;
    immediate.Update(serve,Dt);
    Check(immediate.Game.State==Phase::Toss && !immediate.Game.Players[0].Routine.Active(),
          "a shot key starts the serve without a mandatory routine");
    Check(worst<.003f,"service catch has no jump in velocity");
    std::printf("Serve routine %d catches, %d kick-slice deliveries, flight %.3f to %.3f m, catch error %.2f mm\n",
                catches,contacts,lowest,highest,worst*1000);
}
