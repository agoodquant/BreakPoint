#pragma once

// Change the match pace from the actual settings screen. It should apply
// to the next point call even when the menu is opened during a walk.
void ChangePace(Session& s,int expected)
{
    Controls config;
    config.Configure=true;
    s.Update(config,0);
    Check(s.Options.Shown,"open match settings");
    const MenuLayout ui(s,1280,720);
    const auto row=ui[MenuAction::PreferencesList];
    const float centre=(float(Preferences::Pace)+.5f)*MenuLayout::PreferenceHeight;
    const auto action=ui.HitTest((row.X+775)*ui.Scale,(row.Y+centre)*ui.Scale);
    Controls press;
    action.Apply(press,s.Setup,true);
    s.Update(press,0);
    Check(press.OptionIndex==Preferences::Pace && s.Options[Preferences::Pace]==expected,
          "pace arrow selects last row");
    s.Update(config,0);
    Check(!s.Options.Shown,"close match settings");
}

void CheckLivePace(const Rig& rig)
{
    int steps=0,skips=0;
    for (auto mode:{Event::Exhibition,Event::Cup,Event::Local,Event::Practice})
    for (bool skip:{false,true})
    {
        Session s;
        s.MotionRig=&rig;
        s.Openings=false;
        s.AutoReplays=false;
        s.Setup.Options={4,7,1,2,0,int(mode)};
        s.Load(9927);
        ChangePace(s,1);
        Controls play;
        play.Accept=true;
        s.Update(play,0);
        if (mode==Event::Cup) s.Update(play,0);
        const auto& g=s.Game;
        const auto atPoint=[&]
        {
            for (int n=0;n<9000 && g.State!=Phase::Point;++n)
                s.Update(MatchPilot::Play(g,7),Dt);
            Check(g.State==Phase::Point && !g.AutoNear && !s.TV.Active(),"reach a regular point call");
        };
        atPoint();
        if (mode==Event::Practice)
        {
            Check(!s.Walking() && g.InPractice(),"continuous setting keeps practice intervals");
            for (int n=0;n<162 && g.State==Phase::Point;++n) s.Update({},Dt);
            Check(g.State==Phase::Ready && g.CompletedFeeds==1,"quick restart for drills");
            continue;
        }
        Check(s.Walking() && !s.ReplaySeek,"walk on human point");
        const int revision=s.CupRevision;
        Check(mode!=Event::Cup || (s.SavedCup.Available && revision>=2),"cup saves on the call");
        for (int t=0;t<264;++t) s.Update({},Dt);
        Check(s.Walking() && g.Players[0].Walking && g.Players[1].Walking,"players keep walking past quick cut");
        ChangePace(s,0);
        Check(s.Walking(),"menu change preserves current walk");
        Controls held;
        held.Flat=held.Second.Flat=true;
        if (skip)
        {
            const MenuLayout ui(s,1280,720);
            const auto button=ui[MenuAction::Accept];
            Check(button.W>0 && !ui[MenuAction::Broadcast].W,"ordinary walk offers Next serve");
            const auto action=ui.HitTest((button.X+19)*ui.Scale,(button.Y+10)*ui.Scale);
            action.Apply(held,s.Setup,true);
            Check(held.Accept,"skip walk by mouse");
            ++skips;
        }
        int walk=0;
        do
        {
            s.Update(held,Dt);
            Check(++walk<1020,"walk finishes");
        } while (s.Walking());
        steps+=walk;
        Check((skip ? walk==1 : walk>1) && s.ReplaySeek==skip && g.State==Phase::Ready &&
              !g.ReturnWalk.Enabled && !g.loose && g.Points[0]+g.Points[1]==1 &&
              revision==s.CupRevision,"arrive once, with a fresh ball and correct score");
        if (mode==Event::Local)
        {
            held.Accept=false;
            for (int t=0;t<30;++t) s.Update(held,Dt);
            Check(g.State==Phase::Ready && g.Server==1,"held key cannot force the far player's toss");
            held.Second.Flat=false;
            s.Update(held,Dt);
            held.Second.Flat=true;
            s.Update(held,Dt);
            Check(g.State==Phase::Toss,"fresh serve independent of held near key");
        }
        else
        {
            atPoint();
            Check(!s.Walking(),"quick setting applies to the next result");
            int ticks=0;
            while (g.State==Phase::Point && ++ticks<270) s.Update({},Dt);
            Check(ticks>=252 && ticks<=253 && s.ReplaySeek && g.State==Phase::Ready,"quick mode keeps restart timing");
        }
    }
    std::printf("Point pace %d extra ticks, %d mouse skips, exhibition, cup, local and practice passed\n",steps,skips);
}

// Launch a real serve on both sides of the centre line. Supply only
// the final bounce so each stance sees the same three line decisions.
// In particular, run across the court before the fault is called.
void CheckRetryPace()
{
    constexpr float dt=Session::Step;
    int returns=0,skips=0;
    float largest=0;
    for (int server:{0,1})
    for (int half:{0,1})
    for (int kind:{0,1,2}) // first fault, first let, second let
    for (int pace:{0,1,2}) // quick, continuous, skip
    for (int player=0;player<TourSize;++player)
    {
        Session s;
        s.Openings=s.AutoReplays=false;
        s.Setup.Options={player,(player+5)%TourSize,player%3,1,2,int(Event::Local)};
        s.Options.Values[Preferences::Pace]=int(pace>0);
        s.Load(9927+player);
        Controls k;
        k.Accept=true;
        s.Update(k,0);
        auto& g=s.Game;
        g.FirstServer=server;
        g.Score[0]=half;
        g.ResetPoint();
        g.SecondServe=kind==2;
        const int direction=server ? -1 : 1;
        const int side=g.side;
        const auto& p=g.Players[server];
        k={};
        auto& buttons=server ? k.Second : static_cast<ShotButtons&>(k);
        buttons.Horizontal=float(direction*side);
        for (int n=0;n<58;++n) s.Update(k,dt);
        buttons.Flat=true;
        s.Update(k,dt);
        for (int n=0;n<200 && g.State==Phase::Toss;++n)
        {
            buttons.Flat=g.Toss()<g.IdealRelease();
            s.Update(k,dt);
        }
        const float start=p.X;
        Check(g.State==Phase::InPlay && g.service && std::abs(start)>2.44f,"serve from a wide mark");
        buttons.Flat=false;
        buttons.Forward=1;
        buttons.Horizontal=-buttons.Horizontal;
        for (int n=0;n<31;++n) s.Update(k,dt);
        Check(g.State==Phase::InPlay && std::abs(p.X-start)>.14f,"move before service decision");
        g.Cord=kind!=0;
        g.ball={-1.1f*direction*side,.041f,(kind?5.01f:7.02f)*direction,0,-5.f,8.f*direction};
        k={};
        const auto events=s.Update(k,dt);
        Check(events.Fault && !events.Point && g.State==Phase::Retry && g.Let==(kind!=0) &&
              s.Walking()==(pace>0) && !g.Points[0] && !g.Points[1],"serve decision keeps the point live");
        int ticks=0;
        while (g.State==Phase::Retry)
        {
            Check(++ticks<=1200,"retry returns to the line");
            k.Accept=pace==2 && ticks==98;
            const float x=p.X,z=p.Z;
            s.Update(k,dt);
            if (pace==1 && g.State==Phase::Ready)
                largest=std::max(largest,std::hypot(x-p.X,z-p.Z));
        }
        Check(g.State==Phase::Ready && g.Server==server && g.side==side && p.X==start &&
              g.SecondServe==(kind!=1) && g.FirstAttempts[server]==int(kind==0) &&
              !g.Doubles[server] && s.ReplaySeek==(pace!=1),"retry at original mark with correct attempt");
        Check(pace==2 ? ticks==98 : pace==1 ? ticks>300 : ticks==165,"retry duration and skip");
        if (pace==2) ++skips;
        ++returns;
    }
    Check(largest<.001f,"continuous retry has no jump");
    std::printf("Service mark %d retries, %d skips, largest continuous reset %.3f mm\n",returns,skips,1000*largest);
}
