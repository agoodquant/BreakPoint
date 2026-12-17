#include "../Source/BreakPoint/MatchPilot.h"
#include <cstdio>
#include <vector>
#include <numeric>

using namespace Harbour;

struct Heights
{
    std::vector<float> heights;
    float depth=0,pace=0,offset=0;
    int low=0,waist=0,high=0;
    void Sample(const Player& hitter,float rebound,float speed)
    {
        heights.push_back(hitter.HitHeight);
        depth+=rebound;
        pace+=speed;
        offset+=std::abs(hitter.Z);
        if (hitter.HitHeight<.51f) ++low;
        else if (hitter.HitHeight<1.17f) ++waist;
        else ++high;
    }
    void Report(const char* type)
    {
        if (heights.empty()) return;
        std::sort(heights.begin(),heights.end());
        float n=float(heights.size());
        std::printf("  %-9s%5zu h p10 %.2f p50 %.2f p90 %.2f  knee %2.0f%% waist %2.0f%% upper %2.0f%%  bounce %.1f position %.1f pace %.0f\n",
            type,heights.size(),heights[size_t(.1f*n)],heights[heights.size()/2],heights[size_t(.9f*n)],
            low*100/n,waist*100/n,high*100/n,depth/n,offset/n,pace/n);
    }
};

int main()
{
    for (int surface=0;surface<3;++surface)
    {
        Heights flat,spin,slice,block,second,high,volley;
        int rallies=0,hits=0,longer=0,attacks=0,late=0;
        for (int index=0;index<230;++index)
        {
            Session match;
            MatchPilot::Select(match,surface,index);
            Controls input;
            input.Accept=true;
            match.Update(input,0);
            const auto& g=match.Game;
            for(int i=0;i<5100;++i)
            {
                const bool afterServe=g.service,defending=g.LateReturn;
                const auto kind=g.LastStroke;
                const bool bounced=g.bounces>0;
                const float speed=g.LastSpeed,depth=std::abs(g.Incoming.GuideZ);
                input=MatchPilot::Play(g,index);
                auto cue=match.Update(input,Session::Step);
                if (cue.Contact && g.Hits>1)
                {
                    auto& group=afterServe?second:!bounced?volley:defending?block:
                        kind==Stroke::Topspin?spin:kind==Stroke::Drive?flat:kind==Stroke::Slice?slice:high;
                    group.Sample(g.Players[1-g.Receiver],depth,speed);
                    if (g.RisingDrive) ++attacks;
                    if (g.LateReturn) ++late;
                }
                if(cue.Point)
                {
                    ++rallies;
                    if(g.Hits>=5) ++longer;
                    hits+=g.Hits;
                    break;
                }
            }
        }
        std::printf("Surface %d  mean %.1f  5+ %d/%d  blocks %d attacks %d\n",surface,hits/float(rallies),longer,rallies,late,attacks);
        flat.Report("flat");
        spin.Report("spin");
        slice.Report("slice");
        block.Report("block");
        second.Report("serve");
        volley.Report("volley");
        high.Report("touch");
    }
}
