#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace Harbour
{
// Visibility from a point on the dental mesh through the aperture
// formed by the actual lip margins. The head uses centimetres.
struct MouthLight
{
    struct Point { float Forward,Across,Up; };
    static constexpr int Columns=17;
    using Lip=std::array<Point,Columns>;
    Lip Top,Bottom;

    // The two fitted heads share the same atlas. Sample the inner rim,
    // following the turn of each corner rather than a horizontal line.
    static float U(int i) {return .5f-.0102f*(i-Columns/2);}
    static float V(int i,bool upper)
    {
        const float y=(i-Columns/2)/8.f;
        return upper ? .5746f+.0082f*y*y : .5944f-.0067f*y*y;
    }

    static Point At(const Lip& lip,float y)
    {
        int i=1;
        while (i<Columns-1 && y>lip[i].Across) ++i;
        const auto& a=lip[i-1];
        const auto& b=lip[i];
        const float t=std::clamp((y-a.Across)/std::max(.001f,b.Across-a.Across),0.f,1.f);
        return {a.Forward+t*(b.Forward-a.Forward),y,a.Up+t*(b.Up-a.Up)};
    }
    float Exposure(Point p) const
    {
        const auto high=At(Top,p.Across),low=At(Bottom,p.Across);
        const float gap=high.Up-low.Up;
        if (gap<=0.f) return 0.f;
        const float depth=std::max(.23f,.5f*(high.Forward+low.Forward)-p.Forward);
        const float left=p.Across-.5f*(Top.front().Across+Bottom.front().Across);
        const float right=.5f*(Top.back().Across+Bottom.back().Across)-p.Across;
        const auto edge=[depth](float h) {return h/std::sqrt(depth*depth+h*h);};
        const float vertical=edge(high.Up-p.Up)+edge(p.Up-low.Up);
        const float width=edge(left)+edge(right);
        return std::clamp(.25f*vertical*width,0.f,1.f);
    }
};
}
