#pragma once
#include "../Source/BreakPoint/MatchSamples.h"

void CheckRecovery(const Rig& rig)
{
    float longest=0,ankle=0,maxDelta=0;
    int poses=0;
    for (int id=0;id<TourSize;++id)
    for (auto phase:{Phase::Point,Phase::Finished,Phase::Retry})
    {
        Rally g;
        g.Players[0]=Player::Select(id);
        g.Players[1]=Player::Select((id+1)%TourSize);
        g.ResetPoint();
        g.State=phase;
        g.LastWinner=0;
        g.Hits=8;
        const float initial=g.Players[0].X;
        for (int side=0;side<2;++side)
        {
            auto& p=g.Players[side];
            p.ServingStance=false;
            p.VelocityX=phase==Phase::Retry?0.f:side?5.2f:-6.3f;
            p.VelocityZ=phase==Phase::Retry?0.f:-2.5f;
            p.Stride=.0671f*id;
        }
        int frames=phase==Phase::Retry?150:240;
        Pose previous[2];
        bool celebrated=false,restored=false,walking=false;
        for (int i=0;i<frames;++i)
        {
            g.Step(Dt,0,0,false,Stroke::Drive);
            Check(g.State==phase,"no early reset");
            for (int side=0;side<2;++side)
            {
                const Player& p=g.Players[side];
                Pose pose;
                pose.Sample(rig,p);
                ++poses;
                RecoveryPose response(p);
                if (response.Win>.75f) celebrated=true;
                if (response.Rest>.95f) restored=true;
                if (i>85 && p.Run>.11f) walking=true;
                for (int joint=0;joint<17;++joint)
                {
                    const Vec pt=pose.joint[joint];
                    Check(std::isfinite(pt.Length()),"recovery stays finite");
                    if (i>0 && joint!=16)
                        maxDelta=std::max(maxDelta,(pt-previous[side].joint[joint]).Length());
                }
                for (int root:{4,7})
                {
                    float length=(pose.joint[root+2]-pose.joint[root]).Length();
                    longest=std::max(longest,length);
                    ankle=std::max(ankle,.085f-pose.joint[root+2].y);
                }
                previous[side]=pose;
            }
        }
        Check(restored,"returns to a relaxed stance");
        Check(phase==Phase::Retry ? !celebrated && !walking && initial==g.Players[0].X :
            celebrated && walking,"recovery and result match the call");
        Check(g.Players[0].Run==0 && g.Players[1].Run==0,"rest at end of walk");
        if(phase!=Phase::Finished)
        {
            for (int i=0;i<20;++i) g.Step(Dt,0,0,false,Stroke::Drive);
            Check(g.State==Phase::Ready && g.Players[0].RestTime==0,"new point clears reaction");
        }
    }
    std::printf("After play %d poses, leg %.4f, ankle %.4f, max joint step %.4f m\n",
        poses,longest,ankle,maxDelta);
    Check(longest<.91f && ankle<.012f && maxDelta<.19f,"anatomical post-point motion");
}

void CheckWalkToServe(const Rig& rig)
{
    // Let the call stand, then follow play through the time the camera
    // comes back from a winner. Test both halves of the service rotation.
    int samples=0;
    for (int id=0;id<TourSize;++id)
    for (int total:{1,2,3,4})
    {
        Rally g;
        g.FirstServer=id%2;
        g.Score[0]=total;
        g.Players[0]=Player::Select(id);
        g.Players[1]=Player::Select((id+1)%TourSize);
        g.ResetPoint();
        const Rally ready=g;
        g.State=Phase::Point;
        g.Hits=8;
        g.LastWinner=total%2;
        for (auto& p:g.Players)
        {
            p.ServingStance=false;
            p.X=0;
            p.Stride=.51f;
        }
        PlayerFocus focus[2];
        for (int step=1;step<=192;++step)
        {
            g.Step(Dt,0,0,false,Stroke::Drive);
            for (int side:{0,1})
            {
                auto& p=g.Players[side];
                BodyPose::Record(rig,p);
                Pose pose;
                pose.Sample(rig,p);
                auto& eyes=focus[side];
                eyes.Track(p,pose,{},false,side==1,false,g.Clock,Dt);
                if (step!=192) continue;
                const auto& next=ready.Players[side];
                Check(p.X*next.X>0 && std::abs(next.X-p.X)<std::abs(next.X),
                      "the walk approaches the next service position");
                if (side==g.LastWinner)
                {
                    const float height=pose.joint[12].y;
                    const auto finish=p.Description().Finish;
                    Check(height>.94f && height<1.69f && eyes.Reaction>.6f,
                          "carry the reaction through the replay cut");
                    if (finish==Celebration::Lift) Check(height>1.38f,"lift the fist clear of the shoulder");
                    if (finish==Celebration::LowPull || finish==Celebration::Nod)
                        Check(height<1.25f,"keep the low gesture at the waist");
                    if (finish==Celebration::Turn) Check(eyes.Yaw<-.18f,"turn to the box");
                }
                else
                {
                    const Vec strings=pose.StringCentre()-pose.joint[3];
                    Check(pose.StringCentre().y>.95f && eyes.Pitch>.27f &&
                          eyes.Vergence>.62f && eyes.Orientation().front.Dot(strings.Unit())>.79f,
                          "lift the strings and follow them with the eyes on a loss");
                }
                ++samples;
            }
        }
    }
    std::printf("Service positions and reactions checked for %d players and calls\n",samples);
}

void CheckPostPointHands(const Rig& rig)
{
    int measured=0,contacts=0,players=0;
    float wristStep=0,nearest=1;
    for (int id=0;id<TourSize;++id)
    {
        Rally ace;
        ace.ResetPoint();
        ace.State=Phase::Point;
        ace.LastWinner=0;
        ace.Players[0]=Player::Select(id);
        ace.Hits=1;
        ace.Clock=1.12f;
        ace.Recover(Dt);
        const RecoveryPose quiet(ace.Players[0]);
        Check(quiet.Fist==0 && quiet.Nod>.35f,"acknowledge a routine point with a nod");
        ace.Pulse.Stakes=1;
        ace.Recover(Dt);
        Check(RecoveryPose(ace.Players[0]).Fist>.8f,"react to the same serve on match point");

        // Fitted hands are local authoring assets. The timing and
        // gesture tests above also run on a source-only checkout.
        const std::string path=std::string("Saved/Players/")+Profile(id).Slot+".skin";
        std::ifstream stream(LocalFile(path.c_str()),std::ios::binary);
        if (!stream) continue;
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(stream),{});
        BodyMesh hand;
        Check(hand.Load({bytes.data(),bytes.size()}),"load the player's own hand");
        ++players;
        for (int side:{0,1})
        for (int direction:{-1,1})
        {
            Rally g;
            g.Players[side]=Player::Select(id);
            g.Players[1-side]=Player::Select((id+1)%TourSize);
            g.ResetPoint();
            g.State=Phase::Point;
            g.Hits=6;
            g.Fault=true;
            g.LastWinner=1-side;
            auto& p=g.Players[side];
            p.ServingStance=false;
            p.VelocityX=direction*4.7f;
            Vec last{};
            int held=0;
            for (int i=0;i<238;++i)
            {
                g.Step(Dt,0,0,false,Stroke::Drive);
                BodyPose::Record(rig,p);
                if (p.RestTime<1.f) continue;
                Pose pose;
                pose.Sample(rig,p);
                BodyPose body(pose,p);
                hand.SettleFingertips(pose,p,body);
                const Vec wrist=body.Parts[12].Origin;
                if (last.y>0) wristStep=std::max(wristStep,(wrist-last).Length());
                last=wrist;
                const auto rest=RecoveryPose(p);
                if (rest.Touch<.03f) continue;
                const float gap=hand.FingerGap(pose,body);
                nearest=std::min(nearest,gap);
                ++measured;
                if (gap<.003f && rest.Touch>.97f) ++held;
            }
            Check(held>=10,"fingers settle against the strings during the glance");
            contacts+=held;
        }
    }
    std::printf("Free hand %d players, %d samples, %d touching, min %.2f mm, max step %.1f mm\n",
                players,measured,contacts,nearest*1000,wristStep*1000);
    Check(nearest>-.0001f && wristStep<.045f,"no crossing the strings or jumping on release");
}

void CheckFieldAudio()
{
    SampleRack bank;
    Check(!bank.LoadContacts(nullptr,0),"contacts require a header");
    std::ifstream soundFile(LocalFile("Content/Match/Contacts.bin"),std::ios::binary);
    std::vector<uint8_t> hits(std::istreambuf_iterator<char>(soundFile),{});
    Check(!hits.empty() && bank.LoadContacts(hits.data(),hits.size()),"load recorded ball bank");
    Check(!bank.LoadContacts(hits.data(),hits.size()-1),"reject partial ball bank");
    hits[0]^=0x40;
    Check(!bank.LoadContacts(hits.data(),hits.size()),"reject incorrect bank signature");
    int count=0;
    for (int style=0;style<=int(Effect::GrassBounce);++style)
    {
        const Effect type=Effect(style);
        const std::vector<int16_t>* previous=nullptr;
        for (float speed:{2.f,5.5f,9.f})
        {
            for (int take=0;take<3;++take)
            {
                const auto& clip=bank[{type,.37f,1.f,.13f,take,speed}];
                Check(!previous || *previous!=clip,"different impact recordings");
                Check(clip.size()==SampleRate/2 && clip.front()==0 && clip.back()==0,"contact endpoints");
                Check(*std::max_element(clip.begin(),clip.begin()+SampleRate/50)>1600,
                      "audible contact within the first 20 milliseconds");
                previous=&clip;
                ++count;
            }
            if (type<Effect::Bounce) break;
        }
    }
    Check(count==45,"six shots and nine court and bounce speed combinations, three takes each");
    // A real strike should arrive on the same frame on either side.
    // Reflections depend on the source, not on the camera's zoom.
    auto strike=[&](float x,float z)
    {
        const CourtAcoustics court{x,z};
        return bank.StereoFor({Effect::Drive,.8f,1.f,court.Balance(),1,0.f,court});
    };
    const auto left=strike(-3.76f,-11.f),right=strike(3.76f,-11.f);
    const auto close=strike(0,-12.f),distant=strike(0,12.f);
    Check(left.size()==SampleRate && left.size()==right.size() && left.back()==0 && right.back()==0,
          "spatial cues preserve duration and fade");
    double level[2]{},brightness[2]{};
    for (int i=2;i<int(left.size());i+=2)
    {
        Check(left[i]==right[i+1] && left[i+1]==right[i],"lateral court reflections mirror");
        level[0]+=double(left[i])*left[i];
        level[1]+=double(left[i+1])*left[i+1];
        brightness[0]+=std::abs(close[i]-close[i-2]);
        brightness[1]+=std::abs(distant[i]-distant[i-2]);
    }
    Check(level[0]>level[1]*1.45 && brightness[1]<brightness[0]*.96,
          "near channel leads and far baseline is less bright");
    std::vector<int16_t> pulse(SampleRate/2);
    pulse[0]=16000;
    for (float z:{-12.f,0.f,12.f})
    {
        const auto test=CourtAcoustics{0,z}.Stereo(pulse,Effect::Serve);
        Check(test.front()>6000 && test[1]==test[0],"no added impact delay");
        int reflected=0;
        for (int i=200;i<SampleRate/2;++i) if (test[i*2]>100) {reflected=i;break;}
        Check(reflected>SampleRate/60 && reflected<SampleRate/10,"wall return follows direct sound");
    }
    Check(!bank.LoadStands(nullptr,0),"missing stands use synthetic fallback");
    std::ifstream file(LocalFile("Content/Match/Stand.bin"),std::ios::binary);
    const std::vector<uint8_t> raw(std::istreambuf_iterator<char>(file),{});
    Check(bank.LoadStands(raw.data(),raw.size()),"field recording size");
    for (auto type:{Effect::Crowd,Effect::Ovation})
        for (int i=0;i<3;++i)
        {
            auto sound=bank.StereoFor({type,.21f,1.f,0.f,i});
            auto alt=bank.StereoFor({type,.21f,1.f,0.f,(i+1)%3});
            Check(sound.size()>3*SampleRate && sound!=alt && sound.front()==0 && sound.back()==0,
                  "recording variation and fade");
            long long energy=0;
            for (size_t j=0;j<sound.size();j+=2) energy+=std::abs(sound[j]-sound[j+1]);
            Check(energy>int(sound.size())*260,"different stadium reflections");
        }
}
