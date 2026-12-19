#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <optional>

namespace Harbour
{
struct Preferences
{
    enum Row { Quality, Smoothing, FrameLimit, Details, Guides, Introductions, Effects, Crowd, Counter,
               Highlights, Pace, Vibration, Count };
    inline static constexpr int Limits[]={3,2,6,3,3,2,11,11,2,3,2,3};
    static constexpr int Defaults[]={1,1,0,0,1,1,9,8,0,1,0,1};
    static_assert(std::size(Limits)==Count && std::size(Defaults)==Count);
    std::array<int,Count> Values{};
    int Selection{};
    bool Shown=false;
    Preferences() {Reset();}
    int operator[](Row row) const {return Values[row];}
    void Reset()
    {
        std::copy(std::begin(Defaults),std::end(Defaults),Values.begin());
        savedDisplay.reset();
    }
    // Keep an undo option until a manual display edit. Only the three
    // ordinary preference values are persisted in the player record.
    bool CanUndoPreset() const {return savedDisplay.has_value();}
    void Toggle30FPS()
    {
        if (savedDisplay)
        {
            Values[Quality]=(*savedDisplay)[0];
            Values[Smoothing]=(*savedDisplay)[1];
            Values[FrameLimit]=(*savedDisplay)[2];
            savedDisplay.reset();
            return;
        }
        savedDisplay=std::array{Values[Quality],Values[Smoothing],Values[FrameLimit]};
        Values[Quality]=0;
        Values[Smoothing]=0;
        Values[FrameLimit]=Rate30;
    }
    void Validate()
    {
        for (int i=0;i<Count;++i) Values[i]=std::clamp(Values[i],0,Limits[i]-1);
    }
    void Change(int axis,int delta,int index=-1)
    {
        Selection=index>=0 ? std::min(index,Count-1) : (Selection+axis%Count+Count)%Count;
        if (delta && Selection<=FrameLimit) savedDisplay.reset();
        const int m=Limits[Selection];
        int& item=Values[Selection];
        if (Selection==Effects || Selection==Crowd) item=std::clamp(item+std::clamp(delta,-1,1),0,10);
        else item=(item+m+delta%m)%m;
    }
    int MaxFPS() const
    {
        // Preserve the first four indices in existing player saves.
        constexpr int rates[]={60,90,120,0,30,45};
        static_assert(std::size(rates)==Limits[FrameLimit]);
        static_assert(rates[Rate30]==30);
        return rates[Values[FrameLimit]];
    }
    int DisplayLimit(bool focused,bool menu) const
    {
        if (!focused) return 15;
        const int limit=MaxFPS();
        return menu && (!limit || limit>45) ? 45 : limit;
    }
    float Resolution(int width,int height) const
    {
        if (width<=0 || height<=0 || Values[Quality]==2) return 100;
        const float budget=Values[Quality]==0 ? 1280.f*720.f : 1920.f*1080.f;
        // A 50% floor on a 4K display would turn Performance back into
        // 1080p. Keep the court at 720p and the HUD at output resolution.
        const float floorPercent=Values[Quality]==0 ? 100.f/3 : 50.f;
        return std::clamp(100.f*std::sqrt(budget/(float(width)*float(height))),floorPercent,100.f);
    }
    bool ShowMarkers(bool practice) const {return Values[Guides]==2 || (practice && Values[Guides]==1);}
private:
    static constexpr int Rate30=4;
    std::optional<std::array<int,3>> savedDisplay;
};
}
