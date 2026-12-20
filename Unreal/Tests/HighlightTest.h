#pragma once
// Included with the other session checks. These synthetic frames isolate
// close calls. The match loop below uses a real serve and playing controls.
void CheckHighlightTiming(int rate,int preference)
{
    // Run a tiebreak with identical input on two courts. One pauses for
    // highlights. Compare both the solved state and the displayed ball.
    Session live,reference;
    MatchPilot::Select(live,1,8);
    MatchPilot::Select(reference,1,8);
    live.Options.Values[Preferences::Highlights]=preference;
    live.AutoReplays=true;
    live.HasCourtside=true;
    Controls start;
    start.Accept=true;
    live.Update(start,Dt);
    reference.Update(start,Dt);
    constexpr int mixed[]={60,75,120,144,48,30,95,59};
    int count=0,closeups=0;
    for (int n=0;n<72000 && live.Game.State!=Phase::Finished;++n)
    {
        const auto keys=MatchPilot::Play(live.Game,8);
        const float elapsed=1.f/(rate?rate:mixed[n%std::size(mixed)]);
        live.Update(keys,elapsed);
        reference.Update(keys,elapsed);
        if (live.Highlight.Active())
        {
            ++count;
            const auto parked=live.Game.Clock;
            const bool feature=live.Highlight.Feature();
            const bool brush=feature && !live.Highlight.Strike(live.History).Players[live.Highlight.Subject].Volley &&
                live.Highlight.Strike(live.History).Players[live.Highlight.Subject].Swing!=Stroke::Drop;
            int cuts=0,hits=0,air=0;
            float duration=0,macro=0;
            MatchMix desk;
            while (live.Highlight.Active() && duration<6)
            {
                const bool atStrings=live.Highlight.AtStrings();
                const auto cue=live.Update({},elapsed);
                if (live.Highlight.AtStrings()!=atStrings)
                {
                    ++cuts;
                    Check(live.ReplaySeek,"cut camera history on entry and release");
                }
                Check(!cue.Contact && !cue.ImpactPulse,"a replay never drives the controller");
                if (feature)
                {
                    if (live.Highlight.AtStrings()) macro+=elapsed;
                    if (cue.ReplayHit)
                        Check(live.Highlight.AtStrings() && live.Highlight.Seconds()==0 &&
                            live.Picture().Response.Strings.Pressure()>.999f,"winner reaches maximum string deflection");
                    desk.Update(live,{},cue,elapsed,[&](MatchMix::Cue sound)
                    {
                        if (!sound.Stroke.Close) return;
                        if (sound.Type==Effect::Air) ++air;
                        else ++hits;
                    });
                }
                duration+=elapsed;
            }
            if (feature)
            {
                ++closeups;
                Check(cuts==2 && macro>.93f && macro<1.24f,"one continuous insert at the strings");
                Check(air==int(brush) && hits==1,"one air pass and one hit on a drive");
            }
            Check(!live.History.Active() && parked==live.Game.Clock,"freeze and return after a highlight");
        }
        const auto& a=live.Game;
        const auto& b=reference.Game;
        Check(a.State==b.State && a.Hits==b.Hits && a.ball.Z==b.ball.Z && a.Clock==b.Clock &&
            a.Points[0]==b.Points[0] && a.Points[1]==b.Points[1],
            "no simulation drift during auto highlights");
        Check(live.Picture().Ball.Z==reference.Picture().Ball.Z,
              "keep the interpolation fraction on return from replay");
    }
    Check(live.Game.State==Phase::Finished && count>=2,"highlights triggered in a regular match");
    Check(preference==3 ? closeups>=2 : !closeups,"show string inserts only on request");
}

void CheckHighlights()
{
    auto record=[](Session& match,float gap,int count)
    {
        match.Lobby=false;
        match.HasCourtside=true;
        auto& g=match.Game;
        g.State=Phase::InPlay;
        g.Points[0]=6;
        g.Server=0;
        g.Receiver=1;
        g.LastSpeed=124;
        g.LastStroke=Stroke::Topspin;
        g.Surface=1;
        for (int n=0;n<count;++n)
        {
            g.Hits=n<count-118 ? 6 : 7;
            g.ball.X=.01f*n;
            g.Response.Landing.Judged=(n==count-66);
            g.Response.Landing.Margin=gap;
            g.Response.Landing.Age=0;
            match.History.Record(g);
        }
        g.State=Phase::Point;
        g.Clock=1.41f;
    };
    auto begin=[](Session& s)
    {
        s.Highlight.Schedule(s.Game,s.History,s.Options[Preferences::Highlights]);
        Check(s.Highlight.Begin(s.Game,s.History),"start automatic replay");
    };
    for (int rate:{30,60,144})
    {
        Session s;
        record(s,.002f,4500);
        begin(s);
        const int samples=s.History.Count();
        const auto before=s.Game.ball;
        int hits=0,landings=0,played=0;
        float fastest=0,slowest=1;
        MatchMix desk;
        for (;s.Highlight.Active() && played<rate*6;++played)
        {
            const auto event=s.Update({},1.f/rate);
            if (event.ReplayHit)
            {
                Check(s.Picture().Hits==7 && s.CameraPlayer()==0,"exact final strike in replay");
                Check(std::abs(s.Picture().Ball.X-43.82f)<.001f,"ring buffer final contact");
            }
            if (event.ReplayBounce)
                Check(s.History.LineView() && s.History.Frozen() && s.CameraPlayer()==-1,"cut to line review");
            if (s.Highlight.Active() && !s.History.LineView())
            {
                fastest=std::max(fastest,s.DisplaySpeed());
                slowest=std::min(slowest,s.DisplaySpeed());
            }
            desk.Update(s,{},event,1.f/rate,[&](MatchMix::Cue cue)
            {
                hits+=cue.Type==Effect::Spin;
                landings+=cue.Type==Effect::ClayBounce;
            });
        }
        Check(played>=rate*3 && played<rate*5 && !s.History.Active(),"replay ends at normal and high refresh");
        Check(hits==1 && landings==1 && fastest>.57f && slowest<.17f,"one strike and bounce, gradual change of speed");
        Check(s.Game.Points[0]==6 && s.Game.Clock==1.41f && s.Game.ball.X==before.X &&
            samples==s.History.Count(),"live match and replay buffer intact");
        s.Highlight.Schedule(s.Game,s.History,1);
        Check(!s.Highlight.Pending(),"avoid back-to-back best point replays");
    }
    for (int variant=0;variant<5;++variant)
    {
        Session shot;
        record(shot,variant==1?.002f:.61f,270);
        auto& game=shot.Game;
        game.ClayFinal=variant!=2;
        game.AutoNear=variant!=3;
        game.LastWinner=variant==4 ? game.Receiver : 1-game.Receiver;
        auto& cut=shot.Highlight;
        cut.Schedule(game,shot.History,3);
        game.Clock=.76f;
        Check(cut.Pending() && !cut.Begin(game,shot.History),"allow the call to finish");
        game.Clock=.80f;
        Check(cut.Begin(game,shot.History)==(variant==0),"reserve the early cut for clear Solana winners");
        if (variant!=0)
        {
            game.Clock=1.4f;
            Check(cut.Begin(game,shot.History),"normal lead-in for line decisions, errors and manual play");
        }
    }
    for (bool inspect:{true,false})
    {
        Session s;
        record(s,.61f,220);
        begin(s);
        s.Update({},Dt);
        MenuLayout layout(s,1920,1080);
        const auto& box=layout[inspect?MenuAction::Replay:MenuAction::Accept];
        const auto pick=layout.HitTest((box.X+8)*layout.Scale,(box.Y+8)*layout.Scale);
        Controls click;
        pick.Apply(click,s.Setup,true);
        const float position=s.History.Position();
        s.Update(click,Dt);
        Check(!s.Highlight.Active() && s.History.Active()==inspect,"mouse inspect or skip");
        if (inspect) Check(s.History.Frozen() && s.History.Position()==position,"exact transfer to manual review");
    }
    Session s;
    record(s,-.002f,240);
    s.Highlight.Schedule(s.Game,s.History,0);
    Check(!s.Highlight.Pending(),"automatic replays disabled");
    s.Game.DoubleFault=true;
    s.Highlight.Schedule(s.Game,s.History,2);
    Check(!s.Highlight.Pending(),"no replay on a double fault");

    for (int preference:{2,3})
    for (int rate:{30,45,60,120,144,0}) CheckHighlightTiming(rate,preference);
    std::printf("Standard and Impact highlights preserve twelve tiebreaks at fixed and variable frame rates\n");
}
