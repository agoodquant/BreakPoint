#pragma once

void CheckSolanaLens()
{
    SolanaLens rig;
    auto runner=Player::Select(0);
    runner.Z=-12.2f;
    runner.X=0;
    const auto still=rig.Update(runner,{},0,true);
    // Measure the internal footprint and final diameter separately.
    // On a near bounce the real ball still sets the size at every step.
    const float across=1280.f/std::tan(still.Fov*Pi/360.f);
    const float original=SolanaLens::BallAngle(1.f)*across;
    Check(original>4.f && original<4.06f,"the regular broadcast keeps its original ball size");
    for (float scale:{1.f,.875f,.75f})
    {
        const float angle=SolanaLens::BallAngle(scale);
        Check(angle*27.f<BallMotion::Radius && angle*50.f>BallMotion::Radius,
              "only protect the small end of the ball's perspective");
        Check(angle*across*scale>=3.4f && angle*across-original<.56f,
              "the far ball stays legible within a fraction of a pixel of the broadcast size");
    }
    const HarbourTest::CourtProjection frame(still);
    const auto nearLine=frame({5.485f,0,-11.885f}),farLine=frame({5.485f,0,11.885f});
    Check(std::abs(2*nearLine.x-1-.626f)<.001f && std::abs(nearLine.y-.7856f)<.001f &&
          std::abs(2*farLine.x-1-.342f)<.001f && std::abs(farLine.y-.3196f)<.001f,
          "Solana main keeps both baseline widths and heights at 16:9");
    for (const auto size:{std::array<int,2>{1024,768},{1280,800},{1920,1080},{2560,1080}})
    {
        const float ratio=9.f*size[0]/(16.f*size[1]);
        const float height=std::min(1.f,ratio);
        const float rise=SolanaLens::Rise(size[0],size[1]);
        const auto pad=[height,rise](float v) {return .5f+height*(v-.5f)+.5f*rise;};
        Check(std::abs(pad(1.f)-1.f)<.00001f && pad(0)>=-.00001f &&
              std::abs((1.f-pad(nearLine.y))-height*(1.f-nearLine.y))<.00001f,
              "the upper tier keeps its lower crop on narrow and ultrawide displays");
    }
    Check(SolanaLens::Rise(0,0)==0.f,"a minimized game has no lens offset");
    for (float x:{-2.f,0.f,2.f})
    {
        runner.X=x;
        const auto centre=rig.Update(runner,{-x*2,3.64f,12},Dt,false);
        Check((centre.Focus-still.Focus).Length()<.00001f && centre.Fov==still.Fov,
              "the main stand stays parked through a central exchange");
    }
    for (float x:{-6.65f,6.65f})
    for (float depth:{-ReceivingPosition::RearLimit,-12.f,-1.4f})
    for (float height:{.03f,3.f,6.5f})
    {
        runner.X=x;
        runner.Z=depth;
        const auto shot=rig.Update(runner,{x,height,1.f},0,true);
        const HarbourTest::CourtProjection view(shot);
        const auto shoe=view({x+Sign(x)*.68f,0,depth-.58f});
        Check(shoe.x>.04f && shoe.x<.96f && shoe.y<.96f && shoe.z>SolanaLens::NearPlane+1.1f,
              "upper tier leaves room for the trailing foot and a wide slide");
        Check(view({-x,3.15f,12.2f}).y>.07f && view({x,height,1.f}).y>.025f,
              "high camera covers the far serve and lob");
        for (float side:{-11.f,-7.f,0.f,7.f,11.f})
        {
            const auto crown=view({side,.72f,SolanaLens::SeatsZ-.14f});
            const auto clay=view({side,0,SolanaLens::SeatsZ+.24f});
            Check(view({side,3.45f,-19.9f}).z<SolanaLens::NearPlane &&
                  view({side,2.5f,-18.75f}).z<SolanaLens::NearPlane,"the stand clears the back wall");
            Check((crown.y>1.f || crown.z>SolanaLens::NearPlane) && crown.y>.923f && clay.y>1.f,
                  "the rail stays below play and the clay cannot cut off heads");
        }
        const auto hold=rig.Update(runner,{0,0,0},0,false);
        Check((hold.Focus-shot.Focus).Length()<.00001f && std::abs(hold.Fov-shot.Fov)<.00001f,"upper tier pauses on frame");
    }
    int hits=0,seen=0;
    float drift=0;
    for (int stride:{1,2,4})
    {
        Session play;
        play.Openings=false;
        play.KeepReplay=false;
        MatchPilot::Select(play,1,36);
        Controls start;
        start.Accept=true;
        play.Update(start,0);
        for (int tick=0;tick<4800;++tick)
        {
            const auto event=play.Update(MatchPilot::Play(play.Game,36),Dt);
            if (event.Point) break;
            if (event.Contact) ++hits;
            if (tick%stride) continue;
            const auto& match=play.Game;
            const auto& b=match.ball;
            const Vec ball{b.X,b.Y,b.Z};
            const auto cam=rig.Update(match.Players[0],ball,Dt*stride,tick==0);
            const HarbourTest::CourtProjection screen(cam);
            const auto net=screen({0,.915f,0});
            drift=std::max(drift,std::abs(net.x-.5f));
            Check((cam.Eye-still.Eye).Length()==0 && net.y>.29f && net.y<.54f,
                  "the same fixed mount covers the point at 30, 60 and 120 Hz");
            if (match.State!=Phase::Toss && match.State!=Phase::InPlay) continue;
            const auto spot=screen(ball);
            // The winning volley runs all the way to the back wall.
            // Let it leave through the bottom of the picture naturally.
            const auto ratio=SolanaLens::RunoutScale(spot.z);
            const Vec projected=screen(cam.Eye+(ball-cam.Eye)*ratio);
            Check(projected.z>SolanaLens::NearPlane+.09f &&
                  std::abs(spot.x-projected.x)+std::abs(spot.y-projected.y)<.00001f,
                  "the camera cannot cut off a ball on its way to the wall");
            if (ball.z>=-ReceivingPosition::RearLimit-2.f)
                Check(ratio==1.f && spot.x>.035f && spot.x<.965f && spot.y>.035f && spot.y<.965f,
                      "Solana main keeps the ball and its runout in shot");
            ++seen;
        }
    }
    std::printf("Solana main %d samples, %d shots, net moves at most %.1f%% sideways\n",seen,hits,drift*100);
    Check(seen>5100 && hits>=60 && drift<.078f,"full rally pans sparingly");
}
