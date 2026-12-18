#pragma once

// Replay a real rally. Check both ends of the court, the contact tick,
// half-turn of the far player and last-frame seek without resimulating.
void CheckMatchPaths(const Rig& rig)
{
    Session s;
    s.MotionRig=&rig;
    s.HasCourtside=true;
    Controls k;
    k.Accept=true;
    s.Update(k,0);
    k={};k.Flat=true;
    for(int i=0;i<950 && s.Game.Hits<4;++i)
    {
        auto& g=s.Game;
        k={};
        if(i==0) k.Flat=true;
        if(g.State==Phase::Toss) k.Flat=g.Toss()<g.IdealRelease();
        if(g.Hits==2)
        {
            const auto& p=g.Players[0];
            const float gap=g.TargetX-Sign(g.TargetX)*.5f-p.X;
            k.Flat=g.ball.Z-p.Z<1.5f;
            if (!k.Flat && std::abs(gap)>.12f) k.Horizontal=float(Sign(gap));
        }
        s.Update(k,Session::Step);
    }
    auto& tape=s.History;
    const auto& path=s.Analysis;
    const auto z=s.Game.ball.Z,clock=s.Game.Clock;
    const int count=tape.Count();
    Check(s.Game.Hits>=2 && tape.Available(),"real serve and return on tape");
    k={};k.Review=true;
    s.Update(k,0);
    for(auto dims:{std::pair{1280,720},std::pair{1024,768},std::pair{1920,1080},std::pair{2560,1080}})
    {
        MenuLayout view(s,float(dims.first),float(dims.second));
        const auto& box=view[MenuAction::Trace];
        auto target=view.HitTest((box.X+box.W/2)*view.Scale,(box.Y+box.H/2)*view.Scale);
        Check(target.Action==MenuAction::Trace && box.W>0,"replay path button is reachable");
    }
    k={};k.Trace=true;
    s.Update(k,Session::Step);
    int impacts=0;
    for(int shot=0;shot<s.Game.Hits;++shot)
    {
        const auto at=tape.Read(s.Game);
        const int side=shot%2;
        Check(path.InRange() && path.Hitter==side && path.Now==path.Impact() && path.Seconds()==0 &&
              s.CameraPlayer()==side && tape.Frozen(),"swing review follows the recorded hitter");
        const auto& ball=at.Ball;
        const auto& measure=path.Measure(path.Now);
        Check((measure.Strings-Vec{ball.X,ball.Y,ball.Z}).Length()<.019f,"recorded contact aligns on both baselines");
        const float speed=BallMotion::Length(ball.Vx,ball.Vy,ball.Vz)*3.6f;
        Check(std::abs(path.Speed-speed)<.001f && path.Spin>0 && path.RacketSpeed(path.Now)>1,
              "compare measured swing speed to the recorded launch");
        if(!shot) Check(at.Note.Lead>.7f && at.Note.Release==ServeTiming::Result::Clean,"review records serve release");
        else Check(at.Note.Lead>=0 && path.TurnTarget>.1f,"review keeps setup at contact");
        ++impacts;
        k={};k.FrameStep=-6;s.Update(k,0);
        // The playhead is integral. The float conversion of six steps can
        // differ by one ULP from constant-folding the whole 50 ms interval.
        Check(path.Now==path.Impact()-6 && std::abs(path.Seconds()+.05f)<1.e-8f,
              "frame steps preserve the time relative to impact");
        k={};k.FrameStep=6;s.Update(k,0);
        k={};k.NextHit=true;s.Update(k,0);
    }
    Check(path.Hitter==0 && path.Seconds()==0,"review path wraps to the first contact");
    k={};k.NextBounce=true;s.Update(k,0);
    Check(!path.Active() && tape.LineView(),"line decision closes the path before placing the ball");
    k={};k.NextHit=true;s.Update(k,0);
    k={};k.Trace=true;s.Update(k,0);
    Check(path.Active(),"reopen analysis");
    k={};k.Back=true;s.Update(k,Session::Step);
    Check(!tape.Active() && !path.Active() && tape.Count()==count && s.Game.ball.Z==z && s.Game.Clock==clock,
          "return to the same live frame without advancing match or replay");
    std::printf("Replay traces verified at %d actual contacts on both baselines\n",impacts);
}
