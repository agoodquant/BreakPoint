#pragma once

void CheckReactionLens()
{
    Session match;
    match.Lobby=false;
    match.HasCourtside=match.AutoReplays=true;
    match.Game.State=Phase::Point;
    match.Game.LastWinner=1;
    match.Game.Clock=.51f;
    Check(match.ReactionSide()==-1,"stay on court for the bounce");
    match.Game.Clock=1.02f;
    Check(match.ReactionSide()==1 && match.CameraPlayer()==1,"follow the point winner");
    match.Game.Fault=true;
    Check(match.ReactionSide()==0,"watch the miss after an error");
    match.Game.Practice=Exercise::Serve;
    Check(match.ReactionSide()==-1,"stay on the drill");
    match.Game.Practice=Exercise::None;
    match.Options.Values[Preferences::Highlights]=0;
    Check(match.ReactionSide()==-1,"respect the broadcast setting");
    match.Options.Values[Preferences::Highlights]=1;
    for (int camera=1;camera<BaselineLens::Count;++camera)
    {
        match.Camera=camera;
        Check(match.ReactionSide()==-1,"keep the requested gameplay angle");
    }

    int frames=0,cuts=0;
    // Test both sides, the widest ball and a player right on top of the net.
    // A brief walk crosses the lens's shoulder-selection threshold.
    for (int who=0;who<TourSize;++who)
    for (int side:{0,1})
    for (float lane:{-6.f,-2.4f,0.f,2.4f,6.f})
    for (float depth:{.8f,5.f,13.6f})
    {
        ReactionLens lens;
        Player p=Player::Select(who);
        CourtsideLens prior{};
        for (int i=0;i<=84;++i)
        {
            p.X=lane*(1-.205f*i/84);
            p.Z=(side ? 1.f : -1.f)*(depth+(11.8f-depth)*.12f*i/84);
            p.RestTime=.69f+float(i)/60;
            const auto frame=lens.Update(p,side,1.f/60,!i);
            const HarbourTest::CourtProjection project({frame.Eye,frame.Focus,frame.Fov});
            const auto head=project({p.X,1.96f*p.Scale(),p.Z});
            const auto hand=project({p.X+.43f,.91f*p.Scale(),p.Z});
            Check(head.y>.018f && head.y<.35f && head.x>.31f && head.x<.69f &&
                  hand.x>.12f && hand.x<.88f && hand.y<.97f,"keep face and gesture in frame");
            Check(std::abs(frame.Eye.x)<10.25f && std::abs(frame.Eye.z)<17.6f &&
                  frame.Eye.y>1.2f,"camera clear of court boards");
            if (i) Check((frame.Eye-prior.Eye).Length()<.12f,"no flip while walking");
            prior=frame;
            ++frames;
        }
        const auto hold=lens.Update(p,side,0,false);
        Check((hold.Eye-prior.Eye).Length()<.00001f,"hold the reaction when paused");
    }

    for (auto previous:{Phase::Point,Phase::Retry})
    for (int camera=0;camera<BaselineLens::Count;++camera)
    for (int rate:{30,45,60,90,120,144,240})
    {
        Session s;
        s.Lobby=false;
        s.Camera=camera;
        s.Game.State=previous;
        s.Game.Clock=previous==Phase::Point ? 2.099f : 1.369f;
        s.Game.Players[0].X=-4.55f;
        s.Game.Players[0].Z=-1.4f;
        s.Game.Hits=previous==Phase::Point ? 6 : 1;
        s.Update({},1.f/rate);
        Check(s.Game.State==Phase::Ready && s.ReplaySeek && !s.Picture().Hits,
              "cut to first frame of new service stance");
        s.Update({},1.f/rate);
        Check(!s.ReplaySeek,"cut once per reset");
        ++cuts;
    }
    std::printf("Between points: %d camera frames and %d service resets\n",frames,cuts);
}
