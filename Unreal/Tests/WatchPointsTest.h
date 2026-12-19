#pragma once

void CheckShotFocus(WatchPoints& desk,Session& play,bool& night)
{
    auto& view=play.Viewing;
    const int index=view.Index;
    const auto start=play.Picture();
    const float original=view.Position;
    const int angle=view.Angle;
    Controls look,next;
    look.Review=true;
    next.NextHit=true;
    for (int rate:{30,60,144})
    {
        desk.Update(play,look,0,night);
        for (int hit=0;hit<int(view.Contacts.size());++hit)
        {
            if (hit)
            {
                desk.Update(play,look,0,night);
                for (int k=0;k<hit;++k) desk.Update(play,next,0,night);
            }
            const auto zoom=view.Focus;
            Check(zoom.Number==hit+1 && zoom.Impact==view.Contacts[hit] &&
                  play.CameraPlayer()==zoom.Hitter && zoom.BallSpeed>0 && play.ReplaySeek,
                  "the courtside replay follows the actual hitter");
            float closest=1.f;
            int contacts=0;
            const int budget=rate*5;
            for (int frame=0;frame<budget && view.Focus.Active();++frame)
            {
                const float before=view.Position;
                closest=std::min(closest,play.DisplaySpeed());
                const auto sound=desk.Update(play,{},1.f/rate,night);
                if (sound.Contact)
                {
                    ++contacts;
                    Check(play.Game.Hits==hit+1 && play.Game.LastSpeed==zoom.BallSpeed,
                          "one clean sound at the selected hit");
                }
                if (view.Focus.Active())
                    Check(view.Position>before && view.Position<=zoom.Last &&
                          view.Position-before<=120.f/rate+.002f,"the close replay advances without a hitch");
            }
            Check(contacts==1 && closest>=.169f && closest<.18f,"slow only at the selected impact");
            Check(!view.Focus.Active() && play.ReplaySeek && view.Position==original &&
                  view.Index==index && view.Angle==angle && !view.Paused && play.Game.ball.Z==start.Ball.Z,
                  "the court returns to the same running picture");
        }
    }
}

void CheckWatchPoints(const Rig& rig)
{
    // A change of tactics can keep the rally playable and still move
    // the last bounce away from the line. Check the actual replay cue.
    for (const auto& cut:FilmCuts)
    {
        if (!cut.Line) continue;
        Session line;
        line.MotionRig=&rig;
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
        const auto position=line.History.Position();
        line.Update(InspectionKey(line,MenuAction::ImpactCam),0);
        Check(line.Inspection.Active() && line.Inspection.Number()==line.Inspection.Count(),
              "inspect the deciding strike from the line review");
        for (int i=0;i<300;++i) line.Update({},1.f/60);
        line.Update(InspectionKey(line,MenuAction::Back),0);
        Check(line.Highlight.Active() && line.History.LineView() && line.History.Position()==position,
              "return to the exact line call with the highlight still running");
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
    for (int cam=1;cam<=PointView::Angles;++cam)
    {
        click(MenuAction::Camera);
        Check(view.Angle==cam%PointView::Angles && play.CameraPlayer()==view.Subject(),"switch main, low, high, player and tracking cameras");
        if (cam==PointView::Rail) Check(play.Camera==BaselineLens::Tracking,"watch from the rail");
        Check(play.CameraPlayer()==(cam==4?1:cam==3?0:-1),"camera follows the chosen athlete");
    }
    click(MenuAction::NextHit);
    const auto impact=play.Picture();
    Check(impact.Hits==1 && play.ReplaySeek,"jump to live service contact");
    click(MenuAction::FrameBack);
    Check(play.Picture().Hits==0,"last frame before impact");
    const auto previous=play.Picture();
    view.Position+=.5f;
    desk.Update(play,{},0,night);
    const auto halfway=play.Picture();
    Check(halfway.Hits==0 && std::abs(halfway.Ball.Y-previous.Ball.Y)>.001f &&
          std::abs(halfway.Ball.Y-.5f*(previous.Ball.Y+impact.Ball.Y))<.0001f,
          "slow motion advances all the way to the service frame");
    view.Position-=.5f;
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
    const auto longPoint=view.Contacts;
    Check(longPoint.size()==24 && view.End>35/Dt && !night,
          "watch a full clay rally from serve to put-away");
    Controls track;
    track.Track=track.Camera=true;
    desk.Update(play,track,0,night);
    click(MenuAction::Rate);
    click(MenuAction::Pause);
    for (int i=0;i<22;++i) click(MenuAction::NextHit);
    click(MenuAction::FrameBack);
    const auto at=view.Position;
    const auto before=play.Picture();
    click(MenuAction::Replay);
    Check(view.Focus.Number==22 && !view.Paused && view.Angle==4,"replay the nearest hit on pause");
    click(MenuAction::NextHit);
    Check(view.Focus.Number==23 && view.Angle==3,"move to the next hitter at the other end");
    Controls seekStrike;
    seekStrike.Scrub=view.Fraction(float(view.Focus.Impact));
    desk.Update(play,seekStrike,0,night);
    Check(view.Paused && std::abs(view.Position-view.Focus.Impact)<.001f,"seek the close-up at impact");
    click(MenuAction::FrameBack);
    Check(view.Position==longPoint[22]-1,"step back inside the replay");
    click(MenuAction::Replay);
    Check(!view.Focus.Active() && view.Paused && view.Angle==PointView::Rail && view.Rate()==.5f &&
          view.Position==at && play.Game.ball.Z==before.Ball.Z,"return to the paused tracking view exactly");
    desk.Update(play,track,0,night);
    for (int i=0;i<3;++i) click(MenuAction::Rate);
    click(MenuAction::FollowingShot);
    int balls=0;
    for (int point=0;point<WatchPoints::Count;++point)
    {
        Check(view.Index==point && view.Contacts.size()>=5 && view.Rate()==1,"exhibition point is available");
        const int total=int(view.Contacts.size());
        CheckShotFocus(desk,play,night);
        int strikes=0,scores=0;
        if (point==6) Check(view.Contacts==longPoint,"prefetched and manual recordings match");
        bool buffered=false;
        for (int i=0;i<1500 && view.Index==point;++i)
        {
            if (view.Position>=view.End) buffered=desk.Buffered((point+1)%WatchPoints::Count);
            const auto cue=desk.Update(play,{},4*Dt,night);
            strikes+=cue.Contact;
            scores+=cue.Point;
            if (cue.Contact) Check(play.Game.Hits==strikes,"contact count follows the clock");
            if (point==0 && cue.Contact && strikes==9)
                Check(play.Game.LateReturn && play.Game.LastSpeed<80.f,"defender saves the wide ball late");
            if (point==0 && cue.Contact && strikes==10)
                Check(play.Game.RisingDrive && play.Game.LastSpeed>115.f &&
                      std::abs(play.Game.Players[1].Z)<10.f,"attacker steps inside on the rise");
            if (point==6 && cue.Contact && strikes==23)
                Check(play.Game.LateReturn && play.Game.LastLead<.15f && play.Game.LastSpeed<70,
                      "late preparation leaves a short reply at the end of a long rally");
            if (point==6 && cue.Contact && strikes==24)
                Check(play.Game.RisingDrive && play.Game.LastSpeed>140 &&
                      std::abs(play.Game.Players[1].Z)<8.f,"attack the short ball from inside the court");
        }
        Check(buffered,"next point is fully prepared before the cut");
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
              view.FirstSpeed>0 && scores==1,"all finishes are winnable with ordinary key inputs");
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
        if (i==6) Check(firstHit==22 && left.Shot().Kind==Stroke::Drop && !left.Reply().Note.Blocked &&
                        right.Reply().Note.Blocked && right.Speed<70,
                        "compare the winning change of pace with the late forehand on shot 23");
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
    std::printf("Watch points %d rallies, %d contacts, prefetch and playable finishes with paired replays, six cameras and restore passed\n",WatchPoints::Count,balls);
}
