#pragma once

// A short residual shuffle is normal under keyboard control. In a
// prepared drive the on-court position of the front shoe should stay
// put between the last adjustment and the release, even in replay.
void CheckPlantedGroundstrokes(const Rig& rig)
{
    float greatest=0.f;
    for (int id=0;id<TourSize;++id)
    for (const int end:{-1,1})
    for (const int wing:{1,2})
    for (const int direction:{-1,1})
    {
        Player p=Player::Select(id);
        p.Motion=wing;
        p.Swing=Stroke::Drive;
        p.HitWidth=wing==1?.86f:p.SingleDrive()?.91f:.787f;
        p.HitHeight=1.06f;
        p.HitDepth=p.SingleDrive()?.573f:.42f;
        p.Z=-11.5f*end;
        Vec atPlant{};
        for (int step=-34;step<=9;++step)
        {
            p.SwingTime=step*Session::Step;
            p.MotionTime=p.SwingTime/(step<0?.56f:p.FollowTime());
            p.VelocityX=.72f*direction;
            p.X=p.SwingTime*p.VelocityX;
            p.Run=.144f;
            BodyPose::Record(rig,p);
            if (step<-9) continue;
            Pose picture;
            picture.Sample(rig,p);
            const auto& ankle=picture.joint[wing==1?6:9];
            const Vec world{p.X+ankle.x*p.Scale()*p.Hand*end,0,p.Z+ankle.z*p.Scale()*end};
            if (step==-9) atPlant=world;
            greatest=std::max(greatest,(atPlant-world).Length());
        }
    }
    Check(greatest<.01f,"lead ankle moves less than 1 cm around impact on a settled approach");
}

// Groundstroke measurements in the same coordinate frame as the ball
// solver. Replay goes through the same guide history as the live pose.
void CheckKineticChain(const Rig& rig)
{
    CheckPlantedGroundstrokes(rig);
    constexpr float step=Session::Step;
    const auto file=LocalFile("Saved/MatchTests/Technique.csv");
    std::filesystem::create_directories(file.parent_path());
    std::ofstream trace(file);
    trace<<"player,stroke,tick,phase,hipYaw,chestYaw,reach,eyeYaw,eyePitch";
    for (const auto* joint:{"hip","lead","rear","balance","shoulder","elbow","grip","string"})
        for (auto letter:{'X','Y','Z'}) trace<<','<<joint<<letter;
    trace<<",shoulderYaw\n";
    float error=0,peakStep=0;
    for (int i=0;i<TourSize;++i)
    for (int swing=0;swing<4;++swing)
    {
        auto p=Player::Select(i);
        p.Motion=swing<2 ? 1 : 2;
        p.Swing=swing==1 ? Stroke::Topspin : swing==3 ? Stroke::Slice : Stroke::Drive;
        p.Slice=swing==3;
        p.HitWidth=p.Motion==1 ? .86f : p.SingleDrive() ? .91f : .787f;
        p.HitDepth=p.Motion==1 ? .42f : p.SingleDrive() ? .573f : .42f;
        p.HitHeight=1.06f;
        p.Z=-11.5f;
        const Vec target=StrikeZone::Center(p);
        Vec prev{};
        PlayerFocus track;
        for (int frame=-67;frame<=std::floor(120*p.FollowTime());++frame)
        {
            p.SwingTime=frame*step;
            p.MotionTime=p.SwingTime/(frame<0 ? .56f : p.FollowTime());
            BodyPose::Record(rig,p);
            Pose pose;
            pose.Sample(rig,p);
            const auto& j=pose.joint;
            const Vec centre=j[15]+pose.bone[16].up*.46f;
            const Vec ball{target.x*p.Hand*p.Scale(),p.HitHeight+p.SwingTime,
                           p.Z+p.HitDepth+std::abs(p.SwingTime)*(frame>0 ? 31.f : 18.f)};
            track.Track(p,pose,ball,true,false,false,p.SwingTime+1.f,step);
            const auto rotation=[](Frame f){return std::atan2(f.front.x,f.front.z)*180.f/Pi;};
            const float hips=rotation(pose.bone[0]),chest=rotation(pose.bone[1]);
            if (p.Motion==1)
            {
                if (frame==-12)
                    Check(std::abs(hips)<14 && chest-hips>37 && j[0].y<.79f,
                          "hips start the drive before the shoulders open");
                if (frame==0)
                    Check(hips<-17 && std::abs(chest)<13 && j[0].y>.78f && j[6].z>j[9].z,
                          "ground reaction, leg drive and open chest at contact");
                if (frame==20)
                    Check(chest<-46 && j[14].y>1.2f,"forehand finishes across the body with a raised elbow");
            }
            if (p.SingleDrive() || (swing==3 && p.Motion==2))
            {
                if (p.MotionTime>=-.835f && p.MotionTime<=-.401f)
                {
                    const Vec throat=BackhandDrive::Throat(j[15],pose.bone[16].up);
                    Check((throat-j[12]).Length()<.023f,
                          "the guide hand supports a one-handed takeback at the throat");
                }
                if (frame==0)
                    Check(j[12].z<j[10].z-.154f && (j[12]-j[10]).Length()>.44f,
                          "free arm separates behind the shoulder by contact");
            }
            if (swing==2)
            {
                if (frame==-12)
                    Check(chest<-52 && j[9].z>j[6].z+.19f && j[9].y<.105f,
                          "backhand leads on the racket-side foot");
                if (frame==0 && p.SingleDrive())
                    Check(chest<-36 && (j[15]-j[13]).Length()>.61f,
                          "one-handed backhand stays side-on and extends through contact");
                if (frame==0 && p.TwoHands())
                    Check(chest>-27 && (j[12]-j[15]-pose.bone[16].up*.08f).Length()<.01f,
                          "two hands stay on the grip as the torso unwinds");
                if (frame==48 && p.SingleDrive())
                    Check(std::abs(j[9].z-j[6].z)<.089f && j[6].y>.087f,"back foot comes around after the drive");
            }
            trace<<p.Description().Family<<','<<swing<<','<<frame<<','<<p.MotionTime<<','
                <<hips<<','<<chest<<','
                <<(j[15]-j[13]).Length()<<','<<track.Yaw<<','<<track.Pitch;
            for (Vec v:{j[0],j[6],j[9],j[12],j[13],j[14],j[15],centre})
                trace<<','<<v.x<<','<<v.y<<','<<v.z;
            trace<<','<<RacketTrack::Measurement::From(p,pose).Shoulder<<'\n';
            if (frame==0) error=std::max(error,(centre-target).Length()*p.Scale());
            if (frame>-67) peakStep=std::max(peakStep,(centre-prev).Length()/step);
            prev=centre;
        }
    }
    trace.close();
    Check(bool(trace),"stroke measurements written");
    Check(error<.002f,"drive, spin, one-handed, two-handed and sliced backhands meet within 2 mm");
    Check(peakStep<45.f,"bounded continuous across-body racket speed");
}
