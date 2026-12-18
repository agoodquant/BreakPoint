#pragma once

void CheckShotPlayback(const Rig& rig)
{
    int samples=0,contacts=0;
    for (const auto& cut:{FilmCuts[3],FilmCuts[4],FilmCuts[5],FilmCuts[6],FilmCuts[7],FilmCuts[8],
                         FilmCuts[11],FilmCuts[13],FilmCuts[15],PressureCuts[1],PressureCuts[2],
                         PressureCuts[3],PressureCuts[5],PressureCuts[6],PressureCuts[8],
                         PressureCuts[9],PressureCuts[10],PressureCuts[11]})
    {
        MatchCut::Range window;
        const bool routine=cut.Contact>5;
        Check(cut.Locate(window,routine) && window.Player>=0,"find the slow motion contact");
        Session play;
        play.MotionRig=&rig;
        MatchPilot::Select(play,cut.Surface,cut.Variation);
        Controls enter;
        enter.Accept=true;
        play.Update(enter,0);
        if (routine) play.Game.SettleServe();
        int solved=0;
        while (solved<window.FirstTick)
        {
            play.Update(MatchPilot::Play(play.Game,cut.Variation),Dt);
            ++solved;
        }
        ShotPlayback movie;
        AudioTrack sound;
        int count=0;
        int tick=-1;
        const int duration=(window.LastTick-window.FirstTick)*cut.Slow;
        Moment previous(play.Game);
        for (int u=0;u<duration;++u)
        {
            Controls keys;
            const auto cues=movie.Advance(play,cut,window,solved,keys);
            sound.Tick(u,play,keys,cues);
            const auto sample=movie.Picture(play,cut);
            const int phase=u%cut.Slow+1;
            const Moment current(play.Game);
            const auto expected=Moment::Blend(previous,current,float(phase)/cut.Slow);
            Check(solved==window.FirstTick+1+u/cut.Slow &&
                  std::abs(sample.Ball.X-expected.Ball.X)<.0001f &&
                  std::abs(sample.Ball.Z-expected.Ball.Z)<.0001f &&
                  std::abs(sample.Ball.Y-expected.Ball.Y)<.0001f &&
                  std::abs(sample.Players[window.Player].Steps.Tempo-
                           expected.Players[window.Player].Steps.Tempo)<.00001f,
                  "slow camera reads the entire subframe including flight and footwork");
            Check(cues.Contact==(phase==cut.Slow && current.Hits>previous.Hits),
                  "one impact cue when the shot becomes visible");
            if (cues.Contact && current.Hits==cut.Contact)
            {
                Check(sound.LastStrike()==current.Hits,"featured impact reaches the stereo mixer");
                Check((u+1)%2==0,"the 60 Hz close-up includes the exact instant of contact");
                tick=u;
                ++count;
            }
            if (phase==cut.Slow) previous=current;
            else ++samples;
        }
        Controls idle;
        Check(count==1 && movie.Finished(cut,window) &&
              !movie.Advance(play,cut,window,solved,idle).Contact && solved==window.LastTick,
              "stop at the requested time even on an odd output half-frame");
        const auto wav=sound.Wave(duration);
        int peak=0;
        const size_t first=44+4*size_t((tick*SampleRate+60)/120);
        const size_t end=std::min(wav.size(),first+4*(SampleRate/16));
        for (size_t i=first;i+1<end;i+=2)
            peak=std::max(peak,std::abs(int(int16_t(wav[i]+256*wav[i+1]))));
        Check(peak>2500,"a strike is audible in the recorded PCM at the expected instant");
        contacts+=count;
    }
    std::printf("Slow motion %d interpolated samples and %d impact cues passed\n",samples,contacts);
}

// Draw the same point at divisors and non-divisors of the physics rate.
// The clock in the receiver's pose is independent of collisions and serves
// as a timestamp, including on a frame with both a landing and an impact.
void CheckStepBoundaries()
{
    int checks=0;
    for (const int rate:{30,45,60,75,90,120,144,165,240})
    {
        MatchClock ticks;
        int solved=0;
        for (int frame=1;frame<=rate*180;++frame)
        {
            ticks.Advance(1.f/rate);
            while (ticks.TakeStep()) ++solved;
            const int position=frame*MatchClock::Rate;
            const int latest=(position+rate-1)/rate;
            const float weight=1.f-float(latest*rate-position)/rate;
            Check(solved==latest && std::abs(ticks.Blend()-weight)<.00002f,
                  "no extra simulation tick on a display boundary");
            ++checks;
        }
        ticks.Advance(1);
        int clamped=0;
        while (ticks.TakeStep()) ++clamped;
        Check(clamped==15 && ticks.Blend()==1.f,"cap time after a stall");
        ticks.Advance(-.1f);
        Check(!ticks.TakeStep(),"ignore negative display time");
    }
    std::printf("Tick boundaries %d refreshes, 30 to 240 Hz, no extra steps\n",checks);
}

void CheckPlaybackClock(const Rig& rig)
{
    CheckStepBoundaries();
    CheckShotPlayback(rig);
    float drift=0;
    int samples=0,hits=0,rebounds=0;
    for (int rate:{30,60,75,120,144,165,240})
    for (int court=0;court<3;++court)
    {
        Session play;
        play.MotionRig=&rig;
        play.Lobby=false;
        play.Game.Surface=court;
        play.Game.FirstServer=1;
        play.Game.ResetPoint();
        Moment before=play.Picture();
        for (int frame=1;frame<=rate*3;++frame)
        {
            const auto event=play.Update({},1.f/rate);
            const auto after=play.Picture();
            const float elapsed=after.Players[0].Steps.Tempo;
            drift=std::max(drift,std::abs(elapsed-float(frame)/rate));
            hits+=event.Contact;
            rebounds+=event.Rebound;
            if (before.Hits && after.Visible && std::abs(before.Ball.Vz)>8 && before.Hits==after.Hits)
            {
                ++samples;
                Check(std::abs(after.Ball.Z-before.Ball.Z)>.001f,"no repeated frame after contact or rebound");
            }
            if (event.Point) break;
            before=after;
        }
    }
    Check(hits==21 && rebounds>=21 && samples>1500 && drift<.00008f,"consistent match clock across refresh rates");
    for (int court=0;court<3;++court)
    {
        Session play;
        play.Lobby=false;
        play.Game.Surface=court;
        play.Game.FirstServer=1;
        play.Game.ResetPoint();
        bool touched=false;
        for (int frame=0;frame<420 && !touched;++frame)
        {
            const auto a=play.Picture();
            const auto event=play.Update({},Dt);
            if (!event.Rebound || !a.Hits) continue;
            const auto b=play.Picture();
            const auto& mark=b.Response.Landing;
            const auto bounce=Moment::Blend(a,b,mark.Fraction);
            Check(std::abs(bounce.Ball.Y-BallMotion::Radius)<.00001f &&
                  std::abs(bounce.Ball.Z-mark.Z)<.00001f &&
                  std::abs(bounce.Ball.X-mark.X)<.00001f,"fractional frame touches the actual court mark");
            touched=true;
        }
        Check(touched,"physical landing between simulation steps");
    }
    std::printf("Frame cadence %d in flight, %d serves, %d rebounds, max drift %.4f ms\n",
                samples,hits,rebounds,drift*1000);
}

void CheckCourtOnly()
{
    Session play;
    play.Openings=play.Lobby=false;
    Controls clean,pause;
    clean.Panels=true;
    pause.Pause=true;
    play.Update(clean,0);
    MenuLayout view(play,1280,720);
    Check(play.Unobstructed() && !view[MenuAction::Bounce].W && !view[MenuAction::Pause].W,
          "unobstructed court cannot receive hidden button clicks");
    play.Update(pause,0);
    Check(play.Paused && !play.Unobstructed() && MenuLayout(play,1280,720)[MenuAction::Pause].W,
          "pause controls visible in court-only mode");
    play.Update(pause,0);
    Check(play.Unobstructed(),"return to court-only view after pause");
    play.Update(clean,0);
    Check(!play.Unobstructed() && MenuLayout(play,1280,720)[MenuAction::Bounce].W,"restore match controls");
}

// Unlike an isolated stroke, a real return starts with a live support foot
// and can overlap the previous finish. Inspect every frame between strokes.
void CheckLateBlock(const Rig& rig)
{
    Session play;
    play.MotionRig=&rig;
    play.Openings=false;
    MatchPilot::Select(play,1,36);
    Controls enter;
    enter.Accept=true;
    play.Update(enter,0);
    play.Game.SettleServe();
    // Shot 22 comes back at the standing player's hip. Let the pilot
    // make the same late decision as in the playable finish. Include
    // the first frames after contact so a pop cannot hide on the way out.
    int observed=0,after=0;
    float speed=0,change=0,turn=0,hand=0;
    Vec last{},before{};
    for (int i=0;i<4800 && after<6;++i)
    {
        const auto cue=play.Update(MatchPilot::Play(play.Game,36),Dt);
        const auto& game=play.Game;
        if (game.Hits<22) continue;
        const auto& p=game.Players[0];
        Pose pose;
        pose.Sample(rig,p);
        const auto centre=Vec{p.X,0,p.Z}+pose.StringCentre()*p.Scale();
        const auto sweep=(centre-last)*(1/Dt);
        if (game.Hits==22 && !p.StrokeSide && p.Steps.Receive>.9f && p.Run<.04f)
        {
            ++observed;
            turn=std::max(turn,std::abs(pose.bone[1].right.z));
            hand=std::max(hand,pose.StringCentre().x);
            Check(!p.HeldTime,"reading the approaching ball gives no free preparation");
        }
        if (p.StrokeSide || game.Hits==23)
        {
            speed=std::max(speed,sweep.Length());
            change=std::max(change,(sweep-before).Length());
        }
        if (game.Hits==23)
        {
            if (!after)
                Check(cue.Contact && game.LateReturn && game.LastSpeed<70 && game.LastLead<.11f &&
                      (centre-Vec{game.ball.X,game.ball.Y,game.ball.Z}).Length()<.005f,
                      "the compact save is a real late block on the strings");
            ++after;
        }
        before=sweep;
        last=centre;
    }
    std::printf("Reflex %d ready frames, strings %.2f m, peak %.2f m/s, max velocity change %.2f m/s\n",
                observed,hand,speed,change);
    Check(after==6 && observed>=3 && turn<.025f && hand>.20f && speed<24 && change<11.5f,
          "load the knees before input, keep the turn manual and reach the hip without a full drive");
}

void CheckRecoveryMotion(const Rig& rig)
{
    struct Path
    {
        Vec Head,Hoop,Shift,Sweep;
        bool Free=false;
        Vec Foot[2]{},Knee[2]{},Stride[2]{},Bend[2]{};
    };
    int resets=0,runs=0,misses=0;
    int recoveries[2]{};
    int moving=0,feet=0,knees=0;
    float worstHead=0,worstRacket=0;
    for (int court=0;court<3;++court)
    for (int variation:{2,6,7,12,13,14,82,130})
    {
        Session play;
        play.MotionRig=&rig;
        play.Openings=false;
        MatchPilot::Select(play,court,variation);
        Controls accept;
        accept.Accept=true;
        play.Update(accept,0);
        Path path[2]{};
        for (int tick=0;tick<2600;++tick)
        {
            const auto& game=play.Game;
            const Vec start[2]={{game.Players[0].X,0,game.Players[0].Z},{game.Players[1].X,0,game.Players[1].Z}};
            const auto cue=play.Update(MatchPilot::Play(play.Game,variation),Dt);
            if (cue.Contact && game.Hits>1)
            {
                const auto& defender=game.Players[game.Receiver];
                const Vec position{defender.X,0,defender.Z};
                const Vec velocity{defender.VelocityX,0,defender.VelocityZ};
                Check((position-start[game.Receiver]-velocity*Dt).Length()<.00001f,
                      "both players keep moving on the tick of a live strike");
                if (velocity.Length()>.75f) ++recoveries[game.Receiver];
            }
            for (int side=0;side<2;++side)
            {
                const auto& p=play.Game.Players[side];
                Pose pose;
                pose.Sample(rig,p);
                auto& prior=path[side];
                const Vec head=pose.joint[3]*p.Scale(),hoop=pose.StringCentre()*p.Scale();
                const Vec shift=(head-prior.Head)*(1/Dt),sweep=(hoop-prior.Hoop)*(1/Dt);
                const bool free=p.Motion<0 && !p.ServingStance;
                if (tick>1 && free && play.Game.State==Phase::InPlay)
                {
                    runs+=prior.Free;
                    resets+=!prior.Free;
                    worstHead=std::max(worstHead,(shift-prior.Shift).Length());
                    worstRacket=std::max(worstRacket,(sweep-prior.Sweep).Length());
                }
                if (side==1 && play.Game.reaction>=100 && p.Shortfall>.18f && p.Motion>0 &&
                    p.SwingTime>0 && p.SwingTime<.024f)
                {
                    Check(!p.StrokeSide && p.MotionTime>0 && sweep.Dot(prior.Sweep)>0 && !cue.Contact,
                          "finish a missed wide return without reversing the racket");
                    ++misses;
                }
                // Check the end of a stride at full simulation rate.
                // Measure in player space so this also catches a locked
                // ankle yanking the knee forward on a change of direction.
                for (int i:{0,1})
                {
                    const int shoe=i?9:6;
                    const Vec foot=pose.joint[shoe]*p.Scale(),knee=pose.joint[shoe-1]*p.Scale();
                    const Vec stride=(foot-prior.Foot[i])*(1/Dt),bend=(knee-prior.Knee[i])*(1/Dt);
                    if (tick>1 && free && prior.Free && play.Game.State==Phase::InPlay)
                    {
                        ++moving;
                        feet+=(stride-prior.Stride[i]).Length()>3.f;
                        knees+=(bend-prior.Bend[i]).Length()>3.f;
                    }
                    prior.Foot[i]=foot;
                    prior.Knee[i]=knee;
                    prior.Stride[i]=stride;
                    prior.Bend[i]=bend;
                }
                prior.Head=head;
                prior.Hoop=hoop;
                prior.Shift=shift;
                prior.Sweep=sweep;
                prior.Free=free;
            }
            if (cue.Point) break;
        }
    }
    std::printf("Recovery %d steps and %d transitions, max change in velocity head %.2f, hoop %.2f m/s, %d miss frames\n",
                runs,resets,worstHead,worstRacket,misses);
    Check(resets>60 && runs>5000 && misses>0 && worstHead<3 && worstRacket<5,"continuous recovery in live points");
    Check(recoveries[0]>5 && recoveries[1]>5,"cover both ends at the opponent's contact");
    std::printf("Stride %d samples, velocity changes above 3 m/s, ankle %d, knee %d\n",moving,feet,knees);
    Check(moving>50000 && feet*1000<moving && knees*1000<moving,"continuous stride during the chase");
}
