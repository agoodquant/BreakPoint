#pragma once
#include "Session.h"
#include <array>

namespace Harbour
{
// Only a versioned list of numbers is stored. Rebuild the live match from
// validated options on load instead of persisting pointer or object layouts.
struct PlayerRecords
{
    static constexpr int LegacySize=18;
    // Keep the nine settings and four extra drill records at their v3
    // offsets. Version 4 appends the highlight choice after those scores.
    static constexpr int OriginalSettings=9;
    static constexpr int OptionsSize=LegacySize+OriginalSettings;
    static constexpr int OriginalDrills=4;
    static constexpr int DrillsSize=OptionsSize+PracticeSession::Count-OriginalDrills;
    static constexpr int HighlightsSize=DrillsSize+1;
    static constexpr int PaceSize=HighlightsSize+1;
    static constexpr int Version=6;
    static_assert(Preferences::Highlights==OriginalSettings && Preferences::Pace==OriginalSettings+1 &&
                  Preferences::Vibration==OriginalSettings+2 && Preferences::Count==OriginalSettings+3);
    using Data=std::array<int,PaceSize+1>;

    static constexpr bool Matches(int version,int length)
    {
        return (version==1 && length==LegacySize) || (version==2 && length==OptionsSize) ||
               (version==3 && length==DrillsSize) || (version==4 && length==HighlightsSize) ||
               (version==5 && length==PaceSize) || (version==Version && length==int(Data{}.size()));
    }
    static Data Encode(const Session& game,bool night)
    {
        Data values{Version,int(night),int(game.Muted),game.SavedCamera(),game.Matches,game.Wins,game.Titles,game.BestRally};
        std::copy_n(game.BestDrills.begin(),OriginalDrills,values.begin()+8);
        std::copy(game.BestDrills.begin()+OriginalDrills,game.BestDrills.end(),values.begin()+OptionsSize);
        std::copy(game.SavedSetup().Options.begin(),game.SavedSetup().Options.end(),values.begin()+12);
        std::copy_n(game.Options.Values.begin(),OriginalSettings,values.begin()+LegacySize);
        values[DrillsSize]=game.Options[Preferences::Highlights];
        values[HighlightsSize]=game.Options[Preferences::Pace];
        values[PaceSize]=game.Options[Preferences::Vibration];
        return values;
    }

    static bool Decode(Session& game,bool& night,const Data& values)
    {
        if (values[0]<1 || values[0]>Version) return false;
        for (int v:values) if (v<0 || v>1000000) return false;
        if (values[4]<values[5] || values[5]<values[6]) return false;
        night=values[1]!=0;
        game.Muted=values[2]!=0;
        game.Camera=std::min(values[3],BaselineLens::Count-1);
        game.Matches=values[4]; game.Wins=values[5];
        game.Titles=values[6]; game.BestRally=values[7];
        game.BestDrills={};
        for (int n=0;n<OriginalDrills;++n) game.BestDrills[n]=std::min(values[8+n],PracticeSession::Balls);
        std::copy(values.begin()+12,values.begin()+LegacySize,game.Setup.Options.begin());
        game.Options.Reset();
        if (values[0]>=2)
        {
            std::copy(values.begin()+LegacySize,values.begin()+OptionsSize,game.Options.Values.begin());
            if (values[0]>=4) game.Options.Values[Preferences::Highlights]=values[DrillsSize];
            if (values[0]>=5) game.Options.Values[Preferences::Pace]=values[HighlightsSize];
            if (values[0]>=6) game.Options.Values[Preferences::Vibration]=values[PaceSize];
            game.Options.Validate();
        }
        if (values[0]>=3)
            for (int n=OriginalDrills;n<PracticeSession::Count;++n)
                game.BestDrills[n]=std::min(values[OptionsSize+n-OriginalDrills],PracticeSession::Balls);
        game.Setup.Validate();
        return true;
    }
};
}
