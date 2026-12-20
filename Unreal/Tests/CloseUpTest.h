#pragma once

void CheckPlayerLens(const Rig& rig)
{
    Session match;
    match.MotionRig=&rig;
    match.HasCourtside=match.AutoReplays=true;
    match.Openings=false;
    match.Options.Values[Preferences::Highlights]=3;
    Controls open;
    open.Solana=true;
    match.Update(open,0);
    for (int i=0;i<6000 && !match.Highlight.Active();++i) match.Update({},Session::Step);
    const int reply=match.PlayerContact(),who=match.CameraPlayer();
    auto& tape=match.History;
    const int winner=tape.FinalContact();
    Check(match.AtPlayer() && who==1 && reply>=24 && winner>=reply+61 && tape.Recorded(reply).Note.Hitter==who,
          "the first Solana exchange holds for the shot before the winner");
    const auto parked=match.Game.Clock;
    // Verify the on-air insert and the peak of the next shot, including
    // their independent impact events. This is real match playback.
    auto air=match;
    int first=0,second=0;
    for (int i=0;i<1100 && air.Highlight.Active();++i)
    {
        const auto cue=air.Update({},Session::Step);
        Check(!cue.Contact && !cue.ImpactPulse && air.Game.Clock==parked,"no live time or rumble on the insert");
        if (!cue.ReplayHit) continue;
        if (air.AtPlayer())
        {
            Check(air.CameraPlayer()==who && air.Highlight.Seconds()==0,"clean reply contact on the face camera");
            ++first;
        }
        else
        {
            Check(air.CameraPlayer()!=who && air.Highlight.AtStrings(),"cut on to the winner at the strings");
            ++second;
        }
    }
    Check(first==1 && second==1 && !air.History.Active(),"return to play with each hit heard once");
    const auto click=[&](MenuAction action)
    {
        MenuLayout view(match,1280,720);
        const auto area=view[action];
        const auto hit=view.HitTest((area.X+area.W*.5f)*view.Scale,(area.Y+area.H*.5f)*view.Scale);
        Check(area.W && area.H && hit.Action==action,"an unobstructed replay button");
        Controls input;
        hit.Apply(input,match.Setup,true);
        match.Update(input,0);
    };
    click(MenuAction::Replay);
    Check(match.AtPlayer() && !match.Highlight.Active() && tape.Frozen() && match.PlayerContact()==reply,
          "inspect the reply at the current time");
    click(MenuAction::ImpactCam);
    Check(match.Inspection.Active() && match.Studio.Subject==who,"open the reply, not the later winner");
    Controls leave;
    leave.ImpactCam=true;
    match.Update(leave,0);
    Check(match.AtPlayer() && tape.Frozen(),"return from strings to the close-up");
    click(MenuAction::Camera);
    Check(!match.AtPlayer() && match.Courtside,"return to the shoulder camera");
    click(MenuAction::PlayerCam);
    Check(match.AtPlayer() && match.CameraPlayer()==who,"enter the player shot with a click");
    Check(tape.SeekFrame(reply),"find previous contact");
    click(MenuAction::NextHit);
    Check(match.AtPlayer() && match.CameraPlayer()!=who && match.PlayerContact()==winner,"follow the next hitter");

    CloseUpLens lens;
    int moments=0;
    for (int k=0;k<tape.Count();++k)
    {
        const int side=tape.Recorded(k).Note.Hitter;
        if (side<0) continue;
        Check(tape.SeekFrame(k) && match.CameraPlayer()==side,"a seek chooses the recorded player");
        const float size=tape.Recorded(k).Players[side].Scale();
        lens.Prepare(tape,k,side,rig);
        const auto key=lens.Performance(k+.25f);
        const auto shot=lens.Compose(k+.25f,size,false);
        Check(lens.Active() && !lens.Changed(k,side) && key.Initialized,"pre-roll the eyes for each close-up");
        for (int n=-21;n<=29;++n)
        {
            const auto now=lens.Compose(float(k+n),size,true);
            const auto next=lens.Compose(float(k+n)+.5f,size,true);
            const auto ray=now.Eye-now.Focus;
            const float height=ray.Length()*std::tan(now.Fov*Pi/360.f)*9.f/16.f*2.f;
            Check(height>.39f && height<.68f && ray.Length()>4.9f && (now.Eye-next.Eye).Length()<.065f,
                  "smooth long lens and stable headroom across the drive");
            ++moments;
        }
        lens.Clear();
        Check(!lens.Active() && lens.Changed(k,side),"discard camera state on cut");
        lens.Prepare(tape,k,side,rig);
        const auto same=lens.Performance(k+.25f);
        Check((shot.Eye-lens.Compose(k+.25f,size,false).Eye).Length()<.00001f && same.Yaw==key.Yaw &&
              same.Actions.Weights==key.Actions.Weights && same.Blink==key.Blink,"repeatable after scrubbing");
    }
    click(MenuAction::PlayerCam);
    Check(!match.AtPlayer() && tape.Frozen(),"leave the facial shot without advancing time");
    click(MenuAction::Replay);
    Check(!tape.Active() && !match.AtPlayer() && match.Game.Clock==parked,"back to the parked score");
    std::printf("Player replay passed at %d times on the recorded point\n",moments);
}
