#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace Harbour
{
struct Preferences
{
    enum Row { Quality, Smoothing, FrameLimit, Details, Guides, Introductions, Effects, Crowd, Counter, Highlights, Count };
    inline static constexpr int Limits[]={3,2,4,3,3,2,11,11,2,3};
    static constexpr int Defaults[]={1,1,1,0,1,1,9,8,0,1};
    std::array<int,Count> Values{};
    int Selection{};
    bool Shown=false;
    Preferences() {Reset();}
    int operator[](Row row) const {return Values[row];}
    void Reset() {std::copy(std::begin(Defaults),std::end(Defaults),Values.begin());}
    void Validate()
    {
        for (int i=0;i<Count;++i) Values[i]=std::clamp(Values[i],0,Limits[i]-1);
    }
    void Change(int axis,int delta,int index=-1)
    {
        Selection=index>=0 ? std::min(index,Count-1) : (Selection+axis%Count+Count)%Count;
        const int m=Limits[Selection];
        int& item=Values[Selection];
        if (Selection==Effects || Selection==Crowd) item=std::clamp(item+std::clamp(delta,-1,1),0,10);
        else item=(item+m+delta%m)%m;
    }
    int MaxFPS() const
    {
        const int rates[]={60,90,120,0};
        return rates[Values[FrameLimit]];
    }
    float Resolution(int width,int height) const
    {
        if (width<=0 || height<=0 || Values[Quality]==2) return 100;
        const float budget=Values[Quality]==0 ? 1280.f*720.f : 1920.f*1080.f;
        return std::clamp(100.f*std::sqrt(budget/(float(width)*float(height))),50.f,100.f);
    }
    bool ShowMarkers(bool practice) const {return Values[Guides]==2 || (practice && Values[Guides]==1);}
};
}
