#pragma once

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
    for (int i=1;i<=3;++i)
    {
        Controls change;
        change.Camera=true;
        play.Update(change,Session::Step);
        Check(play.Camera==i%3 && play.ReplaySeek,"changing broadcast mounts makes a camera cut");
    }
    std::printf("Baseline camera checks passed for %d positions\n",samples);
}
