#include "MatchCanvas.h"
#include "LineReview.h"

namespace
{
FString StrokeTitle(const Harbour::ShotMark& Mark)
{
    const TCHAR* Contact[]={TEXT("FIRST SERVE"),TEXT("SECOND SERVE"),TEXT("FOREHAND"),
        TEXT("BACKHAND"),TEXT("SMASH"),TEXT("FH VOLLEY"),TEXT("BH VOLLEY")};
    static_assert(UE_ARRAY_COUNT(Contact)==int(Harbour::ContactType::BackhandVolley)+1);
    const TCHAR* Spin[]={TEXT("FLAT"),TEXT("SLICE"),TEXT("LOB"),TEXT("DROP"),TEXT("TOPSPIN"),TEXT("KICK + SLICE")};
    FString Name=Contact[int(Mark.Contact)];
    if (Mark.Return) Name+=TEXT(" RETURN");
    if (Mark.Late) return Name+TEXT("   /   LATE BLOCK");
    const bool Kick=Mark.Contact<=Harbour::ContactType::SecondServe && Mark.Shot==Harbour::Stroke::Topspin;
    return Name+TEXT("   /   ")+(Kick?TEXT("KICK"):Spin[int(Mark.Shot)]);
}
}

void FMatchCanvas::ShotMap()
{
    using Placement=Harbour::Placement;
    using Journal=Harbour::ShotJournal;
    const auto& Marks=G.Journal;
    const float X=W/2-525,Y=H/2-364;
    const TCHAR* Filters[]={TEXT("ALL SHOTS"),TEXT("FIRST SERVES"),TEXT("SECOND SERVES"),TEXT("RETURNS"),
        TEXT("FOREHANDS"),TEXT("BACKHANDS"),TEXT("VOLLEYS"),TEXT("TOPSPIN"),TEXT("FLAT DRIVES"),TEXT("SLICES")};
    static_assert(UE_ARRAY_COUNT(Filters)==int(Harbour::ShotFilter::Count));
    Rect(0,0,W,H,FLinearColor(.001f,.004f,.009f,.61f));
    Rect(X,Y,1050,728,Navy);
    Rect(X,Y,1050,4,Mint);
    Emblem(X+39,Y+40,22,Mint);
    Type(TEXT("SHOT MAP"),X+91,Y+32,24,White,false,true);
    Type(Filters[int(Play.Filter)],X+468,Y+43,14,Mint,true);
    Button(Action::PrevFilter,TEXT(""));
    Button(Action::NextFilter,TEXT(""));
    Chev(X+334,Y+55,7,Hot(Action::PrevFilter)?Navy:Mint,true);
    Chev(X+601,Y+55,7,Hot(Action::NextFilter)?Navy:Mint);
    Button(Action::ShotMap,TEXT("G    STATISTICS"));
    Button(Action::Back,TEXT("Tab    CLOSE"));

    constexpr float Scale=29.f;
    constexpr float Half=Scale*Harbour::LineReview::Singles;
    constexpr float NetToBase=Scale*Harbour::LineReview::Baseline;
    constexpr float ShortLine=Scale*Harbour::LineReview::ServiceLine;
    const float Center[2]={X+277,X+773},Net=Y+546;
    const auto WhiteLine=FLinearColor(.431f,.59f,.676f);
    const FLinearColor Colours[2]={Mint,Teal};
    for (int Side=0;Side<2;++Side)
    {
        const float Mid=Center[Side];
        const float Left=Mid-Half;
        Rect(Mid-237,Y+97,474,524,FLinearColor(.01f,.026f,.042f));
        int32 Inside=0,Count=0,Total=0,Late=0;
        for (int I=0;I<Marks.Count();++I)
        {
            const auto& Mark=Marks[I];
            if (Mark.Hitter!=Side || !Mark.Matches(Play.Filter)) continue;
            Inside+=Mark.Result==Placement::In;
            Total+=Mark.Pace;
            Late+=Mark.Late;
            ++Count;
        }
        Type(Family(Side),Mid-213,Y+115,17,Colours[Side]);
        Type(FString::Printf(TEXT("%d / %d   IN"),Inside,Count),Mid+150,Y+119,13,White,true);
        Rect(Mid-213,Y+152,426,1,Line);
        const auto Court=G.Surface==1 ? FLinearColor(.214f,.071f,.04f) : G.Surface==2 ?
                         FLinearColor(.043f,.135f,.091f) : FLinearColor(.024f,.096f,.19f);
        const float Lane=Scale*1.37f;
        Rect(Left-Lane,Net-NetToBase,Half*2+Lane*2,NetToBase,Court);
        Rect(Left-Lane,Net-NetToBase,Half*2+Lane*2,2,WhiteLine);
        Rect(Left,Net-ShortLine,Half*2,1.5f,WhiteLine);
        for (float Span:{-Half-Lane,-Half,Half,Half+Lane})
            Rect(Mid+Span-1,Net-NetToBase,1.7f,NetToBase,WhiteLine);
        Rect(Mid-1,Net-ShortLine,1.8f,ShortLine,WhiteLine);
        Rect(Mid-1,Net-NetToBase,2,8,WhiteLine);
        Rect(Left-Lane-11,Net-1.5f,Half*2+Lane*2+22,3,White);
        Type(TEXT("NET"),Mid+192,Net-9,10,Cool,true);
        if (!Count) Type(TEXT("No placements yet"),Mid,Net-264,14,White,true);
        FString Summary=Count ? FString::Printf(TEXT("AVERAGE    %d km/h       /       LATE BLOCKS    %d"),
                    FMath::RoundToInt(float(Total)/Count),Late) : TEXT("FROM THE HITTER'S END");
        Type(Summary,Mid,Y+578,12,Cool,true);
    }
    int32 Last=INDEX_NONE,Nearest=INDEX_NONE;
    float Closest=15*15;
    auto Locate=[&](const Harbour::ShotMark& M)
    {
        const float Width=FMath::Clamp(M.X*.01f*Scale,-197.f,197.f);
        const float Deep=FMath::Clamp(M.Depth*.01f*Scale,-16.f,NetToBase+33.f);
        return FVector2f(Center[M.Hitter]+Width,Net-Deep);
    };
    for (int I=0;I<Marks.Count();++I)
    {
        const auto& Mark=Marks[I];
        if (!Mark.Matches(Play.Filter)) continue;
        Last=I;
        const FVector2f Dot=Locate(Mark);
        const float D=FMath::Square(Dot.X-Hover.Row)+FMath::Square(Dot.Y-Hover.Direction);
        if (Hot(Action::Chart) && D<=Closest) { Nearest=I; Closest=D; }
        auto Spot=[&](float R,FLinearColor Ink)
        {
            Rect(Dot.X-R,Dot.Y-R*.65f,2*R,1.3f*R,Ink);
            Rect(Dot.X-R*.65f,Dot.Y-R,1.3f*R,2*R,Ink);
        };
        Spot(6.75f,Navy);
        if (Mark.Result==Placement::In) Spot(4.97f,Colours[Mark.Hitter]);
        else
        {
            Rule(Dot.X-4,Dot.Y-4,Dot.X+4,Dot.Y+4,2.8f,Warning);
            Rule(Dot.X+4,Dot.Y-4,Dot.X-4,Dot.Y+4,2.8f,Warning);
        }
    }
    const int32 Selected=Nearest==INDEX_NONE?Last:Nearest;
    if (Selected!=INDEX_NONE)
    {
        const auto& Mark=Marks[Selected];
        const auto P=Locate(Mark);
        for (int32 I=0;I<18;++I)
        {
            const float A=I*UE_TWO_PI/18.f,B=(I+1)*UE_TWO_PI/18.f;
            Rule(P.X+10*FMath::Cos(A),P.Y+10*FMath::Sin(A),P.X+10*FMath::Cos(B),P.Y+10*FMath::Sin(B),1.45f,White);
        }
        const TCHAR* Call[]={TEXT("IN"),TEXT("OUT"),TEXT("NET"),TEXT("FENCE")};
        const FString Note=FString::Printf(TEXT("%s     /     %s     /     %d km/h     /     %s"),
            *Family(Mark.Hitter),*StrokeTitle(Mark),Mark.Pace,Call[int(Mark.Result)]);
        Type(Note,W/2,Y+641,14,White,true);
    }
    else Type(TEXT("Only first bounces and misses are shown"),W/2,Y+641,14,White,true);
    Type(TEXT("Hover a shot     /     A  D  or scroll to filter     /     Orange crosses are misses     /     Last 96 placements"),
         W/2,Y+687,11,Cool,true);
}
