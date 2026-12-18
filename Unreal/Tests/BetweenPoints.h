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
    Check(count==42,"all shot and court speed combinations");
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
