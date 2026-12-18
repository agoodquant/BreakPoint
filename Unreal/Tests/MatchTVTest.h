#pragma once

// Exercise a net retreat, both singles sidelines and a short shuffle for
// every frame and handedness. Measure the rendered poses in court space.
void CheckTVWalk(const Rig& rig)
{
    int poses=0,longest=0;
    float reset=0,slide=0,largest=0;
    for (int index=0;index<TourSize;++index)
    for (int path=0;path<6;++path)
    {
        Rally g;
        g.Players[0]=Player::Select(index);
        g.Players[1]=Player::Select((index+7)%TourSize);
        g.AutoNear=true;
        g.ResetPoint();
        g.ReturnWalk.Enabled=true;
        g.State=Phase::Point;
        g.Score[0]=g.Points[0]=path%3;
        g.LastWinner=path%2;
        g.Fault=path%3==1;
        g.Hits=7;
        Vec last[2][17]{},pad[2][2]{};
        bool planted[2][2]{};
        for (int side:{0,1})
        {
            auto& p=g.Players[side];
            p.ServingStance=false;
            p.Alert=0;
            p.X=path==5?.01f:path==0?.11f:path<3?6.51f:-4.36f;
            const float depth=path==5?11.5f:path==0?1.62f:path%3==1?4.77f:13.f;
            p.Z=side?depth:-depth;
            p.VelocityX=path<3?-2.7f:2.7f;
            p.VelocityZ=side?-4.7f:4.7f;
        }
        for (int tick=0;g.State!=Phase::Ready;++tick)
        {
            Check(tick<1200,"both sides reach the service line in ten seconds");
            g.Step(Dt,0,0,false,Stroke::Drive);
            for (int side:{0,1})
            {
                auto& p=g.Players[side];
                BodyPose::Record(rig,p);
                Pose actual;
                actual.Sample(rig,p);
                const Vec base=FootPlant::Origin(p);
                const Frame turn=Frame::Torso(p.WalkYaw);
                for (int n=0;n<17;++n)
                {
                    const Vec world=(base+turn.Apply(actual.joint[n]))*p.Scale();
                    const float jump=(world-last[side][n]).Length();
                    Check(std::isfinite(jump),"finite walk pose");
                    if (tick>0 && p.RestTime>.6f) largest=std::max(largest,jump);
                    if (g.State==Phase::Ready) reset=std::max(reset,jump);
                    last[side][n]=world;
                }
                for (int foot:{0,1})
                {
                    const auto contact=Footfall::Point(p,foot);
                    const bool down=p.Steps.Shoe[foot].Gap<.002f;
                    if (down && planted[side][foot] && p.RestTime>.63f)
                        slide=std::max(slide,(contact-pad[side][foot]).Length());
                    pad[side][foot]=contact;
                    planted[side][foot]=down;
                    const int leg=foot?7:4;
                    Check((actual.joint[leg+2]-actual.joint[leg]).Length()<.882f,"leg stays within reach");
                }
                Check((actual.StringCentre()+actual.bone[16].up*.171f).y>=0,"racket stays above the surface");
                ++poses;
            }
            longest=std::max(longest,tick);
        }
    }
    std::printf("TV walk %d poses, max step %.2f cm, loaded foot %.2f mm, reset %.3f mm, longest %.2f s\n",
                poses,100*largest,1000*slide,1000*reset,longest*Dt);
    Check(largest<.078f && slide<.0035f && reset<.001f,"continuous walk, load transfer and service stance");
}

void CheckTVSkip()
{
    Session s;
    TVExample::Select(s);
    Controls open;
    open.Broadcast=true;
    s.Update(open,0);
    for (int t=0;t<3600 && !s.Walking();++t)
        s.Update(TVExample::Input(s),Dt);
    Check(s.Walking() && s.TV.Queued(),"entry queued before walk");
    const int total=s.Game.Points[0]+s.Game.Points[1];
    const MenuLayout ui(s,1920,1080);
    const auto rect=ui[MenuAction::Accept];
    const auto target=ui.HitTest((rect.X+12)*ui.Scale,(rect.Y+9)*ui.Scale);
    Controls skip;
    target.Apply(skip,s.Setup,true);
    s.Update(skip,Dt);
    Check(s.TV.Playing() && s.TV.AtLine(s.Game) && s.ReplaySeek && !s.Game.AutoNear,"skip honours reserved point");
    Check(total==1 && s.Game.Points[0]+s.Game.Points[1]==1,"skip preserves result");
}

// The renderer and slow replays can take a different number of frames
// on different screens. The same computer players must still produce
// exactly the same sequence of shots, faults and point winners.
void CheckTVTiming()
{
    using EventStamp=std::array<int,5>;
    int matches=0,points=0,hits=0,replays=0,frames=0;
    for (int format=0;format<4;++format)
    {
        std::vector<EventStamp> expected;
        for (int hz:{30,45,60,144,240})
        {
            Session s;
            s.Setup.Options={2*format,(2*format+5)%TourSize,format%3,format,format,0};
            s.Load(9927+200*format);
            s.HasCourtside=s.AutoReplays=true;
            s.Options.Values[Preferences::Highlights]=2;
            Controls start;
            start.Broadcast=true;
            s.Update(start,0);
            const auto& g=s.Game;
            std::vector<EventStamp> events;
            int played=0,idle=0;
            while ((g.State!=Phase::Finished || s.Highlight.Active()) && played<1200)
            {
                const bool showing=s.Highlight.Active();
                const auto cue=s.Update({},1.f/hz);
                ++frames;
                if (!showing && s.Highlight.Active())
                {
                    if (!replays)
                    {
                        const MenuLayout ui(s,1280,720);
                        const auto& rect=ui[MenuAction::Broadcast];
                        const auto hit=ui.HitTest((rect.X+8)*ui.Scale,(rect.Y+8)*ui.Scale);
                        Controls click;
                        hit.Apply(click,s.Setup,true);
                        const float when=g.Clock;
                        s.Update(click,0);
                        Check(s.TV.Queued() && s.Highlight.Active(),"reserve a TV point during slow motion");
                        s.Update(click,0);
                        Check(!s.TV.Queued() && s.Highlight.Active() && g.Clock==when,"cancel without skipping replay");
                    }
                    ++replays;
                }
                Check(g.AutoNear && s.TV.Active() && !s.Lobby && !s.Revision,"continuous TV exhibition");
                if (cue.Contact)
                {
                    events.push_back({1,g.Hits,g.Receiver,int(g.LastSpeed+.5f),int(g.LastStroke)});
                    ++hits;
                }
                if (cue.Fault) events.push_back({2,g.Server,int(g.Let),g.Hits,0});
                if (cue.Point)
                {
                    idle=0;
                    ++played;
                    events.push_back({3,g.LastWinner,g.Points[0],g.Points[1],g.Hits});
                }
                Check(++idle<hz*180,"TV did not stall between points");
            }
            if (g.State!=Phase::Finished || played!=g.Points[0]+g.Points[1])
                std::printf("TV format %d at %d Hz recorded %d scores for %d-%d, sets %d-%d\n",
                            format,hz,played,g.Points[0],g.Points[1],g.Sets[0],g.Sets[1]);
            Check(g.State==Phase::Finished && played>0 && played==g.Points[0]+g.Points[1],"all TV points scored once");
            if (expected.empty()) expected=events;
            else Check(expected==events,"TV shots and outcomes independent of display refresh");
            points+=played;
            ++matches;
        }
    }
    Check(replays>0,"automatic TV replays were included");
    std::printf("TV timing %d matches, %d points, %d hits, %d highlights, %d frames at 30 to 240 Hz\n",
                matches,points,hits,replays,frames);
}

// Exercise both the real menu hitboxes and the controller/keyboard path.
// Switching sides or restarting must never give away a point or a record.
void CheckMatchTV(const Rig& rig)
{
    Session s;
    auto& game=s.Game;
    auto& tv=s.TV;
    s.MotionRig=&rig;
    s.HasCourtside=true;
    s.Setup.Options={0,7,0,2,0,0};
    s.Load(9927);
    s.Matches=19; s.Wins=12; s.Titles=3; s.BestRally=6;
    const auto tap=[&](bool Controls::*field)
    {
        Controls key;
        key.*field=true;
        s.Update(key,0);
    };
    const auto button=[&](float width=1280,float height=720)
    {
        MenuLayout ui(s,width,height);
        const MenuRect area=ui[MenuAction::Broadcast];
        Controls key;
        if (area.W>0)
        {
            const auto action=ui.HitTest((area.X+area.W*.5f)*ui.Scale,(area.Y+area.H*.5f)*ui.Scale);
            action.Apply(key,s.Setup,true);
            Check(key.Broadcast && !key.Accept,"match TV has its own clickable button");
        }
        return key;
    };
    for (const auto mode:{Event::Cup,Event::Local,Event::Practice})
    {
        s.Setup.Options[Settings::Mode]=int(mode);
        s.Load(9927);
        tap(&Controls::Broadcast);
        Check(s.Lobby && !tv.Active() && !game.AutoNear && !button().Broadcast,"TV only offers exhibitions");
    }
    s.Setup.Options[Settings::Mode]=int(Event::Exhibition);
    s.Load(9927);
    Check(button(1024,768).Broadcast && button(3440,1440).Broadcast,"TV fits narrow and wide menus");
    s.Update(button(),0);
    Check(!s.Lobby && tv.Active() && tv.AtLine(game) && game.AutoNear && game.Computer(1),"both sides are live");
    Check(!MenuLayout(s,1280,720)[MenuAction::Bounce].W,"no manual bounce during automatic serve");
    s.Update(button(),0);
    Check(tv.Playing() && !game.AutoNear && game.Computer(1),"join immediately before first toss");
    s.Update(button(),0);
    Check(!tv.Playing() && !tv.Queued() && game.AutoNear,"hand back before first toss");
    tap(&Controls::Panels);
    Check(s.Unobstructed() && !button().Broadcast,"clean match TV view has no invisible click target");
    tap(&Controls::Panels);
    s.Options.Values[Preferences::Counter]=1;
    Check(button().Broadcast && MenuLayout(s,1280,720)[MenuAction::Broadcast].Y>140,"counter clear of TV button");
    tap(&Controls::Back);
    tap(&Controls::Broadcast);
    Check(s.Paused && !tv.Playing() && !button().Broadcast,"no entry while paused");
    tap(&Controls::Pause);
    const auto until=[&](auto predicate,bool play=false)
    {
        for (int i=0;i<7200 && !predicate();++i)
            s.Update(play ? MatchPilot::Play(game,7) : Controls{},Session::Step);
        Check(predicate(),"TV point progressed within a minute");
    };
    until([&] {return game.State==Phase::InPlay && game.Hits>=2;});
    const int hits=game.Hits;
    const auto ball=game.ball;
    s.Update(button(),0);
    Check(tv.Queued() && game.AutoNear && game.Hits==hits && ball.Z==game.ball.Z,"join waits without rewinding");
    tap(&Controls::Broadcast);
    Check(!tv.Queued() && game.AutoNear,"cancel queued point");
    tap(&Controls::Broadcast);
    until([&] {return game.State==Phase::Point;});
    Check(tv.Queued() && !tv.Playing() && game.AutoNear && s.History.Available(),"booking survives score");
    tap(&Controls::Review);
    Check(s.History.Active(),"watch last rally from TV");
    tap(&Controls::Broadcast);
    Check(tv.Queued() && s.History.Active(),"review cannot cancel booking");
    tap(&Controls::Review);
    until([&] {return tv.Playing();});
    Check(!s.ReplaySeek,"camera continues through the end of the walk");
    Check(game.Server==1 && !game.AutoNear && tv.AtLine(game) && !game.SecondServe,"entry on next first serve");
    until([&] {return game.State==Phase::InPlay && game.Hits>=2;},true);
    tap(&Controls::Broadcast);
    Check(tv.Playing() && !game.AutoNear && !button().Broadcast,"no swap while playing");
    until([&] {return game.State==Phase::Point;},true);
    Check(game.Points[0]+game.Points[1]==2 && game.AutoNear && !tv.Playing() && !tv.Queued(),"one point then watch again");

    // Ask to serve on the fourth point. Ignore an old stroke carried
    // through the walk, then accept a fresh press with no extra wait.
    until([&] {return game.State==Phase::Point && game.Points[0]+game.Points[1]==3;});
    tap(&Controls::Broadcast);
    Controls held;
    held.Flat=true;
    for (int t=0;t<480 && !tv.Playing();++t) s.Update(held,1.f/30);
    s.Update(held,1.f/30);
    Check(tv.Playing() && tv.AtLine(game) && !game.Server,"held stroke cannot launch next automatic handoff");
    s.Update({},Session::Step);
    s.Update(held,Session::Step);
    Check(game.State==Phase::Toss && !tv.AtLine(game),"new stroke starts serve");
    s.MotionRig=nullptr;
    for (int t=0;t<14400 && game.State!=Phase::Finished;++t)
        s.Update(tv.Playing() ? MatchPilot::Play(game,7) : Controls{},1.f/45);
    Check(game.State==Phase::Finished && game.Best>=2 && !tv.CanSwitch(game),"automatic exhibition can finish");
    Check(s.Matches==19 && s.Wins==12 && s.Titles==3 && s.BestRally==6 && !s.CupRevision && !s.Revision,"no career changes");
    tap(&Controls::Accept);
    Check(game.State==Phase::Ready && tv.Active() && game.AutoNear && !game.Hits,"watch rematch");
    tap(&Controls::Broadcast);
    tap(&Controls::Pause);
    tap(&Controls::Restart);
    Check(tv.Active() && game.AutoNear && !s.Paused,"restart as viewer");
    tap(&Controls::Back);
    tap(&Controls::Back);
    Check(s.Lobby && !tv.Active() && !game.AutoNear,"leave TV");
    tap(&Controls::Accept);
    tap(&Controls::Broadcast);
    Check(!s.Lobby && !game.AutoNear && !tv.Active(),"ordinary play never becomes automatic");

    for (bool manual:{false,true})
    for (bool second:{false,true})
    {
        tv.Begin(game,true);
        game.State=Phase::Ready;
        game.SecondServe=false;
        if (manual) tv.Switch(game);
        game.State=Phase::Toss;
        tv.Step(game,Phase::Ready);
        if (!manual) tv.Switch(game);
        game.State=Phase::Retry;
        tv.Step(game,Phase::Toss);
        game.State=Phase::Ready;
        game.SecondServe=second;
        tv.Step(game,Phase::Retry);
        Check(tv.Playing()==manual && tv.Queued()!=manual && !tv.AtLine(game) && game.AutoNear!=manual,
              "let and second serve belong to the same player");
    }
    std::printf("Match TV: entry, cancellation, return, serve, replay, let, fault, rematch and record passed\n");
}
