#pragma once
#include "../Source/BreakPoint/BallCover.h"

void CheckCover()
{
    Check(BallCover::Resolved(287,52,false) && BallCover::Resolved(645,12,false) &&
          !BallCover::Resolved(645,48,false),"use the detailed felt when a long lens resolves the ball");
    Check(!BallCover::Resolved(620,18,false) && BallCover::Resolved(620,18,true),
          "retain the detail between the two zoom thresholds");
    Check(!BallCover::Resolved(1800,16,true),"keep the match ball light on the high camera");
    const BallCover ball;
    const int core=BallCover::Shell;
    const int fibres=int(ball.Points.size()-core)/3;
    Check(fibres>=15200 && ball.Indices.size()%3==0,"complete ball and felt");
    float low=1,high=0;
    int seams=0;
    for (int i=0;i<int(ball.Points.size());++i)
    {
        const auto& v=ball.Points[i];
        const float radius=v.Position.Length();
        low=std::min(low,radius);
        high=std::max(high,radius);
        Check(std::abs(v.Normal.Length()-1)<.001f,"finite unit normal");
        Check(v.Position.Dot(v.Normal)>.019f,"outward ball normal");
        if (i<core && v.Seam>.9f)
        {
            ++seams;
            Check(radius<BallMotion::Radius-.00022f,"inset seam band");
        }
        if (i>=core) Check(v.Seam==0 && v.Strand==1,"clear seam at pile");
    }
    for (size_t k=0;k<ball.Indices.size();k+=3)
    {
        const auto& a=ball.Points.at(ball.Indices[k]);
        const auto& b=ball.Points.at(ball.Indices[k+1]);
        const auto& c=ball.Points.at(ball.Indices[k+2]);
        Vec n=((c.Position-a.Position)*1000).Cross((b.Position-a.Position)*1000);
        Check(n.Length()>.000001f,"no zero area triangles");
        if (a.Strand==0) Check(n.Dot(a.Normal)>0,"consistent triangle winding");
    }
    Check(low>.03304f && high<.03407f && seams>540,"ball cover tracks regulation shell");
    std::printf("Ball %d base vertices, %d tufts, radius %.2f to %.2f mm\n",core,fibres,1000*low,1000*high);
}
