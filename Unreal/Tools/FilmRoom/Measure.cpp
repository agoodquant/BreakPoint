// Reproduce each slow camera's solved pose between the same two ticks as
// ReelDirector. A changed player, strike or camera clock rejects the export
// in build.py. No pixels or estimated joint locations are used as inputs.
#include "../../Source/BreakPoint/ShotPlayback.h"
#include "../../Source/BreakPoint/RacketTrack.h"
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace Harbour;
struct FrameReading
{
    RacketTrack::Measurement Racket;
    float FootLead,Running,Hips;
    int Strike{},Speed{},Spin{},Height{};

    FrameReading(const Rig& rig,const Moment& moment,int side)
    {
        const Player& p=moment.Players[side];
        Pose pose;
        pose.Sample(rig,p);
        Racket=RacketTrack::Measurement::From(p,pose,side);
        // In the shared rig ankle 9 is on the racket side. Positive lead
        // means the anatomical right ankle is closer to the net at either end.
        FootLead=p.Hand*p.Scale()*(pose.joint[9].z-pose.joint[6].z);
        Running=std::hypot(p.VelocityX,p.VelocityZ);
        Hips=.5f*p.Scale()*(pose.joint[4].y+pose.joint[7].y);
    }
};

int Round(float x) {return int(std::floor(x+.5f));}

void Measure(const Rig& rig,int clip,const MatchCut& cut,std::ostream& csv)
{
    MatchCut::Range window;
    if (cut.Slow<2 || !cut.Locate(window,true) || window.Player<0)
        throw std::runtime_error("Could not locate contact in clip "+std::to_string(clip));
    Session play;
    play.MotionRig=&rig;
    play.KeepReplay=false;
    MatchPilot::Select(play,cut.Surface,cut.Variation);
    Controls keys;
    keys.Accept=true;
    play.Update(keys,0);
    play.Game.SettleServe();
    int tick=0;
    for (;tick<window.FirstTick;++tick)
        play.Update(MatchPilot::Play(play.Game,cut.Variation),Session::Step);

    std::vector<FrameReading> samples;
    ShotPlayback playback;
    const int side=window.Player;
    const int identity=play.Game.Players[side].Identity;
    int matches=0;
    while (!playback.Finished(cut,window))
    {
        bool strike=false;
        for (int i=0;i<2;++i)
        {
            const auto event=playback.Advance(play,cut,window,tick,keys);
            if (event.Contact && play.Game.Hits==cut.Contact)
            {
                if (i!=1 || play.Game.Receiver==side)
                    throw std::runtime_error("Hitter or frame boundary changed");
                strike=true;
            }
        }
        samples.emplace_back(rig,playback.Picture(play,cut),side);
        if (strike)
        {
            auto& read=samples.back();
            const auto& ball=play.Game.ball;
            if ((read.Racket.Strings-Vec{ball.X,ball.Y,ball.Z}).Length()>.025f)
                throw std::runtime_error("String centre misses the ball in clip "+std::to_string(clip));
            read.Strike=play.Game.Hits;
            read.Speed=Round(play.Game.LastSpeed);
            read.Spin=Round(BallMotion::Length(ball.Wx,ball.Wy,ball.Wz)/BallMotion::Rpm);
            read.Height=Round(ball.Y*100);
            ++matches;
        }
    }
    if (matches!=1 || samples.size()<2) throw std::runtime_error("Missing or repeated strike");
    const int count=int(samples.size());
    for (int i=0;i<count;++i)
    {
        const auto& s=samples[i];
        const int a=std::max(i-1,0),b=std::min(i+1,count-1);
        // These distances are between exposure times. Convert back from
        // recorded time to on-court speed before reporting km/h.
        const Vec velocity=(samples[b].Racket.Strings-samples[a].Racket.Strings)*(60.f*cut.Slow/(b-a));
        const float angle=std::atan2(velocity.y,std::hypot(velocity.x,velocity.z))*180.f/Pi;
        csv<<clip<<','<<i<<','<<identity<<','<<cut.Slow<<','<<s.Strike<<','<<s.Speed<<','
           <<s.Spin<<','<<s.Height<<','<<Round(velocity.Length()*3.6f)<<','<<Round(angle)<<','
           <<Round(s.Racket.Separation())<<','<<Round(100*s.FootLead)<<','<<Round(100*s.Hips)
           <<','<<Round(10*s.Running)<<'\n';
    }
}
}

int wmain(int argc,wchar_t** argv)
{
    if (argc!=2)
    {
        std::fputs("Pass an unused filename for Movement.csv\n",stderr);
        return 2;
    }
    try
    {
        const std::filesystem::path target(argv[1]);
        if (std::filesystem::exists(target)) throw std::runtime_error("Output already exists");
        Rig rig{};
        std::ifstream file("Content/Match/Player.bin",std::ios::binary);
        std::array<char,4> magic{};
        if (!file.read(magic.data(),4) || magic!=std::array<char,4>{'B','P','P','2'} ||
            !file.read(reinterpret_cast<char*>(&rig),sizeof(rig)))
            throw std::runtime_error("Missing or invalid player rig");
        std::ostringstream text;
        text<<"clip,frame,player,slow,hit,kmh,rpm,height_cm,racket_kmh,path_deg,separation_deg,"
               "right_lead_cm,hips_cm,run_dm_s\n";
        for (int i:{3,4,6}) Measure(rig,i,FilmCuts[i],text);
        const int offset=int(std::size(FilmCuts)+std::size(StudyCuts));
        for (int i=0;i<int(std::size(PressureCuts));++i)
            if (PressureCuts[i].Contact) Measure(rig,offset+i,PressureCuts[i],text);
        std::ofstream csv;
        csv.exceptions(std::ios::badbit|std::ios::failbit);
        csv.open(target);
        csv<<text.str();
        csv.close();
        std::puts("Measured 12 slow-motion chapters at their recorded frame times.");
        return 0;
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr,"Motion export failed: %s\n",error.what());
        return 1;
    }
}
