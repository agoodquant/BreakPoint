#pragma once

void CheckWatchPoints(const Rig& rig)
{
    // A change of tactics can keep the rally playable and still move
    // the last bounce away from the line. Check the actual replay cue.
    for (const auto& cut:FilmCuts)
    {
        if (!cut.Line) continue;
        Session line;
        MatchPilot::Select(line,cut.Surface,cut.Variation);
        line.AutoReplays=true;
        line.Options.Values[Preferences::Highlights]=2;
        Controls start;
        start.Accept=true;
        line.Update(start,0);
        for (int i=0;i<4800 && !line.Highlight.Active();++i)
            line.Update(MatchPilot::Play(line.Game,cut.Variation),Dt);
        Check(line.Highlight.Active(),"line review starts from a scored rally");
        int strikes=0,calls=0;
        for (int i=1;i<133;++i)
        {
            const auto sound=line.Update({},1.f/48);
            strikes+=sound.ReplayHit;
            calls+=sound.ReplayBounce;
        }
        Check(strikes==1 && calls==1 && line.History.LineView(),
              "final shot produces one impact and a close line review");
    }
    for (const auto& cut:PressureCuts)
    {
        MatchCut::Range range;
        Check(cut.Locate(range) && (cut.Contact==0 || (range.Player>=0 && range.LastTick>range.FirstTick)),
              "the featured strike still exists in its match");
    }
    Session play;
    play.MotionRig=&rig;
    play.Load(2821);
    play.Setup.Cursor=Settings::Court;
    play.Camera=2;
    play.Game.Points[1]=9;
    play.Game.ball.Vz=-6.91f;
    play.Matches=32;
    const auto revision=play.Revision;
    const auto original=play.Setup.Options;
    bool night=false;
    WatchPoints desk;
    play.Studio.Index=8;
    play.Studio.Camera=2;
    play.Studio.Trace=true;
    auto click=[&](MenuAction action)
    {
        play.PointerBar=true;
        const MenuLayout menu(play,1280,720);
        const auto& box=menu[action];
        auto target=menu.HitTest((box.X+.5f*box.W)*menu.Scale,(box.Y+.5f*box.H)*menu.Scale);
        Check(target.Action==action,"watch button can be clicked");
        Controls keys;
        target.Apply(keys,play.Setup,true);
        Check(WatchPoints::Handles(play,keys),"route exhibition input");
        return desk.Update(play,keys,0,night);
    };
    auto& view=play.Viewing;
    click(MenuAction::Watch);
    Check(!play.Lobby && view.Index==0 && night && view.End>960,"open a complete night point");
    click(MenuAction::Pause);
    const auto frozen=view.Position;
    desk.Update(play,{},.10f,night);
    Check(frozen==view.Position && view.Paused && play.DisplaySpeed()==0,"hold exact exhibition frame");
    for (int cam=1;cam<=5;++cam)
    {
        click(MenuAction::Camera);
        Check(view.Angle==cam%5 && play.CameraPlayer()==view.Subject(),"switch main, low, high and player cameras");
        Check(play.CameraPlayer()==(cam==4?1:cam==3?0:-1),"camera follows the chosen athlete");
    }
    click(MenuAction::NextHit);
    const auto impact=play.Picture();
    Check(impact.Hits==1 && play.ReplaySeek,"jump to live service contact");
    click(MenuAction::FrameBack);
    Check(play.Picture().Hits==0,"last frame before impact");
    click(MenuAction::FrameForward);
    Check(play.Picture().Ball.Vz==impact.Ball.Vz,"restore the same ball speed");
    const auto seek=click(MenuAction::Timeline);
    Check(std::abs(view.Fraction()-.5f)<.001f && !seek.Contact && !seek.Point && !seek.Rebound,
        "scrubbing the broadcast never scores or plays a hit");
    click(MenuAction::Panels);
    Check(view.Hidden,"clear all overlays");
    click(MenuAction::Panels);
    click(MenuAction::Rate);
    click(MenuAction::Pause);
    const float slow=view.Position;
    desk.Update(play,{},4*Dt,night);
    Check(std::abs(view.Position-slow-2)<.001f && play.DisplaySpeed()==.5f,"watch at half speed");
    for (int i=0;i<3;++i) click(MenuAction::Rate);
    click(MenuAction::PriorShot);
    Check(view.Index==WatchPoints::Count-1,"wrap backwards through the programme");
    click(MenuAction::FollowingShot);
    int balls=0;
    for (int point=0;point<WatchPoints::Count;++point)
    {
        Check(view.Index==point && view.Contacts.size()>=5 && view.Rate()==1,"exhibition point is available");
        const int total=int(view.Contacts.size());
        int strikes=0,scores=0;
        for (int i=0;i<1500 && view.Index==point;++i)
        {
            const auto cue=desk.Update(play,{},4*Dt,night);
            strikes+=cue.Contact;
            scores+=cue.Point;
            if (cue.Contact) Check(play.Game.Hits==strikes,"contact count follows the clock");
            if (point==0 && cue.Contact && strikes==9)
                Check(play.Game.LateReturn && play.Game.LastSpeed<80.f,"defender saves the wide ball late");
            if (point==0 && cue.Contact && strikes==10)
                Check(play.Game.RisingDrive && play.Game.LastSpeed>115.f &&
                      std::abs(play.Game.Players[1].Z)<10.f,"attacker steps inside on the rise");
        }
        Check(view.Index==(point+1)%WatchPoints::Count && scores==1 && strikes==total,
              "auto advance after one complete scored point");
        balls+=strikes;
    }
    using Finish=PointView::Finish;
    const auto position=view.Position;
    const auto watching=play.Game;
    click(MenuAction::Accept);
    Check(view.Stage==Finish::Ready && play.Game.Hits==8 && play.Game.Receiver==0 &&
          play.DisplaySpeed()==0 && play.CameraPlayer()==-1,"watch to playable handoff");
    const auto incoming=play.Game;
    for (int i=0;i<12;++i) desk.Update(play,{},.07f,night);
    Check(play.Game.age==incoming.age && play.Game.ball.Z==incoming.ball.Z && !view.Attempts,
          "opening shot waits for an input");
    click(MenuAction::Accept);
    desk.Update(play,{},.04f,night);
    click(MenuAction::Pause);
    const auto age=play.Game.age;
    desk.Update(play,{},.092f,night);
    Check(view.Stage==Finish::Pause && age>incoming.age && play.Game.age==age,"hold a live finish");
    click(MenuAction::Accept);
    for (int i=0;i<240 && view.Live();++i) desk.Update(play,{},4*Dt,night);
    Check(view.Stage==Finish::Result && view.Wins()==0 && play.Game.LastWinner==1 && !view.FirstSpeed && !view.CanCompare,
          "the original pilot cannot rescue a player who stands still");
    click(MenuAction::Accept);
    Check(view.Stage==Finish::Ready && play.Game.ball.X==incoming.ball.X && play.Game.ball.Vz==incoming.ball.Vz &&
          play.Game.Players[0].VelocityX==incoming.Players[0].VelocityX,"retries preserve incoming movement");
    click(MenuAction::Back);
    Check(!view.Trying() && view.Paused && position==view.Position && play.Game.ball.X==watching.ball.X &&
          play.Game.Hits==watching.Hits,"return to the same instant in the original point");

    // Keyboard only, including the change from running to aiming. The
    // far player must be allowed to play the reply if it is in reach.
    click(MenuAction::Accept);
    for (int i=0;i<WatchPoints::Count;++i)
    {
        Check(view.Index==i && view.Stage==Finish::Ready && view.Wins()==i &&
              !view.Complete(i),"advance to a fresh playable situation");
        const int firstHit=play.Game.Hits;
        int scores=0;
        for (int t=0;t<1200 && view.Stage!=Finish::Result;t+=2)
        {
            const auto keys=play.Game.Hits==firstHit ? FinishControls::At(i,t) : Controls{};
            auto cue=desk.Update(play,keys,2*Dt,night);
            scores+=int(cue.Point);
        }
        Check(view.Stage==Finish::Result && view.Complete(i) && view.Wins()==i+1 &&
              view.FirstSpeed>0 && scores==1,"all six finishes are winnable with ordinary key inputs");
        for (int n=0;n<40;++n) desk.Update(play,{},.065f,night);
        Check(play.DisplaySpeed()==0 && view.Stage==Finish::Result && play.Game.State==Phase::Point &&
              play.Game.Points[0]==1,"results hold without serving the next ball");
        Check(view.CanCompare,"a first reply can be compared");
        const auto result=play.Game;
        click(MenuAction::CompareShot);
        const auto& left=play.Studio;
        const auto& right=play.Partner;
        Check(play.Comparing() && left.Paused && left.Measured() && right.Measured() &&
              left.Impact==right.Impact && left.Seconds()==0 && right.Seconds()==0 &&
              left.End()==right.End() && left.Impact>=40,"open both recordings at contact");
        Check(std::abs(left.Speed-view.FirstSpeed)<.1f && left.Reply().Note.Hitter==0 &&
              right.Reply().Note.Hitter==0 && left.Reply().Hits==firstHit+1 &&
              right.Reply().Hits==firstHit+1,"both comparisons use real first replies");
        if (!i) Check(left.Shot().Kind==Stroke::Drop && !left.Reply().Note.Blocked &&
                      right.Reply().Note.Blocked && right.Speed>60 && right.Speed<66,
                      "distinguish the player's drop shot from the original block");
        click(MenuAction::Trace);
        click(MenuAction::Camera);
        click(MenuAction::FrameBack);
        Check(left.Trace && left.Camera==1 && left.Position()==left.Impact-1 &&
              left.Picture().Hits==firstHit && right.Picture().Hits==firstHit &&
              left.Position()==right.Position(),"inspect the move before contact");
        click(MenuAction::Pause);
        const auto heard=desk.Update(play,{},5*Dt,night);
        Check(heard.ReplayHit && !heard.Contact && !heard.Point && play.DisplaySpeed()==.25f,
              "one synchronized replay impact without a live score");
        click(MenuAction::Timeline);
        click(MenuAction::NextHit);
        Check(left.Seconds()==0 && right.Seconds()==0 && play.DisplaySpeed()==0,"jump to synchronized contacts");
        click(MenuAction::Back);
        Check(view.Stage==Finish::Result && !left.Active() && !right.Active() &&
              play.Game.ball.Z==result.ball.Z && play.Game.Clock==result.Clock &&
              left.Index==8 && left.Camera==2 && left.Trace,"restore result and independent stroke viewer");
        if (i<WatchPoints::Count-1) click(MenuAction::NextHit);
    }
    Check(view.Wins()==WatchPoints::Count && view.Attempts==WatchPoints::Count+1,
          "each challenge can be cleared once per viewing session");
    click(MenuAction::CompareShot);
    click(MenuAction::Restart);
    Check(view.Stage==Finish::Ready && !play.Studio.Active() && !view.CanCompare &&
          view.Wins()==WatchPoints::Count,"retry from comparison clears only the previous recording");
    click(MenuAction::Back);
    click(MenuAction::Back);
    Check(!view.Active() && play.Lobby && !night && play.Camera==2 && play.Setup.Cursor==Settings::Court &&
          play.Setup.Options==original && play.Game.ball.Vz==-6.91f && play.Game.Points[1]==9 &&
          play.Matches==32 && play.Revision==revision,"return to untouched lobby, game and career");
    std::printf("Watch points %d rallies, %d contacts, six playable finishes and paired replays, five cameras and restore passed\n",WatchPoints::Count,balls);
}
