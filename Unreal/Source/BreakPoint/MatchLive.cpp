#include "MatchCanvas.h"
#include "PointLabel.h"
#include "SolanaScore.h"
#include "Engine/Canvas.h"

namespace
{
const TCHAR* StrokeCaption(const Harbour::Rally& G)
{
    using Shot=Harbour::Stroke;
    return G.Hits==1 && G.FromPartner() ? TEXT("FEED") :
        G.Hits==1 && G.LastStroke==Shot::Drive ? TEXT("FLAT SERVE") :
        G.Hits==1 && G.LastStroke==Shot::Topspin ? TEXT("KICK SERVE") :
        G.LateReturn ? TEXT("LATE BLOCK") : G.RisingDrive ? TEXT("ON THE RISE") :
        G.LastSmash ? TEXT("SMASH") :
        G.LastVolley && G.LastStroke==Shot::Drop ? TEXT("DROP VOLLEY") :
        G.LastVolley && G.LastStroke==Shot::Slice ? TEXT("SLICE VOLLEY") :
        G.LastVolley && G.LastStroke==Shot::Topspin ? TEXT("SWING VOLLEY") :
        G.LastVolley && G.LastStroke==Shot::Lob ? TEXT("LOB VOLLEY") :
        G.LastVolley ? TEXT("VOLLEY") :
        G.LastStroke==Shot::Slice ? TEXT("SLICE") : G.LastStroke==Shot::Topspin ? TEXT("TOPSPIN") :
        G.LastStroke==Shot::Lob ? TEXT("LOB") : G.LastStroke==Shot::Drop ? TEXT("DROP") :
        G.LastStroke==Shot::KickSlice ? TEXT("KICK + SLICE") : TEXT("FLAT DRIVE");
}
}

void FMatchCanvas::Score()
{
    const float Left=34,Top=33;
    if (G.InPractice())
    {
        const int Attempt=FMath::Min(G.CompletedFeeds+int(G.State!=Phase::Point && G.State!=Phase::Finished),G.Balls);
        const TCHAR* Drill[]={TEXT("SERVE TARGETS"),TEXT("RETURN OF SERVE"),TEXT("DEEP CORNERS"),TEXT("SIX-SHOT RALLY"),
            TEXT("FIRST VOLLEY"),TEXT("DROP VOLLEY"),TEXT("OVERHEAD"),TEXT("ON THE RISE")};
        static_assert(UE_ARRAY_COUNT(Drill)==Harbour::PracticeSession::Count);
        Rect(Left,Top,313,96,Navy);
        Rect(Left,Top,4,96,Mint);
        Type(Drill[int(G.Practice)-1],Left+17,Top+10,14,White);
        Type(FString::Printf(TEXT("BALL    %02d / %d      /      SCORE    %02d"),Attempt,G.Balls,G.Goals),Left+17,Top+42,11,Mint);
        for (int32 I=0;I<G.Balls;++I)
        {
            const bool Scored=I<G.CompletedFeeds && (G.Scored&(1<<I));
            const bool Active=I==G.CompletedFeeds && G.State!=Phase::Point;
            Rect(Left+18+28*I,Top+75,23,5,Scored?Mint:I<G.CompletedFeeds?Warning:Active?White:Line);
        }
        return;
    }
    const bool longForm=G.SetPlay();
    const bool full=G.SetsNeeded>1;
    float Width=longForm ? (full ? 332 : 286) : 239;
    for (int I=0;I<2;++I)
    {
        float Y=Top+I*39;
        Rect(Left,Y,Width,38,Navy);
        if (G.Server==I)
        {
            Rect(Left,Y,4,38,Mint);
            Rect(Left+166,Y+16,6,6,Mint);
        }
        Type(Family(I),Left+17,Y+8,14,White);
        float X=Left+186;
        if (full)
        {
            Type(FString::FromInt(G.Sets[I]),X+20,Y+8,14,Teal,true);
            X+=46;
        }
        if (longForm)
        {
            Rect(X,Y,45,38,Tile);
            Type(FString::FromInt(G.Games[I]),X+22,Y+8,14,White,true);
            X+=47;
        }
        const FString Points=Harbour::PointLabel(G,I);
        Rect(X,Y,53,38,FLinearColor(.86f,.92f,.95f));
        Type(Points,X+26,Y+6,16,Navy,true);
    }
    FString Situation;
    for (int I=0;I<2;++I)
    {
        if (G.MatchPoint(I)) Situation=TEXT("MATCH POINT");
        else if (G.SetPoint(I)) Situation=TEXT("SET POINT");
        else if (G.RegularGame() && G.GamePoint(I) && G.Server!=I) Situation=TEXT("BREAK POINT");
    }
    if (Situation.IsEmpty() && G.RegularGame() && G.Score[0]>=3 && G.Score[0]==G.Score[1])
        Situation=TEXT("DEUCE");
    if (Situation.IsEmpty() && G.Breaker()) Situation=TEXT("TIEBREAK");
    if (Situation.IsEmpty() && Play.Setup.IsCup())
    {
        const TCHAR* Stages[]={TEXT("QUARTERFINAL"),TEXT("SEMIFINAL"),TEXT("FINAL")};
        Situation=Stages[FMath::Min(Play.Cup.Round,2)];
    }
    if (!Situation.IsEmpty() && G.State!=Phase::Finished)
    {
        Rect(Left,Top+78,Width,26,Tile);
        Type(Situation,Left+16,Top+82,11,Mint);
    }
    if (Play.TV.Active() && G.State!=Phase::Finished)
    {
        const float Y=Top+(Situation.IsEmpty()?78:104);
        const FString Label=Play.TV.Playing() ? FString(TEXT("YOU    /    "))+Family(0) :
            Play.TV.Queued() ? TEXT("YOU PLAY NEXT") : TEXT("MATCH TV");
        Rect(Left,Y,Width,27,Play.TV.Playing()?Mint:Navy);
        Type(Label,Left+16,Y+5,11,Play.TV.Playing()?Navy:Mint);
    }
}

// The TV view reserves the left corner for the score. Keep the server
// flag, games and points in fixed columns even on a change of server.
void FMatchCanvas::TVScore()
{
    const bool Sets=G.SetsNeeded>1,Games=G.SetPlay();
    const Harbour::SolanaScore Panel(Sets,Games);
    const float X=Panel.X,Y=H-Panel.YFromBottom,Row=Panel.Row;
    const float Width=Panel.Width,Box=X+Width-44;
    const auto& Near=G.Players[0];
    const auto Foot=Canvas.Project(100.*FVector(Near.Z-.34,Near.X-.71,0.))/S;
    const float Alpha=Panel.Opacity(float(Foot.X),H-float(Foot.Y));
    if (Alpha<.004f) return;
    const FLinearColor Deep(.003f,.041f,.039f,.97f*Alpha),Green(.004f,.102f,.08f,.97f*Alpha);
    const FLinearColor Gold(.98f,.74f,.28f,Alpha),Paper(.939f,.95f,.882f,Alpha);
    const FLinearColor PlayerInk(White.R,White.G,White.B,Alpha),PointsInk(Navy.R,Navy.G,Navy.B,Alpha);
    for (int I:{0,1})
    {
        const float Top=Y+I*Row;
        Rect(X,Top,Box-X,Row,Deep);
        if (G.Server==I)
        {
            Rule(X+9,Top+20,X+13,Top+11,2.7f,Gold);
            Rule(X+14,Top+20,X+18,Top+11,2.7f,Gold);
        }
        Type(Family(I),X+27,Top+5,13,PlayerInk);
        float Col=X+Panel.Name;
        if (Sets)
        {
            Type(FString::FromInt(G.Sets[I]),Col+16,Top+5,13,Gold,true);
            Col+=32;
        }
        if (Games)
        {
            Rect(Col,Top,34,Row,Green);
            Type(FString::FromInt(G.Games[I]),Col+17,Top+5,13,PlayerInk,true);
        }
        Rect(Box,Top,44,Row,Paper);
        Type(Harbour::PointLabel(G,I),Box+22,Top+5,13,PointsInk,true);
    }
    Rect(X,Y+Row-.5f,Width,1,FLinearColor(.025f,.096f,.077f,.35f*Alpha));
    FString Strap;
    if (Play.TV.Queued()) Strap=TEXT("YOU PLAY NEXT");
    else if (G.State==Phase::Point && G.Clock<2.05f)
    {
        const FString Call=G.DoubleFault ? TEXT("DOUBLE FAULT") : G.Fault ? TEXT("OUT") :
            G.Hits==1 ? TEXT("ACE") : TEXT("POINT");
        Strap=Call+TEXT("   /   ")+Family(G.LastWinner);
    }
    else if (G.State==Phase::Retry) Strap=G.Let ? TEXT("LET") : TEXT("SECOND SERVE");
    else if (G.MatchPoint(0) || G.MatchPoint(1)) Strap=Play.InFinal()?TEXT("CHAMPIONSHIP POINT"):TEXT("MATCH POINT");
    else if (G.SetPoint(0) || G.SetPoint(1)) Strap=TEXT("SET POINT");
    else if (G.RegularGame() && G.GamePoint(1-G.Server)) Strap=TEXT("BREAK POINT");
    else if (G.Breaker()) Strap=TEXT("TIEBREAK");
    else if (G.SecondServe && !G.Hits) Strap=TEXT("SECOND SERVE");
    else if (Play.InFinal() && G.State==Phase::Ready) Strap=TEXT("SOLANA    /    FINAL");
    if (!Strap.IsEmpty())
    {
        Rect(X,Y-Panel.Strap,Width,Panel.Strap,Deep);
        Type(Strap,X+12,Y-21,10,Gold);
    }
}

void FMatchCanvas::PracticeTarget()
{
    if (!G.TargetVisible() || G.State==Phase::Point || G.State==Phase::Finished) return;
    auto Spot=[&](double Angle,double Size)
    {
        FVector Point(G.GoalZ()+FMath::Sin(Angle)*Size,G.GoalX()+FMath::Cos(Angle)*Size,.008);
        return Canvas.Project(Point*100.)/S;
    };
    const auto Center=Spot(0.,0.);
    for (int32 I=0;I<72;++I)
    {
        const FVector A=Spot(2.*UE_DOUBLE_PI*I/72.,G.GoalRadius());
        const FVector B=Spot(2.*UE_DOUBLE_PI*(I+1)/72.,G.GoalRadius());
        if (I%12<10) Rule(A.X,A.Y,B.X,B.Y,2.15f,Mint);
    }
    Rule(Center.X-7,Center.Y,Center.X+7,Center.Y,2,Mint);
    Rule(Center.X,Center.Y-4,Center.X,Center.Y+4,2,Mint);
}

void FMatchCanvas::BounceGuide()
{
    if (!Play.Options.ShowMarkers(G.InPractice()) || !G.Incoming.FirstBounceKnown ||
        G.State!=Phase::InPlay || G.bounces>0 || G.Cord || (!G.Local && G.Receiver!=0)) return;
    if (FMath::Abs(G.Incoming.GuideZ)>16.f || FMath::Abs(G.Incoming.GuideX)>8.2f) return;
    // A small, hollow estimate on the ground. It guides spacing without
    // picking a side, pressing a shot or steering the player's feet.
    auto At=[&](int32 K)
    {
        const double A=K*(UE_DOUBLE_TWO_PI/48.);
        return Canvas.Project(FVector(100.*G.Incoming.GuideZ+35.*FMath::Cos(A),
            100.*G.Incoming.GuideX+35.*FMath::Sin(A),.64))/S;
    };
    FLinearColor Ink=White;
    Ink.A=.77f;
    for (int32 K=0;K<48;++K)
    {
        if (K%12>=9) continue;
        const auto A=At(K),B=At(K+1);
        Rule(A.X,A.Y,B.X,B.Y,1.87f,Ink);
    }
}

namespace
{
FString GradeText(const Harbour::Rally& Drill)
{
    using Grade=Harbour::Feedback;
    switch (Drill.Grade)
    {
    case Grade::Good:
        if (Drill.TargetVisible()) return FString::Printf(TEXT("ON TARGET     /     %d cm"),
             FMath::RoundToInt(Drill.Error*100.f));
        if (Drill.Streak>1) return FString::Printf(TEXT("IN PLAY     /     STREAK   %d"),Drill.Streak);
        return TEXT("WELL PLAYED");
    case Grade::Distance: return FString::Printf(TEXT("%.2f m FROM TARGET"),Drill.Error);
    case Grade::Out: return TEXT("OUT");
    case Grade::Bounce: return TEXT("MEET IT BEFORE THE BOUNCE");
    case Grade::Drop: return TEXT("K     /     DROP VOLLEY");
    case Grade::High: return TEXT("GET UNDER THE LOB");
    case Grade::Late: return TEXT("TURN EARLIER");
    case Grade::Drive: return TEXT("H     /     DRIVE ON THE RISE");
    default: return TEXT("MISSED");
    }
}

FString ReleaseHint(const Harbour::ServeTiming& Timing)
{
    using Result=Harbour::ServeTiming::Result;
    const int32 Ms=FMath::RoundToInt(FMath::Abs(Timing.Offset)*1000.f);
    switch (Timing.Feedback)
    {
    case Result::Early: return FString::Printf(TEXT("%d ms EARLY"),Ms);
    case Result::Clean: return TEXT("CLEAN RELEASE");
    case Result::Late: return FString::Printf(TEXT("%d ms LATE"),Ms);
    case Result::Held: return TEXT("HELD TOO LONG");
    default: return TEXT("RELEASE IN THE ZONE");
    }
}
}

void FMatchCanvas::TrainingCue()
{
    using Drill=Harbour::Exercise;
    if (!G.InPractice() || G.Practice==Drill::Serve || !Play.Options.ShowMarkers(true)) return;
    const bool graded=G.State==Phase::Point;
    if (!graded && G.State!=Phase::InPlay) return;
    if (G.Receiver==1 || graded)
    {
        if (G.SetupLead<=0) return;
        const bool Late=G.SetupLead<G.FullTurn() || G.Grade==Harbour::Feedback::Late;
        const auto Ink=Late?Warning:Mint;
        Rect(34,H-106,372,76,Navy);
        Rect(34,H-106,4,76,Ink);
        Type(FString::Printf(TEXT("TURN    /    %d ms"),FMath::RoundToInt(G.SetupLead*1000)),52,H-95,12,Ink);
        const auto* Tip=Late ? TEXT("Start the turn earlier. Keep holding.") :
            G.Grade==Harbour::Feedback::Distance ? TEXT("Aim with A or D while you hold.") :
            G.Practice==Drill::RallySix && !graded ? TEXT("Recover towards the centre.") :
            TEXT("Good preparation time.");
        Type(Tip,52,H-64,11,White);
        return;
    }
    const auto& Player=G.Players[0];
    const float ToHit=FMath::Max(0.f,G.Incoming.Time-G.age);
    const bool Held=Player.HeldTime>0;
    const float Remaining=Held ? FMath::Max(0.f,-Player.SwingTime) : ToHit;
    const bool Turn=Remaining<G.TurnWindow();
    const bool Late=Remaining+Player.HeldTime<G.FullTurn();
    const auto Ink=Late ? Warning : Held || Turn ? Mint : Teal;
    Rect(34,H-134,396,104,Navy);
    Rect(34,H-134,4,104,Ink);
    const FString Header=Held ? (Player.Motion==1 ? TEXT("FOREHAND") : TEXT("BACKHAND")) :
        Turn ? (Late ? TEXT("BLOCK NOW") : TEXT("TURN NOW")) : TEXT("MOVE FIRST");
    Type(Header,51,H-123,12,Ink);
    if (Held)
    {
        Type(FString::Printf(TEXT("%d ms"),FMath::RoundToInt(Player.HeldTime*1000)),334,H-122,11,White);
        Type(G.TargetVisible() ? TEXT("Keep holding. Aim with A or D.") :
            TEXT("Hold through contact."),51,H-94,11,White);
    }
    else Type(UTF8_TO_TCHAR(Turn ? G.Cue() : G.Instruction()),51,H-94,11,White);
    // Time to the contact prediction. Wait, start turning, then block.
    constexpr float Bar=358.f;
    const float Begin=Bar*(1-G.TurnWindow());
    const float End=Bar*(1-G.FullTurn());
    Rect(51,H-58,Bar,5,Line);
    Rect(51+Begin,H-58,End-Begin,5,Mint);
    Rect(51+End,H-58,Bar-End,5,Warning*.73f);
    Rect(49+Bar*(1-FMath::Clamp(Remaining,0.f,1.f)),H-64,4,17,White);
}

void FMatchCanvas::JoinPoint()
{
    if (!Play.TV.CanSwitch(G)) return;
    const TCHAR* Label=Play.TV.Queued() ? TEXT("F7    CANCEL ENTRY") :
        Play.TV.Playing() ? TEXT("F7    BACK TO TV") :
        Play.TV.AtLine(G) ? TEXT("F7    PLAY THIS POINT") : TEXT("F7    PLAY NEXT POINT");
    Button(Action::Broadcast,Label,11,Play.TV.Queued());
}

void FMatchCanvas::PlayControls()
{
    JoinPoint();
    if (Play.Walking()) Button(Action::Accept,TEXT("Space    Next serve"),11);
    Button(Action::Stats,TEXT("Tab   Stats"),10);
    Button(Action::Replay,TEXT("R    Replay"),10);
    const TCHAR* Cameras[]={TEXT("C    Main"),TEXT("C    Low"),TEXT("C    High"),TEXT("C    Track")};
    Button(Action::Camera,Cameras[Play.Camera],10);
    Button(Action::Lighting,TEXT("X    Lighting"),10);
    Button(Action::Help,TEXT("F1   Controls"),10);
    Button(Action::Pause,TEXT("P    Pause"),10);
    if (Play.MainFeed()) return;
    if (G.State==Phase::Retry)
    {
        if (G.Clock<2.1f) Banner(G.Let ? TEXT("LET     /     SERVE AGAIN") : TEXT("FAULT     /     SECOND SERVE"));
    }
    else if (G.State==Phase::Point)
    {
        if (Play.Walking() && G.Clock>=2.1f) return;
        if (G.InPractice()) Banner(GradeText(G));
        else
        {
            FString Result=G.DoubleFault ? TEXT("DOUBLE FAULT") : G.Fault ? TEXT("OUT") :
                           G.Hits==1 ? TEXT("ACE") : TEXT("POINT");
            if (Play.ReactionSide()<0)
                Banner(Result+TEXT("     /     ")+Family(G.LastWinner));
            else
            {
                // Leave the face and the free hand clear. The camera
                // can be on the player who missed, so name the winner.
                const FString Call=G.Fault ? Result+TEXT("    /    POINT TO ") : Result+TEXT("    /    ");
                const FString Label=Call+Family(G.LastWinner);
                const float Width=FMath::Clamp(Label.Len()*11.f+65,259.f,W-88);
                Rect(34,H-130,Width,48,Navy);
                Rect(34,H-130,4,48,Mint);
                Type(Label,53,H-118,14,White);
            }
        }
    }
    else if (G.State==Phase::Ready || G.State==Phase::Toss)
    {
        if (G.AutoNear)
        {
            const FString Serve=G.SecondServe ? TEXT("SECOND SERVE") : TEXT("SERVING");
            Rect(W-243,32,209,68,Navy);
            Type(Family(G.Server),W-224,41,14,White);
            Type(Serve,W-224,72,10,Mint);
        }
        else if (G.FromPartner())
        {
            Rect(34,H-104,405,74,Navy);
            Type(TEXT("PARTNER FEED"),49,H-93,11,Mint);
            Type(UTF8_TO_TCHAR(G.Instruction()),49,H-63,11,White);
        }
        else if (G.Server==0 || G.Local)
        {
            const bool P2=G.Server==1;
            Rect(34,H-132,373,102,Navy);
            FString Player=G.Local ? (P2?TEXT("P2    "):TEXT("P1    ")) : TEXT("");
            Type(Player+(G.SecondServe ? TEXT("2ND SERVE") : TEXT("SERVE")),49,H-119,11,Mint);
            const auto& Release=G.Release;
            const auto Ink=Release.Feedback==Harbour::ServeTiming::Result::Clean ? Mint :
                Release.Locked() ? Warning : White;
            const bool Bouncing=G.Players[G.Server].Routine.Active();
            if (G.State==Phase::Ready && !Bouncing) Button(Action::Bounce,TEXT("B    BOUNCE"),10);
            else Type(Bouncing ? FString(TEXT("HOLD TO SERVE")) : ReleaseHint(Release),233,H-118,9,Ink);
            Type(P2 ? TEXT("1    Flat       2    Kick       5   Slice       2 + 4   Mix") :
                TEXT("H   Flat      J   Kick      I   Slice      J + I   Mix"),49,H-91,11,White);
            const float T=Release.Locked()?Release.Phase:G.State==Phase::Ready ? 0.f : G.Toss();
            constexpr float HalfZone=Harbour::ServeTiming::Tolerance*343;
            Rect(49,H-57,343,5,FLinearColor(.14f,.20f,.28f));
            Rect(49+343*G.IdealRelease()-HalfZone,H-57,HalfZone*2,5,Mint);
            Rect(47+343*T,H-63,4,17,Ink);
        }
        else
        {
            Rect(34,H-104,368,74,Navy);
            Type(G.SecondServe?TEXT("SECOND SERVE    /    STEP IN"):TEXT("RETURN    /    MOVE EARLY"),49,H-93,11,Mint);
            Type(TEXT("H   Flat    J   Spin    K   Drop    L   Lob    I   Slice"),49,H-63,10,White);
        }
    }
}

void FMatchCanvas::PlayFinish()
{
    using Stage=Harbour::PointView::Finish;
    const auto& View=Play.Viewing;
    const bool Ready=View.Stage==Stage::Ready;
    const bool Result=View.Stage==Stage::Result;
    const bool Won=Result && G.LastWinner==0;
    const bool Pause=View.Stage==Stage::Pause;
    const auto Accent=Result && !Won ? Warning : Mint;
    const FString Name(UTF8_TO_TCHAR(G.Players[0].Description().Family));

    Rect(34,33,273,101,Navy);
    Rect(34,33,4,101,Accent);
    Type(FString::Printf(TEXT("YOU    /    %s"),*Name),53,45,12,Accent);
    Type(FString(UTF8_TO_TCHAR(View.Name)).ToUpper(),53,71,14,White,false,true);
    const float Space=235.f/View.Count;
    for (int I=0;I<View.Count;++I)
    {
        const float X=53+I*Space;
        Rect(X,110,Space-5,5,View.Complete(I) ? Mint : I==View.Index ? White : Line);
        if (I==View.Index) Rect(X,119,Space-5,2,White);
    }
    Rect(W-253,33,219,79,Navy);
    Type(FString::Printf(TEXT("%d km/h     /     %02d"),FMath::RoundToInt(G.LastSpeed),G.Hits),W-235,44,14,White);
    Type(StrokeCaption(G),W-235,78,10,G.LateReturn ? Warning : Mint);

    if (!View.Live())
    {
        Rect(34,141,321,141,Navy);
        Rect(34,141,4,141,Accent);
        const TCHAR* Heading=Ready ? TEXT("WIN THE POINT") : Pause ? TEXT("PAUSED") :
              Won ? (View.Wins()==View.Count ? TEXT("ALL WON") : TEXT("POINT WON")) : TEXT("POINT LOST");
        Type(Heading,53,155,18,Accent,false,true);
        Type(FString::Printf(TEXT("%d / %d   WON"),View.Wins(),View.Count),257,163,10,Cool);
        if (Result)
        {
            const FString Reply=View.FirstSpeed>0 ?
                FString::Printf(TEXT("Your first %s    %d km/h"),View.Blocked ? TEXT("block") : TEXT("shot"),
                                FMath::RoundToInt(View.FirstSpeed)) : FString(TEXT("No return on this attempt"));
            Type(Reply,53,200,12,White);
            Type(Won ? TEXT("Try the next point or play again.") : UTF8_TO_TCHAR(View.Hint),53,237,11,Cool);
            if (View.CanCompare) Button(Action::CompareShot,TEXT("B    COMPARE FIRST SHOT"),12);
        }
        else
        {
            Type(FString(UTF8_TO_TCHAR(View.Hint)),53,200,12,White);
            Type(Pause ? TEXT("Press P to resume.") : TEXT("Move or swing to start."),53,237,11,Cool);
        }
    }
    if (View.Live() && !Play.PointerBar) return;
    Gradient(0,H-125,W,125,FLinearColor(.002f,.008f,.018f,.94f));
    if (Ready || Pause)
        Type(TEXT("W A S D   Move       H   Flat       J   Topspin       K   Drop       L   Lob       I   Slice"),
             W*.5f,H-101,12,White,true);
    Button(Action::Back,TEXT("ESC   WATCH"),11);
    if (!Result) Button(Action::Restart,TEXT("R   RETRY"),11);
    if (View.Live()) Button(Action::Pause,TEXT("P   PAUSE"),11);
    else Button(Action::Accept,Result ? TEXT("ENTER   TRY AGAIN") : Ready ? TEXT("ENTER   START") : TEXT("RESUME"),11,true);
    if (Result || Pause) Button(Action::NextHit,TEXT("N   NEXT"),11,Won);
    const TCHAR* Cameras[]={TEXT("C   MAIN"),TEXT("C   LOW"),TEXT("C   HIGH"),TEXT("C   TRACK")};
    Button(Action::Camera,Cameras[Play.Camera],11);
    Button(Action::Audio,Play.Muted ? TEXT("M   OFF") : TEXT("M   ON"),11);
    Button(Action::Panels,TEXT("F5   HIDE"),11);
}

void FMatchCanvas::Spectate()
{
    if (Play.Studio.Active()) {Strokes();return;}
    const auto& View=Play.Viewing;
    if (View.Hidden)
    {
        if (Play.PointerBar) Button(Action::Panels,TEXT("F5   SHOW CONTROLS"),11);
        return;
    }
    if (View.Trying()) { PlayFinish();return; }
    Score();
    Rect(34,111,239,28,Tile);
    Type(FString::Printf(TEXT("%02d / %02d"),View.Index+1,View.Count),48,117,10,Mint);
    Type(FString(UTF8_TO_TCHAR(View.Name)).ToUpper(),108,117,10,White);
    Rect(W-249,33,215,75,Navy);
    const TCHAR* Rates[]={TEXT("1x"),TEXT("1/2x"),TEXT("1/4x"),TEXT("1/8x")};
    const auto& Focus=View.Focus;
    if (Focus.Active())
    {
        const FString Player(UTF8_TO_TCHAR(G.Players[Focus.Hitter].Description().Family));
        const int32 Offset=FMath::RoundToInt((View.Position-Focus.Impact)*1000.f/120.f);
        const FString Clock=FMath::Abs(Offset)<=4 ? TEXT("CONTACT") : FString::Printf(TEXT("%+d ms"),Offset);
        Type(FString::Printf(TEXT("%02d    /    %s"),Focus.Number,*Player),W-231,44,14,White);
        Type(Clock,W-231,79,10,Mint);
        Type(FString::Printf(TEXT("%d km/h"),FMath::RoundToInt(Focus.BallSpeed)),W-125,79,10,Cool);
    }
    else
    {
        if (G.State==Harbour::Phase::Point)
        {
            const FString Winner(UTF8_TO_TCHAR(G.Players[G.LastWinner].Description().Family));
            Type(TEXT("POINT   /   ")+Winner,W-231,44,14,Mint);
        }
        else if (G.Hits)
            Type(FString::Printf(TEXT("%d km/h     /     %02d"),FMath::RoundToInt(G.LastSpeed),G.Hits),W-231,44,14,White);
        else Type(TEXT("FIRST SERVE"),W-231,44,14,White);
        const FString Caption=G.Hits ? StrokeCaption(G) : TEXT("WATCH POINTS");
        Type(Caption,W-231,79,10,G.LateReturn?Warning:Mint);
        Type(View.Paused ? TEXT("PAUSE") : Rates[View.Speed],W-93,79,10,Cool);
    }
    if (!Play.PointerBar && !View.Paused) return;
    Button(Action::Accept,TEXT("ENTER   PLAY THE FINISH"),11,true);
    if (!View.Contacts.empty())
        Button(Action::Replay,Focus.Active() ? TEXT("Z    RETURN TO POINT") : TEXT("Z    SLOW REPLAY"),11);
    Button(Action::ImpactCam,TEXT("G    IMPACT CAM"),11);
    const auto& Bar=Layout[Action::Timeline];
    Gradient(0,H-147,W,147,FLinearColor(.002f,.006f,.013f,.98f));
    const float Y=Bar.Y+Bar.H*.5f;
    Rect(Bar.X,Y-2,Bar.W,4,Cool);
    Rect(Bar.X,Y-2,Bar.W*View.Fraction(),4,Mint);
    for (int Hit:View.Contacts)
        if (Hit>=View.BeginTick() && Hit<=View.EndTick())
            Rect(Bar.X+Bar.W*View.Fraction(float(Hit))-1.5f,Y-6,3,12,White);
    Rect(Bar.X+Bar.W*View.Fraction()-3,Y-10,6,20,Mint);
    Button(Action::Back,TEXT("ESC   BACK"),11);
    Button(Action::PriorShot,TEXT("PREVIOUS"),11);
    Button(Action::FollowingShot,TEXT("NEXT POINT"),11);
    Button(Action::FrameBack,TEXT("-1"),12);
    Button(Action::Pause,View.Paused ? TEXT("PLAY") : TEXT("PAUSE"),12,true);
    Button(Action::FrameForward,TEXT("+1"),12);
    Button(Action::Rate,FString(TEXT("V    "))+Rates[View.Speed],11);
    Button(Action::NextHit,Focus.Active() ? TEXT("N   NEXT SHOT") : TEXT("N   CONTACT"),11);
    const TCHAR* Names[]={TEXT("MAIN"),TEXT("LOW"),TEXT("HIGH"),TEXT("TRACK")};
    const FString Camera=View.Subject()<0 ? FString(Names[View.Mount()]) :
        FString(UTF8_TO_TCHAR(G.Players[View.Subject()].Description().Family));
    Button(Action::Camera,FString(TEXT("C    "))+Camera,11);
    Button(Action::Audio,Play.Muted ? TEXT("M   OFF") : TEXT("M   ON"),11);
    Button(Action::Panels,TEXT("F5   HIDE"),11);
}

void FMatchCanvas::Match()
{
    if (Play.MainFeed()) TVScore();
    else Score();
    if (G.Hits>0 && (!Play.MainFeed() || Play.PlayBar()))
    {
        Rect(W-243,32,209,68,Navy);
        Type(FString::Printf(TEXT("%d km/h     /     %02d"),FMath::RoundToInt(G.LastSpeed),G.Hits),W-224,41,14,White);
        Type(StrokeCaption(G),W-224,72,10,G.LateReturn?Warning:Mint);
        if (G.Hits==1 && G.Release.Locked() && G.State!=Phase::Finished && !G.AutoNear)
        {
            Rect(W-243,102,209,29,Tile);
            Type(ReleaseHint(G.Release),W-224,108,10,
                G.Release.Feedback==Harbour::ServeTiming::Result::Clean?Mint:Warning);
        }
    }
    if (Play.Paused || G.State==Phase::Finished) Pause();
    else
    {
        PracticeTarget();
        if (!G.AutoNear) BounceGuide();
        TrainingCue();
        PlayControls();
    }
}

void FMatchCanvas::Replay()
{
    const auto& Tape=Play.History;
    const bool Hold=Tape.Frozen();
    const bool LineCall=Tape.LineView();
    if (Play.Highlight.Active())
    {
        const auto& ActionFrame=Play.Highlight.Strike(Tape);
        const float Speed=ActionFrame.Response.Strings.Hitter>=0 ?
            3.6f*ActionFrame.Response.Strings.Outgoing.Length() : G.LastSpeed;
        if (Play.QuietFinal() && !LineCall)
        {
            // The automatic replay stays clean until the pointer moves.
            // Keep the impact close-up free of the lower third.
            const FLinearColor Deep(.003f,.041f,.039f,.96f),Gold(.98f,.74f,.28f);
            Rect(35,32,106,32,Deep);
            for (int I=0;I<3;++I) Rule(46+I*5,53,50+I*5,43,2.5f,Gold);
            Type(TEXT("REPLAY"),68,38,12,White);
            if (!Play.Highlight.AtStrings())
            {
                Rect(35,H-64,225,34,Deep);
                Type(Family(Play.Highlight.Subject),48,H-58,13,White);
                Type(FString::Printf(TEXT("%d km/h"),FMath::RoundToInt(Speed)),154,H-58,13,Gold);
            }
            return;
        }
        const float Y=H-128;
        Gradient(0,H-186,W,186,FLinearColor(.002f,.008f,.018f,.71f));
        Rect(36,34,152,44,Mint);
        Emblem(54,49,14,Navy);
        Type(TEXT("REPLAY"),96,43,14,Navy,false,true);
        Rect(188,34,153,44,Navy);
        Type(LineCall ? TEXT("LINE REVIEW") : Play.Highlight.AtPlayer() ? TEXT("CLOSE-UP") :
            Play.Highlight.Feature() ? TEXT("IMPACT CAM") :
            TEXT("SLOW MOTION"),264,46,11,White,true);
        const int Side=Play.Highlight.Subject;
        const auto& Bio=G.Players[Side].Description();
        const FString Name=UTF8_TO_TCHAR(Bio.Name);
        const FString Text=FString::Printf(TEXT("%s     /     %d km/h"),
            Play.Highlight.AtPlayer() ? TEXT("SETUP SHOT") : StrokeCaption(G),FMath::RoundToInt(Speed));
        Rect(39,Y+14,4,74,Side?Teal:Mint);
        Type(Text,62,Y+15,12,Side?Teal:Mint);
        Type(Name.ToUpper(),61,Y+40,25,White,false,true);
        JoinPoint();
        Button(Action::ImpactCam,Play.Highlight.Feature() ? TEXT("G   Take control") : TEXT("G   Impact Cam"),11);
        Button(Action::PlayerCam,TEXT("Q    Close-up"),12);
        Button(Action::Replay,TEXT("R    Inspect"),12);
        Button(Action::Accept,TEXT("Space    Skip"),12,true);
        if (LineCall) LineDecision();
        return;
    }
    Gradient(0,H-174,W,174,FLinearColor(.002f,.008f,.018f,.82f));
    Button(Action::Replay,TEXT("R   Back to match"),11);
    Button(Action::ImpactCam,TEXT("G   Impact Cam"),10);
    Button(Action::Pause,Hold ? TEXT("P    Resume") : TEXT("P    Freeze"),12,Hold);
    Button(Action::PlayerCam,Play.AtPlayer() ? TEXT("Q    Pull back") : TEXT("Q    Close-up"),11,Play.AtPlayer());
    Button(Action::Camera,LineCall ? TEXT("C   Leave line") :
        Play.Courtside && !Play.AtPlayer() ? TEXT("C   Full court") : TEXT("C   Courtside"),11);
    Button(Action::ResetView,TEXT("Home   Reset"),11);
    if (Play.AtPlayer())
    {
        Button(Action::Framing,Tape.Lens.FramesRacket() ? TEXT("F    Face") : TEXT("F    Racket"),11);
        Button(Action::HandCam,Tape.Lens.Hands ? TEXT("H    Back") : TEXT("H    Hands"),11,Tape.Lens.Hands);
    }
    Button(Action::NextHit,TEXT("N    Next hit"),12);
    Button(Action::Bounce,TEXT("B    Bounce"),12,LineCall);
    Button(Action::Trace,TEXT("T    Paths"),11,Play.Analysis.Active());
    if (Play.Analysis.Active()) StrokeReview();
    const TCHAR* Rate=Tape.Rate()==.125f ? TEXT("0.125x") : Tape.Rate()==.25f ? TEXT("0.25x") :
                      Tape.Rate()==1.f ? TEXT("1x") : TEXT("0.6x");
    Button(Action::Rate,FString(TEXT("V    "))+Rate);
    Button(Action::FrameBack,TEXT("<"),15);
    Button(Action::FrameForward,TEXT(">"),15);
    auto Area=Layout[Action::Timeline];
    const float BarY=Area.Y+Area.H*.5f;
    const float Travel=Area.W*Tape.Fraction();
    Rect(Area.X,BarY-2,Area.W,4,FLinearColor(.25f,.36f,.41f));
    Rect(Area.X,BarY-2,Travel,4,Mint);
    for (int I=0;I<Tape.Count();++I)
    {
        bool Contact=Tape.ContactAt(I);
        if (!Contact && !Tape.CallAt(I)) continue;
        float At=Area.X+Area.W*I/(Tape.Count()-1);
        Rect(At-1.5f,BarY-(Contact?12:7),3,Contact?24:14,Contact?White:Teal);
    }
    Rect(Area.X+Travel-4,BarY-13,8,26,Hot(Action::Timeline)?White:Mint);
    Type(FString::Printf(TEXT("REPLAY     /     %.2f s    OF    %.2f s"),Tape.Position(),Tape.Duration()),36,H-119,13,White);
    if (Play.Analysis.Active())
        Type(TEXT("N   Next hit      /      Arrows   Step      /      T   Hide paths"),W*.5f,H-117,11,White,true,false,true);
    else if (Play.AtPlayer())
        Type(TEXT("Drag to orbit    /    Scroll to zoom"),W*.5f-215,H-117,11,White,true,false,true);
    else if (Play.Courtside || LineCall)
        Type(TEXT("Drag to orbit      /      Scroll to zoom      /      Arrows step through frames"),W*.5f,H-117,11,White,true,false,true);
    Rect(W-260,H-110,5,12,White);
    Type(TEXT("Hit"),W-246,H-117,11,White);
    Rect(W-170,H-107,5,7,Teal);
    Type(TEXT("Bounce"),W-156,H-117,11,Teal);
    if (LineCall) LineDecision();
}

void FMatchCanvas::LineDecision()
{
    const auto& Stamp=Play.History.Read(G).Response.Landing;
    const float Gap=FMath::Abs(Stamp.Margin);
    const bool Good=Stamp.Margin>=0;
    const FLinearColor Decision=Good ? Mint : Warning;
    const FVector Mark(Stamp.CentreZ()*100,Stamp.CentreX()*100,.22);
    const FVector LineEnd(Stamp.EdgeZ*100,Stamp.EdgeX*100,.22);
    const FVector Along=(LineEnd-Mark).GetSafeNormal2D();
    const FVector Across(-Along.Y,Along.X,0.);
    auto Project=[&](FVector Where){return Canvas.Project(Where)/S;};
    const FVector A=Project(Mark),B=Project(LineEnd);
    const bool CloseCall=Gap<.115f;
    if (!CloseCall && A.Z>0 && B.Z>0 && FVector::Dist2D(A,B)>4.)
    {
        const double Length=FVector::Dist2D(A,B);
        const double Clear=FMath::Max(7.,FVector::Dist2D(A,Project(Mark+Along*3.7)));
        if (Length>Clear)
        {
            FVector Start=A+(B-A)*(Clear/Length);
            const int32 Dashes=FMath::Clamp(int32((Length-Clear)/16.),1,60);
            for (int32 K=0;K<Dashes;++K)
            {
                const auto U=FMath::Lerp(Start,B,double(K)/Dashes);
                const auto V=FMath::Lerp(Start,B,(K+.65)/Dashes);
                Rule(U.X,U.Y,V.X,V.Y,3.75f,Navy);
                Rule(U.X,U.Y,V.X,V.Y,1.85f,Decision);
            }
        }
        const double R=FMath::Clamp(.092*FVector::Dist2D(Mark,LineEnd),1.85,15.);
        const auto L=Project(LineEnd-Across*R);
        const auto T=Project(LineEnd+Across*R);
        Rule(L.X,L.Y,T.X,T.Y,6.4f,Navy);
        Rule(L.X,L.Y,T.X,T.Y,3.f,Decision);
    }
    Rect(36,109,284,124,Navy);
    Rect(36,109,4,124,Decision);
    Type(TEXT("LINE REVIEW"),54,122,11,Cool);
    Type(Good?TEXT("IN"):TEXT("OUT"),51,143,32,Decision);
    const FString Distance=Gap>=1 ? FString::Printf(TEXT("%.2f m"),Gap) :
        Gap<.0005f ? TEXT("< 1 mm") : Gap<.01f ? FString::Printf(TEXT("%.0f mm"),Gap*1000) :
        FString::Printf(TEXT("%.1f cm"),Gap*100);
    Type(Distance,176,155,19,White);
    Type(Good ? TEXT("Inside the boundary") : TEXT("Beyond the boundary"),54,200,11,Cool,false,false,true);
    if (CloseCall) Footprint(Stamp);
}

// The visible sphere overhangs the compressed contact patch. When the
// gap is tiny, a ruler drawn through the ball would obscure the evidence.
// Use one scale for both axes so an oblique print at a corner stays true.
void FMatchCanvas::Footprint(const Harbour::CourtContact& Stamp)
{
    constexpr float X=54,Y=250,Width=248,Height=119;
    const FLinearColor Ink=Stamp.Margin>=0 ? Mint : Warning;
    Rect(36,233,284,184,Navy);
    Rect(36,233,4,184,Ink);
    Rect(X,Y,Width,Height,Tile);
    const auto& Path=Stamp.Print;
    const auto End=Path.At(1);
    const auto Mid=Path.At(.5f);
    const float Extra=Mid.Radius+.015f;
    const float U0=FMath::Min(Stamp.EdgeX,Stamp.X+FMath::Min(0.f,End.X))-Extra;
    const float V0=FMath::Min(Stamp.EdgeZ,Stamp.Z+FMath::Min(0.f,End.Z))-Extra;
    const float U1=FMath::Max(Stamp.EdgeX,Stamp.X+FMath::Max(0.f,End.X))+Extra;
    const float V1=FMath::Max(Stamp.EdgeZ,Stamp.Z+FMath::Max(0.f,End.Z))+Extra;
    const float Units=FMath::Min(Width/(U1-U0),Height/(V1-V0));
    auto Px=[&](float A){return X+Width*.5f+(A-(U0+U1)*.5f)*Units;};
    auto Py=[&](float A){return Y+Height*.5f-(A-(V0+V1)*.5f)*Units;};
    const float Left=Px(Stamp.Court.Left),Right=Px(Stamp.Court.Right);
    const float Top=Py(FMath::Max(0.f,Stamp.Court.End));
    const float Lower=Py(FMath::Min(0.f,Stamp.Court.End));
    const float L=FMath::Max(Left,X),R=FMath::Min(X+Width,Right);
    const float T=FMath::Max(Top,Y),D=FMath::Min(Y+Height,Lower);
    Rect(L,T,R-L,D-T,FLinearColor(.028f,.132f,.158f));
    if (Left>=X) Rect(L,T,2,D-T,White);
    if (Right<=X+Width) Rect(R-2,T,2,D-T,White);
    if (Top>=Y) Rect(L,T,R-L,2,White);
    if (Lower<=Y+Height) Rect(L,D-2,R-L,2,White);

    // Scan-convert the union once per row to avoid drawing translucent
    // circles on top of each other and biasing the apparent footprint.
    float A[int32(Height)],B[int32(Height)];
    for (int32 J=0;J<int32(Height);++J) { A[J]=X+Width; B[J]=X; }
    for (int32 I=0;I<=48;++I)
    {
        const auto Patch=Path.At(I/48.f);
        const float Cx=Px(Stamp.X+Patch.X),Cy=Py(Stamp.Z+Patch.Z)-Y;
        const float Radius=Patch.Radius*Units;
        const int32 First=FMath::Max(0,FMath::FloorToInt(Cy-Radius));
        const int32 Last=FMath::Min(int32(Height)-1,FMath::CeilToInt(Cy+Radius));
        for (int32 J=First;J<=Last;++J)
        {
            const float Span=Radius*Radius-FMath::Square(J+.5f-Cy);
            if (Span<=0) continue;
            const float Half=FMath::Sqrt(Span);
            A[J]=FMath::Min(A[J],Cx-Half);
            B[J]=FMath::Max(B[J],Cx+Half);
        }
    }
    for (int32 J=0;J<int32(Height);++J)
        if (B[J]>A[J]) Rect(A[J],Y+J,B[J]-A[J],1.19f,Ink);
    Type(TEXT("CONTACT PATCH"),X,382,10,Cool);
    Type(FString::Printf(TEXT("%.1f ms"),1000*Path.Dwell),X+189,379,12,White);
}
