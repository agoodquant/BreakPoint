#include "../Source/BreakPoint/MatchPilot.h"
#include "../Source/BreakPoint/AudioTrack.h"
#include "NetAudit.h"
#include "DrillAudit.h"
#include "ServeAudit.h"
#include <string_view>
#include <fstream>
#include <memory>
#include <cstdio>
#include <cstdlib>

using namespace Harbour;
int main(int argc,char** argv)
{
    if (argc>1 && std::string_view(argv[1])=="-profiles")
        return HarbourTest::NetAudit{}.Play(argc>2 ? std::clamp(std::atoi(argv[2]),1,20) : 2);
    if (argc>1 && std::string_view(argv[1])=="-drills")
        return HarbourTest::DrillAudit{}.Run();
    if (argc>1 && std::string_view(argv[1])=="-serve")
        return HarbourTest::ServeAudit{}.Run(argc>2 ? std::clamp(std::atoi(argv[2]),1,12) : 2);
    bool detail=argc>1;
    for (int surface=0;surface<3;++surface)
    for (int index=0;index<230;++index)
    {
        if(detail && (surface!=std::atoi(argv[1]) || (argc>2 && index!=std::atoi(argv[2])))) continue;
        Session match;
        MatchPilot::Select(match,surface,index);
        const auto sound=argc>3 ? std::make_unique<AudioTrack>() : nullptr;
        if (sound)
        {
            std::ifstream file("Unreal/Content/Match/Stand.bin",std::ios::binary);
            const std::vector<uint8_t> data(std::istreambuf_iterator<char>(file),{});
            if (!sound->LoadStands(data.data(),data.size())) return 6;
        std::ifstream impacts("Unreal/Content/Match/Contacts.bin",std::ios::binary);
        const std::vector<uint8_t> samples(std::istreambuf_iterator<char>(impacts),{});
        if (!sound->LoadContacts(samples.data(),samples.size())) return 7;
        }
        const int level=match.Setup.Options[3];
        Controls input;
        input.Accept=true;
        match.Update(input,0);
        const auto& g=match.Game;
        int attacks=0,left=0,right=0,deep=0,lates=0,shots=0,shotsAt=0;
        float line=10.f;
        bool fault=false;
        for (int i=0;i<3600;++i)
        {
            input=MatchPilot::Play(g,index);
            const auto events=match.Update(input,Session::Step);
            if (sound) sound->Tick(i,match,input,events);
            fault|=events.Fault;
            if (events.Contact)
            {
                const auto& p=g.Players[1-g.Receiver];
                ++shots;
                if (g.RisingDrive) ++attacks;
                if (g.LateReturn) ++lates;
                if (std::abs(g.ball.X)>2.55f) ++deep;
                if (p.Motion==1) ++right;
                if (p.Motion==2 && p.Backhand==0) ++left;
                if (detail) std::printf("  %4d %d %s %s %s%s %.1f %.2f %.2f %.2f\n",i,1-g.Receiver,p.Description().Family,
                    p.Motion==0?"Serve":p.Motion==1?"FH":p.Backhand?"BH2":"BH1",
                    g.LastStroke==Stroke::Drive?"Drive":g.LastStroke==Stroke::Topspin?"Spin":g.LastStroke==Stroke::Slice?"Slice":
                    g.LastStroke==Stroke::Drop?"Drop":g.LastStroke==Stroke::Lob?"Lob":"KickMix",
                    g.RisingDrive?" ATTACK":g.LateReturn?" LATE":"",g.LastSpeed,p.HitHeight,g.ball.X,g.ball.Z);
            }
            const auto& landing=g.Response.Landing;
            if (landing.Age==0 && landing.Judged)
            {
                if (std::abs(landing.Margin)<std::abs(line)) {line=landing.Margin; shotsAt=i;}
            }
            if (events.Point)
            {
                if (detail || (!fault && shots>=5))
                    std::printf("%d %3d %s %s %d   %d hits %d deep %d 1bh %d fh %d attack %d late %.3f line at %d win%d %d ticks\n",
                    surface,index,g.Players[0].Description().Family,g.Players[1].Description().Family,
                    level,shots,deep,left,right,attacks,lates,line,shotsAt,g.LastWinner,i);
                if (sound)
                {
                    for (int k=1;k<=210;++k) sound->Tick(i+k,match,{},match.Update({},Session::Step));
                    const auto data=sound->Wave(i+211);
                    std::ofstream wav(argv[3],std::ios::binary);
                    wav.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
                    if (!wav) return 2;
                    std::printf("%d cues, %zu bytes\n",sound->CuesRecorded(),data.size());
                }
                break;
            }
        }
    }
}
