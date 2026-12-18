#pragma once

void CheckCourtsideMotion()
{
    float lensSpeed=0,drift=0,arcError=0,frozen=0;
    int frames=0;
    for (int rate:{30,60,144})
    for (int subject:{0,1})
    {
        CourtsideRig rail;
        auto p=Player::Select(subject ? 1 : 0);
        const float end=subject ? 1.f : -1.f;
        const float dt=1.f/rate;
        p.X=0;p.Z=end*11.8f;
        auto last=rail.Update(p,subject,true,0,0,true);
        for (int f=1;f<=8*rate;++f)
        {
            const float t=f*dt;
            // Accelerate out of the service landing, turn twice and
            // come forward. Both sides of the court use the same lens.
            p.X=4.74f*std::sin(1.48f*t);
            p.VelocityX=4.74f*1.48f*std::cos(1.48f*t);
            p.Z=end*(7.7f+4.1f*std::cos(.842f*t));
            p.VelocityZ=-end*4.1f*.842f*std::sin(.842f*t);
            const auto lens=rail.Update(p,subject,t<.6f,t>=4.35f && t<5.1f ? 1.f : 0.f,dt,false);
            const Vec ray=lens.Focus-lens.Eye;
            const float gap=std::hypot(lens.Focus.x-p.X,lens.Focus.z-p.Z+end*.24f);
            drift=std::max(drift,gap);
            lensSpeed=std::max(lensSpeed,std::abs(lens.Fov-last.Fov)*rate);
            arcError=std::max(arcError,std::abs(std::hypot(ray.x,ray.z)-7.65f));
            if (f==rate*2/3)
            {
                const auto still=rail.Update(p,subject,false,0,0,false);
                frozen=std::max(frozen,(still.Eye-lens.Eye).Length()+
                    (still.Focus-lens.Focus).Length()+std::abs(still.Fov-lens.Fov));
            }
            if (f==rate*2) Check(rail.ServiceFrame()<.001f,"finish the zoom after the return");
            last=lens;
            ++frames;
        }
        const auto seek=rail.Update(p,subject,true,0,dt,true);
        const auto exact=CourtsideLens::Follow(p,subject,true,0);
        Check((seek.Eye-exact.Eye).Length()<.0001f && seek.Fov==exact.Fov,"a replay seek resets both springs");
    }
    std::printf("Courtside %d frames, peak %.2f deg/s, lag %.3f m, arc error %.3f mm, freeze %.6f\n",
                frames,lensSpeed,drift,1000*arcError,frozen);
    Check(lensSpeed<48 && drift<.19f && arcError<.0001f && frozen==0,
          "a courtside replay holds its framing across service, changes of direction and pause");
}

// Exercise all three mounts from a short ball to the deepest legal run.
// Reproject the court and the nearest spectator row at the game's 16:9
// reference aspect ratio so a clear lens also needs a clear line of sight.
void CheckBaselineLenses()
{
    int samples=0;
    for (int view : {0,1,2})
    for (float x : {-6.65f,-4.12f,-1.2f,0.f,1.2f,4.12f,6.65f})
    for (float ball : {-7.5f,-4.f,0.f,4.f,7.5f})
    for (float speed : {-7.6f,0.f,7.6f})
    for (int step=0;step<=50;++step)
    {
        Player runner;
        runner.X=x;
        runner.Z=-11.55f-.06f*step;
        runner.VelocityZ=speed;
        const auto cam=BaselineLens::Follow(view,runner,ball);
        const Vec f=(cam.Focus-cam.Eye).Unit();
        const Vec right=Vec{f.z,0,-f.x}.Unit();
        const Vec up=f.Cross(right);
        const float focal=.5f/std::tan(cam.Fov*Pi/360.f);
        auto screen=[&](Vec point)
        {
            const Vec ray=point-cam.Eye;
            const float depth=ray.Dot(f);
            return Vec{.5f+focal*ray.Dot(right)/depth,.5f-(16.f/9.f)*focal*ray.Dot(up)/depth,depth};
        };
        // The underside of the first array in venue.py is 9.85 m high.
        // Mounted behind the array, even the top ray must point below it.
        const Vec top=f+up*(.5625f*std::tan(cam.Fov*Pi/360.f));
        Check(cam.Eye.y<9.55f && (cam.Eye.z>-22.3f || top.y<0),
              "baseline camera clears roof and lamps");
        const Vec feet=screen({x,0,runner.Z});
        Check(feet.z>0 && feet.x>.09f && feet.x<.91f && feet.y<.945f,
              "deep receiver stays in the broadcast picture");
        for (float server : {-4.1f,4.1f})
            Check(screen({server,2.85f,12.6f}).y>.035f,"far contact stays below the top edge");
        for (int seat=-24;seat<=24;++seat)
        {
            // Include the cap and a small margin for crowd movement.
            const Vec row=screen({seat*.5f,3.56f,-19.84f});
            if (row.x>.1f && row.x<.9f)
                Check(row.y>.96f,"the near crowd cannot cover the receiver");
        }
        ++samples;
    }
    Session play;
    play.Openings=false;
    Controls start;
    start.Accept=true;
    play.Update(start,0.f);
    for (int i=1;i<=BaselineLens::Count;++i)
    {
        Controls change;
        change.Camera=true;
        play.Update(change,Session::Step);
        Check(play.Camera==i%BaselineLens::Count && play.ReplaySeek,"changing broadcast mounts makes a camera cut");
    }
    Controls quick;
    quick.Camera=quick.Track=true;
    play.Update(quick,Session::Step);
    Check(play.Camera==BaselineLens::Tracking && play.ReplaySeek,"toggle to player tracking");
    const auto prefs=PlayerRecords::Encode(play,false);
    bool night=false;
    play.Update(quick,Session::Step);
    Check(play.Camera==0,"quick return to main");
    Check(PlayerRecords::Decode(play,night,prefs) && play.Camera==BaselineLens::Tracking,"keep tracking preference");
    std::printf("Baseline camera checks passed for %d positions\n",samples);
}
