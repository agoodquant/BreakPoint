#include "MatchCanvas.h"
#include "PointLabel.h"
#include "VenueDesign.h"

namespace
{
const TCHAR* const CupStageLabels[]={TEXT("QUARTERFINAL"),TEXT("SEMIFINAL"),TEXT("FINAL"),TEXT("CHAMPION")};

FString CupScore(const Harbour::Scoreboard& Board)
{
    FString Result;
    if (Board.SetsNeeded>1)
        Result=FString::Printf(TEXT("SETS   %d - %d      "),Board.Sets[0],Board.Sets[1]);
    if (Board.SetPlay())
        Result+=FString::Printf(TEXT("GAMES   %d - %d      "),Board.Games[0],Board.Games[1]);
    return Result+TEXT("POINTS   ")+Harbour::PointLabel(Board,0)+TEXT(" - ")+Harbour::PointLabel(Board,1);
}
}

void FMatchCanvas::CupDraw()
{
    using Page=Harbour::CupPage;
    const auto& Cup=Play.ShownCup();
    const auto& Set=Play.Resuming() ? Play.SavedCup.Setup : Play.Setup;
    const int32 Stage=Cup.Round;
    const int32 Home=Cup.Draw[0][0],Winner=Cup.Champion();
    const bool Waiting=Play.Bracket==Page::New;
    const float X=W/2-574,Y=H/2-352;
    const float Step=290,Width=235,Center=Y+350;
    Rect(0,0,W,H,FLinearColor(.002f,.005f,.009f,.6f));
    Rect(X,Y,1148,704,Navy);
    Rect(X,Y,1148,4,Mint);
    Emblem(X+39,Y+35,28,Mint);
    Type(TEXT("HARBOUR CUP"),X+96,Y+24,29,White,false,true);
    const TCHAR* Formats[]={TEXT("TIEBREAK TO 7"),TEXT("FIRST TO 3 GAMES"),TEXT("ONE SET"),TEXT("BEST OF 3 SETS")};
    const TCHAR* Levels[]={TEXT("CLUB"),TEXT("TOUR"),TEXT("PRO"),TEXT("ELITE")};
    Type(FString(FVenueDesign::Name(Set.Options[Option::Court])).ToUpper()+TEXT("     /     ")+
         Formats[Set.Options[Option::Format]]+TEXT("     /     ")+Levels[Set.Options[Option::Level]],
         X+97,Y+77,11,Cool);

    FString Tag=CupStageLabels[Stage];
    if (Play.Resuming()) Tag=TEXT("SAVED     /     ")+Tag;
    if (Winner!=INDEX_NONE) Tag=Winner==Home ? TEXT("TITLE WON") : TEXT("DRAW COMPLETE");
    Type(Tag,X+946,Y+44,14,Mint,true);
    Rect(X+39,Y+111,1070,1,Line);

    // Each advancing line meets the midpoint of the two feeding matches.
    for (int32 Round=0;Round<3;++Round)
    {
        const float Left=X+39+Step*Round;
        const int32 Count=4>>Round;
        const float Spacing=108.f*(1<<Round);
        Type(CupStageLabels[Round],Left,Y+126,11,Round==Stage ? Mint : Cool);
        for (int32 Pair=0;Pair<Count;++Pair)
        {
            const float Mid=Center+(Pair-(Count-1)*.5f)*Spacing;
            const bool Known=Round<=Stage,Decided=Round<Stage;
            const bool Next=Round==Stage && Pair==0;
            const int32 Through=Decided ? Cup.Draw[Round+1][Pair] : INDEX_NONE;
            if (Next) Rect(Left-2,Mid-43,Width+4,86,Mint);
            for (int32 Slot=0;Slot<2;++Slot)
            {
                const float Top=Mid-41+Slot*41;
                const int32 Identity=Known ? Cup.Draw[Round][2*Pair+Slot] : INDEX_NONE;
                const bool Won=Decided && Identity==Through;
                const auto Dim=FLinearColor(.009f,.025f,.045f);
                Rect(Left,Top,Width,41,Won?FLinearColor(.034f,.103f,.111f):Known?Tile:Dim);
                if (Identity==Home) Rect(Left,Top,4,41,Mint);
                if (!Known)
                {
                    Type(TEXT("To be decided"),Left+17,Top+10,12,Cool,false,false,true);
                    continue;
                }
                const auto& Athlete=Harbour::Profile(Identity);
                const auto Ink=Won ? Teal : Decided ? Cool : White;
                Type(UTF8_TO_TCHAR(Athlete.Nation),Left+15,Top+13,10,Cool);
                Type(UTF8_TO_TCHAR(Athlete.Name),Left+56,Top+8,14,Ink);
                if (Decided && Pair==0)
                    Type(FString::FromInt(Cup.HomeResults[Round][Slot]),Left+210,Top+8,14,Ink,true);
                else if (Won) Chev(Left+211,Top+20,5,Teal);
            }
            Rect(Left,Mid-.5f,Width,1,Line);
            const float End=Left+Width,Join=End+27;
            const float NextMid=Mid+(Count>1 ? (Pair%2 ? -1.f:1.f)*Spacing/2 : 0);
            const auto Ink=Decided ? Teal : Line;
            Rule(End+2,Mid,Join,Mid,2,Ink);
            Rule(Join,Mid,Join,NextMid,2,Ink);
            if (Pair%2==0) Rule(Join,NextMid,Left+Step-2,NextMid,2,Ink);
        }
    }

    const float Prize=X+1009;
    const auto Gold=Winner==INDEX_NONE ? Cool : FLinearColor(1.f,.68f,.205f);
    Type(TEXT("CHAMPION"),Prize,Y+126,11,Gold,true);
    Rect(Prize-100,Center-117,200,234,Tile);
    Rect(Prize-100,Center-117,200,3,Gold);
    // Fluted cup with two handles, on the same grid as the final match.
    for (int32 I=0;I<38;++I)
    {
        const float T=I/38.f;
        const float Span=27*FMath::Sqrt(1.f-T*T);
        Rect(Prize-Span,Center-72+I,Span*2,1.32f,Gold);
    }
    for (float Dir:{-1.f,1.f})
    {
        Rule(Prize+Dir*21,Center-67,Prize+Dir*39,Center-67,4,Gold);
        Rule(Prize+Dir*39,Center-69,Prize+Dir*34,Center-49,4,Gold);
        Rule(Prize+Dir*34,Center-49,Prize+Dir*12,Center-38,4,Gold);
    }
    Rect(Prize-4,Center-36,8,17,Gold);
    Rect(Prize-19,Center-21,38,5,Gold);
    if (Winner!=INDEX_NONE)
    {
        const auto& Champ=Harbour::Profile(Winner);
        Type(UTF8_TO_TCHAR(Champ.Family),Prize,Center+6,21,White,true,true);
        Type(UTF8_TO_TCHAR(Champ.Nation),Prize,Center+57,13,Gold,true);
    }
    else
    {
        Type(TEXT("WINS TO TITLE"),Prize,Center+7,11,Cool,true);
        Type(FString::FromInt(3-Stage),Prize,Center+34,28,White,true,true);
    }
    Rect(X+39,Y+588,1070,1,Line);
    FString Detail=TEXT("Saves automatically after each point");
    FString Caption=TEXT("Enter    Play match");
    if (Play.ReplaceCup || (Waiting && Play.HasSavedCup()))
    {
        Detail=Play.ReplaceCup ? TEXT("This will replace your saved Cup. Esc cancels.") :
                                TEXT("You have another Cup in progress.");
        Caption=Play.ReplaceCup ? TEXT("Replace and start") : TEXT("Enter    Start a new Cup");
    }
    else if (Play.Resuming())
    {
        const auto& Board=Play.SavedCup.Board;
        Detail=Board.Points[0]+Board.Points[1]>0 ? CupScore(Board) : TEXT("Saved at the start of this round");
        Caption=TEXT("Enter    Resume Cup");
    }
    else if (Play.Paused)
    {
        Detail=CupScore(G);
        Caption=TEXT("Enter    Resume match");
    }
    else if (Winner!=INDEX_NONE)
    {
        Detail=Winner==Home ? TEXT("Three wins. Harbour Cup champion.") : TEXT("Tournament complete");
        Caption=TEXT("Enter    Match result");
    }
    Button(Action::Back,Play.ReplaceCup?TEXT("Esc    Cancel"):TEXT("Esc    Back"),13);
    Button(Action::Accept,Caption,14,true);
    Type(Detail,X+532,Y+629,13,Play.ReplaceCup?Warning:White,true);
}
