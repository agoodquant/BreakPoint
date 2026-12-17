#pragma once

void CheckShotJournal()
{
    ShotJournal journal;
    journal.Launch(0,Stroke::Topspin,ContactType::SecondServe,147.7f,false,false);
    journal.Cancel();
    journal.Record(-1.2f,6.1f,Placement::In);
    Check(!journal.Count(),"exclude let");
    journal.Launch(1,Stroke::Slice,ContactType::Backhand,113.6f,true,false);
    journal.Record(2.314f,-9.486f,Placement::In);
    journal.Record(2.4f,-13,Placement::Out);
    Check(journal.Count()==1 && journal[0].X==-231 && journal[0].Depth==949 && journal[0].Pace==114,
          "one first bounce oriented to the away player");
    Check(journal[0].Matches(ShotFilter::Returns) && journal[0].Matches(ShotFilter::Backhand) &&
          !journal[0].Matches(ShotFilter::Forehand) && journal[0].Matches(ShotFilter::Slice),"return filters");
    for (int k=0;k<132;++k)
    {
        journal.Launch(k%2,Stroke::Drive,ContactType::Forehand,float(50+k),false,k%3==1);
        journal.Record(-1.03f,0,Placement::Net);
    }
    Check(journal.Count()==96 && journal[0].Pace==86 && journal[95].Pace==181,"last 96 placements");
    ShotJournal::Data data;
    journal.AppendTo(data);
    ShotJournal restored;
    Check(restored.Read(data,0,data.size()) && restored.Count()==96,"restore full journal");
    ShotJournal::Data copy;
    restored.AppendTo(copy);
    Check(copy==data,"exact placements persisted");
    copy[4]=9;
    Check(!restored.Read(copy,0,copy.size()),"bad player id");
    copy=data;
    copy.pop_back();
    Check(!restored.Read(copy,0,copy.size()),"bad placement count");

    for (int surface=0;surface<3;++surface)
    for (int player=0;player<TourSize;++player)
    {
        Rally game;
        game.Surface=surface;
        game.Players[0]=Player::Select(player);
        game.ResetPoint();
        Serve(game,Stroke::Drive,.4f);
        Check(game.Release.Feedback==ServeTiming::Result::Clean && std::abs(game.Release.Offset)<.02f,
              "release latched at ideal window");
        const float actual=game.Release.Phase;
        for (int i=0;i<600 && !game.bounces && game.State==Phase::InPlay;++i)
            game.Step(Dt,0,0,false,Stroke::Drive);
        Check(actual==game.Release.Phase && game.Journal.Count()==1,"timing persists to first bounce");
        Check(game.Journal[0].Matches(ShotFilter::First) && !game.Journal[0].Matches(ShotFilter::Second),
              "classify first serve");
        if (game.bounces)
            Check(std::abs(game.Journal[0].X*.01f-game.LandingX)<.0051f &&
                  std::abs(game.Journal[0].Depth*.01f-game.LandingZ)<.0051f,"map uses actual flight");
    }

    for (auto result:{ServeTiming::Result::Early,ServeTiming::Result::Late,ServeTiming::Result::Held})
    {
        ServeTiming timing;
        const bool held=result==ServeTiming::Result::Held;
        timing.Register(held?1.f:result==ServeTiming::Result::Early?.41f:.85f,.64f,1.1f,held);
        timing.Register(.64f,.64f,1.1f,false);
        Check(timing.Feedback==result && timing.Quality<.9f,"off-time release cannot be overwritten");
    }
    Session play;
    play.Lobby=false;
    Controls tab;
    tab.Stats=true;
    play.Update(tab,Dt);
    auto hit=[&](MenuAction action)
    {
        MenuLayout ui(play,1920,1080);
        auto rect=ui[action];
        Check(rect.W>0 && rect.H>0,"stats button available");
        auto target=ui.HitTest((rect.X+rect.W*.5f)*ui.Scale,(rect.Y+rect.H*.5f)*ui.Scale);
        Check(target.Action==action,"stats pointer");
        Controls keys;
        target.Apply(keys,play.Setup,true);
        play.Update(keys,Dt);
    };
    hit(MenuAction::ShotMap);
    Check(play.Stats && play.Mapping && play.Filter==ShotFilter::All,"open map");
    hit(MenuAction::PrevFilter);
    Check(play.Filter==ShotFilter::Slice,"cycle filters backwards");
    hit(MenuAction::NextFilter);
    hit(MenuAction::NextFilter);
    Check(play.Filter==ShotFilter::First,"cycle filters forwards");
    hit(MenuAction::ShotMap);
    Check(!play.Mapping && play.Stats,"statistics view");
    hit(MenuAction::Back);
    Check(!play.Stats && !play.Mapping && !play.Paused,"close stats");
    std::puts("Serve release, measurement, shot filters, placement history and stats controls passed");
}
