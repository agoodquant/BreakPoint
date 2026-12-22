#pragma once

void CheckFacialTiming()
{
    using Key=FaceAction;
    // A single step in the control signal should move the lip first.
    // Sample the same constant target in one long or two short ticks.
    const StrokeExpression rest{};
    auto target=rest;
    target[Key::Open]=target[Key::Lift]=target[Key::TightenL]=1.f;
    target[Key::LookUp]=target[Key::BraceL]=.54f;
    auto first=target;
    first.Follow(rest,Dt);
    Check(first[Key::Lift]>first[Key::Open] && first[Key::Open]>first[Key::TightenL] &&
          first[Key::LookUp]==.54f && first[Key::BraceL]==.54f,"lip, jaw and cheek timing");
    auto direct=target,next=target;
    direct.Follow(rest,2*Dt);
    next.Follow(first,Dt);
    for (int i=0;i<int(Key::Count);++i)
        Check(std::abs(direct.Weights[i]-next.Weights[i])<1.e-6f,"facial timing follows elapsed seconds");
    auto pause=target;
    pause.Follow(first,0);
    Check(pause==first,"paused muscles stay still");
    first.Follow(rest,-Dt);
    Check(first==pause,"a backwards cut keeps the sampled shape");
}

void CheckImpactReaction(const Rig& rig)
{
    CheckFacialTiming();
    using Key=FaceAction;
    const auto flight=[](float speed,float rotation,int side=0,int hand=1)
    {
        const float sign=side ? -1.f : 1.f;
        BallMotion arriving{},leaving{};
        arriving.Vz=-19.f*sign;
        leaving.Vz=speed*sign;
        leaving.Vx=-6.f*sign*hand;
        leaving.Wx=rotation*BallMotion::Rpm*sign;
        return ContactLoad::From(arriving,leaving,side,hand);
    };
    const auto drive=flight(40,770),cut=flight(18,770),spin=flight(40,3800);
    const auto mirrored=flight(40,3800,1,-1);
    Check(mirrored.Push==spin.Push && mirrored.Speed==spin.Speed && mirrored.SurfaceSpeed==spin.SurfaceSpeed &&
          spin.SurfaceSpeed>13 && spin.Speed>40 && spin.Speed<41,"same ball load after changing ends and handedness");
    for (int id:{0,7})
    {
        Player p=Player::Select(id);
        p.Motion=1;
        p.Swing=Stroke::Drive;
        auto take=[&](float t,const ContactLoad& impact)
        {
            p.SwingTime=t;
            p.MotionTime=t/(t<0 ? .56f : p.FollowTime());
            p.Impact=impact;
            Pose pose;
            pose.Sample(rig,p);
            PlayerFocus gaze;
            gaze.Track(p,pose,{.69f,1.05f,.46f},true,false,false,2.f+t,Dt);
            return std::make_pair(gaze.Actions,MuscleLoad::From(pose,p));
        };
        for (float t:{-.083f,0.f})
        {
            const auto a=take(t,drive),b=take(t,spin),c=take(t,cut);
            Check(a.first==b.first && b.first==c.first &&
                  a.second.Expansion==b.second.Expansion && a.second.Limb[14].Flex==c.second.Limb[14].Flex,
                  "the outgoing ball cannot change the wind-up or contact");
        }
        const auto hard=take(.114f,drive),soft=take(.114f,cut),brushed=take(.114f,spin);
        Check(hard.first[Key::Open]>soft.first[Key::Open]+.155f &&
              hard.second.Expansion<soft.second.Expansion-.19f,"jaw and ribs release together on a drive");
        Check(brushed.first[Key::Blow]>hard.first[Key::Blow]+.08f &&
              brushed.second.Limb[14].Extend>hard.second.Limb[14].Extend+.11f,
              "active forearm and rounded lip on a heavily brushed ball");
        const auto finish=take(.231f,drive).second,block=take(.231f,cut).second;
        Check(finish.Limb[13].Flex>block.Limb[13].Flex+.055f &&
              finish.Check[1]>block.Check[1]+.046f,"a quicker swing loads the braking shoulder");
        Check(take(.114f,drive).first==hard.first,"repeat the contact after a seek");
        p.Impact=drive;
        const auto feel=[&](float t)
        {
            p.SwingTime=t;
            return StrokeBreath(p).Reaction;
        };
        const auto early=feel(.019f),peak=feel(.114f),done=feel(.501f);
        Check(early.Forearm>0 && early.Shoulder==0 && peak.Shoulder>early.Shoulder &&
              done.Forearm==0 && done.Shoulder==0 && done.Breath==1,"arm absorbs then releases the impact");
        p.Impact={};
        Check(feel(.093f).Strain==0 && feel(.093f).Breath==1,"a miss cannot transmit contact");
        p.Feeding=true;
        p.Impact=drive;
        Check(feel(.094f).Forearm==0 && feel(.094f).Strain==0,"the feeder never absorbs a return");
    }
}
