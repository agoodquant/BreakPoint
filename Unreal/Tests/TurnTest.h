#pragma once

// Measure the visible lines between the sockets, after the reach, shoe,
// shoulder blade and inertia solves. The rig faces +Z on either baseline.
// Normalise the sign so a positive angle always means winding back.
void CheckBodyTurn(const Rig& rig)
{
    struct Turn
    {
        float Belt{},Shoulders{},Roll{};
        static Turn From(const Pose& pose,float sign)
        {
            const Vec shoulders=(pose.joint[13]-pose.joint[10]).Unit();
            const auto yaw=[sign](Vec v){return sign*std::atan2(-v.z,v.x)*180/Pi;};
            return {yaw(pose.joint[7]-pose.joint[4]),yaw(shoulders),
                    std::asin(std::clamp(shoulders.y,-1.f,1.f))*180/Pi};
        }
    };
    int count=0;
    for (int id=0;id<TourSize;++id)
    for (int shot:{0,1,2,3,4,8,9,10,11,12,13,14,16})
    {
        StrokeStudio viewer;
        viewer.Prepare(id,(id+1)%TourSize,0,shot,&rig);
        const auto& hitter=viewer.Reply().Players[0];
        const bool serve=hitter.Motion==0;
        const bool smash=hitter.Overhead;
        const bool single=hitter.SingleDrive();
        const float sign=hitter.Motion==2 ? -1.f : 1.f;
        const int start=serve ? -51 : -36;
        Turn wind,finish,contact,prior;
        float beltSpeed=0,shoulderSpeed=0;
        float apex=0,atBall=0;
        int beltPeak=0,shoulderPeak=0;
        for (int i=start;i<=40;++i)
        {
            viewer.Clock=float(viewer.Impact+i);
            const auto picture=viewer.Picture();
            Pose pose;
            pose.Sample(rig,picture.Players[0]);
            const Turn now=Turn::From(pose,sign);
            const auto& display=viewer.Measure(viewer.Impact+i);
            Check(std::abs(display.Shoulder-sign*now.Shoulders)<.01f && std::abs(display.Hip-sign*now.Belt)<.01f,
                  "turn diagram follows the solved body on both wings");
            if (serve && i>=-38 && i<=0)
                Check((pose.joint[12]-pose.joint[10]).Length()>.216f,"tossing hand clears the shoulder on the tuck");
            if (smash)
            {
                const auto& j=pose.joint;
                apex=std::max(apex,j[0].y);
                if (i==-30)
                    Check(j[12].y>j[10].y+.42f && pose.StringCentre().y>j[3].y+.13f && j[6].z>j[9].z+.3f,
                          "overhead tracks the lob with both hands up and a staggered stance");
                if (i==0)
                {
                    atBall=j[0].y;
                    Check((pose.StringCentre()-StrikeZone::Center(hitter)).Length()*hitter.Scale()<.002f,
                          "overhead meets the ball as the shoulders roll");
                }
                if (i==30)
                    Check(j[9].z>j[6].z+.26f && j[6].y<.12f,"overhead exchanges feet before landing");
            }
            if (i==0) contact=now;
            if (i<0 && now.Shoulders>wind.Shoulders) wind=now;
            if (i>0 && now.Shoulders<finish.Shoulders) finish=now;
            if (i>start)
            {
                const float hips=prior.Belt-now.Belt,upper=prior.Shoulders-now.Shoulders;
                Check(std::abs(hips)<9 && std::abs(upper)<10,"no single-tick jump in a planted or running turn");
                if (hips>beltSpeed) {beltSpeed=hips;beltPeak=i;}
                if (upper>shoulderSpeed) {shoulderSpeed=upper;shoulderPeak=i;}
            }
            prior=now;
        }
        if (shot==16)
            Check(wind.Shoulders<48 && finish.Shoulders>-43,"rushed return uses an abbreviated swing");
        else if (shot==3 || shot==4)
            Check(wind.Shoulders>84 && contact.Shoulders>50 && finish.Shoulders>-34,
                  "cut keeps the hitting shoulder out in front");
        else
        {
            Check(beltPeak<shoulderPeak && shoulderPeak<0,"hip speed peaks before shoulder speed, including wide balls");
            if (serve)
                Check(wind.Belt>47 && wind.Shoulders>78 && wind.Roll<-22 && contact.Roll>17 &&
                      finish.Shoulders<contact.Shoulders-12,"serve rolls up to contact and turns into the landing");
            else if (smash)
                Check(wind.Belt>49 && wind.Shoulders>76 && wind.Roll<-20 && contact.Roll>14 &&
                      finish.Shoulders<-46 && apex-atBall<.026f,"smash turns and reaches near the top of the jump");
            else if (single)
                Check(wind.Belt>65 && wind.Shoulders>108 && contact.Belt>10 && contact.Shoulders>40 &&
                      finish.Shoulders<-21,"one hand opens later over the lead foot");
            else
                Check(wind.Belt>53 && wind.Shoulders>88 && wind.Shoulders-wind.Belt<49 &&
                      finish.Belt<-36 && finish.Shoulders<-65,"leg and torso complete a full drive together");
        }
        ++count;
    }
    std::printf("Body turn: %d strokes including wide balls, blocks, cuts, smashes and serves\n",count);
}
// Use the match clock as well as the pre-recorded viewer. A held key
// should keep the loading pose ready until there is a ball to drive.
void CheckHeldTurn(const Rig& rig)
{
    for (int id=0;id<TourSize;++id)
    for (Stroke stroke:{Stroke::Drive,Stroke::Slice,Stroke::Drop})
    {
        auto p=Player::Select(id);
        p.Motion=1;
        p.PrepareGrip(stroke);
        p.HitDepth=.445f;
        p.HitWidth=.877f;
        p.HitHeight=1.024f;
        p.Z=-11.5f;
        float held=0,finish=0;
        for (int i=-116;i<=42;++i)
        {
            p.SwingTime=i*Session::Step;
            p.HeldTime=(116+i)*Session::Step;
            p.MotionTime=i<0 ? StrokeTiming::Phase(p.HeldTime,-p.SwingTime) : p.SwingTime/p.FollowTime();
            Pose pose;
            BodyPose::Record(rig,p,pose);
            const auto m=RacketTrack::Measurement::From(p,pose);
            if (i==-67) held=m.Shoulder;
            if (i==-36)
                Check(held>(p.Slice?69.f:90.f) && std::abs(held-m.Shoulder)<1,
                      "an early turn holds the loaded shoulder until release");
            if (i==0)
                Check((pose.StringCentre()-StrikeZone::Center(p)).Length()*p.Scale()<.002f,
                      "a held forehand meets the ball after the full turn");
            if (i>0) finish=std::max(finish,-m.Shoulder);
        }
        if (stroke==Stroke::Drive) Check(finish>66,"drive turns fully through");
        if (stroke==Stroke::Slice) Check(finish>31 && finish<54,"slice follows the front shoulder");
        if (stroke==Stroke::Drop) Check(finish<30,"drop shows the same preparation and a shorter finish");
    }
}

// The run and the swing share the pelvis during the last adjustment.
// Sample each wing both into and against the direction of the shuffle.
void CheckMovingTurn(const Rig& rig)
{
    for (int id=0;id<TourSize;++id)
    for (int wing:{1,2})
    for (float direction:{-1.f,1.f})
    {
        auto p=Player::Select(id);
        p.Motion=wing;
        p.PrepareGrip(Stroke::Drive);
        p.HitDepth=.45f;
        p.HitWidth=.88f;
        p.HitHeight=1.f;
        p.VelocityX=direction*2.6f;
        p.Z=-11.f;
        const float stride=std::abs(p.VelocityX)*Session::Step/p.StrideLength(std::abs(p.VelocityX));
        for (int i=0;i<=58;++i)
        {
            p.X+=p.VelocityX*Session::Step;
            p.Stride=std::fmod(p.Stride+stride,1.f);
            p.SwingTime=(i-100)*Session::Step;
            p.HeldTime=i*Session::Step;
            p.MotionTime=StrokeTiming::Phase(p.HeldTime,-p.SwingTime);
            Pose pose;
            BodyPose::Record(rig,p,pose);
            if (i<42) continue;
            const auto turn=RacketTrack::Measurement::From(p,pose);
            const float sign=wing==1 ? 1.f : -1.f;
            Check(turn.Shoulder*sign>85 && turn.Hip*sign>45 && turn.Separation()<55,
                  "pelvis joins the held turn while the feet are still shuffling");
        }
    }
}

// Use the actual return decisions. The same lob can arrive during a
// backhand take-back, a backward run or a last-second reflex block.
void CheckLobRecovery(const Rig& rig)
{
    int contacts=0,blocks=0,forehand=0,left=0;
    for (const auto& cut : {FilmCuts[8],MatchCut{0,99,false},MatchCut{0,186,false}})
    {
        Session session;
        session.MotionRig=&rig;
        session.Openings=false;
        session.KeepReplay=false;
        MatchPilot::Select(session,cut.Surface,cut.Variation);
        Controls keys;
        keys.Accept=true;
        session.Update(keys,0);
        struct History
        {
            float belt{},chest{},speed{},pivot{};
            bool reversing=false;
        } last[2]{};
        for (int tick=0;tick<4800;++tick)
        {
            const auto& game=session.Game;
            const auto result=session.Update(MatchPilot::Play(game,cut.Variation),Session::Step);
            for (int end:{0,1})
            {
                const auto& p=game.Players[end];
                auto& old=last[end];
                Pose pose;
                pose.Sample(rig,p);
                const auto turn=RacketTrack::Measurement::From(p,pose);
                const float hip=turn.Hip-old.belt;
                const float speed=turn.Shoulder-old.chest;
                const bool impact=result.Contact && end!=game.Receiver && p.Overhead;
                if (p.Trunk.Reversing || old.reversing)
                {
                    Check(std::abs(hip)<9 && std::abs(speed)<10,"turn smoothly out of the backhand for a lob");
                    Check(std::abs(speed-old.speed)<6 && std::abs(hip-old.pivot)<5,
                          "brake the torso before reversing under a lob");
                }
                if (impact && old.reversing)
                {
                    ++contacts;
                    left+=p.Hand<0;
                    forehand+=p.Motion==1;
                    blocks+=p.Preparation<.5f;
                    Check(!p.Trunk.Reversing,"release the turn at impact");
                    Check((pose.StringCentre()-StrikeZone::Center(p)).Length()*p.Scale()<.003f,
                          "changing direction preserves smash contact");
                }
                old={turn.Hip,turn.Shoulder,speed,hip,p.Trunk.Reversing};
            }
            if (result.Point) break;
        }
    }
    Check(contacts>=4 && blocks && forehand && left,"cover a rushed change of wing and a running smash");
}
