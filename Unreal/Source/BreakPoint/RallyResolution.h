#pragma once
#include <algorithm>
#include <cmath>

namespace Harbour
{
// Only the moving court in Performance / FXAA may borrow pixels. Keep
// the score at output size and return to the selected budget on pause.
// Measure work without the wait imposed by the frame limiter. Individual
// hitches have one vote, just like ordinary frames.
class RallyResolution
{
    int step=0;
    double elapsed=0,headroom=0;
    int frames=0,late=0,early=0;

    void NextWindow()
    {
        elapsed=0;
        frames=late=early=0;
    }
public:
    // Supply zero seconds for a still or a window without focus.
    int Observe(double seconds,double idle)
    {
        if (!(seconds>0.))
        {
            NextWindow();
            headroom=0;
            return 0;
        }
        if (seconds>.25) return step; // Window drag or resuming after a stall.
        elapsed+=std::min(seconds,.09);
        ++frames;
        const double work=seconds-std::clamp(idle,0.,seconds);
        late+=work>.037;
        early+=work<.026;
        if (frames<10 || elapsed<.72) return step;
        if (late*5>=frames*3)
        {
            step=std::min(2,step+1);
            headroom=0;
        }
        else if (step && early*5>=frames*4)
        {
            headroom+=elapsed;
            if (headroom>=4.)
            {
                --step;
                headroom=0;
            }
        }
        else headroom=0;
        NextWindow();
        return step;
    }

    static float Percent(int stage,int width,int height,float selected)
    {
        if (!stage || width<=0 || height<=0) return selected;
        // 720p, 630p and 540p on a 16:9 screen. A small native
        // viewport and the game's 4K projection need different floors.
        const float minimum=100.f*std::sqrt((960.f*540.f)/(float(width)*float(height)));
        return std::min(selected,std::max(minimum,selected*(1.f-.125f*stage)));
    }
};
}
