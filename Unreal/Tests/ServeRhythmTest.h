#pragma once

// Check the shared hold, the hand bounce and the first separation
// of the hands. The ball radius stays fixed for different heights.
void CheckCradle(const Rig& rig)
{
    float gap=1.f;
    for (int id=0;id<TourSize;++id)
    {
        Rally rally;
        const int end=id%2;
        rally.FirstServer=end;
        rally.Local=true;
        rally.Players[end]=Player::Select(id);
        rally.ResetPoint();
        rally.SettleServe();
        for (int tick=0;tick<240 && (rally.State==Phase::Ready || rally.Toss()<.38f);++tick)
        {
            const auto& p=rally.Players[end];
            Pose pose;
            pose.Sample(rig,p);
            const float side=end ? -1.f : 1.f;
            const auto& b=rally.ball;
            const Vec center{(b.X-p.X)*side*p.Hand,b.Y,(b.Z-p.Z)*side};
            gap=std::min(gap,RacketClearance(pose,center*(1.f/p.Scale()))*p.Scale()-BallMotion::Radius);
            rally.SecondPressed=true;
            rally.Step(Dt,0,0,true,Stroke::Drive);
        }
        Check(rally.State==Phase::Toss,"service routine reaches toss");
    }
    std::printf("Ball clearance through hold and bounce %.1f mm\n",gap*1000);
    Check(gap>.012f,"cradled ball clears frame, hand and strings");
}

// Compare the identical toss under three keyboard releases. The receiver
// and the clock are immaterial at this stage. Only the striking face and
// the hand can change between the samples.
void CheckServiceContact(const Rig& rig)
{
    float maxGap=0,minTurn=1,maxTurn=0,maxHand=0;
    int samples=0;
    for (int id=0;id<TourSize;++id)
    for (int end:{0,1})
    for (Stroke shot:{Stroke::Drive,Stroke::Topspin,Stroke::Slice,Stroke::KickSlice})
    {
        float pitch[3]{};
        Vec grip[3]{};
        for (int k=0;k<3;++k)
        {
            Rally g;
            g.Local=true;
            g.FirstServer=end;
            g.Players[end]=Player::Select(id);
            g.ResetPoint();
            auto step=[&](bool down)
            {
                g.SecondPressed=down;
                g.SecondShot=shot;
                g.Step(Dt,0,0,down,shot);
            };
            step(true);
            float prior=0;
            for (int i=0;i<240 && !g.Hits;++i)
            {
                step(g.Toss()<g.IdealRelease()+(k==0 ? -.278f : k==1 ? 0.f : .55f));
                const float bias=g.Players[end].ServeBias;
                if (k==2) Check(std::abs(bias-prior)<.07f,"late wrist adjustment is continuous");
                prior=bias;
            }
            Check(g.Hits==1 && g.Server==end,"service stroke started on correct end");
            const auto& p=g.Players[end];
            Pose pose;
            pose.Sample(rig,p);
            const Vec centre=RacketTrack::Measurement::From(p,pose,end).Strings;
            const Vec delta=centre-Vec{g.ball.X,g.ball.Y,g.ball.Z};
            maxGap=std::max(maxGap,delta.Length());
            grip[k]=pose.joint[15];
            pitch[k]=pose.bone[16].front.y;
            Check(k!=1 || p.ServeBias==0.f,"clean serve keeps authored wrist");
            ++samples;
        }
        maxHand=std::max(maxHand,(grip[0]-grip[2]).Length());
        minTurn=std::min(minTurn,std::min(pitch[0]-pitch[1],pitch[1]-pitch[2]));
        maxTurn=std::max(maxTurn,pitch[0]-pitch[2]);
    }
    Check(maxGap<.001f && maxHand<.045f,"all service grips centred and within reach");
    Check(minTurn>.003f && maxTurn<.09f,"early face opens and late face closes");
    std::printf("Release pose %d serves, gap %.5f m, tilt %.6f..%.6f, hand %.4f m\n",
                samples,maxGap,minTurn,maxTurn,maxHand);
}

// Check the recovery after the strike as well as the grip at contact.
// The hip hinge must survive the transition into the recorded torso.
void CheckServiceLanding(const Rig& rig)
{
    int samples=0;
    float tiltStep=0,hinge=0;
    for (int id:{0,7})
    for (int end:{0,1})
    for (Stroke shot:{Stroke::Drive,Stroke::Topspin,Stroke::Slice,Stroke::KickSlice})
    {
        Rally game;
        game.Local=true;
        game.FirstServer=end;
        game.Players[end]=Player::Select(id);
        game.ResetPoint();
        auto& p=game.Players[end];
        int after=0;
        float previous=0;
        for (int tick=0;tick<360 && after<=59;++tick)
        {
            const bool press=!game.Hits && game.Toss()<game.IdealRelease();
            game.SecondPressed=press;
            game.SecondShot=shot;
            game.Step(Dt,0,0,press,shot);
            BodyPose::Record(rig,p);
            if (!game.Hits) continue;
            Pose pose;
            pose.Sample(rig,p);
            const auto& belt=pose.bone[0];
            const auto& joint=pose.joint;
            const float tilt=std::acos(std::clamp(belt.up.y,-1.f,1.f));
            tiltStep=std::max(tiltStep,std::abs(tilt-previous));
            hinge=std::max(hinge,tilt);
            previous=tilt;
            if (after>=19 && after<=27)
            {
                Check(tilt>.263f && joint[6].y<.137f && joint[9].y>.435f,
                      "tip onto the front shoe with the trailing leg clear");
                Check(pose.bone[9].front.y<-.832f &&
                      pose.bone[7].up.Unit().Dot(belt.front)<.755f,
                      "rear leg follows the hips with a relaxed ankle");
                Check((joint[7]-joint[9]).Length()<.856f,"keep flexion at the trailing knee");
            }
            ++after;
            ++samples;
        }
        Check(after==60 && previous<.03f,"recover into the next split step");
    }
    std::printf("Service landing %d frames, peak tilt %.2f and step %.2f degrees\n",
                samples,hinge*180.f/Pi,tiltStep*180.f/Pi);
    Check(hinge<.589f && tiltStep<.081f,"a continuous hip hinge through service recovery");
}

// Run real launches. A green release should be reliable. Holding until
// impact should cost first serves, with extra margin on the kicking ball.
void CheckServiceMargin()
{
    int clean=0,flat=0,kick=0,n=0;
    for (int id=0;id<TourSize;++id)
    for (int surface=0;surface<3;++surface)
    for (int draw=0;draw<9;++draw)
    {
        Settings setup;
        setup.Options={id,(id+3+draw%8)%TourSize,surface,draw%4,1,0};
        auto lands=[&](Stroke shot,bool release)
        {
            Rally game;
            setup.Apply(game,-1,947+id*967+surface*113+draw*43);
            game.Step(Dt,0,0,true,shot);
            const float aim=float(draw%3-1);
            for (int tick=0;tick<280 && !game.Hits;++tick)
            {
                const bool hold=!release || game.Toss()<game.IdealRelease();
                game.Step(Dt,game.Toss()<.24f ? 0.f : aim,0,hold,shot);
            }
            for (int t=0;t<180 && game.State==Phase::InPlay && !game.bounces;++t)
                game.Step(Dt,0,0,false,shot);
            Check(game.FirstAttempts[0]==1 || game.Let,"serve reaches service decision");
            return game.FirstIn[0];
        };
        clean+=lands(Stroke::Drive,true);
        flat+=lands(Stroke::Drive,false);
        kick+=lands(Stroke::Topspin,false);
        ++n;
    }
    std::printf("First serves in, out of %d each: clean %d, held flat %d, held kick %d\n",
                n,clean,flat,kick);
    Check(clean>n*.95f && flat>n*.25f && flat<n*.8f,"release timing affects the flight");
    Check(kick>flat+n*.18f,"spin adds margin to a mistimed delivery");
}
