#include "MatchCanvas.h"

void FMatchCanvas::Pause()
{
    Rect(0,0,W,H,FLinearColor(.001f,.006f,.012f,.47f));
    const float X=W/2-272,Y=H/2-273;
    Rect(X,Y,544,558,Navy);
    Rect(X,Y,544,4,Mint);
    FString Message=Play.Paused ? TEXT("MATCH PAUSED") : Family(G.LastWinner)+TEXT(" WINS");
    if (G.InPractice()) Message=Play.Paused ? TEXT("DRILL PAUSED") : TEXT("DRILL COMPLETE");
    if (!Play.Paused && Play.Setup.IsCup() && Play.Cup.Champion()==G.Players[0].Identity)
        Message=TEXT("HARBOUR CUP CHAMPION");
    Type(Message,W/2,Y+(Play.Setup.IsCup()?15:29),23,White,true,true);
    FString Info;
    if (G.InPractice())
    {
        Info=FString::Printf(TEXT("SCORE    %d / %d       /       BEST STREAK    %d"),G.Goals,G.CompletedFeeds,G.BestStreak);
    }
    else if (Play.TV.Active())
    {
        Info=TEXT("MATCH TV     /     NO CHANGE TO RECORD");
    }
    else if (Play.NextRound() && !Play.Paused)
    {
        Info=FString::Printf(TEXT("NEXT     /     %s     /     %s"),Play.Cup.Round==1?TEXT("SEMIFINAL"):TEXT("FINAL"),
                         UTF8_TO_TCHAR(Harbour::Profile(Play.Cup.Opponent()).Family));
    }
    else if (Play.Setup.IsCup() && Play.Paused)
    {
        const TCHAR* Rounds[]={TEXT("QUARTERFINAL"),TEXT("SEMIFINAL"),TEXT("FINAL")};
        Info=FString(TEXT("HARBOUR CUP     /     "))+Rounds[FMath::Min(Play.Cup.Round,2)];
    }
    else
    {
        Info=FString::Printf(TEXT("POINTS    %d - %d      /      LONGEST RALLY    %d"),G.Points[0],G.Points[1],G.Best);
    }
    if (Play.Setup.IsCup()) Button(Action::Draw,TEXT("T   Tournament draw"),12);
    else Type(Info,W/2,Y+92,12,Mint,true);
    if (Play.Paused) Button(Action::Pause,TEXT("P     RESUME"),15,true);
    else Button(Action::Accept,Play.TV.Active()?TEXT("ENTER     WATCH REMATCH"):
                Play.NextRound()?TEXT("ENTER     NEXT ROUND"):G.InPractice()?TEXT("ENTER     TRAIN AGAIN"):
                Play.Setup.IsCup()?TEXT("ENTER     NEW CUP"):TEXT("ENTER     REMATCH"),15,true);
    Button(Action::Stats,TEXT("Tab    Statistics"));
    Button(Action::Help,TEXT("F1    Controls"));
    Button(Action::Audio,Play.Muted ? TEXT("M    Audio off") : TEXT("M    Audio on"));
    Button(Action::Lighting,Night ? TEXT("X    Night session") : TEXT("X    Day session"));
    Button(Action::Fullscreen,TEXT("F11    Fullscreen"));
    Button(Action::Replay,TEXT("R    Watch replay"));
    Button(Action::Restart,TEXT("Restart"));
    Button(Action::Quit,TEXT("Quit game"));
    Button(Action::Configure,TEXT("F2    Settings"));
    Button(Action::Back,TEXT("Esc    Back to setup"));
}

void FMatchCanvas::Help()
{
    float X=W/2-460,Y=H/2-307;
    Rect(0,0,W,H,FLinearColor(.001f,.005f,.008f,.56f));
    Rect(X,Y,920,614,Navy);
    Rect(X,Y,920,4,Mint);
    Button(Action::Back,TEXT("F1    CLOSE"));
    Type(TEXT("CONTROLS"),X+41,Y+36,24,White,false,true);
    Type(TEXT("PLAYER 1"),X+40,Y+114,11,Mint);
    Type(TEXT("PLAYER 2"),X+221,Y+114,11,Mint);
    Type(TEXT("ON COURT"),X+425,Y+114,11,Mint);
    struct FRow { const TCHAR* Home; const TCHAR* Visitor; const TCHAR* Instructions; };
    const FRow Rows[]={
        {TEXT("W A S D"),TEXT("Arrow keys"),TEXT("Run, adjust your return or move along the baseline.")},
        {TEXT("H"),TEXT("1"),TEXT("Flat drive or flat serve.")},
        {TEXT("J"),TEXT("2"),TEXT("Topspin drive or kick serve.")},
        {TEXT("K    /    L"),TEXT("3    /    4"),TEXT("Drop shot or lob.")},
        {TEXT("I"),TEXT("5"),TEXT("Slice return or slice serve.")},
        {TEXT("J + I"),TEXT("2 + 4"),TEXT("Serve with kick and sidespin.")}
    };
    int I=0;
    for (auto& Row:Rows)
    {
        float Top=Y+146+I++*40;
        Rect(X+40,Top-5,840,1,Line);
        Type(Row.Home,X+40,Top+4,12,White);
        Type(Row.Visitor,X+221,Top+4,12,White);
        Type(Row.Instructions,X+425,Top+4,12,White,false,false,true);
    }
    Rect(X+40,Y+399,840,78,Tile);
    Type(TEXT("Serve     B to bounce. Hold a shot, aim and release in the green zone."),X+56,Y+410,12,Mint);
    Type(TEXT("Rally     Run first. Hold to turn, then aim. Late contact produces a high, short ball."),X+56,Y+442,12,White);
    Type(TEXT("C   Camera     Q   Track     R   Replay     P   Pause     N   Next hit     Tab   Statistics"),X+40,Y+503,12,White);
    if (Play.TV.Active() || (Play.Lobby && Play.CanBroadcast()))
        Type(TEXT("F7   Match TV or play a point      F5   Hide panels      F11   Fullscreen      Esc   Back"),X+40,Y+546,12,Cool);
    else Type(TEXT("X   Lighting      F11   Fullscreen      M   Sound      Esc   Back      Mouse   Click or scroll"),X+40,Y+546,12,Cool);
}

void FMatchCanvas::Stats()
{
    if (Play.Mapping) { ShotMap(); return; }
    float X=W/2-460,Y=H/2-307;
    Rect(0,0,W,H,FLinearColor(.001f,.005f,.008f,.56f));
    Rect(X,Y,920,614,Navy);
    Rect(X,Y,920,4,Mint);
    Button(Action::Back,TEXT("Tab    CLOSE"));
    Button(Action::ShotMap,TEXT("G    SHOT MAP"));
    Type(G.InPractice()?TEXT("TRAINING"):TEXT("MATCH STATISTICS"),X+39,Y+35,24,White,false,true);
    Type(Family(0),X+163,Y+112,17,Mint,true);
    Type(Family(1),X+757,Y+112,17,Teal,true);
    int Count=0;
    auto Row=[&](const TCHAR* Name,FString Home,FString Away)
    {
        const float Top=Y+155+Count++*39;
        Rect(X+41,Top-5,838,1,Line);
        Type(Home,X+163,Top+3,14,White,true);
        Type(Name,X+460,Top+6,11,Cool,true);
        Type(Away,X+757,Top+3,14,White,true);
    };
    auto Data=[&](const TCHAR* Name,const int* Pair)
    {
        Row(Name,FString::FromInt(Pair[0]),FString::FromInt(Pair[1]));
    };
    if (G.InPractice())
    {
        Row(TEXT("DRILL SCORE"),FString::Printf(TEXT("%d / %d"),G.Goals,G.CompletedFeeds),TEXT("TRAINING PARTNER"));
        Row(TEXT("PERSONAL BEST"),FString::FromInt(Play.BestDrills[Play.Setup.Options[Option::Format]]),TEXT("-"));
        Row(TEXT("BEST STREAK"),FString::FromInt(G.BestStreak),TEXT("-"));
        if (G.TargetVisible() && G.Closest<99)
            Row(TEXT("CLOSEST TO CENTRE"),FString::Printf(TEXT("%.2f m"),G.Closest),TEXT("-"));
        Type(UTF8_TO_TCHAR(G.Instruction()),W/2,Y+389,15,Mint,true);
        for (int32 I=0;I<G.Balls;++I)
        {
            const bool Hit=(G.Scored&(1<<I))!=0;
            const float At=W/2-355+72*I;
            Rect(At,Y+458,62,49,I>=G.CompletedFeeds?Tile:Hit?Mint:Warning);
            Type(FString::FromInt(I+1),At+31,Y+470,14,I>=G.CompletedFeeds?Cool:Navy,true);
        }
        Type(TEXT("G     /     OPEN SHOT MAP"),W/2,Y+556,12,Mint,true);
        return;
    }
    else
    {
        Data(TEXT("TOTAL POINTS"),G.Points);
        Data(TEXT("WINNERS"),G.Winners);
    }
    Data(TEXT("ACES"),G.Aces);
    Data(TEXT("DOUBLE FAULTS"),G.Doubles);
    auto Percent=[&](int I)
    {
        if (G.FirstAttempts[I]==0) return FString(TEXT("-"));
        return FString::Printf(TEXT("%d%%"),FMath::RoundToInt(G.FirstIn[I]*100.f/G.FirstAttempts[I]));
    };
    Row(TEXT("FIRST SERVES IN"),Percent(0),Percent(1));
    Row(TEXT("FASTEST SERVE   /   KM/H"),FString::FromInt(FMath::RoundToInt(G.FastestServe[0])),
        FString::FromInt(FMath::RoundToInt(G.FastestServe[1])));
    Data(TEXT("SERVE POINTS WON"),G.ServePointsWon);
    Data(TEXT("ERRORS"),G.Errors);
    auto Pair=[&](int A,int B) {return FString::Printf(TEXT("%d / %d"),A,B);};
    Row(TEXT("BREAK POINTS WON"),Pair(G.Breaks[0],G.BreakOpportunities[0]),Pair(G.Breaks[1],G.BreakOpportunities[1]));
    Row(TEXT("NET POINTS WON"),Pair(G.NetPoints[0],G.NetApproaches[0]),Pair(G.NetPoints[1],G.NetApproaches[1]));
    FString Footer=FString::Printf(TEXT("LONGEST RALLY    %d"),G.Best);
    if (G.StandardSet)
        for (int I=0;I<G.Sets[0]+G.Sets[1];++I)
            Footer+=FString::Printf(TEXT("       /       SET %d     %d - %d"),I+1,G.Completed[I][0],G.Completed[I][1]);
    Type(Footer,W/2,Y+556,12,Mint,true);
}

void FMatchCanvas::Exit()
{
    Rect(0,0,W,H,FLinearColor(.001f,.005f,.009f,.62f));
    Rect(W/2-263,H/2-123,526,231,Navy);
    Rect(W/2-263,H/2-123,526,4,Mint);
    Type(TEXT("QUIT BREAK POINT?"),W/2,H/2-94,23,White,true,true);
    const TCHAR* ExitText=Play.Lobby ? TEXT("Your settings and records are saved.") :
        Play.Setup.IsCup() && Play.HasSavedCup() && !Play.SaveError ?
        TEXT("Resume the Cup from the last completed point.") : TEXT("The current match will end.");
    Type(ExitText,
         W/2,H/2-37,13,Cool,true);
    Button(Action::Back,TEXT("Esc    Cancel"),13,true);
    Button(Action::Accept,TEXT("Enter    Quit"),13);
}
