#pragma once

void CheckServeLens(const Rig& rig)
{
    for (int id=0;id<TourSize;++id)
    {
        StrokeStudio view;
        view.Prepare(id,(id+1)%TourSize,2,8,&rig);
        view.ToggleDirector();
        for (bool hidden:{true,false})
        for (int tick=0;tick<=view.End();++tick)
        {
            view.Hidden=hidden;
            view.Clock=float(tick);
            if (!view.Director.Cut(view.Seconds())) continue;
            const auto sample=view.Picture();
            const auto camera=ImpactLens::Compose(view,rig,sample,{});
            const Vec ray=camera.Eye-camera.Focus;
            const float keep=CourtsideLens::ClearFraction(camera.Focus,ray,true);
            const Vec forward=ray.Unit()*-1.f;
            const Vec up=(Vec{0,1,0}-forward*forward.y).Unit();
            const float fov=CourtsideLens::Reframe(camera.Fov,keep);
            const auto elevation=[&](Vec point)
            {
                const Vec d=point-camera.Focus-ray*keep;
                return d.Dot(up)/(d.Dot(forward)*std::tan(fov*Pi/360)*.5625f);
            };
            const auto& p=sample.Players[0];
            Check(elevation({p.X,0,p.Z})>(hidden?-.92f:-.74f),"keep the stance above the frame edge and timeline");
            const auto& b=sample.Ball;
            if (tick<view.Impact)
                Check(elevation({b.X,b.Y+BallMotion::Radius,b.Z})<(hidden?.90f:.78f),"keep the whole toss below the top bar");
        }
    }
}

Controls InspectionKey(const Session& match,MenuAction action)
{
    Controls click;
    for (int width:{1024,1280,1920,2560})
    {
        const MenuLayout menu(match,float(width),width==1024 ? 768.f : width==1280 ? 720.f : 1080.f);
        const auto box=menu[action];
        auto button=menu.HitTest((box.X+box.W*.5f)*menu.Scale,(box.Y+box.H*.5f)*menu.Scale);
        Check(box.W>0 && button.Action==action,"impact viewer control is clickable");
        button.Apply(click,match.Setup,true);
    }
    return click;
}

void CheckPointInspection(const Rig& rig)
{
    CheckServeLens(rig);
    Session match;
    match.MotionRig=&rig;
    match.HasCourtside=true;
    match.Load(811);
    match.PointerBar=true;
    match.Studio.Index=8;
    match.Studio.Trace=true;
    match.Studio.Camera=2;
    WatchPoints desk;
    bool night=false;
    auto& view=match.Viewing;
    auto& lab=match.Studio;
    auto& lens=match.Inspection;
    auto press=[&](MenuAction action){return desk.Update(match,InspectionKey(match,action),0,night);};
    press(MenuAction::Watch);
    int examined=0,ends=0;
    float worst=0;
    for (int point=0;point<WatchPoints::Count;++point)
    {
        Check(view.Index==point,"point order in match viewer");
        const int count=int(view.Contacts.size());
        press(MenuAction::Pause);
        press(MenuAction::NextHit);
        const float at=view.Position;
        const auto picture=match.Picture();
        press(MenuAction::ImpactCam);
        Check(lens.Active() && lens.Count()==count && lab.Director.Enabled && !lab.Trace && !lab.Paused &&
              lab.Position()==0 && !match.Comparing(),"isolated recording opens at the start of its windup");
        for (int i=0;i<count;++i)
        {
            const int who=lab.Subject;
            ends|=1<<who;
            Check(lens.Number()==i+1 && match.CameraPlayer()==who && lab.Measured(),"follow the recorded swing");
            const auto& hit=lab.Reply();
            const auto& player=hit.Players[who];
            Check(hit.Note.Hitter==who && hit.Response.Strings.Hitter==who &&
                  hit.Response.Strings.Age==0 && hit.Hits==i+1 && lab.Identity()==player.Identity,
                  "number, profile and contact come from the same physics tick");
            const auto silent=press(MenuAction::NextHit);
            Check(lab.Seconds()==0 && lab.Paused && !silent.ReplayHit && match.Picture().Ball.X==hit.Ball.X,
                  "silent seek lands exactly on the recorded shot");
            const auto& centre=lab.Measure(lab.Impact).Strings;
            const Vec ball{hit.Ball.X,hit.Ball.Y,hit.Ball.Z};
            Check((centre-ball).Length()<.001f,"far and near samples agree with the original contact");
            if (player.Motion==1 && player.Swing==Stroke::Topspin && !player.Volley &&
                player.Preparation>.95f && player.HitWidth<.4f && player.HitDepth>.34f)
            {
                const float end=who ? -1.f : 1.f;
                const float carry=(lab.Measure(lab.Impact+1).Strings.z-lab.Measure(lab.Impact-1).Strings.z)*end;
                Check(carry>.096f,"a prepared topspin at the hip still drives through the ball");
            }
            const auto close=ImpactLens::Compose(lab,rig,hit,{});
            Check((close.Focus-ball).Length()<.01f && (close.Focus-close.Eye).Length()>.86f,
                  "macro focus remains on the selected string bed");
            for (int sample=-16;sample<=72;++sample)
            {
                lab.Clock=lab.Impact+sample*.0005f*lab.Hz;
                const auto scene=match.Picture();
                const auto& p=scene.Players[who];
                const auto& impact=scene.Response.Strings;
                if (!impact.Active(who)) continue;
                Pose posed;
                posed.Sample(rig,p);
                const auto response=RacketFlex::Sample(impact,p,posed,scene.Ball,who==1);
                if (sample>=0) worst=std::max(worst,response.Ball.Shift.Length());
            }
            ++examined;
            press(MenuAction::FollowingShot);
        }
        Check(lens.Number()==1 && !lab.Paused,"cycle to the opening delivery");
        press(MenuAction::PriorShot);
        Check(lens.Number()==count,"step back to the last hit");
        press(MenuAction::Camera);
        press(MenuAction::Rate);
        press(MenuAction::Trace);
        press(MenuAction::FollowingShot);
        Check(lab.Trace && lab.Director.WholeSwing && lab.Director.Speed==2,"keep settings while changing hits");
        press(MenuAction::ImpactCam);
        Check(!lab.Active() && !lens.Active() && lab.Trace && lab.Camera==2 && lab.Index==8 &&
              !lab.Director.Enabled && view.Position==at && view.Paused &&
              match.Picture().Ball.Z==picture.Ball.Z && match.Game.Hits==picture.Hits,
              "resume exact point and leave the practice viewer alone");
        press(MenuAction::Replay);
        press(MenuAction::NextHit);
        const auto follow=view.Focus;
        const float before=view.Position;
        press(MenuAction::ImpactCam);
        Check(follow.Number==lens.Number() && follow.Hitter==lab.Subject,"inspect the current shot inside slow replay");
        int air=0,contact=0;
        for (int frame=0;frame<360 && lab.Clock<lab.End();++frame)
        {
            const auto sound=desk.Update(match,{},1.f/48,night);
            air+=sound.Sweep[lab.Subject];
            contact+=sound.ReplayHit;
            Check(!sound.Sweep[1-lab.Subject] && !sound.Contact && !sound.Point,"replay audio cannot score");
        }
        Check(contact==1 && air==1,"one approach and impact for a recorded return");
        press(MenuAction::Back);
        Check(view.Focus.Active() && view.Position==before && view.Focus.Number==follow.Number,
              "return from inspection to the same slow replay");
        press(MenuAction::Replay);
        Controls next;
        next.Row=1;
        desk.Update(match,next,0,night);
    }
    Check(worst<.065f && ends==3,"release the actual ball without overtaking a soft block");
    std::printf("Recorded impacts: %d, both baselines, peak visual adjustment %.2f mm\n",examined,worst*1000);
}

void CheckMatchInspection(const Rig& rig)
{
    Session s;
    s.MotionRig=&rig;
    s.HasCourtside=true;
    MatchPilot::Select(s,0,82);
    Controls start;
    start.Accept=true;
    s.Update(start,0);
    s.Game.SettleServe();
    for (int i=0;i<4800 && s.Game.State!=Phase::Point;++i)
        s.Update(MatchPilot::Play(s.Game,82),Session::Step);
    auto& tape=s.History;
    Controls review;
    review.Review=true;
    s.Update(review,0);
    Check(tape.Active() && tape.FinalContact()>2 && tape.SeekFrame(tape.FinalContact()-2),"open a saved match");
    s.Update(InspectionKey(s,MenuAction::Trace),0);
    const auto position=tape.Position();
    const auto shot=s.Picture();
    const auto match=s.Game;
    const int frames=tape.Count();
    const int hitter=tape.Recorded(tape.FinalContact()).Note.Hitter;
    s.Update(InspectionKey(s,MenuAction::ImpactCam),0);
    Check(s.Inspection.Active() && s.Inspection.Number()==s.Inspection.Count() &&
          s.Studio.Subject==hitter && hitter==1,"nearest opponent shot selected from instant replay");
    for (int i=0;i<500;++i) s.Update({},1.f/60);
    s.Update(InspectionKey(s,MenuAction::Panels),0);
    Controls exit;
    exit.Back=true;
    s.Update(exit,0);
    Check(!s.Studio.Hidden && s.Inspection.Active(),"first escape brings back hidden controls");
    s.Update(exit,0);
    Check(!s.Inspection.Active() && tape.Active() && tape.Frozen() && s.Analysis.Active() &&
          position==tape.Position() && tape.Count()==frames && shot.Ball.Z==s.Picture().Ball.Z &&
          s.Game.Points[0]==match.Points[0] && s.Game.Points[1]==match.Points[1] &&
          s.Game.Clock==match.Clock && s.Game.Hits==match.Hits,"restore paused paths and actual match");
    s.Update(review,0);
    Check(!tape.Active() && !s.Studio.Active(),"exit replay to play");
    s.Game.Clock=1.4f;
    for (bool skip:{true,false})
    {
        s.Highlight.Schedule(s.Game,tape,3);
        Check(s.Highlight.Begin(s.Game,tape) && s.Highlight.Feature(),"winning shot has a camera replay");
        for (int n=0;n<120 && !s.Highlight.AtStrings();++n) s.Update({},1.f/60);
        Check(s.Highlight.AtStrings() && s.CameraPlayer()==hitter,"insert sees the correct end of the court");
        auto wide=ImpactLens::Winner(s.Highlight,tape,rig,s.Picture(),{});
        Check(wide.Fov<37 && (wide.Focus-wide.Eye).Length()<2.1f,"direct a recorded winner");
        const auto time=tape.Position();
        s.Update(InspectionKey(s,MenuAction::ImpactCam),0);
        Check(s.Inspection.Active() && s.Studio.Subject==hitter,"take control of the winner");
        s.Update(exit,0);
        Check(!s.Inspection.Active() && s.Highlight.AtStrings() && tape.Position()==time,"return to the exact close-up");
        s.Update(skip ? exit : review,0);
        Check(!s.Highlight.Active() && tape.Active()!=skip,"skip or switch to the full replay");
        if (!skip)
        {
            Check(tape.Frozen() && tape.Position()==time,"park manual review at the same instant");
            s.Update(review,0);
        }
    }
}
