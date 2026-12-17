#pragma once

// Run the full draw through the same menu targets as a real mouse click.
void CheckCupRecovery()
{
    using Action=MenuAction;
    int recovered=0;
    for (int mode=0;mode<4;++mode)
    for (int athlete=0;athlete<TourSize;++athlete)
    {
        Session play;
        play.Setup.Options={athlete,(athlete+3)%TourSize,athlete%3,2,mode,int(Event::Cup)};
        play.Load(91000+athlete);
        auto click=[&](Action which)
        {
            MenuLayout ui(play,2560,1440);
            auto rect=ui[which];
            Check(rect.H!=0 && rect.W!=0,"cup button present");
            Controls input;
            auto target=ui.HitTest((rect.X+.5f*rect.W)*ui.Scale,(rect.Y+.5f*rect.H)*ui.Scale);
            Check(target.Action==which,"draw hit test");
            target.Apply(input,play.Setup,true);
            play.Update(input,Dt);
        };
        click(Action::Accept);
        Check(play.ShowingDraw() && !play.HasSavedCup() && play.Lobby,"preview only");
        click(Action::Back);
        Check(!play.ShowingDraw() && !play.HasSavedCup(),"back from preview");
        click(Action::Accept);
        click(Action::Accept);
        Check(play.HasSavedCup() && !play.Lobby && !play.ShowingDraw(),"cup entered");

        auto& g=play.Game;
        for (int i=0;i<317;++i) g.contactError.NextDouble();
        for (int i=0;i<121;++i) g.random.NextDouble();
        if (mode==3)
        {
            for (int i=0;i<24;++i) Check(!g.Award(0),"set one");
            for (int i=0;i<24;++i) Check(!g.Award(1),"set two");
        }
        g.Hits=2;
        g.State=Phase::InPlay;
        g.Receiver=0;
        g.ball={-4.43f,.041f,-8.f,1.3f,-5.f,-8.f};
        g.FastestServe[0]=201.68f;
        g.Journal.Launch(1,Stroke::Drive,ContactType::Forehand,143.f,false,false);
        const int revision=play.Revision;
        play.Update({},Dt);
        Check(g.State==Phase::Point && play.Revision==revision+1,"autosave completed point");
        const auto stored=play.SavedCup.Encode();
        CupCheckpoint restored;
        Check(restored.Decode(stored) && restored.Encode()==stored,"checkpoint round trip");
        for (size_t i=0;i<stored.size();++i)
        {
            auto torn=stored;
            torn[i]^=4;
            Check(!restored.Decode(torn) && restored.Encode()==stored,"changed record rejected atomically");
            torn.resize(i);
            Check(!restored.Decode(torn) && restored.Encode()==stored,"truncated checkpoint rejected");
        }
        auto stale=stored;
        stale[2]=TourSize;
        stale.back()=CupCheckpoint::Checksum(stale,stale.size()-1);
        Check(!restored.Decode(stale),"bad roster value rejected");
        const auto expected=g.random.NextDouble();
        const auto expectedContact=g.contactError.NextDouble();
        const int expectedServer=g.ServerForPoint(),points=g.Points[0];
        play=Session{};
        play.Load(1757);
        Check(play.SavedCup.Decode(stored),"new session load");
        click(Action::ResumeCup);
        Check(play.Resuming() && play.Lobby && !play.Setup.IsCup(),"preview saved draw without changing setup");
        click(Action::Back);
        click(Action::ResumeCup);
        click(Action::Accept);
        Check(!play.Lobby && play.Setup.IsCup() && g.Players[0].Identity==athlete &&
              g.Players[1].Identity==(athlete+3)%TourSize && g.State==Phase::Ready,"resume same players");
        Check(g.Points[0]==points && g.Server==expectedServer && g.Score[0]==1 &&
              std::abs(g.FastestServe[0]-201.68f)<.01f,"resume current point and serve speed");
        Check(g.Journal.Count()==1 && g.Journal[0].Pace==143 && g.Journal[0].Result==Placement::Out,
              "restore shot map");
        Check(expected==g.random.NextDouble() && expectedContact==g.contactError.NextDouble(),"resume random streams");
        Check(g.Sets[0]==int(mode==3) && g.Sets[1]==int(mode==3),"resume deciding set");
        Controls pause;
        pause.Pause=true;
        play.Update(pause,Dt);
        click(Action::Draw);
        Check(play.ShowingDraw() && play.Paused,"show bracket in pause");
        click(Action::Back);
        click(Action::Back);
        Check(play.Lobby && play.HasSavedCup(),"save survives setup");
        click(Action::Accept);
        click(Action::Accept);
        Check(play.ReplaceCup && play.SavedCup.Encode()==stored,"new draw confirms replacement");
        click(Action::Back);
        click(Action::Back);
        Check(play.Lobby && !play.ShowingDraw() && play.SavedCup.Encode()==stored,"cancel replacing save");
        click(Action::ResumeCup);
        click(Action::Accept);
        g.Score[1]=g.RegularGame()?3:6;
        if (g.SetPlay()) g.Games[1]=g.ShortSet ? 2 : 5;
        g.Hits=3; g.State=Phase::InPlay; g.Receiver=1;
        g.ball={4.48f,.041f,8.f,-.3f,-4.f,9.f};
        play.Update({},Dt);
        Check(g.State==Phase::Finished && play.Cup.Champion()!=athlete && play.Cup.Champion()>=0 &&
              !play.HasSavedCup() && play.Titles==0 && play.Matches==1,"complete draw after elimination");
        Check(restored.Decode(play.SavedCup.Encode()) && !restored.Available,"erase finished run");
        ++recovered;
    }
    std::printf("Cup save, draw, interruption, elimination and resume passed in %d configurations\n",recovered);
}
