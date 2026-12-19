#include "MatchCanvas.h"
#include "VenueDesign.h"

namespace
{
FString DisplayOption(const Harbour::Session& Play,int I)
{
    using Opt=Harbour::Settings;
    const auto& Set=Play.Setup;
    if (I==Opt::Style || I==Opt::Rival) return UTF8_TO_TCHAR(Play.Game.Players[I].Description().Name);
    const TCHAR* Courts[]={TEXT("Hard court"),TEXT("Red clay"),TEXT("Grass")};
    const TCHAR* Levels[]={TEXT("Club"),TEXT("Tour"),TEXT("Pro"),TEXT("Elite")};
    const TCHAR* Formats[]={TEXT("Tiebreak to 7"),TEXT("First to 3 games"),TEXT("One set"),TEXT("Best of 3 sets")};
    const TCHAR* Events[]={TEXT("Exhibition"),TEXT("Harbour Cup"),TEXT("Local 2P"),TEXT("Practice")};
    const TCHAR* Drills[]={TEXT("Serve targets"),TEXT("Return of serve"),TEXT("Deep corners"),TEXT("Six-shot rally"),
        TEXT("First volley"),TEXT("Drop volley"),TEXT("Overhead"),TEXT("On the rise")};
    static_assert(UE_ARRAY_COUNT(Drills)==Harbour::PracticeSession::Count);
    const int Choice=Set.Options[I];
    if (I==Opt::Court) return Courts[Choice];
    if (I==Opt::Level) return Play.Game.Local?TEXT("Human"):Levels[Choice];
    if (I==Opt::Mode) return Events[Choice];
    return Set.IsTraining() ? Drills[Choice] : Formats[Choice];
}
}

void FMatchCanvas::Lobby()
{
    const auto& Rows=Layout[Action::Options];
    const float X=Rows.X, Y=Rows.Y-193;
    const FLinearColor Dark(.0025f,.008f,.016f,.985f);
    Gradient(0,H-387,W,304,FLinearColor(.002f,.006f,.014f,.96f));
    Rect(0,H-83,W,83,FLinearColor(.002f,.006f,.014f,.96f));
    Rect(0,0,512,H,Dark);
    Gradient(512,0,361,H,Dark,true);
    Emblem(X,Y+2,16,Mint);
    Type(FString(FVenueDesign::Name(G.Surface)).ToUpper()+TEXT("     /     SINGLES"),X+41,Y+1,11,White);
    Type(TEXT("BREAK"),X-4,Y+23,56,White,false,true);
    Type(TEXT("POINT"),X+240,Y+23,56,Mint,false,true);
    Rect(X,Y+121,Rows.W,1,Line);
    const auto& Lights=Layout[Action::Lighting];
    if (Hot(Action::Lighting)) Rect(Lights.X,Lights.Y,Lights.W,Lights.H,Tile);
    Type(Night?TEXT("NIGHT SESSION"):TEXT("DAY SESSION"),X+1,Y+145,12,Mint);
    Type(TEXT("X      Switch lighting"),X+344,Y+145,12,Hot(Action::Lighting)?Mint:Cool);
    const TCHAR* Names[]={TEXT("PLAYER  1"),G.Local ? TEXT("PLAYER  2") : TEXT("OPPONENT"),TEXT("COURT"),
        TEXT("DIFFICULTY"),G.InPractice()?TEXT("DRILL"):TEXT("FORMAT"),TEXT("MODE")};
    for (int32 I=0;I<Option::OptionCount;++I)
    {
        const bool Over=Hot(Action::Options) && I==Hover.Row;
        const bool Chosen=I==Play.Setup.Cursor;
        const float Top=Rows.Y+I*Layout.RowHeight;
        Rect(X,Top-1,Rows.W,1,Line);
        if (Over || Chosen)
            Rect(X,Top,Rows.W,Layout.RowHeight-1,Over ? FLinearColor(.079f,.149f,.194f,.97f) : Tile);
        if (Chosen) Rect(X,Top,4,Layout.RowHeight-1,Mint);
        const float Previous=(Layout.PreviousLeft+Layout.PreviousRight)/2;
        const float Next=Rows.W-26;
        const bool Disabled=I==Option::Level && G.Local;
        if (!Disabled)
        {
            if (Over && Hover.Direction!=0) Rect(X+(Hover.Direction<0 ? Previous : Next)-18,Top+8,36,36,Mint);
            Chev(X+Previous,Top+26,6,Over && Hover.Direction<0 ? Navy : Mint,true);
            Chev(X+Next,Top+26,6,Over && Hover.Direction>0 ? Navy : Mint);
        }
        Type(Names[I],X+17,Top+18,11,Chosen || Over ? Mint : Cool);
        const bool Choose=Over && Hover.Direction==0;
        Type(DisplayOption(Play,I),X+197,Top+12,17,Disabled ? Cool : Choose ? Mint : White);
        if (Choose) Type(TEXT("PICK"),X+360,Top+19,10,Mint);
    }
    Rect(X,Y+511,Rows.W,1,Line);
    Type(TEXT("Click a name to browse all players"),X,Y+526,11,Cool);
    Type(TEXT("W  S     Select        A  D     Change"),X,Y+549,10,Cool);
    Button(Action::Help,TEXT("F1     CONTROLS"),11);
    const auto& Start=Layout[Action::Accept];
    Rect(Start.X,Start.Y,Start.W,Start.H,Hot(Action::Accept) ? White : Mint);
    Type(G.InPractice() ? TEXT("START DRILL") : Play.Setup.IsCup() ? TEXT("VIEW DRAW") :
        TEXT("PLAY MATCH"),X+22,Start.Y+16,23,Dark,false,true);
    Type(TEXT("ENTER"),X+380,Start.Y+26,11,Dark);
    Chev(X+461,Start.Y+35,9,Dark);
    Button(Action::Audio,Play.Muted ? TEXT("M   AUDIO OFF") : TEXT("M   AUDIO ON"),10);
    Button(Action::Fullscreen,TEXT("F11   FULLSCREEN"),10);
    Button(Action::Quit,TEXT("QUIT GAME"),10);
    Button(Action::Studio,TEXT("F4    STROKES"),11);
    Button(Action::Watch,TEXT("F6    WATCH POINTS"),11);
    Button(Action::Broadcast,TEXT("F7    MATCH TV"),11);
    Button(Action::Solana,TEXT("F9   SOLANA FINAL"),11,true);
    Button(Action::Roster,TEXT("F3    PLAYERS"),11);
    Button(Action::Configure,TEXT("F2   SETTINGS"),11);
    Spotlight();
    if (Play.HasSavedCup())
    {
        const auto& Ticket=Play.SavedCup;
        const TCHAR* Stage[]={TEXT("QF"),TEXT("SF"),TEXT("F")};
        const auto& Draw=Ticket.Draw;
        const auto& Home=Harbour::Profile(Draw.Draw[0][0]);
        const auto& Rival=Harbour::Profile(Draw.Opponent());
        Button(Action::ResumeCup,FString::Printf(TEXT("U    RESUME CUP       /       %s     %s  v  %s"),
            Stage[Draw.Round],UTF8_TO_TCHAR(Home.Family),UTF8_TO_TCHAR(Rival.Family)),12,true);
    }
}

void FMatchCanvas::Spotlight()
{
    const int Slot=Play.Setup.Cursor==Option::Rival ? 1 : 0;
    const auto& P=G.Players[Slot].Description();
    const float Width=557,X=FMath::Max(693.f,W*.746f-Width*.5f),Y=H-247;
    if (Play.Setup.Cursor==Option::Court)
    {
        const TCHAR* Pace[]={TEXT("Balanced pace    /    True bounce"),TEXT("Slower pace    /    High bounce"),
                            TEXT("Fast pace    /    Low bounce")};
        Type(FString(FVenueDesign::Name(G.Surface)).ToUpper()+TEXT("     /     CENTRE COURT"),X,Y+60,12,Mint);
        Type(DisplayOption(Play,Option::Court).ToUpper(),X-3,Y+91,37,White,false,true);
        Type(Pace[G.Surface],X,Y+164,15,White);
        return;
    }
    FString Side=Slot ? (G.Local?TEXT("PLAYER 2"):TEXT("OPPONENT")) : TEXT("PLAYER 1");
    FString Nationality=UTF8_TO_TCHAR(P.Nation);
    FString Role=UTF8_TO_TCHAR(P.Style);
    Type(Side+TEXT("     /     ")+Nationality+TEXT("     /     ")+Role.ToUpper(),X,Y+6,12,Mint);
    Type(FString(UTF8_TO_TCHAR(P.Name)).ToUpper(),X-3,Y+32,36,White,false,true);
    Type(FString::Printf(TEXT("%d cm      /      %s      /      %s"),FMath::RoundToInt(P.Height*100),
        P.Hand>0 ? TEXT("Right-handed") : TEXT("Left-handed"),
        P.Backhand ? TEXT("Two-handed backhand") : TEXT("One-handed backhand")),X,Y+98,13,White,false,false,true);
    Rect(X,Y+140,Width-19,1,Line);
    int Values[]={P.Serve,P.Power,P.Speed,P.Control,P.Net};
    const TCHAR* Names[]={TEXT("SERVE"),TEXT("POWER"),TEXT("SPEED"),TEXT("CONTROL"),TEXT("VOLLEY")};
    for (int I=0;I<5;++I)
    {
        float Left=X+I*Width/5;
        Type(Names[I],Left,Y+157,10,Cool);
        Type(FString::FromInt(Values[I]),Left,Y+176,22,White,false,true);
        if (I!=4) Rect(Left+89,Y+162,1,45,Line);
    }
    const float A=W-588.f;
    if (Play.Setup.IsCup() || G.InPractice() || Play.Matches>0)
    {
        Rect(A,41,336,51,Navy);
        FString Record;
        if (G.InPractice())
            Record=FString::Printf(TEXT("10 BALLS       /       PERSONAL BEST    %d"),Play.BestDrills[Play.Setup.Options[Option::Format]]);
        else if (Play.Setup.IsCup())
            Record=FString::Printf(TEXT("8-PLAYER DRAW       /       TITLES    %d"),Play.Titles);
        else Record=FString::Printf(TEXT("WON   %d      /      LOST   %d      /      BEST RALLY   %d"),
                                    Play.Wins,Play.Matches-Play.Wins,Play.BestRally);
        Type(Record,A+168,57,11,Mint,true);
        if (G.InPractice())
        {
            Rect(A,94,336,43,Tile);
            Type(UTF8_TO_TCHAR(G.Instruction()),A+168,106,10,White,true);
        }
    }
}
