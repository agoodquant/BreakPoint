#pragma once

// Check the same solved clips as F4, including held poses and backwards
// seeks. Measurements are made in handedness-neutral rig space.
void CheckPursuit(const Rig& rig)
{
    int clips=0,steps=0;
    Player change;
    change.Motion=2;
    change.Backhand=1;
    change.PrepareGrip(Stroke::Slice);
    change.HeldTime=.3f;
    change.SwingTime=-.058f;
    change.PrepareGrip(Stroke::Lob);
    Check(!change.TwoHands() && change.Swing==Stroke::Lob,"late lob keeps a slice grip");
    change.SwingTime=-.23f;
    change.PrepareGrip(Stroke::Topspin);
    Check(change.TwoHands(),"change hands while there is time to prepare");
    for (int id=0;id<TourSize;++id)
    {
        for (int end:{-1,1})
        for (int direction:{-1,1})
        {
            auto p=Player::Select(id);
            p.Z=-end*11.9f;
            p.VelocityX=3.08f*end*direction*p.Hand;
            p.Run=.616f;
            p.Alert=1;
            p.Stride=.32f;
            for (int k=-28;k<=20;++k)
            {
                ReadyStep::Advance(p,true,-k*Dt,false,0,Dt);
                Pose pose;
                pose.Sample(rig,p);
                if (k==0)
                {
                    Check(std::min(pose.joint[6].y,pose.joint[9].y)>.108f,"move through the split step");
                    Check(pose.joint[15].z>pose.joint[1].z+.243f,"ready grip in front on a moving split");
                    ++steps;
                }
            }
        }

        for (int surface=0;surface<3;++surface)
        for (int i=0;i<StrokeStudio::Count;++i)
        {
            StrokeStudio feed;
            const auto route=StrokeStudio::Shots[i].Path;
            if (route==Route::Set) continue;
            feed.Prepare(id,(id+1)%TourSize,surface,i,&rig);
            auto sample=[&](int ticks)
            {
                feed.Contact();
                feed.StepBy(ticks);
                Pose pose;
                pose.Sample(rig,feed.Picture().Players[0]);
                return pose;
            };
            const Pose strike=sample(0);
            const auto hitter=feed.Picture().Players[0];
            if (route==Route::Wide)
            {
                const float wing=hitter.Motion==1 ? 1.f : -1.f;
                Check(hitter.Steps.Load>.67f && std::abs(hitter.VelocityX)<1.f,
                    "outside leg stays loaded after braking");
                Check(strike.joint[9].x-strike.joint[6].x>.79f && strike.joint[0].y<.774f,
                    "running shot has a low, wide base");
                Check(std::abs(strike.joint[9].z-strike.joint[6].z)<.315f,
                    "brake without crossing the feet");
                const auto up=sample(15);
                const float light=std::min(up.joint[6].y,up.joint[9].y);
                if (surface==0) Check(light>.129f,"unweight both shoes on a hard-court recovery");
                if (surface==1) Check(light<.121f,"stay low through a clay slide");
                sample(-28);
                const auto chase=feed.Picture();
                sample(36);
                const auto recovery=feed.Picture();
                Check((hitter.X-chase.Players[0].X)*wing*hitter.Hand>.64f &&
                      recovery.Players[0].VelocityX*wing*hitter.Hand< -2.84f,
                      "chase outwards and recover inwards on both wings");
                const auto again=sample(0);
                for (int joint:{0,6,9,12,15})
                    Check((again.joint[joint]-strike.joint[joint]).Length()<.0001f,"restore the loaded pose on seek");
            }
            if (route==Route::Close)
            {
                const auto planted=sample(11);
                Check(strike.joint[6].y>.139f && strike.joint[6].z>strike.joint[9].z+.28f,
                    "low forehand volley in mid-stride");
                Check(planted.joint[6].y<.1f && planted.joint[9].y>.158f && planted.joint[6].z>strike.joint[6].z,
                    "front shoe lands and rear heel clears behind the volley");
            }
            if (route==Route::Receive)
            {
                const auto split=sample(-55);
                Check(std::min(split.joint[6].y,split.joint[9].y)>.106f &&
                    hitter.Preparation<.60f,"split before a short return swing");
            }
            ++clips;
        }
        StrokeStudio slice;
        slice.Prepare(id,(id+1)%TourSize,0,3,&rig);
        slice.Contact();
        Pose cut;
        cut.Sample(rig,slice.Picture().Players[0]);
        Check(cut.bone[1].front.x<-.79f,"stay side-on through a sliced backhand");
        for (int i:{6,7})
        {
            StrokeStudio volley;
            volley.Prepare(id,(id+1)%TourSize,0,i,&rig);
            volley.Contact();
            Pose hit;
            hit.Sample(rig,volley.Picture().Players[0]);
            const int lead=i==6 ? 6 : 9;
            Check(hit.joint[lead].z>hit.joint[15-lead].z+.284f &&
                  hit.joint[lead].y>hit.joint[15-lead].y+.041f,
                  "opposite foot leads on both volley wings");
        }
    }
    std::printf("Pursuit %d moving splits and %d moving study clips passed\n",steps,clips);
}

void CheckCourtCoverage()
{
    for (int sign:{-1,1})
    {
        Player hitter=Player::Select(1);
        hitter.X=sign*4.1f;
        hitter.Z=12.6f;
        CourtCoverage cover;
        cover.Start(hitter,0,3,-sign*3.67f,-9.72f,false);
        Check(cover.X*sign>.34f && cover.X*sign<.97f,
            "guard a wide crosscourt reply behind the baseline");
        for (int i=0;i<42;++i) cover.Recover(hitter,Dt,false);
        const float running=std::abs(hitter.VelocityX);
        Check(running>4.1f,"push back from outside the singles line");
        for (int i=0;i<18;++i) cover.Recover(hitter,Dt,true);
        Check(std::abs(hitter.VelocityX)<running-2.36f,"check the run before reading the reply");
        Player rival=Player::Select(0);
        rival.X=sign*.61f;
        rival.Z=-12.25f;
        rival.VelocityX=-5.45f*sign;
        ShotPlan plan{Stroke::Drive,-.84f*sign};
        hitter.SwingTime=-.31f;
        cover.Commit(plan,hitter,rival,3);
        Check(!cover.Chosen,"wait for the last look during a full turn");
        hitter.SwingTime=-.138f;
        cover.Commit(plan,hitter,rival,3);
        Check(cover.Chosen && plan.Direction*sign>.71f,"play behind an early recovery");
        const float committed=plan.Direction;
        rival.VelocityX*=-1;
        rival.X*=-1;
        cover.Commit(plan,hitter,rival,3);
        Check(plan.Direction==committed,"cannot retarget the forward swing");
        cover.Chosen=false;
        hitter.Preparation=.33f;
        cover.Commit(plan,hitter,rival,3);
        Check(plan.Direction==committed,"no last-second redirection from a rushed block");
    }
}

void CheckPulse()
{
    Session match;
    match.Lobby=false;
    auto& g=match.Game;
    g.Score[0]=6;
    g.Score[1]=5;
    g.ResetPoint();
    Check(g.Pulse.Stakes==1.f && !g.Pulse.Peak,"begin a match point in a quiet stadium");
    auto& p=g.Players[0];
    p.VelocityX=7.7f;
    p.HitWidth=1.28f;
    for (int i=0;i<60;++i) g.Pulse.Advance(g.Players,Dt);
    g.Pulse.Strike(p,0,3,.53f,true,false);
    const float save=g.Pulse.Surprise;
    Check(save>.65f && p.Effort>.28f && g.Pulse.Attention>.32f,"sustained scramble earns one reaction");
    g.Pulse.Strike(p,0,4,.39f,true,false);
    Check(!g.Pulse.Surprise,"suppress repeated gasps");
    const auto live=Moment(g);
    p.VelocityX=0;
    for (int i=0;i<650;++i) g.Pulse.Advance(g.Players,Dt);
    Check(g.Pulse.Energy<.01f && g.Pulse.Attention<live.Attention,"tension settles on a slow ball");
    const auto between=Moment::Blend(live,Moment(g),.5f);
    Check(between.Attention<live.Attention && between.Attention>g.Pulse.Attention,
        "replay records the stands with the point");
    g.Pulse.Finish(11,false);
    Check(g.Pulse.Response>.72f,"hard-won match point gets a bigger response");
    MatchMix mix;
    Cues events;
    events.Contact=true;
    events.Surprise=save;
    events.Split[1]=true;
    int gasp=0,applause=0,land=0;
    auto listen=[&](MatchMix::Cue cue)
    {
        gasp+=cue.Type==Effect::Hush;
        applause+=cue.Type==Effect::Ovation || cue.Type==Effect::Crowd;
        land+=cue.Type==Effect::Step;
    };
    g.State=Phase::InPlay;
    mix.Update(match,{},events,Dt,listen);
    Check(gasp==1 && !applause && land==1,"split landing and breath without live applause");
    match.Paused=true;
    mix.Update(match,{},events,Dt,listen);
    Check(gasp==1 && land==1,"no repeated live cues on pause");
    match.Paused=false;
    g.State=Phase::Point;
    events={};
    events.Point=true;
    mix.Update(match,{},events,Dt,listen);
    Check(applause==1,"applause after the score");
    g.ResetPoint();
    Check(g.Pulse.Attention==0 && g.Pulse.Response==0 && !p.Effort,"new point clears the reaction");
}
